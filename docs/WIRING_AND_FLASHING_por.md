# EH3D-NODE-PNP-HEAD: guia de cablagem e gravação

[English](WIRING_AND_FLASHING.md) · [Español](WIRING_AND_FLASHING_spa.md) · [Deutsch](WIRING_AND_FLASHING_deu.md) · [Français](WIRING_AND_FLASHING_fra.md) · [Italiano](WIRING_AND_FLASHING_ita.md) · [日本語](WIRING_AND_FLASHING_jpn.md) · [中文](WIRING_AND_FLASHING_zho.md) · **Português**

[Manual do utilizador](USER_MANUAL_por.md)

> **Nada do que aqui se descreve foi experimentado numa placa, num módulo ou numa máquina.** Tudo vem do código-fonte, das suas definições e dos ficheiros publicados. Confirme cada pino com o esquema da sua placa e com um multímetro, retire a ferramenta e mantenha uma mão no interruptor geral. Nada disto é um sistema de segurança.

*Tradução sem revisão de um falante nativo; a página em inglês é a referência.*

A lógica do nó da cabeça de uma máquina pick and place.

## 1. O que é preciso

- Um computador com compilador C++17 e CMake 3.16 ou posterior. Nenhum hardware.

## 2. Placa e alimentação

**O firmware deste nó tem apenas o painel, a rede, a configuração Wi-Fi por USB e a atualização assinada ([FIRMWARE.md](FIRMWARE.md)): não aciona nenhuma saída, não lê nenhum sensor e nunca correu numa placa.** A placa é proposta (ESP32-S3-WROOM-1 N16R8, ou Waveshare ESP32-S3-ETH com cabo); os controladores, motores, sensores e fonte não estão escolhidos.

## 3. Cablagem: entradas e saídas

O que se segue é a forma preliminar do hardware ([HARDWARE.md](HARDWARE.md)), não um esquema de cablagem:

| Parte | Notas |
|---|---|
| Bomba de vácuo e uma válvula por bico (1 a 6) | cada uma precisa do seu andar de potência |
| Sensor de vácuo por bico | sensor de pressão analógico ou interruptor digital |
| Z e rotação por bico | motores por escolher |
| Luzes superior e inferior | controladores LED por PWM |

Os únicos números de pino nas definições (`actuator_1_pin` a `actuator_4_pin`, `xy_clear_pin`, `stop_pin`, todos `-1`) ainda não comandam nada.

**Pinos propostos, não verificados em nenhuma placa.** Estão livres nos dois perfis de placa se não se usar câmara nem cartão SD. O firmware não configura nenhum.

| Sinal | GPIO |
|---|---|
| Bomba de vácuo | 15 |
| Válvula, bicos 1 / 2 | 16 / 17 |
| Sensor de vácuo (analógico), bicos 1 / 2 | 1 / 2 |
| Z passo / direção, bico 1 | 4 / 5 |
| Z passo / direção, bico 2 | 6 / 7 |
| Rotação passo / direção, bico 1 | 39 / 40 |
| Rotação passo / direção, bico 2 | 41 / 42 |
| Ativação dos controladores de motor | 8 |
| Luzes superior / inferior | 18 / 21 |
| Botão de paragem (`stop_pin`) | 38 |
| Bicos levantados (`xy_clear_pin`) | 47 |

## 4. Paragem física

- **Botão de paragem opcional, desligado de origem.** `stop_input = nc` e `stop_pin = <GPIO>` (de origem `off` e `-1`). Ligue um contacto normalmente fechado (NC) entre esse pino e GND; o pino precisa de pull-up (3,3 V). Circuito fechado: o nó trabalha. Botão premido, fio partido ou conector solto: o nó para.
- Ao disparar, todo o movimento para onde está (nada sobe), as válvulas fecham e a bomba para (salvo `safe_vacuum = hold`), os sopros terminam, atuadores, doseador e luzes apagam-se e a paragem fica retida. Largar o botão não reconhece nada: mantenha o circuito fechado durante `stop_release_ms` (50) e envie `POST /api/ack` com o token. Antes disso, leia `GET /api/status` com o token cerca de uma vez por segundo durante três segundos, ou a resposta é `still_active`.
- Com `stop_input = nc` e sem pino, o nó fica parado. **Nunca foi experimentado numa placa e o firmware ainda não lê nenhum pino**; só o simulador o executou. O ensaio de bancada é o H-17 de [HARDWARE.md](HARDWARE.md).
- Numa máquina real a paragem de emergência física tem de cortar motores, bomba e variadores por si mesma.

## 5. Gravação do firmware

Não se publica nenhum binário. Cada release contém o código-fonte: transfira `eh3d-node-pnp-head-<version>-source.zip` e `eh3d-node-pnp-head-<version>-source.zip.sha256` da última release deste repositório.

Verifique a transferência no PowerShell. Os dois valores têm de ser iguais; caso contrário não use o ficheiro.

```powershell
(Get-FileHash .\eh3d-node-pnp-head-*-source.zip -Algorithm SHA256).Hash.ToLower()
Get-Content .\eh3d-node-pnp-head-*-source.zip.sha256
```

### Imagens sem marca de placa e recuperação por cabo

A atualização a partir do painel recusa qualquer imagem que não indique a sua placa (`wrong_firmware`). Nenhuma versão publicou uma imagem deste nó; uma imagem compilada a partir do código antes de a marca ficar lá dentro não a tem e é recusada: compile o código atual. Um nó com uma compilação anterior atualiza-se como habitualmente.

Para colocar qualquer imagem num nó por cabo (uma antiga, ou para recuperar um nó que não pode ser atualizado pela rede), ligue o cabo USB e execute isto sobre esse código (`s3-wifi` para a placa Wi-Fi; `COM5` é um exemplo). O cabo não verifica a marca. Não experimentado numa placa.

```powershell
idf.py -p COM5 -D "SDKCONFIG_DEFAULTS=sdkconfig.defaults;sdkconfig.board.s3-eth" flash
```

## 6. Primeiro arranque

Extraia o arquivo e, na sua pasta, compile e execute a lógica contra o simulador:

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
