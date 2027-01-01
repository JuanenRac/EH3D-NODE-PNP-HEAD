# EH3D-NODE-PNP-HEAD: user manual

**English** · [Español](USER_MANUAL_spa.md) · [Deutsch](USER_MANUAL_deu.md) · [Français](USER_MANUAL_fra.md) · [Italiano](USER_MANUAL_ita.md) · [日本語](USER_MANUAL_jpn.md) · [中文](USER_MANUAL_zho.md) · [Português](USER_MANUAL_por.md)

**[Wiring and flashing guide](WIRING_AND_FLASHING.md)**

The logic of a node for the head of a pick-and-place machine: vacuum pump and one valve per nozzle (1 to 6), pressure sensor or vacuum switch, puff of air, Z and rotation of each nozzle, two lights and the interlocks. The pick-and-place program plans; this node would carry out and refuse what is unsafe.

Status: **the machine part has run in the simulator only. The firmware carries the panel, the network, the signed update and the machine part, which is off until it is switched on; it has never run on a board and nothing has been connected to a pump, valve, sensor or motor.**

## Wiring

**The code defines no wiring.** Pin numbers are settings, none by default; the machine part drives them only when it is switched on. The parts below are preliminary and unverified.

| Part | Meaning |
|---|---|
| Controller | An ESP32-S3 module is foreseen. |
| Pump and valves | Small diaphragm pump, one solenoid valve and driver per nozzle, a puff valve. |
| Vacuum sensing | Per nozzle: gauge pressure sensor (analog) or vacuum switch (digital). |
| Z and rotation | One motor per axis and nozzle; model not chosen. |
| Lights | PWM LEDs for the cameras looking up and down. |
| Actuators | `actuator_1_pin` to `actuator_4_pin`, all `-1`. |
| Nozzles-raised line | `xy_clear_pin = -1`, `xy_clear_active_high = 1`. |

## First setup

The firmware is flashed on the board with `esptool`, as the [wiring and flashing guide](WIRING_AND_FLASHING.md) says; no board has been tried. The machine part is then switched on in the panel (System page) with its own token and pins, and answers on port `8080`. The logic can also be run with its simulator, on a computer with a C++17 compiler and CMake 3.16 or newer:

```text
cmake -S tests -B build/host
cmake --build build/host
ctest --test-dir build/host --output-on-failure
```

1. Copy `head.cfg.example` to `head.cfg` and change what you need.
2. Set `token` (8 to 64 characters). Without it every order that moves or changes something is refused.
3. Set `nozzles` and the sensor kind of each.
4. Calibrate analog sensors only with `calibration_enabled = 1`: zero open to air, then a known vacuum. Each nozzle keeps its own calibration, also through a restart, until `pressure_zero` or `pressure_scale` is changed in the settings.

## Web panel

The firmware of the machine part has an administration panel (FIRMWARE.md), tried on a computer only. On a head whose motors are driven, its Overview page has the card **Parked nozzles**: after every start, look at the head, tick the box and press **Nozzles parked** (administrators only). A physical stop keeps it refused until the stop is acknowledged (`POST /api/ack`), also after a restart. It does the same as `POST /api/parked`. The restart, the factory reset and the firmware update of the panel are refused while the head holds a part, moves or runs the pump, unless **even if the head is busy** is ticked.

An administrator can export all the settings to a file from the System page, after typing the password again (`POST /api/v1/config/export`), and load such a file on another board: its values are proposed in the Network page and the machine card, and nothing is saved until **Save** is pressed there. The file holds passwords and the token.

## Interfaces

The machine part of the firmware answers these requests on port `8080` (and the simulator does too); no server program has been tried against it. One line of JSON per answer; token as `Authorization: Bearer`. CONTRACT.md lists every field.

| Request | Meaning |
|---|---|
| `GET /api/status` | Head and all nozzles (no token needed). |
| `GET /api/nozzle?n=N` | One nozzle. |
| `POST /api/nozzle/pick?n=N` | Open the valve and report `held` or `vacuum_not_reached`. |
| `POST /api/nozzle/place?n=N` | Release with a puff, only low enough. |
| `POST /api/nozzle/blow?n=N` | Puff alone; not while holding. |
| `POST /api/z?n=N&mm=H` | Move to height H. |
| `POST /api/rotate?n=N&deg=D` | Turn to angle D, only high enough. |
| `POST /api/light?up=P&down=Q` | Lights in percent. |
| `POST /api/stop` | Stop every move and switch the actuators off; the vacuum stays. |
| `POST /api/ack[?n=N]` | Clear a nozzle fault, or without `n` the safe state. |
| `POST /api/vacuum/calibrate?n=N&kind=zero\|scale[&kpa=K]` | Zero or scale of an analog sensor. |
| `POST /api/xy?moving=1\|0` | The machine asks to move in X and Y, or says it stopped. |
| `GET\|POST /api/actuator?id=I[&percent=P]` | A generic actuator. |
| `GET /api/dispenser, POST /api/dispenser/pulse\|prime\|stop` | Paste dispenser profile (simulator). |
| `POST /api/selftest` | The check of the head on itself: it opens each valve. |

## Settings

In `head.cfg`; a value out of range or an unknown key is reported and the default stays.

| Key | Default | Meaning |
|---|---|---|
| `token` | — | Access token. |
| `port` | `80` | HTTP port. |
| `nozzles` | `2` | 1 to 6. |
| `z_min_mm / z_max_mm / z_safe_mm` | `0 / 40 / 35` | Travel and safe height. |
| `z_speed_mm_s / rot_speed_deg_s` | `30 / 360` | Axis speeds. |
| `rot_min_deg / rot_max_deg` | `-180 / 180` | Turn limits. |
| `rotate_min_z_mm / release_max_z_mm` | `10 / 5` | Lowest height to turn; highest to release. |
| `vacuum_target_kpa / vacuum_hold_min_kpa` | `50 / 35` | Vacuum to hold a part; below the second it is lost. |
| `vacuum_settle_ms / vacuum_loss_ms / blow_ms` | `600 / 100 / 80` | Settle time, loss time, puff. |
| `release_check_ms` | `500` | After a place, the longest the vacuum may take to fall; then the nozzle holds `HEAD-V03`. |
| `pump_max_run_s` | `600` | Longest pump run, s. |
| `nozzle_1_sensor .. nozzle_6_sensor` | `analog` | `analog` or `digital`. |
| `pressure_zero / pressure_scale` | `0 / 0.1` | kPa = (raw - zero) x scale. A scale below 0 is for a signal that falls with the vacuum. |
| `calibration_enabled` | `0` | Allow calibration. |
| `link_lost_ms` | `2000` | Silence of the server before the safe state. |
| `ack_min_heartbeats / ack_min_window_ms` | `3 / 3000` | Run of status reads needed before the safe state can be cleared; `0 / 0` asks for none. |
| `safe_vacuum / safe_z_retract` | `off / 1` | `off` or `hold` the vacuum; raise the nozzles. |
| `open_stop / open_stop_gap_ms` | `1 / 250` | Stop without token and its rate limit. |
| `stop_input / stop_pin / stop_release_ms` | `off / -1 / 50` | Stop button: `off` or `nc` (broken wire stops), its pin, and how long the loop must stay closed. |
| `token_brake_tries` | `5` | Wrong tokens before a source is blocked. |

## Safety and stop behaviour

- With no order the pump is off and valves closed.
- No token request for `link_lost_ms`: safe state. Pump off and valves closed (a held part may fall, unless `safe_vacuum = hold`), nozzles up, lights off, until acknowledged. Keep polling, also while an order waits. Before `POST /api/ack` clears the safe state, read `GET /api/status` with the token about once a second for three seconds (`ack_min_heartbeats`, `ack_min_window_ms`); until then it answers `still_active`.
- A stop does not drop a part and by default needs no token.
- A faulted or safe nozzle is never lowered; going up is allowed.
- X and Y permission only with every nozzle raised; meanwhile no nozzle is lowered.
- Optional stop button (NC contact, `stop_input = nc` and `stop_pin`, off by default): a press or a broken wire puts the head in its safe state at once, with no move at all, and latches until the loop is closed and `POST /api/ack` is sent. Simulator only: not tried on a board.
- **After every start** (power, reset, update) of a head whose motors are driven, the node does not know where the nozzles are: check that they are at the top and the rotations at zero, then send `POST /api/parked` with the token. Until then no nozzle moves and X and Y are not allowed.
- **Not a safety system**: the emergency stop and limits belong to the machine.

## Error codes

Self-check codes (in `selfcheck_codes`; the verdict is `ok`, `warn` or `fail`):

| Code | Severity | Meaning |
|---|---|---|
| `HDN-S01` | warn | No token. |
| `HDN-S02` | fail | Safe state. |
| `HDN-M01` | fail | A motor stalled; restart the node. |
| `HDN-F01` | warn | A nozzle has a fault. |
| `HDN-V01` | info | A pick did not reach vacuum. |
| `HDN-C01` | info | Calibration allowed. |

| Code | Meaning |
|---|---|
| `HEAD-V01` | Vacuum not reached (alarm, no fault). |
| `HEAD-V02` | Held part lost; fault. |
| `HEAD-V03` | The part was not released: the vacuum did not fall; fault. |
| `HEAD-S01` | Sensor reads the impossible; fault. |
| `HEAD-S02` | Sensor frozen; fault. |
| `HEAD-P01` | Pump ran too long; fault. |
| `HEAD-L01` | Head in safe state. |
| `HEAD-E01` | Stop button pressed or its loop open (latched). |
| `HEAD-T01` | Start check: sensor at rest wrong. |
| `HEAD-T02` | Start check: not enough vacuum. |
| `HEAD-T03` | Start check: vacuum stays after closing. |
| `HEAD-T04` | Start check: a part is held. |
| `HEAD-T05` | Start check: lights did not obey. |

Refusals of the requests:

| Code | Meaning |
|---|---|
| `401 unauthorized` | Missing or wrong token. |
| `429 too_many_attempts / too_many_requests` | Blocked after wrong tokens, or stops too close together. |
| `safe_state` | Acknowledge first. |
| `fault / busy` | Nozzle faulted or working, or another order waits. |
| `not_holding / holding` | No part held, or a part is held. |
| `interlock_release_high` | Lower the nozzle before releasing. |
| `interlock_rotate_low` | Raise the nozzle to turn. |
| `interlock_xy_nozzle_low / interlock_xy_moving` | A nozzle is down, or the machine is moving. |
| `out_of_range / bad_request` | Value outside limits or unreadable. |

## Troubleshooting

| Symptom | What to check or do |
|---|---|
| Everything is refused with 401. | Set a token of 8 or more characters and send it in the header. |
| The head keeps going safe. | Send a request with the token more often than `link_lost_ms`, then `POST /api/ack`. First read `GET /api/status` with the token about once a second for three seconds, or the answer is `still_active`. |
| Always `vacuum_not_reached`. | In a real setup check seal, hose and target; in the simulator check the injected faults. |
| A fault does not clear. | `still_active`: the sensor still reads wrong. |
| A setting has no effect. | It was out of range or clashed with another; the group went back to defaults. |
| Calibration says `disabled` or `not_analog`. | Enable it; a switch has no scale. |

## Limits

- The machine part of the firmware is off until switched on and has never run on a board (no homing, rack, changer or check at start).
- Simulated vacuum, noise and delays are invented; no value is tuned.
- The server plugin does not use this node yet; no camera here.
- Plain HTTP: workshop network only.

## Not tried on hardware

Nothing. Bench tests H-01 to H-16 in HARDWARE.md say what to run on the first real head.
