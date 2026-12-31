# EH3D-NODE-PNP-HEAD: guía de cableado y grabación

[English](WIRING_AND_FLASHING.md) · **Español** · [Deutsch](WIRING_AND_FLASHING_deu.md) · [Français](WIRING_AND_FLASHING_fra.md) · [Italiano](WIRING_AND_FLASHING_ita.md) · [日本語](WIRING_AND_FLASHING_jpn.md) · [中文](WIRING_AND_FLASHING_zho.md) · [Português](WIRING_AND_FLASHING_por.md)

[Manual de usuario](USER_MANUAL_spa.md)

> **Nada de lo que se describe aquí se ha probado en una placa, un módulo ni una máquina.** Todo sale del código fuente, de sus ajustes y de los archivos publicados. Compruebe cada pin con el esquema de su placa y con un polímetro, quite la herramienta y tenga una mano en el interruptor general. Nada de esto es un sistema de seguridad.

*Traducción sin revisión de un hablante nativo; la referencia es la página en inglés.*

La lógica del nodo del cabezal de una máquina pick and place.

## 1. Qué necesita

- Un ordenador con compilador C++17 y CMake 3.16 o posterior. Ningún hardware.

## 2. Placa y alimentación

**El firmware de este nodo lleva el panel, la red, la configuración Wi-Fi por USB, la actualización firmada y la parte de máquina ([FIRMWARE.md](FIRMWARE.md)). La parte de máquina está apagada hasta que se enciende, solo acciona los pines nombrados y nunca se ha ejecutado en una placa.** La placa está propuesta (ESP32-S3-WROOM-1 N16R8, o Waveshare ESP32-S3-ETH con cable); los controladores, motores, sensores y fuente no están elegidos.

## 3. Cableado: entradas y salidas

Lo que sigue es la forma preliminar del hardware ([HARDWARE.md](HARDWARE.md)), no un esquema de cableado:

| Parte | Notas |
|---|---|
| Bomba de vacío y una válvula por boquilla (1 a 6) | cada una necesita su etapa de potencia |
| Sensor de vacío por boquilla | sensor de presión analógico o interruptor digital |
| Z y giro por boquilla | motores sin elegir |
| Luces superior e inferior | controladores LED por PWM |

Los ajustes no nombran ningún pin de serie. Los pines de la parte de máquina son ajustes propios (ver [FIRMWARE.md](FIRMWARE.md)); solo se accionan mientras la parte de máquina está encendida. En el reinicio todos los pines quedan al aire: los controladores de la bomba, las válvulas y los motores necesitan sus propias resistencias para quedar apagados.

**Pines propuestos, sin verificar en ninguna placa.** Están libres en los dos perfiles de placa si no se usa cámara ni tarjeta SD. De serie, el firmware no configura ninguno: cada uno es un ajuste de la parte de máquina.

| Señal | GPIO |
|---|---|
| Bomba de vacío | 15 |
| Válvula, boquillas 1 / 2 | 16 / 17 |
| Sensor de vacío (analógico), boquillas 1 / 2 | 1 / 2 |
| Z paso / sentido, boquilla 1 | 4 / 5 |
| Z paso / sentido, boquilla 2 | 6 / 7 |
| Giro paso / sentido, boquilla 1 | 39 / 40 |
| Línea serie de los controladores (`pin_uart_tx`) | 41 |
| Aviso de atasco (`pin_motor_diag`) | 42 |
| Habilitación de los controladores de motor | 8 |
| Válvula de soplado (`pin_blow_N`), boquillas 1 / 2 | 18 / 21 |
| Botón de parada (`stop_pin`) | 38 |
| Boquillas arriba (`xy_clear_pin`) | 47 |

En esta tabla no queda ningún pin libre para las dos luces ni para el giro de la boquilla 2: elíjalos según su placa.

## 4. Parada física

- **Botón de parada opcional, desactivado de fábrica.** `stop_input = nc` y `stop_pin = <GPIO>` (de fábrica `off` y `-1`). Conecte un contacto normalmente cerrado (NC) entre ese pin y GND; el pin necesita pull-up (3,3 V). Lazo cerrado: el nodo trabaja. Botón pulsado, cable roto o conector suelto: el nodo se para.
- Al dispararse detiene todo movimiento donde está (tampoco sube nada), cierra las válvulas y para la bomba (salvo `safe_vacuum = hold`), corta los soplos, apaga actuadores, dosificador y luces, y queda enclavada. Soltar el botón no rearma nada: deje el lazo cerrado durante `stop_release_ms` (50) y envíe `POST /api/ack` con el token. Antes lea `GET /api/status` con el token alrededor de una vez por segundo durante tres segundos; si no, la respuesta es `still_active`.
- Con `stop_input = nc` y sin pin, el nodo queda parado. **Nunca se ha probado en una placa**; el firmware solo lee el pin con la parte de máquina encendida y solo lo ha ejecutado el simulador. La prueba de banco es la H-17 de [HARDWARE.md](HARDWARE.md).
- En una máquina real la parada de emergencia física debe cortar motores, bomba y variadores por sí misma.

## 5. Grabación del firmware

Las releases de este repositorio desde la 0.0.9 llevan imágenes del firmware. **Son experimentales: nunca probadas en una placa.** Descargue `eh3d-node-pnp-head-<version>-s3-eth-complete.bin` y `eh3d-node-pnp-head-<version>-s3-eth-complete.bin.sha256` de la última release en una misma carpeta (`s3-wifi` para la placa Wi-Fi).

Compruebe la descarga en PowerShell. Los dos valores deben ser iguales; si no, no use el archivo.

```powershell
(Get-FileHash .\eh3d-node-pnp-head-*-s3-eth-complete.bin -Algorithm SHA256).Hash.ToLower()
Get-Content .\eh3d-node-pnp-head-*-s3-eth-complete.bin.sha256
```

Conecte la placa con un cable USB de datos y grabe la imagen en la dirección `0x0` (`COM5` es un ejemplo). Esto **sobrescribe los ajustes y usuarios guardados**. El archivo `-app.bin` es solo para la actualización del firmware desde el panel, con el nodo ya en marcha.

```powershell
py -m pip install esptool
py -m esptool --chip esp32s3 -p COM5 write_flash 0x0 (Get-Item .\eh3d-node-pnp-head-*-s3-eth-complete.bin).FullName
```

### Imágenes sin marca de placa y recuperación por cable

La actualización desde el panel rechaza toda imagen que no diga su placa (`wrong_firmware`). Las imágenes de las releases llevan la marca; una imagen compilada desde el código antes de que la marca quedara dentro no la lleva y se rechaza, así que usa la imagen de una release o compila el código actual. Un nodo con una compilación anterior se actualiza como siempre.

Para poner cualquier imagen en un nodo por cable (una antigua, o recuperar un nodo que no se puede actualizar por la red), conecta el cable USB y ejecuta esto sobre ese código (`s3-wifi` para la placa Wi-Fi; `COM5` es un ejemplo). El cable no comprueba la marca. No probado en una placa.

```powershell
idf.py -p COM5 -D "SDKCONFIG_DEFAULTS=sdkconfig.defaults;sdkconfig.board.s3-eth" flash
```

## 6. Primer arranque

Descargue el código fuente de la release (enlace «Source code (zip)» de su página), descomprímalo y, en su carpeta, compile y ejecute la lógica contra el simulador:

```powershell
cmake -S tests -B build/host
cmake --build build/host
ctest --test-dir build/host --output-on-failure
```

## 7. Cómo comprobarlo

`ctest` debe informar de que todas las pruebas pasan. Esto comprueba la lógica en un ordenador, nada del hardware. Las pruebas de banco para cuando exista el hardware están en [HARDWARE.md](HARDWARE.md).

## 8. Lo que no se sabe

- La placa, todos los pines, las tensiones, los conectores y la alimentación.
- Los motores, sensores y controladores y, por tanto, todo valor que dependa de ellos.
