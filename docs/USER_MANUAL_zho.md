# EH3D-NODE-PNP-HEAD: 用户手册

[English](USER_MANUAL.md) · [Español](USER_MANUAL_spa.md) · [Deutsch](USER_MANUAL_deu.md) · [Français](USER_MANUAL_fra.md) · [Italiano](USER_MANUAL_ita.md) · [日本語](USER_MANUAL_jpn.md) · **中文** · [Português](USER_MANUAL_por.md)

**[接线与烧录指南](WIRING_AND_FLASHING_zho.md)**

贴片机机头节点的逻辑：真空泵和每个吸嘴一个阀（1 到 6）、压力传感器或真空开关、吹气、每个吸嘴的 Z 与旋转、两路灯光和互锁。贴片程序负责规划；本节点负责执行并拒绝不安全的动作。

现状：**机器部分只在模拟器中运行过。固件包含面板、网络、签名更新和机器部分（开启之前保持关闭）；从未在电路板上运行，也从未接过泵、阀、传感器或电机。**

## 接线

**代码没有定义任何接线。**引脚号是设置项，出厂时一个也没有；机器部分只有在开启时才驱动它们。下列部件为初步设想，未经核实。

| 部件 | 含义 |
|---|---|
| 控制器 | 计划使用 ESP32-S3 模组。 |
| 泵与阀 | 小型隔膜泵、每吸嘴一个带驱动的电磁阀、一个吹气阀。 |
| 真空检测 | 每吸嘴：表压传感器（模拟）或真空开关（数字）。 |
| Z 与旋转 | 每轴每吸嘴一个电机；型号未定。 |
| 灯光 | 上视和下视相机用的 PWM LED。 |
| 执行器 | `actuator_1_pin` 至 `actuator_4_pin`，均为 `-1`。 |
| 吸嘴抬起信号线 | `xy_clear_pin = -1`，`xy_clear_active_high = 1`。 |

## 首次设置

固件按照 [接线与刷写指南](WIRING_AND_FLASHING_zho.md) 用 `esptool` 刷写到电路板上；尚未在任何电路板上试过。之后在管理面板（系统页面）中用专用令牌和引脚启用机器部分，它在端口 `8080` 上应答。逻辑部分也可以用模拟器运行，需要有 C++17 编译器和 CMake 3.16 以上的电脑：

```text
cmake -S tests -B build/host
cmake --build build/host
ctest --test-dir build/host --output-on-failure
```

1. 把 `head.cfg.example` 复制为 `head.cfg` 并按需修改。
2. 设置 `token`（8 到 64 个字符）。没有令牌时所有移动或修改指令都被拒绝。
3. 设置 `nozzles` 和每个吸嘴的传感器类型。
4. 仅在 `calibration_enabled = 1` 时校准模拟传感器：先通大气归零，再用已知真空。每个吸嘴的校准在重启后仍然保留，直到在设置中修改 `pressure_zero` 或 `pressure_scale`。

## 网页面板

机器部分的固件带有管理面板（FIRMWARE.md），仅在计算机上试过。对于驱动电机的贴装头，其概览页面有 **吸嘴归位确认** 卡片：每次启动后查看贴装头，勾选复选框并按 **吸嘴已归位**（仅管理员）。发生物理急停后，在急停被确认（`POST /api/ack`）之前都会被拒绝，重启后也一样。其作用与 `POST /api/parked` 相同。贴装头持有元件、正在运动或泵在运转时，面板的重启、恢复出厂设置和固件更新会被拒绝，除非勾选 **即使贴装头忙碌也执行**。

管理员可以在系统页面再次输入密码后，将全部设置导出到文件（`POST /api/v1/config/export`），并在另一块板上加载该文件：其中的值会填入网络页面和机器卡片，在那里按下 **保存** 之前不会保存任何内容。该文件包含密码和令牌。

## 接口

这些请求由固件的机器部分在端口 `8080` 上应答（模拟器也一样）；尚未与任何服务程序联调。每个应答一行 JSON；令牌用 `Authorization: Bearer`。全部字段见 CONTRACT.md。

| 请求 | 含义 |
|---|---|
| `GET /api/status` | 机头与全部吸嘴（无需令牌）。 |
| `GET /api/nozzle?n=N` | 单个吸嘴。 |
| `POST /api/nozzle/pick?n=N` | 开阀并报告 `held` 或 `vacuum_not_reached`。 |
| `POST /api/nozzle/place?n=N` | 吹气放件，仅限低位。 |
| `POST /api/nozzle/blow?n=N` | 只吹气；持件时不可。 |
| `POST /api/z?n=N&mm=H` | 移到高度 H。 |
| `POST /api/rotate?n=N&deg=D` | 转到角度 D，仅限足够高处。 |
| `POST /api/light?up=P&down=Q` | 灯光百分比。 |
| `POST /api/stop` | 停止全部运动并关闭执行器；真空保持。 |
| `POST /api/ack[?n=N]` | 清除吸嘴故障；不带 `n` 时解除安全状态。 |
| `POST /api/vacuum/calibrate?n=N&kind=zero\|scale[&kpa=K]` | 模拟传感器的零点或比例。 |
| `POST /api/xy?moving=1\|0` | 机器申请 XY 移动或报告已停。 |
| `GET\|POST /api/actuator?id=I[&percent=P]` | 通用执行器。 |
| `GET /api/dispenser, POST /api/dispenser/pulse\|prime\|stop` | 点锡膏配置（模拟器）。 |
| `POST /api/selftest` | 贴装头自检：会打开每个阀。 |

## 设置

在 `head.cfg` 中；超范围的值或未知键会提示并保留默认值。

| 键 | 默认值 | 含义 |
|---|---|---|
| `token` | — | 访问令牌。 |
| `port` | `80` | HTTP 端口。 |
| `nozzles` | `2` | 1 到 6。 |
| `z_min_mm / z_max_mm / z_safe_mm` | `0 / 40 / 35` | 行程与安全高度。 |
| `z_speed_mm_s / rot_speed_deg_s` | `30 / 360` | 轴速度。 |
| `rot_min_deg / rot_max_deg` | `-180 / 180` | 旋转限位。 |
| `rotate_min_z_mm / release_max_z_mm` | `10 / 5` | 允许旋转的最低高度；允许放件的最高高度。 |
| `vacuum_target_kpa / vacuum_hold_min_kpa` | `50 / 35` | 持件所需真空；低于后者视为丢件。 |
| `vacuum_settle_ms / vacuum_loss_ms / blow_ms` | `600 / 100 / 80` | 建立时间、丢失时间、吹气时间。 |
| `release_check_ms` | `500` | 放件后真空下降的最长时间；超时吸嘴记为 `HEAD-V03`。 |
| `pump_max_run_s` | `600` | 泵最长连续运行（秒）。 |
| `nozzle_1_sensor .. nozzle_6_sensor` | `analog` | `analog` 或 `digital`。 |
| `pressure_zero / pressure_scale` | `0 / 0.1` | kPa =（原始值 - 零点）x 比例。 小于 0 的比例用于信号随真空下降的传感器。 |
| `calibration_enabled` | `0` | 允许校准。 |
| `link_lost_ms` | `2000` | 服务器静默多久进入安全状态。 |
| `ack_min_heartbeats / ack_min_window_ms` | `3 / 3000` | 解除安全状态之前需要的连续状态读取；`0 / 0` 表示不要求。 |
| `safe_vacuum / safe_z_retract` | `off / 1` | 真空 `off` 或 `hold`；抬起吸嘴。 |
| `open_stop / open_stop_gap_ms` | `1 / 250` | 无令牌停止及其频率限制。 |
| `stop_input / stop_pin / stop_release_ms` | `off / -1 / 50` | 停止按钮：`off` 或 `nc`（断线即停）、引脚，以及回路需保持闭合的时间。 |
| `token_brake_tries` | `5` | 锁定前允许的错误令牌次数。 |

## 安全与停机行为

- 无指令时泵关、阀闭。
- 超过 `link_lost_ms` 没有带令牌的请求即进入安全状态：泵关阀闭（持件可能掉落，除非 `safe_vacuum = hold`）、吸嘴抬起、灯灭，直到确认。指令等待期间也要持续查询。 在用 `POST /api/ack` 解除安全状态之前，需带令牌读取 `GET /api/status`，大约每秒一次，持续三秒（`ack_min_heartbeats`、`ack_min_window_ms`）；在此之前应答为 `still_active`。
- 停止不会放掉元件，默认无需令牌。
- 有故障或处于安全状态的吸嘴不会下降；上升允许。
- 只有全部吸嘴抬起才允许 XY 移动；移动期间禁止下降。
- 可选停止按钮（常闭触点，`stop_input = nc` 和 `stop_pin`，默认关闭）：按下或断线时机头立即进入安全状态且不做任何运动，并保持锁定，直到回路闭合并发送 `POST /api/ack`。仅在模拟器中验证，未在电路板上试过。
- 对于驱动电机的贴装头，**每次启动后**（上电、重启、更新）节点都不知道吸嘴在哪里：请确认吸嘴位于最高处且旋转为零，然后携带令牌发送 `POST /api/parked`。在此之前任何吸嘴都不会移动，也不允许 X 和 Y 运动。
- **不是安全系统**：急停和限位属于机器本身。

## 错误代码

自检代码（见 `selfcheck_codes`；结论为 `ok`、`warn` 或 `fail`）：

| 代码 | 级别 | 含义 |
|---|---|---|
| `HDN-S01` | warn | 无令牌。 |
| `HDN-S02` | fail | 安全状态。 |
| `HDN-M01` | fail | 电机堵转；请重启节点。 |
| `HDN-F01` | warn | 某吸嘴有故障。 |
| `HDN-V01` | info | 一次取件未达到真空。 |
| `HDN-C01` | info | 已允许校准。 |

| 代码 | 含义 |
|---|---|
| `HEAD-V01` | 未达到真空（报警，非故障）。 |
| `HEAD-V02` | 持有的元件丢失；故障。 |
| `HEAD-V03` | 元件未放下：真空没有下降；故障。 |
| `HEAD-S01` | 传感器读数不可能；故障。 |
| `HEAD-S02` | 传感器读数冻结；故障。 |
| `HEAD-P01` | 泵运行过久；故障。 |
| `HEAD-L01` | 机头处于安全状态。 |
| `HEAD-E01` | 停止按钮被按下或回路断开（锁定）。 |
| `HEAD-T01` | 开机检查：静止读数异常。 |
| `HEAD-T02` | 开机检查：真空不足。 |
| `HEAD-T03` | 开机检查：关阀后真空不消失。 |
| `HEAD-T04` | 开机检查：吸嘴上有元件。 |
| `HEAD-T05` | 开机检查：灯光未响应。 |

请求被拒的原因：

| 代码 | 含义 |
|---|---|
| `401 unauthorized` | 缺少令牌或错误。 |
| `429 too_many_attempts / too_many_requests` | 错误令牌过多被锁，或停止请求过密。 |
| `safe_state` | 请先确认。 |
| `fault / busy` | 吸嘴故障或忙，或另一指令在等待。 |
| `not_holding / holding` | 没有持件，或正持件。 |
| `interlock_release_high` | 放件前先下降。 |
| `interlock_rotate_low` | 旋转前先抬高。 |
| `interlock_xy_nozzle_low / interlock_xy_moving` | 有吸嘴在低位，或机器正在移动。 |
| `out_of_range / bad_request` | 数值超限或无法读取。 |

## 故障排除

| 现象 | 检查或处理 |
|---|---|
| 全部返回 401。 | 设置至少 8 个字符的令牌并放在请求头中。 |
| 机头反复进入安全状态。 | 带令牌的查询间隔要短于 `link_lost_ms`，然后 `POST /api/ack`。 在此之前先带令牌读取 `GET /api/status`，大约每秒一次，持续三秒，否则应答为 `still_active`。 |
| 总是 `vacuum_not_reached`。 | 实机检查密封、气管和目标值；模拟器中检查注入的故障。 |
| 故障清不掉。 | `still_active`：传感器仍读数异常。 |
| 某设置无效果。 | 超范围或与其他项冲突，该组已回到默认值。 |
| 校准返回 `disabled` 或 `not_analog`。 | 启用校准；开关型传感器没有比例。 |

## 限制

- 固件的机器部分在开启之前保持关闭，从未在电路板上运行（没有回零、料架、换嘴器和启动自检）。
- 模拟的真空、噪声和延迟都是虚构值；没有任何调校。
- 服务器插件尚未使用本节点；本节点无相机。
- 明文 HTTP：仅限车间网络。

## 未在硬件上验证

全部。HARDWARE.md 中的台架测试 H-01 至 H-16 说明首个实机机头需要做什么。
