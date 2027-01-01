# Changelog

All notable changes to this project are documented here.

## [Unreleased]

## [0.1.1] - Stops kept through a restart, said motor faults and guarded settings (not tried on a board)

**Safety:** the physical stop and the safe state survive a restart, a held part is not dropped by a restart from the panel, and a stalled motor is said.

**Picks and sensors:** a pick or a place is not answered as done on a sensor that already read that way, and sensors can be calibrated and keep it.

**Security and panel:** the copy of the settings asks for the password again and the settings can be exported and loaded back.

This version was not tried on a board, a driver or a head.

**Maturity:** the manifest and the READMEs now say functional: the software does what they describe, checked on a computer.

### Added

- **The panel exports the settings and loads them back** (System page, not tried on a board): a file with all of them, to set up another board. Loading it only proposes its values in the Network page and the machine card; nothing is saved until Save. The node keeps its own id and name.

### Changed

- **`POST /api/stop` switches the generic actuators off**, with and without the token. They are not latched: the server may start them again.
- The workflows use the current releases of the artifact upload, artifact download and build attestation actions, the same ones other repositories of the suite use, so that no step runs on the retired Node 20 runtime.

### Security

- **The copy of the settings, with its passwords and token, asks for the password again:** `GET /api/v1/config/export` is gone; it is `POST` with `password`, and wrong ones are counted like those of a login.
- **The setup code is printed on the USB console only:** the reminder of a node with no user was written to the log, which the panel shows to accounts that only look.

### Fixed

- **The status says that an output did not follow** (`output_faults`), so that the server can tell; it was only in the log of the node. Not built or tried on a board.
- **A sensor that rests high or falls with the vacuum can be calibrated** (not built or tried on a board): `pressure_zero` takes the whole range of the converter (-4095 to 4095) and `pressure_scale` may be below 0.
- **`machine.cfg.example`** can be pasted into the machine card of the panel; `head.cfg.example` was over its 4096 bytes and named the port of the panel.
- Texts that said the machine part was not there are corrected.
- **A first set-up that cannot be stored answers `500`** instead of `ok`, and the node does not restart.
- A restart the node starts by itself (first set-up, Improv, its own watchdog, the panel) is put off while the head holds a part, moves or runs the pump, for two minutes at most; `?force=1` restarts at once.
- A long order (a pick, a self-check) no longer lets the watchdog of the node take the task of the machine for one that hangs.
- A full duty of 100 % keeps a PWM output always on instead of leaving a short low pulse in every period.
- The longest run of the pump is counted in time that passed, not in turns of the task, which take longer on a board.
- The count of steps not yet sent is changed under the lock of the step timer.
- An output that is held after it did not follow is counted as one fault, not one at every turn.
- The port of the machine names the answers `429` and `503` instead of `Error`.
- The status no longer says that X and Y are clear when the machine port would refuse to move (a nozzle with no live height motor, or a motor fault).
- The calibration of each vacuum sensor is kept through a restart, until `pressure_zero` or `pressure_scale` is changed in the settings.
- **A restart no longer clears the physical stop or the safe state:** both are kept through it and a person clears them with `POST /api/ack`. Never run on a board.
- **A restart from the panel no longer drops a held part or cuts a move short:** the restart, the factory reset and the update are refused (`machine_busy`) while the head holds a part, moves or runs the pump, unless it is asked for all the same; the periodic restart waits.
- **A stalled motor is now said:** `motor_fault` in the status, `HDN-M01`, no height taken for known, and the order that was moving is answered `motor_fault`, also when the stall comes with the last steps.
- **The stall warning of the drivers is armed:** TCOOLTHRS is written with a stall threshold (`motor_stall_tcoolthrs`), and a threshold without `pin_motor_diag` and `pin_uart_tx` is refused. Not tried on a driver.
- **A pick is no longer answered "held" by a sensor that already reads vacuum at rest** (`vacuum_at_rest`), **and a place is no longer answered "placed" while the vacuum stays** (`not_released`, fault `HEAD-V03`, new setting `release_check_ms`).
- **A nozzle with no height motor driven does not take a part** (`no_motor`): it could never be brought down to release it.
- **A second stop without a token is carried out** even inside `open_stop_gap_ms`; only its answer says that it came too fast.
- **The calibration of one sensor no longer changes the others.** It still lasts until a restart.
- **A new image is confirmed only after 60 s of the node being reachable and, when the machine part is on, running.**
- **`test.bat` returns a failure code when a step fails.**
- **The user manual (eight languages) describes the firmware, its panel and its port, and the proposed pins of the wiring guide include the puff valves, the serial line of the drivers and the stall warning;** the two lights and the rotation of nozzle 2 are no longer in the table.

## [0.1.0] - Slower password hashing and the self-test route

### Security

- **Panel passwords are hashed with more rounds:** PBKDF2 goes from 10000 to 20000 rounds for a user made or a password changed from now on, and each stored user says its own number, so passwords stored before still open (change one to re-hash it). The check no longer holds up the reading of the settings. A password changed by this version does not open on an older image. The time of a login has never been measured: never run on a board.
- **The node's own network is no longer keyed with the set-up code:** the first set-up takes a password of 12 characters or more for it (`ap_password`, optional), and without one the node makes a random one of 16 and shows it once, in the panel and on the USB console; the rescue network uses that password too. A node already set up keeps its password: change it in the panel if it is still the set-up code. Never run on a board.

### Added

- **The parked nozzles can be confirmed on the web panel of the node:** the Overview page of a head whose motors are driven has a card with a box to tick and the button "Nozzles parked", in eight languages, for administrators (`GET /api/v1/machine` and `POST /api/v1/machine/parked` with `{"confirm": true}` on the port of the panel). It is refused after a physical stop, and a request that the machine task does not take within two seconds is withdrawn, never carried out later. Tried on the simulated board only; there is no board.
- **The check of the head can be asked for over the network:** `POST /api/selftest`, with the token, runs the check that was already in `core/head_selftest.hpp` and answers with the result of each nozzle and of the lights. Nothing runs it by itself: it opens each valve. It does not start in the safe state or with a nozzle busy or in fault, and a `POST /api/stop` or the loss of the server cuts it short. On the machine part it is refused (`not_wired`) unless the pump, the valve and the sensor of every nozzle are wired. Simulator only: no board and no valve have run it.
- **The machine part of the firmware, off by default and never run on a board:** `main/machine_board.cpp` runs the rules of `core/` over pins named in the settings (panel, System page, eight languages): pump, valves, lights, sensors, step and direction motors with their drivers set over a UART, stop button and actuators. Every output starts off, a settings text with any problem drives nothing, orders for unwired hardware are refused (`not_wired`, `no_motor`, `motor_fault`) and motors move only if a person declares the nozzles parked (no homing). The words of the contract are answered on their own port (8080) with their own token. It builds, and has run only against the simulated board (`core/head_twin.hpp`, thirteen new tests). The wiring guide and the user manual say so in the eight languages, and the scope, contract, requirements and architecture pages no longer say that it is not written. `main/CMakeLists.txt` names the ESP-IDF components that the machine part needs.

### Fixed

- **Two pages still said that the check of the head had no route:** `docs/NOT_YET.md` and `docs/FIRMWARE.md` now say what there is (`POST /api/selftest`, run only when it is asked for) and that the server has routes for the dispenser too.
- **Connections that say nothing no longer delay the stop button:** the machine port waited up to 200 ms on each, four in a turn, in the task that reads the button and times the pump, the valves and the actuators. No socket of that port waits now (`core/machine_port.hpp`): four connections are held, an unfinished one is closed after 200 ms, and when all are taken the source that holds the most gives way. Tested with made-up sockets; the image compiles; never run on a board, and the time of the stop (bench test H-17) is not measured.
- **A restart with a nozzle down no longer counts it as raised:** when the machine part drives a motor, every start begins with `parked` false in `GET /api/status`: the drivers stay released, no nozzle counts as raised, the line of the lifted nozzles stays inactive and moves, turns, releases and X and Y are refused (`not_parked`) until a person confirms with the new `POST /api/parked`. **A program that drives the head must offer that confirmation.** Checked on the simulated board only.
- The number of tests in the eight READMEs was one behind the code; a test of the repository now counts them and fails when a README is left behind.

## [0.0.9] - Experimental first release, not tried on a board

### Changed

- **The releases carry firmware images (experimental, never tried on a board):** `firmware-build.yml` makes for `s3-eth` and `s3-wifi` the `-app.bin` and `-complete.bin` images, unsigned and each naming its board, with `SHA256SUMS`, a build manifest and a build-provenance attestation; they are signed outside GitHub. The flashing guide (eight languages) and the README say how to check and write them.

### Fixed

- **The image now carries the mark of its board:** the text `EH3D-BOARD-MARK:<board>` was declared but referenced by nothing, so the linker left it out and the panel update accepted the image of the other board profile (`s3-eth` on `s3-wifi` and the reverse) as one with no mark. The start-up log now says it, and `firmware-build.yml` fails when an image does not name its own board. Images built before this change carry no mark. Never run on a board.
- **The flashing section of the wiring guide (eight languages) no longer names an old release:** the file names are given for whatever release is downloaded. A comment of `sdkconfig.defaults` that named another node was corrected.

### Added

- **A web administration panel, the Wi-Fi set-up over USB (Improv) and a signed firmware update, in a new panel firmware for the ESP32-S3:** `main/`, `panel/` (eight languages) and the shared base of the suite, with users, sign-in (with limits on wrong passwords), network and access point settings, restart, factory reset and log, over HTTP or HTTPS and for private networks only. An uploaded image is installed only with the signature of the EH3D release key, for this node and board and with a newer version. The firmware configures no output of the machine and does not serve the words of the contract. It builds with ESP-IDF 5.5.5 and **has never run on a board**. See `docs/FIRMWARE.md`.
- **Proposed pins for the machine part** in the wiring guide (eight languages): proposed, not verified on any board.

### Security

- **CHANGE OF BEHAVIOUR: the panel update refuses a firmware image that names no board (`wrong_firmware`; tested on a computer, not on a board):** `kRequireMark` is on. No release has published an image of this node; images built from source before the mark was kept in them are refused and can only be put on a node by cable (see the wiring and flashing guide). `main/node_guard.cpp` now keeps the mark in the image by itself (`start()` reads it through a volatile pointer, so the linker cannot drop it) and refuses to compile when the mark and the board of the build differ.
- **The safe state is cleared only after the server has been reading the status:** `POST /api/ack` (without `n`) answers `still_active` until there have been `ack_min_heartbeats` (3) reads of `GET /api/status` with the token since the head became safe, none further apart than `link_lost_ms`, the first at least `ack_min_window_ms` (3000 ms) old. The request that acknowledges, other reads and stops do not count; 0 and 0 asks for no run. **A program that acknowledges must poll the status for that time first.** It shows that a program is polling, not that a person is at the machine. Six new tests, on the simulator only.

## [0.0.8] - Physical stop input, off by default, and documentation

### Changed

- **One word for one thing in the translations:** Spanish says "archivo" (it said "fichero" in places). The term the suite already used most was taken; no native speaker reviewed it.
- **The workflows are checked by zizmor, as advice:** `.github/workflows/zizmor.yml` calls the shared reusable workflow, pinned by its full commit; only a finding of high severity fails the run, and everything from low severity up is listed in the summary of the run.

### Added

- **A configurable physical stop input** (`stop_input` = `off` or `nc`, `stop_pin`, `stop_release_ms`; off by default): a press or a broken wire puts the head in its safe state at once with no move, ends the puffs, actuators, dispenser and lights, and is latched until the loop is closed and `POST /api/ack` is sent (refused with `stop_pressed` while open). `GET /api/status` says `stop_input`, `stop_pin`, `stop_open` and `stop_latched`, and `safe_code` `HEAD-E01`. Checked on the simulator only (press, broken wire, bounce, power-up); not tried on a board, and there is no firmware yet: the bench test is H-17 of `docs/HARDWARE.md`.
- A wiring and flashing guide in eight languages (`docs/WIRING_AND_FLASHING.md` and its translations): board, pins, power, inputs and outputs, the physical stop, how to flash the published files and how to check the result; what is not known is said so. Linked from the user manual.

### Fixed

- **The documentation matches the code:** the status, the scope and the README files say that there is no firmware image and that the layer over the pins and the axis driver run only with simulated pins, instead of saying that they are not written.

## [0.0.7] - Token limits, stop without a token and frame reading in the simulator

### Security

- **The token has a least length and a brake on it:** a token must be 8 to 64 characters (or none, and then the node refuses what moves). A source that sends `token_brake_tries` (5) wrong tokens in a row is refused with `429` for `token_brake_first_wait_ms` (1 s), doubling up to `token_brake_max_wait_ms` (300 s); the right token puts the count back. The firmware hands the address of the request to `Node::handle`. Tests cover the doubling, the other sources, the stop of a refused source and a brake of zero tries.
- **A stop needs no token (setting `open_stop`, on):** `POST /api/stop` is taken with no token, at most once every `open_stop_gap_ms` (250 ms), and does not count as hearing the server. Off, it needs the token like the other orders.

### Added

- A user manual in eight languages (`docs/USER_MANUAL.md` and its translations), written from the code: wiring as the code defines it, first setup, interfaces, settings, safety, errors, limits and what was never tried on real boards.
- **The driver of an axis of Z or of rotation, and the rack of nozzle tips with the state of the changer (simulator only):** `core/head_axes.hpp` has `AxisDriver` (the settings are judged before the driver is told anything: micro-steps a power of two to 256, a current under a cap, a search current under the move current, the travel and the back-off; steps are counted; the homing looks for the hard stop at the lower current, takes the stall only when it is seen on several steps in a row, and a search that ends without a stall is a fault and never a position; a stall on a move loses the position) and `Rack` (one presence sensor per slot read twice, a tip taken only from a slot that holds one and put back only into a free one, both confirmed against the sensors afterwards, a tip that moves by itself seen, and a fault held until a person releases it). Seven new tests in `tests/test_axes.cpp` (the register now has no row that is planned: PNPH-045 and PNPH-048 are prototypes on simulated ports). Not on the settings file or on the network yet; no motor, driver, rack or sensor was tried.

### Changed

- The README now starts with the name and e-mail of the author.

- **The register says who asks for the paste dispenser:** the pick and place program has the dispenser routes in its link to a head and tries them against its own made-up head; nothing has asked this node or a real dispenser through them.

## [0.0.6] - Generic actuators, a paste dispenser with its routes, a check of the head at the start and the layer over the pins, all on the simulator

- **The pin and the wiring of the line of the lifted nozzles are settings, and the sensors are read through the middle value (simulator only):** `xy_clear_pin` (-1, none, to 48; a pin of an actuator is refused and the line goes back to none) and `xy_clear_active_high` (1 by default) in `head.cfg.example`; `update_xy_clear_line` in `core/head_firmware.hpp` writes the level of the line and reads it back, and a line that does not follow is left at its inactive level (low when active high, high when active low), never at 0 on an active-low wiring. `read_median` reads a channel of an `InputPort` 1 to 32 times and takes the middle value, so a spike of a noisy line never reaches the head, and `read_nozzle_sensors` reads each nozzle on its own channel. Scripted pins and noise only: no pin is driven, no converter or switch was read. 4 new tests; PNPH-044 and PNPH-049 are partial in the register.

- **The generic actuators and the paste dispenser have routes on the network (simulator only):** `GET /api/actuator?id=I` says the state of one actuator and `POST /api/actuator?id=I&percent=P` sets it; `GET /api/dispenser` says the state of the dispenser and `POST /api/dispenser/pulse`, `/prime` and `/stop` run it. Switching off is always accepted, a refusal says why (`not_configured`, `bad_argument`, `safe_state`, `timed_out`, `busy`, `no_priming`), a word that does not fit is a `400`, and `POST /api/stop` also ends a dispenser that runs. The contract page, the routes of the eight READMEs and the tests of the page know them; the server and the clients do not use them yet and no dispenser has been tried.

- **The layer between the pins and the rules of the node (simulator only):** `core/head_firmware.hpp` has the outputs with a read-back (an output that does not follow what was written is written to 0 at once and held, accepting only 0, until a person releases it), the level of the line that tells the controller of the machine that the nozzles are lifted (active only while every nozzle is raised and the head is not safe, active high or active low) and the words of the network (`serve_http` turns the bytes of a request into the request line and the token of the `Authorization: Bearer` header, refuses a request that is too long, cut short or with a body, and writes the answer as HTTP; the settings in storage are read and a text that cannot be read gives the defaults). The pins are a simulated port: no pump, valve or driver has been tried and nothing was built into firmware. Twelve new tests in `tests/test_firmware.cpp`; PNPH-042, PNPH-043 and PNPH-049 are now partial in the register.

- **A generic profile for a paste dispenser (simulator only, none until an actuator is named):** `dispenser_actuator` (0 to 4, 0 is none), `dispenser_pressure_pct`, `dispenser_pulse_ms`, `dispenser_retract_ms` and `dispenser_prime_ms` in `head.cfg.example`; `core/head_dispenser.hpp` runs a pulse of the set width and pressure on one of the generic actuators, keeps the pump off for the pull back (no new pulse starts then), runs a priming of the set time (0 means none is allowed) and ends whatever is running in the safe state; an on-off pump takes the whole duty. A dispenser on an actuator that has no pin, or a pulse or a priming longer than the longest time of the pump, is no dispenser. No pin is driven, no route of the network takes it and no dispenser has been tried.
- **The test of the codes of the page counts the codes of the check at the start (fix):** the page lists `HEAD-T01` to `HEAD-T05` and the test compared only the faults and the alarms with it, so it failed.

- **Generic actuators set by pin (simulator only, none exists until a pin is named):** `actuator_N_pin`, `_mode` (on-off or PWM), `_inverted` and `_max_on_s` for up to four actuators besides the pump, the valves and the lights. Every actuator starts off, the safe state switches all of them off and refuses to start one, one that stays on past its limit is switched off and refuses to start again until it is told to stop, and two on one pin are refused. The node gives the level each pin must have; no pin is driven and there is no route of the network for them yet. Nine new tests.
- **A self-check of the head at the start (simulator only):** for each nozzle the sensor at rest, a pick over nothing that must make some vacuum (`selftest_min_kpa`) and a vacuum that must fall again after the valve closes (`selftest_release_ms`), and the lights read back, with the codes HEAD-T01 to HEAD-T05. It does not start in the safe state, with a nozzle busy or in fault, and it says when a part is under a nozzle; a vacuum switch cannot measure its valve and is reported as not measurable. There are no end stops in this head yet.
- **No workflow runs on a timer any more:** the scheduled triggers (and the notice sent to the central dashboard, where there was one) are removed, so GitHub Actions only works on the software of this repository when it changes or when a person starts it.

## [0.0.5] - The token goes only in the header, and the maturity says what there is

- **Every code file carries the header of authorship with the mail of the author:** the name of the repository and the path of the file, the author with his mail and the licence; `tools/headers.py` writes it (`--write`) and `tools/ci_validate.py` fails on a code file without it.
- **The validation of the repository refuses the address of a real machine of the workshop:** `tools/ci_validate.py` (the shared copy) fails when a tracked file holds it and asks for an address of the documentation range (192.0.2.0/24).
- **The token goes only in the header:** a request with the token in the address (`?token=`) is refused, so the token no longer stays in the logs of a proxy or a browser; the server already sends it as `Authorization: Bearer`.
- **The maturity says what there is (scaffolding):** the rules of the node are written and tested on a computer, but the firmware of the board is not written; the manifest and the eight README files no longer say functional.
- **Dependabot keeps the pinned actions up to date.**

## [0.0.4] - Cut lines, late orders and the safe state of the head are judged right (host tests, no board)

- **A silence that was already too long is no longer hidden by the order that ends it (safety):** when the watch over the server had not run for longer than `link_lost_ms`, the next request with the token only refreshed it and was carried out. The silence is now judged first and the head is safe. On the simulator only.
- **A puff always ends, also when the millisecond clock wraps around (safety):** after 49.7 days of running, a puff that ended just before the wrap could stay on.
- **A request that arrived cut short or with an unreadable field is no longer an order (safety):** a request line without its HTTP version (where `mm=35` can arrive as `mm=3`) is `400`, and so is a field named without a value: `ack?n=` was read as the acknowledgement of the whole head.
- **No new permission to move in X and Y in the safe state:** `POST /api/xy?moving=1` answers `safe_state` until a person acknowledges; letting the permission go is still accepted. Five new tests.
- **The shared lessons check reads only what is part of the repository:** what git ignores, and folders such as `managed_components` that a firmware build downloads, are no longer analysed, so the local validation no longer fails over downloaded code.

## [0.0.3] - Keeps listening while an order waits and says its link time (simulator only)

- **The head says how long it goes without being asked:** `GET /api/status` has `link_lost_ms`, the value of the settings the head runs with, with or without the token, so a server can tell when it asks too slowly. Two new tests, on the simulator only; nothing has run on a board.
- **The READMEs say what the node is today:** it works in simulation with tested logic, with no firmware and no hardware; they no longer call it a scaffold.
- **A long order no longer ends in the safe state while the server is there:** a move, a turn or a `vacuum_settle_ms` longer than `link_lost_ms` made the head safe although the link was good, because nothing was heard while the node waited. It now goes on listening, and a request with the token counts; the server has to keep asking while it waits. While an order waits, a stop and letting go of the X and Y axes are carried out and other orders are `busy`. The watch itself is unchanged: a link lost in the middle, or a task that did not run for that long, makes the head safe. Not tried on a board: there is no firmware yet.
- **The safe state stops any move (fix):** with `safe_z_retract` off, a nozzle that was moving went on to its target in the safe state. It now stops where it is, and a puff cut short by the safe state is no longer answered as done. Nine new tests.
- **A move that did not arrive is no longer answered as done (fix):** `POST /api/z` and `POST /api/rotate` answered `ok` even when the head went to its safe state or the nozzle got a fault in the middle of the move, so the machine could go on believing the nozzle was where it asked. They now answer `409` with `safe_state`, `fault` or `not_finished`. Two new tests.
- The shared workflow checker (`tools/workflow_hygiene.py`) is the current one of the documentation hub: the filters under a trigger (branches, paths, types) are no longer read as events.

## [0.0.2] - Three buses for the feeders, a pressure sensor or a vacuum switch for every nozzle and the lock of the X and Y axes

- **Two ways to sense the vacuum of a nozzle**, chosen for each nozzle with `nozzle_N_sensor` in `head.cfg`: a pressure sensor read as a number (filtered, calibrated, with a band between the target and the hold limit) or a vacuum switch read as a level (debounced, with its polarity as a setting). The pick, the hold and the loss work the same for both.
- **Alarms of a nozzle:** a part lost, a vacuum not reached, a sensor out of range (a number that cannot be real, or a level that is neither high nor low) and a sensor frozen (a number that does not change, or a switch that says vacuum with nothing pulling), each with a code, shown in the answers until a person acknowledges.
- **Calibration only for the pressure sensors:** a nozzle with a switch refuses it with the reason.
- **Interlock for the X and Y axes of the machine:** the head says in its status when every nozzle is raised to the safe height, which nozzles are not, and grants the permission of `POST /api/xy` only when all are; while the machine holds it, no nozzle is lowered under that height. The height for turning a nozzle plays no part in it, and the tolerance is a setting.
- **Self-check:** an info code when a pick did not reach the vacuum.
- **Documents:** new sections of the contract page on the sensors, the alarms and the interlock; five new bench tests in the hardware page.
- **Tests:** 28 new tests for the sensors and the interlock, 85 in all.

## [0.0.1] - The logic of the node and its simulator

- **The settings of the node:** `head.cfg` with safe defaults (no token, calibration off, the pump and the valves off in the safe state), ranges for every value, and a refusal with the key for a value out of range or a key nobody knows.
- **The pressure sensors:** a filter, a zero and a scale, a reading that cannot be real or does not change as a fault, and a calibration that is off until the settings allow it.
- **Picking and placing:** a pick that tells a part held from nothing, a lost part as a fault, a release with a short puff only when low, a pump shared between nozzles and stopped when the last valve closes or after too long.
- **The axes and the interlocks:** the travel of Z and the turn of each nozzle, no turn when low, no lowering while turning, nothing lowered while a nozzle holds a fault or the head is safe.
- **The safe state:** when the server is not heard the pump stops, the valves close, the nozzles go up and the lights go out, until a person acknowledges; a setting can keep the vacuum instead.
- **The words of the node over HTTP** behind a token, and a self-check with codes.
- **A simulator of the head** with a pump, valves, parts that seal a nozzle or not and sensors with noise, with a fixed seed.
- **57 tests** and a register of 50 requirements that names the test of each; the page `docs/CONTRACT.md` is read by a test and cannot go stale.
- **Ten plain helpers of the firmware base** of EH3D-COMMON, kept identical by its tool; the firmware itself is not written.
