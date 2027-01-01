# What the node says on the network

The server, the desktop programs and the phones talk to the head through HTTP. The words are built in `core/head_node.hpp`, what the head does with its pump, valves and axes in `core/head.hpp`, and `core/head_sim.hpp` is a head on a computer that gives the very same answers. A host test (`tests/test_node.cpp`) reads this page and fails when a key or a code is in the page and not in the answer, or the other way round, so the page cannot go stale.

Nothing in this page has been checked against a real head, pump, valve or pressure sensor: it is checked against the simulator. The numbers of the simulated vacuum, noise and delays are made up.

The node follows the way of the other nodes of the suite: one line of JSON per answer, a token as `Authorization: Bearer <token>` (never in the address, where logs and proxies would keep it), a program ignores a key it does not know. It adds nothing to the server's own protocol: the server's plugin for pick-and-place machines asks for a place, and this node is what carries out the pick and the release of one nozzle when a real machine is connected. The camera and the ring of LEDs that look at the part are the work of the camera node of the head (the profile of the other node of the suite); this node has only the two lights of the head.

## `GET /api/status`

Always answered, with or without the token. One line of JSON.

| Key | Type | Meaning |
|---|---|---|
| `node` | text | the name of the node |
| `version` | text | the version of the firmware |
| `nozzle_count` | number | the nozzles of the head, from the settings |
| `safe` | bool | the head is in its safe state: it lost the server and moves nothing down or takes nothing until a person acknowledges |
| `safe_reason` | text | `server_lost`, `stop_input`, or `none` |
| `safe_code` | text | `HEAD-E01` while the physical stop is latched, `HEAD-L01` while the head is safe for another reason, else `none` |
| `stop_input` | text | the setting of the stop button: `off` or `nc` |
| `stop_pin` | number | its pin, -1 for none |
| `stop_open` | bool | the loop counts as open now: pressed, broken, or closed for less than `stop_release_ms` |
| `stop_latched` | bool | the physical stop was tripped and nobody has reset it |
| `link_lost_ms` | number | milliseconds without a request with the token after which the head is safe: the setting `link_lost_ms` it runs with (500 to 600000), said with or without the token |
| `pump` | bool | the pump is running |
| `pump_run_s` | number | seconds the pump has run without a stop |
| `light_up` | number | the light of the upper camera, 0 to 100 |
| `light_down` | number | the light of the lower camera, 0 to 100 |
| `parked` | true or false | false after a start of a head whose motors are driven, until `POST /api/parked`: while false the heights (`z_mm`) are not to be trusted |
| `motor_fault` | true or false | a motor stalled: the heights are not known (`parked` and `xy_clear` are false) until the node restarts |
| `output_faults` | number | how many times an output (pump, valve, actuator) did not follow what was written to it since the start; such an output is held off until a restart |
| `xy_clear` | bool | every nozzle is raised (at or above `z_safe_mm` less `interlock_z_tolerance_mm`, and going to stay there): the machine may move in X and Y. On the machine part a nozzle with no live height motor, or any nozzle after a motor fault, is never counted as raised |
| `xy_moving` | bool | the machine has the permission to move in X and Y (see `POST /api/xy`) |
| `xy_blocking` | text | the numbers of the nozzles that are not raised, separated by commas; empty when `xy_clear` |
| `z_safe_mm` | number | the safe height, from the settings |
| `calibrated` | bool | a sensor carries a calibration of its own, made since the start or kept from before it |
| `calibration_allowed` | bool | the settings allow the calibration of the sensors |
| `uptime_s` | number | seconds since the start |
| `selfcheck` | text | `ok`, `warn` or `fail` (see below) |
| `selfcheck_codes` | text | the codes behind the verdict, separated by commas; empty when there are none |
| `nozzles` | list | one entry per nozzle, as in the next section |

## `GET /api/nozzle?n=N`

Needs the token. One nozzle.

| Key | Type | Meaning |
|---|---|---|
| `n` | number | 1 to `nozzle_count` |
| `phase` | text | `idle`, `evacuating` (the valve is open and the vacuum is rising), `holding`, `releasing` (the puff of air) or `fault` |
| `fault` | text | the code of the fault it holds, or `none` |
| `sensor` | text | how the vacuum of this nozzle is sensed, from the settings: `analog` (a pressure sensor read as a number) or `digital` (a vacuum switch read as a level) |
| `alarm` | text | the last thing that went wrong with the vacuum or the sensor: `none`, `vacuum_not_reached`, `part_lost`, `sensor_out_of_range` or `sensor_frozen` |
| `alarm_code` | text | the code of the alarm (see below), or `none` |
| `valve` | bool | the valve of this nozzle is open |
| `blow` | bool | the puff of air is on |
| `part` | bool | a part is held (the nozzle is holding) |
| `vacuum_ok` | bool | the vacuum is there: an analog sensor at or above `vacuum_target_kpa` and not yet under `vacuum_hold_min_kpa` since; a digital sensor with its level stable |
| `raised` | bool | the nozzle is at or above the safe height and not going under it |
| `kpa` | number or null | the vacuum, in kPa below the air pressure, filtered; null for a digital sensor, which does not measure |
| `z_mm` | number | the height of the nozzle |
| `z_target_mm` | number | the height it is going to |
| `a_deg` | number | the angle of the nozzle |
| `a_target_deg` | number | the angle it is turning to |
| `last_result` | text | what the last order ended in: `none`, `evacuating`, `held`, `vacuum_not_reached`, `placed`, `blown`, `vacuum_lost`, `pump_overrun`, `sensor_fault`, `sensor_frozen` or `safe_state` |
| `picks` | number | picks that held a part |
| `failed_picks` | number | picks that did not reach the vacuum |
| `places` | number | parts released |
| `losses` | number | parts lost while held |

## The requests that move or change

They need the token (a node with no token refuses them with `401`). A word that does not fit is a `400` with `{"error":"bad_request","key":"<word>"}`. The answer of an order is `{"ok":true,"why":"ok","n":N,"nozzle":{...}}`; when `ok` is false `why` says what stopped it and the status is `409` (`400` for `bad_nozzle` and `out_of_range`).

* `POST /api/nozzle/pick?n=N` opens the valve and answers when the vacuum says if a part is held: `ok` with `why` `held`, or not `ok` with `vacuum_not_reached` (the valve closes again). Refused with `safe_state`, `fault`, `busy` or, for an analog sensor that already reads vacuum with the valve closed, `vacuum_at_rest`; on the machine part also with `no_motor` when the height motor of the nozzle is not driven (it could never be brought down to release).
* `POST /api/nozzle/place?n=N` releases the part (valve closed, a short puff) and answers when it is done, with `why` `placed`. It is done when the sensor says that the vacuum is gone; if it does not within `release_check_ms` (500), the answer is not `ok` with `not_released` and the nozzle holds `HEAD-V03`. Refused with `not_holding`, and with `interlock_release_high` while the nozzle is above the release height of the settings.
* `POST /api/nozzle/blow?n=N` a puff of air alone, with `why` `blown`; refused with `holding` while a part is held.
* `POST /api/z?n=N&mm=H` moves the nozzle to the height H and answers when it is there; if the head goes to its safe state or the nozzle gets a fault before it arrives, the answer is not `ok` (`safe_state`, `fault` or `not_finished`). Refused with `out_of_range`, and, when it would go down, with `safe_state`, `fault` or `interlock_rotate_low` (the nozzle is turning and H is under the turning height).
* `POST /api/rotate?n=N&deg=D` turns the nozzle to the angle D and answers when it is there; a turn that does not arrive is answered like a move of the height that does not. Refused with `out_of_range`, `safe_state`, `fault`, and `interlock_rotate_low` while the nozzle is under the turning height (or going there).
* `POST /api/light?up=P&down=Q` sets the lights in percent; a word that is left out stays as it is. In the safe state only 0 is accepted (`safe_state`).
* `POST /api/stop` stops every move where it is and switches the dispenser and the generic actuators off (they are not latched: the server may start them again). The vacuum is not touched: a stop does not drop a part. It is the one order that is taken with no token (setting `open_stop`, on by default, because a stop only makes the node safer), at most once every `open_stop_gap_ms` (250 by default; a stop that comes sooner is carried out all the same and answered `429` with `too_many_requests`); a stop with no token does not count as hearing the server, so the silence of the server goes on being watched. With `open_stop` off it needs the token like the others. A stop with the token is never limited.
* `POST /api/ack[?n=N]` clears the fault of a nozzle whose cause is gone (`cleared`, `still_active` while a sensor still reads what cannot be real, `not_held` when there was nothing). Without `n` it clears the safe state of the head, and only after a run of reads of the status: at least `ack_min_heartbeats` (3) `GET /api/status` with the token, made while the head is safe, none further apart than `link_lost_ms`, the first at least `ack_min_window_ms` (3000) old and the last no older than `link_lost_ms`; until then it answers `still_active`.
* `POST /api/vacuum/calibrate?n=N&kind=zero|scale[&kpa=K]` sets the zero (the sensor open to the air) or the scale (a known vacuum K, 1 to 200 kPa, on it) of one analog sensor from its present reading. Each nozzle keeps its own zero and scale; the machine part keeps them through a restart, until `pressure_zero` or `pressure_scale` is changed in the settings, which then win. Refused with `disabled` unless the settings allow it, `not_analog` for a nozzle with a digital sensor (a switch has no scale), `busy` while a valve is open or the pump runs, `no_reading` or `bad_reading`. A nozzle held for a reading out of range can still be calibrated, which is how a sensor that rests high or falls with the vacuum is set up; `/api/ack` then clears it.
* A request line without its HTTP version is a line cut short and answers `400`, and so does a field that is named and cannot be read (`n=`, `up=`): it is never taken as left out.
* `POST /api/actuator?id=I&percent=P` sets one generic actuator (`id` 1 to 4, `percent` 0 or 100 for an on-off actuator, 0 to 100 for a PWM one) and answers `{"ok":true,"why":"ok","actuator":{...}}`. Refused with `not_configured` (no pin was named), `bad_argument` (a PWM level on an on-off actuator), `safe_state`, `timed_out` (it stayed on longer than its limit and refuses to start until it is told to stop) and `bad_actuator`; a word that does not fit is a `400`, any other refusal a `409`. Switching off is always accepted.
* `POST /api/dispenser/pulse` gives one pulse of the width and the pressure of the settings, `POST /api/dispenser/prime` runs the priming, `POST /api/dispenser/stop` ends whatever runs at once. Refused with `not_configured` (no actuator named), `safe_state`, `timed_out`, `busy` (a pulse never starts during the pull back of the one before) and `no_priming` (`dispenser_prime_ms` is 0). `POST /api/stop` also ends a dispenser that runs. The answer has the state of the dispenser in `dispenser`. Simulator only: no dispenser has been tried.
* `POST /api/parked` confirms the parked nozzles after a start (see the interlocks below). The web panel of the node does the same for a signed-in administrator, on the port of the panel: `GET /api/v1/machine` answers `running`, `motors`, `parked`, `stop_latched`, `motor_fault` and `busy`, and `POST /api/v1/machine/parked` takes `{"confirm": true}` (`422 not_confirmed` without it; `409` with `machine_off`, `busy`, `safe_state` or `motor_fault`). `POST /api/v1/reboot`, `factory-reset` and `ota` answer `409` `machine_busy` while a part is held, something moves or the pump runs, unless `?force=1` is added; the periodic restart waits. A restart the node starts by itself (after the first set-up, Improv, its own watchdog) is put off while the machine is busy, for two minutes at most.
* `POST /api/xy?moving=1|0` is how the machine asks to move in X and Y (1) and says it has stopped (0). The permission is given only while every nozzle is raised; otherwise the answer is `409` with `interlock_xy_nozzle_low` and `xy_blocking` of the status says which nozzles are down. While the machine has the permission, a move of a nozzle to a height under the safe height is refused with `interlock_xy_moving`. Letting the permission go is always accepted. The node does not stop the axes of the machine: it says whether they may move and refuses to lower a nozzle while they do. In the safe state a new permission is refused (`safe_state`) until a person acknowledges; letting it go is still accepted.

## The token and the guard on it

The machine part of the firmware (`FIRMWARE.md`) answers these words on its own port (8080 by default) and refuses with a `409` what its hardware cannot do: `not_parked` (the parked nozzles were not confirmed since the start), `not_wired` (no pin was named for it; the check of the head, `POST /api/selftest`, needs the pump, the valve and the sensor of every nozzle), `no_motor` (the motor is not wired or the nozzles were not declared parked) and `motor_fault` (a stall was seen on the diagnostic line; restart the node).

The token is 8 to 64 characters (a shorter one is refused when the settings are read: `out_of_range`); with none the node refuses every order that moves or changes something. The token travels in a header of plain HTTP, so the node is meant for the network of the workshop, not for the Internet.

A wrong token is counted for the source it came from (the address of the request; the firmware hands it to `Node::handle`). After `token_brake_tries` wrong tokens in a row (5 by default; 0 is no brake) that source is refused for `token_brake_first_wait_ms` (1000), and the wait doubles with every further wrong token up to `token_brake_max_wait_ms` (300000). While a source is refused every request but the status (public) and the stop answers `429` with `{"error":"too_many_attempts"}`, and the token is not even looked at, so the right one does not tell a guess from the answer; a right token puts the source back. Eight sources are kept at a time.

## The self-check

The node judges itself and says it in `selfcheck` and `selfcheck_codes`. It never moves anything to do so. The verdict is `fail` when any code of severity `fail` is raised, `warn` when the worst is `warn`, `ok` otherwise (`info` codes do not change it). A code is never reused for another meaning.

| Code | Severity | Raised when |
|---|---|---|
| `HDN-S01` | warn | the node has no token: it refuses every command that moves or changes something |
| `HDN-S02` | fail | the head is in its safe state |
| `HDN-M01` | fail | a motor stalled: restart the node |
| `HDN-F01` | warn | a nozzle holds a fault |
| `HDN-V01` | info | a nozzle holds the alarm `vacuum_not_reached` |
| `HDN-C01` | info | the calibration of the sensors is allowed in the settings |

## The check at the start and the generic actuators

`core/head_selftest.hpp` is a second check, one that touches the outputs, and the node does not run it by itself: it opens each valve on purpose, so it runs only when a program with the token asks with `POST /api/selftest`. The answer is `{"ok","why","ran","lights_ok","lights_code","checks":[{"n","ok","code","result"}]}`: `200` when it ran to its end (`why` is `ok` or `failed`), `409` when it did not start (`safe_state`, `busy`, `fault`, nothing touched) or was cut short (`safe_state`, or `stopped` when a `POST /api/stop` arrived in the middle). The check can last longer than `link_lost_ms`: whoever asks has to keep being heard with the token while it waits for the answer (the server does, with its own poll), or the head goes safe and the check is cut short. It has only run in the simulator. It needs the nozzles free and refuses to start (touching nothing) in the safe state, with a nozzle busy or in fault. For each nozzle it reads the sensor at rest, makes a pick over nothing (some vacuum of at least `selftest_min_kpa` must appear), and waits `selftest_release_ms` for the vacuum to fall again after the valve closes; then it sets both lights to 100 and reads the order back, and puts them as they were. A vacuum switch cannot measure how much vacuum a valve makes, so its valve is reported as `valve_not_measurable`. There are no end stops in this head yet.

| Code | Raised when |
|---|---|
| `HEAD-T01` | the sensor at rest reads what cannot be real or says vacuum with the valve closed |
| `HEAD-T02` | a pick over nothing makes less than `selftest_min_kpa`: the valve or the pump does not work |
| `HEAD-T03` | the vacuum is still there after the valve closed: the valve or the hose holds it |
| `HEAD-T04` | a part is held under the nozzle: the check needs the nozzles free |
| `HEAD-T05` | the lights did not take the order |

The generic actuators (`actuator_1_pin` to `actuator_4_pin`, with `_mode` onoff or pwm, `_inverted` and `_max_on_s`) do not exist until a pin is named. Each starts off; the safe state of the head switches every one off and refuses to start one; one that stays on longer than `_max_on_s` is switched off and refuses to start again until it is told to stop; two actuators on one pin are refused. The node only says the level each pin must have: no pin is driven here. The network has two routes for them (see the requests that move or change): `GET /api/actuator?id=I` says the state of one actuator (`configured`, `pin`, `mode`, `percent`, `level`, `timed_out`) and `POST /api/actuator?id=I&percent=P` sets it; the paste dispenser profile (`dispenser_*` settings, none until an actuator is named) has `GET /api/dispenser` (`configured`, `phase`, `busy`, `pulses`) and `POST /api/dispenser/pulse`, `/prime` and `/stop`.

## How the vacuum is sensed

Each nozzle has its own sensor kind in the settings, `nozzle_1_sensor` to `nozzle_6_sensor`: `analog` or `digital`. The rules of the pick, the hold and the loss are the same for both; only the way the vacuum is read differs.

| | analog | digital |
|---|---|---|
| What is read | a pressure sensor, as a number | a vacuum switch, as a level |
| Vacuum is there | `kpa` reaches `vacuum_target_kpa` | the level has been the vacuum level for `digital_debounce_ms` (`digital_active_high` says which level that is) |
| Vacuum is gone (held part) | `kpa` under `vacuum_hold_min_kpa` for `vacuum_loss_ms` | the level has been the other one for `digital_debounce_ms` and then for `vacuum_loss_ms` |
| Hysteresis | the band between `vacuum_hold_min_kpa` and `vacuum_target_kpa` | the switch has its own; the node adds the debounce and the loss time |
| Filter | the average of `pressure_samples` readings | the debounce |
| Calibration | the zero and the scale (`POST /api/vacuum/calibrate`) | none: refused with `not_analog` |
| Sensor out of range | a reading that cannot be real (`HEAD-S01`) | a level that is neither high nor low for `digital_debounce_ms` (`HEAD-S01`) |
| Sensor frozen | no change at all for `pressure_stuck_ms` while a valve is open (`HEAD-S02`) | vacuum said for `pressure_stuck_ms` with the valve closed and nothing pulling (`HEAD-S02`) |
| `kpa` in the answers | the filtered vacuum | null |

## The alarms of a nozzle

An alarm is the last thing that went wrong with the vacuum or the sensor of a nozzle. It stays until a person acknowledges it with `POST /api/ack?n=N` or, for `vacuum_not_reached`, until the next pick starts. A nozzle that did not reach the vacuum is not in a fault state: it is idle and can try again.

| Code | Alarm | Raised when |
|---|---|---|
| `HEAD-V01` | `vacuum_not_reached` | a pick did not reach the vacuum within `vacuum_settle_ms` (no part, a part that does not seal, a blocked hose): the valve closed again |
| `HEAD-V02` | `part_lost` | a held part lost its vacuum |
| `HEAD-V03` | `part_not_released` | the vacuum did not fall after a place |
| `HEAD-S01` | `sensor_out_of_range` | the sensor reads what cannot be real |
| `HEAD-S02` | `sensor_frozen` | the sensor does not change when it should, or says vacuum when nothing is pulling |

## The faults of a nozzle

A nozzle that holds a fault takes no pick and no turn, and is not lowered, until it is acknowledged.

| Code | Held when |
|---|---|
| `HEAD-V02` | a held part lost its vacuum (it was under the hold limit for `vacuum_loss_ms`); the valve closes |
| `HEAD-V03` | a place did not let the part go: the vacuum was still there after `release_check_ms` |
| `HEAD-P01` | the pump ran longer than `pump_max_run_s` without a stop; the valves close |
| `HEAD-S01` | the sensor reads what cannot be real: a number out of range, or a level that is neither high nor low |
| `HEAD-S02` | the sensor is frozen: a number that does not change at all for `pressure_stuck_ms` while its valve is open, or a switch that says vacuum with nothing pulling |
| `HEAD-L01` | not a fault of a nozzle: the code of the safe state of the head, given as `safe_code` |
| `HEAD-E01` | not a fault of a nozzle: the physical stop button was tripped, given as `safe_code` |

## The interlocks and the safe state

* With no order, the pump is stopped and every valve is closed. The pump runs only while a valve is open, and never longer than `pump_max_run_s`.
* A part is released only at or below `release_max_z_mm`; a nozzle is turned only at or above `rotate_min_z_mm`, and is not lowered under it while it is turning.
* A nozzle that holds a fault, or any nozzle while the head is safe, is not lowered; going up is always allowed.
* Where the nozzles are is not kept through a start and there is no homing. When the machine part drives a motor, every start (power, reset, watchdog, update) begins with `parked` false: the drivers stay released, `raised` and `xy_clear` are false, the line of the lifted nozzles is inactive, and `POST /api/z`, `/api/rotate`, `/api/nozzle/place` and `/api/xy?moving=1` are refused with `not_parked`. A person checks that every nozzle is at the top and every rotation at zero (lifting it by hand if needed) and confirms with `POST /api/parked` (token), which is refused (`safe_state`) after a physical stop.
* The safe state and the latched physical stop are kept through a restart (power, reset, watchdog, update): a person clears them with `POST /api/ack` as if the node had not restarted. The node cannot check that the statement is true.
* The machine may move in X and Y only with every nozzle raised. "Raised" is a height: `z_safe_mm`, less `interlock_z_tolerance_mm`. `rotate_min_z_mm` is the height for turning a nozzle and plays no part in this interlock, whatever its value. The head says it in `xy_clear` and `xy_blocking`, grants the permission of `POST /api/xy?moving=1` only when every nozzle is raised, and while the machine holds it refuses to lower a nozzle under that height (`interlock_xy_moving`). The permission is released with `moving=0`, or by a person's acknowledgement of the safe state.
* When the server (a request with the token) is not heard for `link_lost_ms` the head is safe: the pump stops, the valves close (unless `safe_vacuum` is `hold`), the nozzles go up to `z_safe_mm` (unless `safe_z_retract` is off), the lights go out, and no pick, release, turn or lowering is accepted until a person acknowledges with `POST /api/ack`. The server must therefore ask something with the token at least once in that time, **also while it waits for the answer of an order**. The head says that time in `link_lost_ms` of `GET /api/status`, so a server does not have to guess it; asking for the status without the token reads it and does not count as the server being heard.
* The acknowledgement of the safe state is not proof that the server is back: the request that carries it was just heard. The node asks for a run of `GET /api/status` with the token (settings `ack_min_heartbeats`, 0 to 100, default 3, and `ack_min_window_ms`, 0 to 600000, default 3000; both 0 asks for no run). No other request counts, not another read, a stop or the acknowledgement itself; the run starts empty each time the head becomes safe and starts again after a gap longer than `link_lost_ms`. A program that acknowledges must therefore read the status about once a second for three seconds first, or find that another program does. This is not proof that a person is at the machine: while some program with the token keeps reading the status, one acknowledgement with the token is taken.
* A move, a pick or a puff that lasts longer than `link_lost_ms` does not by itself make the head safe: while the node waits it goes on listening, and a request with the token (a read on a second connection) counts as the server being heard. The watch is the same: if nothing is heard for `link_lost_ms` in the middle of an order, the head is safe at once, the move stops there (the nozzle only goes on up to `z_safe_mm`, unless `safe_z_retract` is off) and the order is answered `safe_state`. A task that did not run for that long is judged the same way before anything new is heard. It is also judged before a request counts: the order that ends a silence that was already too long is refused like any other in the safe state.
* While an order waits, reads are answered, `POST /api/stop` and `POST /api/xy?moving=0` are carried out, and any other order is answered `409` with `busy`.
* The machine part of the firmware serves the network while it waits (`Io::listen`); it has run only against a simulator and a simulated board.

## The physical stop button

`stop_input` is `off` (the default) or `nc`: a normally closed contact from `stop_pin` to ground, read through a pull-up, so a press, a broken wire and an unplugged connector all read as an open loop. A value of `stop_input` that cannot be read counts as `nc`, and `nc` with no pin holds the head stopped. The pin of the button is taken from any actuator or from the line of the lifted nozzles that named it.

* An open loop trips at the first reading: the head is safe (`safe_reason` `stop_input`), every move stops where it is (nothing goes up either), the puffs end, the valves close and the pump stops (unless `safe_vacuum` is `hold`), the actuators, the dispenser and the lights go off, and no order that moves or energizes something is accepted.
* The trip is latched. `POST /api/ack` (with no `n`) resets it, and is refused with `stop_pressed` until the loop has been closed for `stop_release_ms`.
* The pin is read at the start, every 10 ms while time passes and before every request. It is not a safety system: the cut of the power of the machine must not depend on this node.
* Checked on the simulator only: no board has read this pin.

## The simulator

`core/head_sim.hpp` is a head on a computer: a pump and valves that make a vacuum, parts that seal a nozzle or not, pressure sensors with a little noise, vacuum switches that make and let go at their own pressures, and faults that can be switched on (a part that falls, a pump that does not pull, a sensor that freezes or reads what cannot be real, a switch that bounces, sticks on or reads a level that is neither high nor low). The random numbers come from a seed, so a run is the same every time. `tests/test_head.cpp` and `tests/test_node.cpp` run it.
