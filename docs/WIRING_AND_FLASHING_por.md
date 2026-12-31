# EH3D-NODE-PNP-HEAD: guia de cablagem e gravação

[English](WIRING_AND_FLASHING.md) · [Español](WIRING_AND_FLASHING_spa.md) · [Deutsch](WIRING_AND_FLASHING_deu.md) · [Français](WIRING_AND_FLASHING_fra.md) · [Italiano](WIRING_AND_FLASHING_ita.md) · [日本語](WIRING_AND_FLASHING_jpn.md) · [中文](WIRING_AND_FLASHING_zho.md) · **Português**

[Manual do utilizador](USER_MANUAL_por.md)

> **Nada do que aqui se descreve foi experimentado numa placa, num módulo ou numa máquina.** Tudo vem do código-fonte, das suas definições e dos ficheiros publicados. Confirme cada pino com o esquema da sua placa e com um multímetro, retire a ferramenta e mantenha uma mão no interruptor geral. Nada disto é um sistema de segurança.

*Tradução sem revisão de um falante nativo; a página em inglês é a referência.*

A lógica do nó da cabeça de uma máquina pick and place.

## 1. O que é preciso

- Um computador com compilador C++17 e CMake 3.16 ou posterior. Nenhum hardware.

## 2. Placa e alimentação

**O firmware deste nó tem o painel, a rede, a configuração Wi-Fi por USB, a atualização assinada e a parte da máquina ([FIRMWARE.md](FIRMWARE.md)). A parte da máquina está desligada até ser ligada, só aciona os pinos nomeados e nunca correu numa placa.** A placa é proposta (ESP32-S3-WROOM-1 N16R8, ou Waveshare ESP32-S3-ETH com cabo); os controladores, motores, sensores e fonte não estão escolhidos.

## 3. Cablagem: entradas e saídas

O que se segue é a forma preliminar do hardware ([HARDWARE.md](HARDWARE.md)), não um esquema de cablagem:

| Parte | Notas |
|---|---|
| Bomba de vácuo e uma válvula por bico (1 a 6) | cada uma precisa do seu andar de potência |
| Sensor de vácuo por bico | sensor de pressão analógico ou interruptor digital |
| Z e rotação por bico | motores por escolher |
| Luzes superior e inferior | controladores LED por PWM |

De origem, as definições não nomeiam nenhum pino. Os pinos da parte da máquina são definições próprias (ver [FIRMWARE.md](FIRMWARE.md)); só são acionados enquanto a parte da máquina está ligada. No reset todos os pinos ficam no ar: os controladores da bomba, das válvulas e dos motores precisam de resistências próprias para ficarem desligados.

**Pinos propostos, não verificados em nenhuma placa.** Estão livres nos dois perfis de placa se não se usar câmara nem cartão SD. De origem, o firmware não configura nenhum: cada um é uma definição da parte da máquina.

| Sinal | GPIO |
|---|---|
| Bomba de vácuo | 15 |
| Válvula, bicos 1 / 2 | 16 / 17 |
| Sensor de vácuo (analógico), bicos 1 / 2 | 1 / 2 |
| Z passo / direção, bico 1 | 4 / 5 |
| Z passo / direção, bico 2 | 6 / 7 |
| Rotação passo / direção, bico 1 | 39 / 40 |
| Linha série dos controladores (`pin_uart_tx`) | 41 |
| Aviso de bloqueio (`pin_motor_diag`) | 42 |
| Ativação dos controladores de motor | 8 |
| Válvula de sopro (`pin_blow_N`), bicos 1 / 2 | 18 / 21 |
| Botão de paragem (`stop_pin`) | 38 |
| Bicos levantados (`xy_clear_pin`) | 47 |

Nesta tabela não sobra nenhum pino livre para as duas luzes nem para a rotação do bico 2: escolha-os conforme a sua placa.

## 4. Paragem física

- **Botão de paragem opcional, desligado de origem.** `stop_input = nc` e `stop_pin = <GPIO>` (de origem `off` e `-1`). Ligue um contacto normalmente fechado (NC) entre esse pino e GND; o pino precisa de pull-up (3,3 V). Circuito fechado: o nó trabalha. Botão premido, fio partido ou conector solto: o nó para.
- Ao disparar, todo o movimento para onde está (nada sobe), as válvulas fecham e a bomba para (salvo `safe_vacuum = hold`), os sopros terminam, atuadores, doseador e luzes apagam-se e a paragem fica retida. Largar o botão não reconhece nada: mantenha o circuito fechado durante `stop_release_ms` (50) e envie `POST /api/ack` com o token. Antes disso, leia `GET /api/status` com o token cerca de uma vez por segundo durante três segundos, ou a resposta é `still_active`.
- Com `stop_input = nc` e sem pino, o nó fica parado. **Nunca foi experimentado numa placa**; o firmware só lê o pino com a parte da máquina ligada; só o simulador o executou. O ensaio de bancada é o H-17 de [HARDWARE.md](HARDWARE.md).
- Numa máquina real a paragem de emergência física tem de cortar motores, bomba e variadores por si mesma.

## 5. Gravação do firmware

As releases deste repositório a partir da 0.0.9 contêm imagens do firmware. **São experimentais: nunca experimentadas numa placa.** Transfira `eh3d-node-pnp-head-<version>-s3-eth-complete.bin` e `eh3d-node-pnp-head-<version>-s3-eth-complete.bin.sha256` da última release para a mesma pasta (`s3-wifi` para a placa Wi-Fi).

Verifique a transferência no PowerShell. Os dois valores têm de ser iguais; caso contrário não use o ficheiro.

```powershell
(Get-FileHash .\eh3d-node-pnp-head-*-s3-eth-complete.bin -Algorithm SHA256).Hash.ToLower()
Get-Content .\eh3d-node-pnp-head-*-s3-eth-complete.bin.sha256
```

Ligue a placa com um cabo USB de dados e grave a imagem no endereço `0x0` (`COM5` é um exemplo). Isto **substitui as definições e os utilizadores guardados**. O ficheiro `-app.bin` serve apenas para a atualização do firmware a partir do painel, com o nó já a funcionar.

```powershell
py -m pip install esptool
py -m esptool --chip esp32s3 -p COM5 write_flash 0x0 (Get-Item .\eh3d-node-pnp-head-*-s3-eth-complete.bin).FullName
```

### Imagens sem marca de placa e recuperação por cabo

A atualização a partir do painel recusa qualquer imagem que não indique a sua placa (`wrong_firmware`). As imagens das releases têm a marca; uma imagem compilada a partir do código antes de a marca ficar lá dentro não a tem e é recusada: use a imagem de uma release ou compile o código atual. Um nó com uma compilação anterior atualiza-se como habitualmente.

Para colocar qualquer imagem num nó por cabo (uma antiga, ou para recuperar um nó que não pode ser atualizado pela rede), ligue o cabo USB e execute isto sobre esse código (`s3-wifi` para a placa Wi-Fi; `COM5` é um exemplo). O cabo não verifica a marca. Não experimentado numa placa.

```powershell
idf.py -p COM5 -D "SDKCONFIG_DEFAULTS=sdkconfig.defaults;sdkconfig.board.s3-eth" flash
```

## 6. Primeiro arranque

Transfira o código-fonte da release (ligação «Source code (zip)» da sua página), extraia-o e, na sua pasta, compile e execute a lógica contra o simulador:

```powershell
cmake -S tests -B build/host
cmake --build build/host
ctest --test-dir build/host --output-on-failure
```

## 7. Como verificar

`ctest` deve indicar que todos os testes passam. Isto verifica a lógica num computador, nada do hardware. Os testes de bancada para quando existir hardware estão em [HARDWARE.md](HARDWARE.md).

## 8. O que não se sabe

- A placa, todos os pinos, as tensões, os conectores e a alimentação.
- Os motores, sensores e controladores e, portanto, qualquer valor que deles dependa.
