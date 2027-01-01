# The firmware

This firmware carries the administration panel and the network of the node, and the machine part: the rules of `core/` over the pins of the board. **The machine part is off until it is switched on, and it has never run on a board**: it has run only against the simulated board of the tests (`core/head_twin.hpp`, `tests/test_machine.cpp`). It builds for the ESP32-S3 with ESP-IDF 5.5.5 (profiles `s3-eth` and `s3-wifi`).

## The machine part

In the panel, System page, card "Machine" (administrators; `PUT /api/v1/config` with `machine.enabled`, `machine.config` and `machine.token`): a switch (off), a token of 8 to 64 characters (stored in the node, never read back) and the settings as `key = value` lines: paste `machine.cfg.example` and change what you need (4096 bytes at most; the keys are those of `head.cfg.example` plus the pins below; not `token`, and not port 80 or 443, which are the panel's). A change applies after a restart. The task that serves that port also reads the stop button, so it never waits for a client (`core/machine_port.hpp`): it holds four connections, gives a request 200 ms to arrive whole and, when they are all taken, closes an unfinished one of the source that holds the most. **If any line has a problem, nothing is driven at all.** The words of `CONTRACT.md` are then answered on their own port (`port`, 8080 unless the settings say otherwise; plain HTTP, with its own token, only for `admin_sources`).

| Setting | What it is |
|---|---|
| `pin_pump`, `pin_valve_N`, `pin_blow_N` | the pump, the valve and the puff of each nozzle |
| `pin_light_up`, `pin_light_down` | the two lights (PWM) |
| `pin_sensor_N` | the pressure sensor (analog: GPIO 1 to 10) or the vacuum switch of each nozzle |
| `pin_z_step_N`, `pin_z_dir_N`, `pin_r_step_N`, `pin_r_dir_N`, `z_invert_N`, `r_invert_N` | the step and direction of the height and turn motors |
| `pin_motor_enable`, `motor_enable_active_low`, `pin_motor_diag` | the common enable and the stall line of the drivers |
| `pin_uart_tx`, `z_uart_addr_N`, `r_uart_addr_N`, `motor_uart_baud`, `motor_current_pct`, `motor_microsteps`, `motor_stall_threshold`, `motor_stall_tcoolthrs` | the set-up of TMC2209-class drivers over one wire (from the public data sheet; not checked on a driver) |
| `z_steps_per_mm`, `rot_steps_per_deg` | how many steps make a millimetre and a degree |
| `motors_start_parked` | a person declares that every start finds the nozzles parked: without it no motor is driven, because there is no homing. It is not enough by itself: after every start the drivers stay released until a person confirms with `POST /api/parked` |

All pins default to none. Pins of the flash, the PSRAM, USB, the cable chip of `s3-eth` and the boot pins are refused, and so is a pin named twice. An order for hardware that is not wired is refused (`not_wired`, `no_motor`); a stall on the diagnostic line releases the motors until a restart (`motor_fault`). The stop button, the generic actuators and the line of the lifted nozzles use their keys of `head.cfg.example`. At reset every pin floats: the drivers need their own pull resistors.

Not there yet: homing, the rack and the nozzle changer. The check of the head (`POST /api/selftest`, see `CONTRACT.md`) is answered on the machine port and needs the whole vacuum of every nozzle wired; it runs only when it is asked for, never by itself at the start.

## What the panel has

* **Web panel** on port 80 (and HTTPS on 443 with a certificate the node makes for itself), in eight languages: first set-up with the code of the USB console, users (administrator and viewer), network (cable or Wi-Fi, fixed or DHCP address, own access point, search of networks), restart, factory reset and log. The panel answers private networks only, unless `admin_sources` says more.
* **Panel passwords** are kept only as a salted PBKDF2-HMAC-SHA256 hash, 20000 rounds; each user stores its number of rounds, so one stored by an earlier version (10000) still logs in and takes the new number when the password is changed. The panel answers nothing else while it checks a password, and that time has not been measured on a board.
* **Wi-Fi set-up over USB** with Improv (ESP Web Tools): it takes a network only while the node has no user yet.
* **Parked nozzles:** while the machine part drives a motor, the Overview page shows whether the nozzles were confirmed since the start and lets an administrator confirm it (box and button). The web server only leaves the request for the task of the machine, which alone touches the head.
* **Recovery:** with no user the node opens the access point `EH3D-SETUP-...` (password: the set-up code); after the set-up the node's own network has a password of its own, given in the form (12 characters or more) or made by the node and shown once, in the panel and on the USB console, never the set-up code; without an address for 90 s it opens the `EH3D-SETUP-...` network again, with the password of the own network (the set-up code only if none is stored). A node set up by an earlier version keeps the password it has: change it in Network if it is still the set-up code; holding BOOT for 8 s in the first 30 s after power-up erases settings and users.
* **Signed firmware update** (administrators, System page): the image and its `.sig` of the EH3D release key (`ssh-keygen -Y sign -n eh3d-release`) are sent; the node installs it only when the signature covers it, it is the firmware of this node for this board and its version is newer. An image built for the other board profile is refused by the board mark it carries; an image with no mark (built before the mark was kept in the image) is refused too, and can only be put on a node by cable (see [WIRING_AND_FLASHING.md](WIRING_AND_FLASHING.md)). There is no setting that accepts an unsigned image. A new image that does not confirm itself is rolled back by the boot loader. The public key is in `core/release_sig.hpp`; the private key is not in any repository.
* **Not there:** update from the releases on GitHub (the node does not look for them; an image is uploaded by hand), change of slot from the panel. The words of `CONTRACT.md` are not on the port of the panel: the machine part answers them on its own port.

## Boards and build

ESP32-S3 with 16 MB of flash, profiles `s3-eth` (W5500, PoE) and `s3-wifi` (`sdkconfig.board.<board>`). Build with ESP-IDF 5.5.5:

```
idf.py -D "SDKCONFIG_DEFAULTS=sdkconfig.defaults;sdkconfig.board.s3-eth" build
```

`firmware-build.yml` (started by hand) builds both profiles and fails when an image does not name its own board or carry the version of `eh3d.project.json`. It keeps one artifact with `eh3d-node-pnp-head-<version>-<board>-app.bin` and `-complete.bin`, `SHA256SUMS` and `build-manifest.json`, with a build-provenance attestation. It uses no signing key: the images come out unsigned and are signed outside GitHub before they are released. With `dry_run` off it also prepares a draft release of the unsigned files.

## Flashing and first use

Write the `-complete.bin` image of your board at address `0x0` with `esptool` (see [WIRING_AND_FLASHING.md](WIRING_AND_FLASHING.md)), open the USB console, join the set-up access point, open `http://192.168.4.1/` and give the code of the console; or give the Wi-Fi network from a page with ESP Web Tools before there is a user.

## Files of the shared base

These are copies of `EH3D-COMMON/firmware_base`, changed there and not here: `core/{admin_sources,board_mark,board_s3,config_common,improv,netplan,node_guard,node_settings,web_policy}.hpp`, the `main/` files `api_shared`, `board_ethernet`, `clock_sync`, `entropy`, `log_buffer`, `network`, `node_guard`, `node_store`, `psram_mem`, `task_health`, `tls_cert` (sources and headers), `main/improv_serial.hpp` and `tools/pack_panel.py`. The files of this node are `core/board.hpp`, `core/node_config.hpp`, `main/app_main.cpp`, `core/{ed25519_verify,release_sig,upload_sig,ota_slot}.hpp`, `main/slot_flash.hpp`, `main/web_server.*`, `main/improv_serial.cpp`, `main/machine_board.*`, `core/{head_machine,motor_uart,head_twin}.hpp` and `panel/`.

## To check on a board

The set-up over the access point and over USB, a signed update and a refused one, the way back after a bad image, the cable and the Wi-Fi, HTTPS, the BOOT button, a long run and the free memory. Of the machine part, everything: each pin and its level at reset and at the start, each pump, valve, sensor, light and motor, the step timing, the bytes to the drivers, the stall line, the stop button and the safe state when the server is lost.

The proposed pins of the machine part are in [WIRING_AND_FLASHING.md](WIRING_AND_FLASHING.md): proposed, not verified on any board, and not set by default.
