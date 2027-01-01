// =============================================================================
// EH3D-NODE-PNP-HEAD - main/machine_board.cpp
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
// GPL-3.0-or-later - see LICENSE
// =============================================================================
// The BoardPort of core/head_machine.hpp on the ESP32-S3: GPIO for the outputs and inputs, LEDC for the lights and the PWM actuators, the first converter for the pressure sensors, a
// periodic timer that sends the steps, UART1 for the drivers and one TCP port for the orders. Nothing here has run on a board.
#include "machine_board.hpp"

#include <atomic>
#include <cerrno>
#include <cstring>
#include <new>

extern "C" {
#include "driver/gpio.h"
#include "driver/ledc.h"
#include "driver/uart.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lwip/sockets.h"
#include "nvs.h"
}

#include "core/admin_sources.hpp"
#include "core/head_machine.hpp"
#include "core/machine_port.hpp"
#include "node_guard.hpp"

namespace eh3d::machine {
namespace {

constexpr char kTag[] = "machine";
constexpr int kStepPeriodUs = 200;  // the fastest a motor is stepped (pnp_head::kMaxStepsPerSecond allows 4000 a second)
constexpr int kMaxAxes = 2 * pnp_head::kMaxNozzles;
constexpr int kPwmChannels = 6;  // two lights and four actuators

class EspBoard : public pnp_head::BoardPort, public pnp_head::PortSockets {
public:
  explicit EspBoard(std::string sources) : sources_(std::move(sources)) {}

  bool open_port(std::uint16_t port) {
    listener_ = socket(AF_INET, SOCK_STREAM, IPPROTO_IP);
    if (listener_ < 0) return false;
    const int yes = 1;
    setsockopt(listener_, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof yes);
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    address.sin_port = htons(port);
    if (bind(listener_, reinterpret_cast<sockaddr*>(&address), sizeof address) != 0 || listen(listener_, 4) != 0) return false;
    return fcntl(listener_, F_SETFL, fcntl(listener_, F_GETFL, 0) | O_NONBLOCK) == 0;
  }

  std::uint32_t now_ms() const override { return static_cast<std::uint32_t>(esp_timer_get_time() / 1000); }
  void sleep_ms(std::uint32_t ms) override { vTaskDelay(pdMS_TO_TICKS(ms) > 0 ? pdMS_TO_TICKS(ms) : 1); }
  void alive() override { nodeguard::beat("machine"); }

  void setup_output(int pin, bool level_high) override {
    const gpio_num_t gpio = static_cast<gpio_num_t>(pin);
    gpio_reset_pin(gpio);
    gpio_set_level(gpio, level_high ? 1 : 0);
    gpio_set_direction(gpio, GPIO_MODE_INPUT_OUTPUT);  // the level of the pad is read back
  }
  void setup_pwm(int pin, int pct) override {
    if (channels_ >= kPwmChannels) return;
    if (channels_ == 0) {
      ledc_timer_config_t timer{};
      timer.speed_mode = LEDC_LOW_SPEED_MODE;
      timer.duty_resolution = LEDC_TIMER_10_BIT;
      timer.timer_num = LEDC_TIMER_0;
      timer.freq_hz = 1000;
      timer.clk_cfg = LEDC_AUTO_CLK;
      ESP_ERROR_CHECK(ledc_timer_config(&timer));
    }
    ledc_channel_config_t channel{};
    channel.gpio_num = pin;
    channel.speed_mode = LEDC_LOW_SPEED_MODE;
    channel.channel = static_cast<ledc_channel_t>(channels_);
    channel.timer_sel = LEDC_TIMER_0;
    channel.duty = pnp_head::pwm_duty(pct);
    ESP_ERROR_CHECK(ledc_channel_config(&channel));
    pwm_pin_[channels_] = pin;
    pwm_pct_[channels_] = pct;
    ++channels_;
  }
  void setup_input(int pin, bool pull_up) override {
    const gpio_num_t gpio = static_cast<gpio_num_t>(pin);
    gpio_reset_pin(gpio);
    gpio_set_direction(gpio, GPIO_MODE_INPUT);
    gpio_set_pull_mode(gpio, pull_up ? GPIO_PULLUP_ONLY : GPIO_FLOATING);
  }
  void write_digital(int pin, bool level_high) override { gpio_set_level(static_cast<gpio_num_t>(pin), level_high ? 1 : 0); }
  bool read_digital(int pin) override { return gpio_get_level(static_cast<gpio_num_t>(pin)) != 0; }
  void write_pwm(int pin, int pct) override {
    for (int i = 0; i < channels_; ++i) {
      if (pwm_pin_[i] != pin || pwm_pct_[i] == pct) continue;
      const ledc_channel_t channel = static_cast<ledc_channel_t>(i);
      ledc_set_duty(LEDC_LOW_SPEED_MODE, channel, pnp_head::pwm_duty(pct));
      ledc_update_duty(LEDC_LOW_SPEED_MODE, channel);
      pwm_pct_[i] = pct;
    }
  }
  double read_analog(int pin) override {
    adc_unit_t unit;
    adc_channel_t channel;
    if (adc_oneshot_io_to_channel(pin, &unit, &channel) != ESP_OK || unit != ADC_UNIT_1) return 0.0;
    if (adc_ == nullptr) {
      adc_oneshot_unit_init_cfg_t init{};
      init.unit_id = ADC_UNIT_1;
      if (adc_oneshot_new_unit(&init, &adc_) != ESP_OK) { adc_ = nullptr; return 0.0; }
    }
    if ((adc_ready_ & (1u << channel)) == 0) {
      adc_oneshot_chan_cfg_t config{};
      config.atten = ADC_ATTEN_DB_12;
      config.bitwidth = ADC_BITWIDTH_12;
      if (adc_oneshot_config_channel(adc_, channel, &config) != ESP_OK) return 0.0;
      adc_ready_ |= 1u << channel;
    }
    int raw = 0;
    return adc_oneshot_read(adc_, channel, &raw) == ESP_OK ? static_cast<double>(raw) : 0.0;
  }

  void pulse_steps(int step_pin, int dir_pin, bool forward, long count) override {
    Axis* axis = nullptr;
    for (int i = 0; i < axes_; ++i)
      if (axis_[i].step == step_pin) axis = &axis_[i];
    if (axis == nullptr) {
      if (axes_ >= kMaxAxes) return;
      axis = &axis_[axes_];
      axis->step = step_pin;
      ++axes_;
      if (timer_ == nullptr) {
        esp_timer_create_args_t args{};
        args.callback = &EspBoard::on_timer;
        args.arg = this;
        args.name = "steps";
        ESP_ERROR_CHECK(esp_timer_create(&args, &timer_));
        ESP_ERROR_CHECK(esp_timer_start_periodic(timer_, kStepPeriodUs));
      }
    }
    // what has not been sent yet and goes the other way is taken off, so that the count stays right when a move turns round
    // under the lock of the step timer: a step taken between the reading and the writing of the count would be sent twice or towards the wrong side
    portENTER_CRITICAL(&steps_lock_);
    const long left = axis->pending.exchange(0);
    const long total = (axis->forward ? left : -left) + (forward ? count : -count);
    if (total != 0) axis->forward = total > 0;
    gpio_set_level(static_cast<gpio_num_t>(dir_pin), axis->forward ? 1 : 0);
    axis->pending.store(total >= 0 ? total : -total);
    portEXIT_CRITICAL(&steps_lock_);
  }

  void uart_begin(int tx_pin, int baud) override {
    uart_config_t config{};
    config.baud_rate = baud;
    config.data_bits = UART_DATA_8_BITS;
    config.parity = UART_PARITY_DISABLE;
    config.stop_bits = UART_STOP_BITS_1;
    config.flow_ctrl = UART_HW_FLOWCTRL_DISABLE;
    config.source_clk = UART_SCLK_DEFAULT;
    ESP_ERROR_CHECK(uart_driver_install(UART_NUM_1, 256, 0, 0, nullptr, 0));
    ESP_ERROR_CHECK(uart_param_config(UART_NUM_1, &config));
    ESP_ERROR_CHECK(uart_set_pin(UART_NUM_1, tx_pin, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE));
  }
  void uart_write(const std::uint8_t* data, std::size_t length) override {
    uart_write_bytes(UART_NUM_1, data, length);
    uart_wait_tx_done(UART_NUM_1, pdMS_TO_TICKS(20));
    esp_rom_delay_us(200);  // a gap between two datagrams
  }

  // The safe state and the physical stop outlive a restart. A value that cannot be read counts as the safe state.
  int load_held() override {
    nvs_handle_t handle;
    const esp_err_t opened = nvs_open("pnp_machine", NVS_READONLY, &handle);
    if (opened == ESP_ERR_NVS_NOT_FOUND) return 0;
    if (opened != ESP_OK) return 1;
    std::uint8_t code = 0;
    const esp_err_t read = nvs_get_u8(handle, "held", &code);
    nvs_close(handle);
    if (read == ESP_ERR_NVS_NOT_FOUND) return 0;
    return read == ESP_OK && code <= 2 ? code : 1;
  }
  void save_held(int code) override {
    nvs_handle_t handle;
    if (nvs_open("pnp_machine", NVS_READWRITE, &handle) != ESP_OK) {
      ESP_LOGE(kTag, "the safe state could not be written: it will not outlive a restart");
      return;
    }
    if (nvs_set_u8(handle, "held", static_cast<std::uint8_t>(code)) != ESP_OK || nvs_commit(handle) != ESP_OK)
      ESP_LOGE(kTag, "the safe state could not be written: it will not outlive a restart");
    nvs_close(handle);
  }

  // The calibrations of the vacuum sensors outlive a restart. A text that cannot be read is no calibration: the settings are used.
  std::string load_calibration() override {
    nvs_handle_t handle;
    if (nvs_open("pnp_machine", NVS_READONLY, &handle) != ESP_OK) return std::string();
    char text[800] = {};
    std::size_t size = sizeof(text);
    const esp_err_t read = nvs_get_str(handle, "calib", text, &size);
    nvs_close(handle);
    return read == ESP_OK ? std::string(text) : std::string();
  }
  void save_calibration(const std::string& text) override {
    nvs_handle_t handle;
    if (nvs_open("pnp_machine", NVS_READWRITE, &handle) != ESP_OK) {
      ESP_LOGE(kTag, "the calibration could not be written: it will not outlive a restart");
      return;
    }
    if (nvs_set_str(handle, "calib", text.c_str()) != ESP_OK || nvs_commit(handle) != ESP_OK)
      ESP_LOGE(kTag, "the calibration could not be written: it will not outlive a restart");
    nvs_close(handle);
  }

  // The loop of this task reads the stop button: core/machine_port.hpp never waits for a client, and no socket here does either.
  void serve(const std::function<std::string(const std::string&, std::uint32_t)>& answer) override { port_.serve(*this, answer); }

  int accept_client(std::uint32_t& source) override {
    if (listener_ < 0) return -1;
    sockaddr_in peer{};
    socklen_t length = sizeof peer;
    const int fd = accept(listener_, reinterpret_cast<sockaddr*>(&peer), &length);
    if (fd < 0) return -1;
    source = ntohl(peer.sin_addr.s_addr);
    if (fcntl(fd, F_SETFL, fcntl(fd, F_GETFL, 0) | O_NONBLOCK) != 0) {
      close(fd);
      return -1;
    }
    return fd;
  }
  bool allowed(std::uint32_t source) override { return adminsrc::allowed(source, sources_); }
  int receive(int fd, char* data, std::size_t length) override {
    const int n = recv(fd, data, length, 0);
    if (n >= 0) return n;
    return errno == EWOULDBLOCK || errno == EAGAIN ? pnp_head::kNothingYet : -2;
  }
  int send_some(int fd, const char* data, std::size_t length) override {
    const int n = send(fd, data, length, 0);
    if (n >= 0) return n;
    return errno == EWOULDBLOCK || errno == EAGAIN ? pnp_head::kNothingYet : -2;
  }
  void drop(int fd) override { close(fd); }

private:
  struct Axis {
    int step = -1;
    bool forward = true;
    std::atomic<long> pending{0};
  };

  static void on_timer(void* self) {
    EspBoard& board = *static_cast<EspBoard*>(self);
    bool high[kMaxAxes] = {};
    portENTER_CRITICAL(&board.steps_lock_);
    for (int i = 0; i < board.axes_; ++i) {
      if (board.axis_[i].pending.load() <= 0) continue;
      board.axis_[i].pending.fetch_sub(1);
      gpio_set_level(static_cast<gpio_num_t>(board.axis_[i].step), 1);
      high[i] = true;
    }
    portEXIT_CRITICAL(&board.steps_lock_);
    esp_rom_delay_us(2);
    for (int i = 0; i < board.axes_; ++i)
      if (high[i]) gpio_set_level(static_cast<gpio_num_t>(board.axis_[i].step), 0);
  }

  std::string sources_;
  int listener_ = -1;
  pnp_head::MachinePort port_;
  int channels_ = 0;
  int pwm_pin_[kPwmChannels] = {};
  int pwm_pct_[kPwmChannels] = {};
  adc_oneshot_unit_handle_t adc_ = nullptr;
  unsigned adc_ready_ = 0;
  Axis axis_[kMaxAxes];
  std::atomic<int> axes_{0};
  portMUX_TYPE steps_lock_ = portMUX_INITIALIZER_UNLOCKED;
  esp_timer_handle_t timer_ = nullptr;
};

struct Run {
  EspBoard board;
  pnp_head::Machine machine;
  Run(const std::string& sources, const pnp_head::MachineSetup& setup) : board(sources), machine(board, setup) {}
};

void machine_task(void* argument) {
  Run& run = *static_cast<Run*>(argument);
  run.machine.begin();
  unsigned long faults = 0;
  for (;;) {
    nodeguard::beat("machine");
    run.machine.run_once();
    if (run.machine.output_faults() != faults) {
      faults = run.machine.output_faults();
      ESP_LOGE(kTag, "an output does not follow what is written to it (%lu so far): it is held off until a restart", faults);
    }
  }
}

}  // namespace

pnp_head::ParkedBox& parked_box() {
  static pnp_head::ParkedBox box;
  return box;
}

void start(const config::Settings& settings) {
  if (!settings.machine.enabled) {
    ESP_LOGW(kTag, "the machine part is off: no pump, valve, motor or sensor is touched");
    return;
  }
  const pnp_head::MachineSetup setup = pnp_head::load_machine(settings.machine.config, settings.machine.token);
  if (!setup.ok()) {
    for (const pnp_head::Problem& problem : setup.problems) ESP_LOGE(kTag, "machine setting %s: %s", problem.key.c_str(), problem.code.c_str());
    ESP_LOGE(kTag, "the machine part stays off");
    return;
  }
  Run* run = new (std::nothrow) Run(settings.admin_sources, setup);
  if (run == nullptr || !run->board.open_port(setup.head.port)) {
    ESP_LOGE(kTag, "the port %u of the machine could not be opened: the machine part stays off", static_cast<unsigned>(setup.head.port));
    return;
  }
  run->machine.attach(&parked_box());
  nodeguard::expect_task("machine");
  if (xTaskCreate(machine_task, "machine", 12288, run, 5, nullptr) != pdPASS) ESP_LOGE(kTag, "the task of the machine could not be started");
  else ESP_LOGW(kTag, "the machine part is on, orders on port %u. It has never been tried on a board", static_cast<unsigned>(setup.head.port));
}

}  // namespace eh3d::machine
