# EH3D-NODE-PNP-HEAD: manual de usuario

[English](USER_MANUAL.md) · **Español** · [Deutsch](USER_MANUAL_deu.md) · [Français](USER_MANUAL_fra.md) · [Italiano](USER_MANUAL_ita.md) · [日本語](USER_MANUAL_jpn.md) · [中文](USER_MANUAL_zho.md) · [Português](USER_MANUAL_por.md)

**[Guía de cableado y grabación](WIRING_AND_FLASHING_spa.md)**

La lógica de un nodo para el cabezal de una máquina pick and place: bomba de vacío y una válvula por boquilla (1 a 6), sensor de presión o vacuostato, soplo de aire, Z y giro de cada boquilla, dos luces y los enclavamientos. El programa pick and place planifica; este nodo ejecutaría y rechaza lo que no es seguro.

Estado: **la parte de máquina solo ha funcionado en el simulador. El firmware lleva el panel, la red, la actualización firmada y la parte de máquina, apagada hasta que se enciende; nunca se ha ejecutado en una placa y no se ha conectado ninguna bomba, válvula, sensor ni motor.**

## Cableado

**El código no define ningún cableado.** Los números de pin son ajustes, ninguno de serie; la parte de máquina solo los acciona cuando está encendida. Las piezas siguientes son preliminares y sin verificar.

| Pieza | Significado |
|---|---|
| Controlador | Se prevé un módulo ESP32-S3. |
| Bomba y válvulas | Pequeña bomba de membrana, una electroválvula con driver por boquilla y una válvula de soplo. |
| Detección de vacío | Por boquilla: sensor de presión (analógico) o vacuostato (digital). |
| Z y giro | Un motor por eje y boquilla; modelo sin elegir. |
| Luces | LED con PWM para las cámaras que miran arriba y abajo. |
| Actuadores | `actuator_1_pin` a `actuator_4_pin`, todos `-1`. |
| Línea de boquillas arriba | `xy_clear_pin = -1`, `xy_clear_active_high = 1`. |

## Puesta en marcha

El firmware se graba en la placa con `esptool`, como dice la [guía de cableado y grabación](WIRING_AND_FLASHING_spa.md); no se ha probado en ninguna placa. Después la parte de máquina se activa en el panel (página Sistema) con su propio token y sus pines, y responde en el puerto `8080`. La lógica también puede ejecutarse con su simulador, en un ordenador con compilador C++17 y CMake 3.16 o posterior:

```text
cmake -S tests -B build/host
cmake --build build/host
ctest --test-dir build/host --output-on-failure
```

1. Copie `head.cfg.example` a `head.cfg` y cambie lo que necesite.
2. Ponga `token` (8 a 64 caracteres). Sin él se rechaza toda orden que mueva o cambie algo.
3. Fije `nozzles` y el tipo de sensor de cada una.
4. Calibre los sensores analógicos solo con `calibration_enabled = 1`: cero abierto al aire y luego un vacío conocido. Cada boquilla conserva su calibración, también tras un reinicio, hasta que se cambie `pressure_zero` o `pressure_scale` en los ajustes.

## Panel web

El firmware de la parte de máquina tiene un panel de administración (FIRMWARE.md), probado solo en un ordenador. En un cabezal con motores accionados, su página Resumen tiene la tarjeta **Boquillas aparcadas**: tras cada arranque, mira el cabezal, marca la casilla y pulsa **Boquillas aparcadas** (solo administradores). Una parada física la rechaza hasta que se confirma la parada (`POST /api/ack`), también tras un reinicio. Hace lo mismo que `POST /api/parked`. El reinicio, el restablecimiento de fábrica y la actualización del panel se rechazan mientras el cabezal sujeta una pieza, se mueve o tiene la bomba en marcha, salvo que se marque **aunque el cabezal esté ocupado**.

Un administrador puede exportar todos los ajustes a un fichero desde la página Sistema, escribiendo de nuevo la contraseña (`POST /api/v1/config/export`), y cargar ese fichero en otra placa: sus valores se proponen en la página Red y en la tarjeta de la máquina, y no se guarda nada hasta pulsar **Guardar** allí. El fichero lleva contraseñas y el token.

## Interfaces

Estas peticiones las responde la parte de máquina del firmware en el puerto `8080` (y también el simulador); no se ha probado ningún programa servidor contra ella. Una línea JSON por respuesta; token como `Authorization: Bearer`. CONTRACT.md lista todos los campos.

| Petición | Significado |
|---|---|
| `GET /api/status` | Cabezal y todas las boquillas (sin token). |
| `GET /api/nozzle?n=N` | Una boquilla. |
| `POST /api/nozzle/pick?n=N` | Abre la válvula e informa `held` o `vacuum_not_reached`. |
| `POST /api/nozzle/place?n=N` | Suelta con un soplo, solo a poca altura. |
| `POST /api/nozzle/blow?n=N` | Solo soplo; no mientras sujeta. |
| `POST /api/z?n=N&mm=H` | Mover a la altura H. |
| `POST /api/rotate?n=N&deg=D` | Girar al ángulo D, solo a suficiente altura. |
| `POST /api/light?up=P&down=Q` | Luces en porcentaje. |
| `POST /api/stop` | Para todo movimiento y apaga los actuadores; el vacío se mantiene. |
| `POST /api/ack[?n=N]` | Borra el fallo de una boquilla o, sin `n`, el estado seguro. |
| `POST /api/vacuum/calibrate?n=N&kind=zero\|scale[&kpa=K]` | Cero o escala de un sensor analógico. |
| `POST /api/xy?moving=1\|0` | La máquina pide moverse en X e Y, o dice que paró. |
| `GET\|POST /api/actuator?id=I[&percent=P]` | Un actuador genérico. |
| `GET /api/dispenser, POST /api/dispenser/pulse\|prime\|stop` | Perfil de dispensador de pasta (simulador). |
| `POST /api/selftest` | La comprobación del cabezal sobre sí mismo: abre cada válvula. |

## Ajustes

En `head.cfg`; un valor fuera de rango o una clave desconocida se informa y queda el valor por defecto.

| Clave | Por defecto | Significado |
|---|---|---|
| `token` | — | Token de acceso. |
| `port` | `80` | Puerto HTTP. |
| `nozzles` | `2` | 1 a 6. |
| `z_min_mm / z_max_mm / z_safe_mm` | `0 / 40 / 35` | Recorrido y altura segura. |
| `z_speed_mm_s / rot_speed_deg_s` | `30 / 360` | Velocidades de ejes. |
| `rot_min_deg / rot_max_deg` | `-180 / 180` | Límites de giro. |
| `rotate_min_z_mm / release_max_z_mm` | `10 / 5` | Altura mínima para girar; máxima para soltar. |
| `vacuum_target_kpa / vacuum_hold_min_kpa` | `50 / 35` | Vacío para sujetar; por debajo del segundo se pierde. |
| `vacuum_settle_ms / vacuum_loss_ms / blow_ms` | `600 / 100 / 80` | Tiempo de asentamiento, de pérdida y soplo. |
| `release_check_ms` | `500` | Tras soltar, lo máximo que puede tardar en caer el vacío; después la boquilla queda con `HEAD-V03`. |
| `pump_max_run_s` | `600` | Máximo de bomba en marcha, s. |
| `nozzle_1_sensor .. nozzle_6_sensor` | `analog` | `analog` o `digital`. |
| `pressure_zero / pressure_scale` | `0 / 0.1` | kPa = (bruto - cero) x escala. Una escala menor que 0 es para una señal que baja con el vacío. |
| `calibration_enabled` | `0` | Permitir calibrar. |
| `link_lost_ms` | `2000` | Silencio del servidor antes del estado seguro. |
| `ack_min_heartbeats / ack_min_window_ms` | `3 / 3000` | Serie de lecturas del estado que hace falta antes de poder salir del estado seguro; `0 / 0` no pide ninguna. |
| `safe_vacuum / safe_z_retract` | `off / 1` | Vacío `off` o `hold`; subir boquillas. |
| `open_stop / open_stop_gap_ms` | `1 / 250` | Parada sin token y su límite de frecuencia. |
| `stop_input / stop_pin / stop_release_ms` | `off / -1 / 50` | Botón de parada: `off` o `nc` (un cable roto para), su pin y cuánto debe seguir cerrado el lazo. |
| `token_brake_tries` | `5` | Tokens erróneos antes de bloquear un origen. |

## Seguridad y comportamiento de parada

- Sin órdenes, bomba apagada y válvulas cerradas.
- Sin petición con token durante `link_lost_ms`: estado seguro. Bomba apagada y válvulas cerradas (una pieza puede caer, salvo `safe_vacuum = hold`), boquillas arriba y luces apagadas hasta reconocer. Siga preguntando, también mientras espera una orden. Antes de que `POST /api/ack` quite el estado seguro, lea `GET /api/status` con el token alrededor de una vez por segundo durante tres segundos (`ack_min_heartbeats`, `ack_min_window_ms`); hasta entonces la respuesta es `still_active`.
- Una parada no suelta la pieza y por defecto no necesita token.
- Una boquilla en fallo o en estado seguro nunca baja; subir está permitido.
- El permiso de X e Y solo con todas las boquillas arriba; mientras tanto ninguna baja.
- Botón de parada opcional (contacto NC, `stop_input = nc` y `stop_pin`, desactivado de fábrica): una pulsación o un cable roto pone el cabezal en estado seguro al instante, sin ningún movimiento, y queda enclavada hasta que el lazo se cierre y se envíe `POST /api/ack`. Solo en simulador: sin probar en placa.
- **Tras cada arranque** (encendido, reinicio, actualización) de un cabezal con motores accionados, el nodo no sabe dónde están las boquillas: comprueba que están arriba y los giros a cero, y envía `POST /api/parked` con el token. Hasta entonces ninguna boquilla se mueve y X e Y no se permiten.
- **No es un sistema de seguridad**: el paro de emergencia y los límites son de la máquina.

## Códigos de error

Códigos de autocomprobación (en `selfcheck_codes`; el veredicto es `ok`, `warn` o `fail`):

| Código | Gravedad | Significado |
|---|---|---|
| `HDN-S01` | warn | Sin token. |
| `HDN-S02` | fail | Estado seguro. |
| `HDN-M01` | fail | Un motor se ha atascado; reinicie el nodo. |
| `HDN-F01` | warn | Una boquilla en fallo. |
| `HDN-V01` | info | Una toma no alcanzó el vacío. |
| `HDN-C01` | info | Calibración permitida. |

| Código | Significado |
|---|---|
| `HEAD-V01` | Vacío no alcanzado (alarma, no fallo). |
| `HEAD-V02` | Pieza sujeta perdida; fallo. |
| `HEAD-V03` | La pieza no se soltó: el vacío no cayó; fallo. |
| `HEAD-S01` | El sensor lee lo imposible; fallo. |
| `HEAD-S02` | Sensor congelado; fallo. |
| `HEAD-P01` | Bomba demasiado tiempo; fallo. |
| `HEAD-L01` | Cabezal en estado seguro. |
| `HEAD-E01` | Botón de parada pulsado o lazo abierto (enclavado). |
| `HEAD-T01` | Comprobación inicial: sensor en reposo erróneo. |
| `HEAD-T02` | Comprobación inicial: vacío insuficiente. |
| `HEAD-T03` | Comprobación inicial: queda vacío al cerrar. |
| `HEAD-T04` | Comprobación inicial: hay una pieza sujeta. |
| `HEAD-T05` | Comprobación inicial: las luces no obedecen. |

Rechazos de las peticiones:

| Código | Significado |
|---|---|
| `401 unauthorized` | Falta el token o es erróneo. |
| `429 too_many_attempts / too_many_requests` | Bloqueado por tokens erróneos, o paradas demasiado seguidas. |
| `safe_state` | Reconozca antes. |
| `fault / busy` | Boquilla en fallo o trabajando, u otra orden en espera. |
| `not_holding / holding` | No sujeta nada, o sujeta una pieza. |
| `interlock_release_high` | Baje la boquilla antes de soltar. |
| `interlock_rotate_low` | Suba la boquilla para girar. |
| `interlock_xy_nozzle_low / interlock_xy_moving` | Hay una boquilla abajo, o la máquina se mueve. |
| `out_of_range / bad_request` | Valor fuera de límites o ilegible. |

## Solución de problemas

| Síntoma | Qué revisar o hacer |
|---|---|
| Todo se rechaza con 401. | Ponga un token de 8 o más caracteres y envíelo en la cabecera. |
| El cabezal pasa a estado seguro continuamente. | Envíe una petición con token más a menudo que `link_lost_ms` y luego `POST /api/ack`. Antes lea `GET /api/status` con el token alrededor de una vez por segundo durante tres segundos; si no, la respuesta es `still_active`. |
| Siempre `vacuum_not_reached`. | En un montaje real revise junta, tubo y objetivo; en el simulador, los fallos inyectados. |
| Un fallo no se borra. | `still_active`: el sensor sigue leyendo mal. |
| Un ajuste no hace efecto. | Estaba fuera de rango o chocaba con otro; el grupo volvió a los valores por defecto. |
| La calibración dice `disabled` o `not_analog`. | Actívela; un vacuostato no tiene escala. |

## Límites

- La parte de máquina del firmware está apagada hasta que se enciende y nunca se ha ejecutado en una placa (sin homing, rack, cambiador ni comprobación al arrancar).
- Vacío, ruido y retardos simulados son inventados; ningún valor está ajustado.
- El plugin del servidor aún no usa este nodo; aquí no hay cámara.
- HTTP en claro: solo red de taller.

## Sin probar en hardware

Nada. Las pruebas de banco H-01 a H-16 de HARDWARE.md dicen qué ejecutar en el primer cabezal real.
