# EH3D-NODE-PNP-HEAD: manual do utilizador

[English](USER_MANUAL.md) · [Español](USER_MANUAL_spa.md) · [Deutsch](USER_MANUAL_deu.md) · [Français](USER_MANUAL_fra.md) · [Italiano](USER_MANUAL_ita.md) · [日本語](USER_MANUAL_jpn.md) · [中文](USER_MANUAL_zho.md) · **Português**

**[Guia de cablagem e gravação](WIRING_AND_FLASHING_por.md)**

A lógica de um nó para a cabeça de uma máquina pick and place: bomba de vácuo e uma válvula por bocal (1 a 6), sensor de pressão ou vacuostato, sopro de ar, Z e rotação de cada bocal, duas luzes e os encravamentos. O programa pick and place planeia; este nó executaria e recusa o que não é seguro.

Estado: **a parte da máquina só correu no simulador. O firmware tem o painel, a rede, a atualização assinada e a parte da máquina, desligada até ser ligada; nunca correu numa placa e nada foi ligado a bomba, válvula, sensor ou motor.**

## Cablagem

**O código não define qualquer cablagem.** Os números de pino são definições, nenhum de origem; a parte da máquina só os aciona quando está ligada. As peças abaixo são preliminares e não verificadas.

| Peça | Significado |
|---|---|
| Controlador | Está previsto um módulo ESP32-S3. |
| Bomba e válvulas | Pequena bomba de membrana, uma eletroválvula com driver por bocal, uma válvula de sopro. |
| Deteção de vácuo | Por bocal: sensor de pressão (analógico) ou vacuostato (digital). |
| Z e rotação | Um motor por eixo e bocal; modelo por escolher. |
| Luzes | LED em PWM para as câmaras que olham para cima e para baixo. |
| Atuadores | `actuator_1_pin` a `actuator_4_pin`, todos `-1`. |
| Linha de bocais levantados | `xy_clear_pin = -1`, `xy_clear_active_high = 1`. |

## Primeira configuração

O firmware grava-se na placa com `esptool`, como explica o [guia de ligações e gravação](WIRING_AND_FLASHING_por.md); nenhuma placa foi experimentada. Depois, a parte da máquina ativa-se no painel (página Sistema) com um token e pinos próprios, e responde na porta `8080`. A lógica também pode ser executada com o seu simulador, num computador com compilador C++17 e CMake 3.16 ou superior:

```text
cmake -S tests -B build/host
cmake --build build/host
ctest --test-dir build/host --output-on-failure
```

1. Copie `head.cfg.example` para `head.cfg` e altere o necessário.
2. Defina `token` (8 a 64 caracteres). Sem ele qualquer ordem que mova ou altere é recusada.
3. Defina `nozzles` e o tipo de sensor de cada um.
4. Calibre sensores analógicos só com `calibration_enabled = 1`: zero ao ar e depois um vácuo conhecido. Cada bico mantém a sua calibração, mesmo após reiniciar, até `pressure_zero` ou `pressure_scale` serem alterados nas definições.

## Painel web

O firmware da parte da máquina tem um painel de administração (FIRMWARE.md), experimentado apenas num computador. Numa cabeça com motores acionados, a página Visão geral tem o cartão **Bicos estacionados**: após cada arranque, observe a cabeça, marque a caixa e carregue em **Bicos estacionados** (só administradores). Uma paragem física faz com que seja recusado até a paragem ser confirmada (`POST /api/ack`), mesmo depois de reiniciar. Faz o mesmo que `POST /api/parked`. O reinício, a reposição de fábrica e a atualização no painel são recusados enquanto a cabeça segura uma peça, se move ou tem a bomba ligada, exceto se marcar **mesmo que a cabeça esteja ocupada**.

Um administrador pode exportar todas as definições para um ficheiro na página Sistema, depois de escrever novamente a palavra-passe (`POST /api/v1/config/export`), e carregar esse ficheiro noutra placa: os valores são propostos na página Rede e no cartão da máquina, e nada é guardado até carregar em **Guardar** nesses sítios. O ficheiro contém palavras-passe e o token.

## Interfaces

Estes pedidos são respondidos pela parte da máquina do firmware na porta `8080` (e também pelo simulador); nenhum programa servidor foi experimentado com ela. Uma linha JSON por resposta; token como `Authorization: Bearer`. CONTRACT.md lista todos os campos.

| Pedido | Significado |
|---|---|
| `GET /api/status` | Cabeça e todos os bocais (sem token). |
| `GET /api/nozzle?n=N` | Um bocal. |
| `POST /api/nozzle/pick?n=N` | Abre a válvula e indica `held` ou `vacuum_not_reached`. |
| `POST /api/nozzle/place?n=N` | Larga com um sopro, só em baixo. |
| `POST /api/nozzle/blow?n=N` | Só sopro; não enquanto segura. |
| `POST /api/z?n=N&mm=H` | Ir para a altura H. |
| `POST /api/rotate?n=N&deg=D` | Rodar para o ângulo D, só em cima. |
| `POST /api/light?up=P&down=Q` | Luzes em percentagem. |
| `POST /api/stop` | Para todos os movimentos e desliga os atuadores; o vácuo mantém-se. |
| `POST /api/ack[?n=N]` | Limpa a falha de um bocal ou, sem `n`, o estado seguro. |
| `POST /api/vacuum/calibrate?n=N&kind=zero\|scale[&kpa=K]` | Zero ou escala de um sensor analógico. |
| `POST /api/xy?moving=1\|0` | A máquina pede para mover em X e Y, ou diz que parou. |
| `GET\|POST /api/actuator?id=I[&percent=P]` | Um atuador genérico. |
| `GET /api/dispenser, POST /api/dispenser/pulse\|prime\|stop` | Perfil de doseador de pasta (simulador). |
| `POST /api/selftest` | A verificação da cabeça por si própria: abre cada válvula. |

## Definições

Em `head.cfg`; um valor fora do intervalo ou uma chave desconhecida é comunicado e fica a predefinição.

| Chave | Predefinição | Significado |
|---|---|---|
| `token` | — | Token de acesso. |
| `port` | `80` | Porta HTTP. |
| `nozzles` | `2` | 1 a 6. |
| `z_min_mm / z_max_mm / z_safe_mm` | `0 / 40 / 35` | Curso e altura segura. |
| `z_speed_mm_s / rot_speed_deg_s` | `30 / 360` | Velocidades dos eixos. |
| `rot_min_deg / rot_max_deg` | `-180 / 180` | Limites de rotação. |
| `rotate_min_z_mm / release_max_z_mm` | `10 / 5` | Altura mínima para rodar; máxima para largar. |
| `vacuum_target_kpa / vacuum_hold_min_kpa` | `50 / 35` | Vácuo para segurar; abaixo do segundo a peça perde-se. |
| `vacuum_settle_ms / vacuum_loss_ms / blow_ms` | `600 / 100 / 80` | Estabilização, perda, sopro. |
| `release_check_ms` | `500` | Depois de largar, o máximo que o vácuo pode demorar a cair; depois o bico fica com `HEAD-V03`. |
| `pump_max_run_s` | `600` | Máximo da bomba ligada, s. |
| `nozzle_1_sensor .. nozzle_6_sensor` | `analog` | `analog` ou `digital`. |
| `pressure_zero / pressure_scale` | `0 / 0.1` | kPa = (bruto - zero) x escala. Uma escala abaixo de 0 é para um sinal que desce com o vácuo. |
| `calibration_enabled` | `0` | Permitir calibração. |
| `link_lost_ms` | `2000` | Silêncio do servidor antes do estado seguro. |
| `ack_min_heartbeats / ack_min_window_ms` | `3 / 3000` | Série de leituras do estado exigida antes de poder sair do estado seguro; `0 / 0` não exige nenhuma. |
| `safe_vacuum / safe_z_retract` | `off / 1` | Vácuo `off` ou `hold`; subir os bocais. |
| `open_stop / open_stop_gap_ms` | `1 / 250` | Paragem sem token e o seu limite. |
| `stop_input / stop_pin / stop_release_ms` | `off / -1 / 50` | Botão de paragem: `off` ou `nc` (um fio partido para), o seu pino e quanto tempo o circuito tem de ficar fechado. |
| `token_brake_tries` | `5` | Tokens errados antes de bloquear. |

## Segurança e comportamento de paragem

- Sem ordens a bomba está desligada e as válvulas fechadas.
- Sem pedido com token durante `link_lost_ms`: estado seguro. Bomba desligada, válvulas fechadas (uma peça pode cair, salvo `safe_vacuum = hold`), bocais em cima, luzes apagadas, até reconhecer. Continue a perguntar, mesmo durante uma ordem. Antes de `POST /api/ack` retirar o estado seguro, leia `GET /api/status` com o token cerca de uma vez por segundo durante três segundos (`ack_min_heartbeats`, `ack_min_window_ms`); até lá a resposta é `still_active`.
- Uma paragem não larga a peça e por predefinição não precisa de token.
- Um bocal em falha ou em estado seguro nunca desce; subir é permitido.
- Permissão X/Y só com todos os bocais em cima; entretanto nenhum desce.
- Botão de paragem opcional (contacto NC, `stop_input = nc` e `stop_pin`, desligado de origem): premir ou um fio partido põe logo a cabeça em estado seguro, sem qualquer movimento, e fica retida até o circuito fechar e se enviar `POST /api/ack`. Apenas no simulador: não experimentado numa placa.
- **Após cada arranque** (ligação, reinício, atualização) de uma cabeça com motores acionados, o nó não sabe onde estão os bicos: verifique que estão em cima e as rotações a zero e envie `POST /api/parked` com o token. Até lá nenhum bico se move e X e Y não são permitidos.
- **Não é um sistema de segurança**: a paragem de emergência e os limites são da máquina.

## Códigos de erro

Códigos de autoverificação (em `selfcheck_codes`; o veredicto é `ok`, `warn` ou `fail`):

| Código | Gravidade | Significado |
|---|---|---|
| `HDN-S01` | warn | Sem token. |
| `HDN-S02` | fail | Estado seguro. |
| `HDN-M01` | fail | Um motor bloqueou; reinicie o nó. |
| `HDN-F01` | warn | Um bocal em falha. |
| `HDN-V01` | info | Uma recolha sem vácuo. |
| `HDN-C01` | info | Calibração permitida. |

| Código | Significado |
|---|---|
| `HEAD-V01` | Vácuo não atingido (alarme, não falha). |
| `HEAD-V02` | Peça segura perdida; falha. |
| `HEAD-V03` | Peça não largada: o vácuo não caiu; falha. |
| `HEAD-S01` | O sensor lê o impossível; falha. |
| `HEAD-S02` | Sensor bloqueado; falha. |
| `HEAD-P01` | Bomba tempo demais; falha. |
| `HEAD-L01` | Cabeça em estado seguro. |
| `HEAD-E01` | Botão de paragem premido ou circuito aberto (retido). |
| `HEAD-T01` | Verificação inicial: sensor em repouso errado. |
| `HEAD-T02` | Verificação inicial: vácuo insuficiente. |
| `HEAD-T03` | Verificação inicial: fica vácuo ao fechar. |
| `HEAD-T04` | Verificação inicial: há uma peça segura. |
| `HEAD-T05` | Verificação inicial: as luzes não obedecem. |

Recusas dos pedidos:

| Código | Significado |
|---|---|
| `401 unauthorized` | Token em falta ou errado. |
| `429 too_many_attempts / too_many_requests` | Bloqueado após tokens errados, ou paragens muito seguidas. |
| `safe_state` | Reconheça primeiro. |
| `fault / busy` | Bocal em falha ou ocupado, ou uma ordem em espera. |
| `not_holding / holding` | Sem peça segura, ou com uma segura. |
| `interlock_release_high` | Baixar antes de largar. |
| `interlock_rotate_low` | Subir para rodar. |
| `interlock_xy_nozzle_low / interlock_xy_moving` | Há um bocal em baixo, ou a máquina move-se. |
| `out_of_range / bad_request` | Valor fora dos limites ou ilegível. |

## Resolução de problemas

| Sintoma | O que verificar ou fazer |
|---|---|
| Tudo recusado com 401. | Defina um token de 8 ou mais caracteres e envie-o no cabeçalho. |
| A cabeça passa sempre a estado seguro. | Pergunte com token mais vezes do que `link_lost_ms` e depois `POST /api/ack`. Antes disso, leia `GET /api/status` com o token cerca de uma vez por segundo durante três segundos, ou a resposta é `still_active`. |
| Sempre `vacuum_not_reached`. | Numa montagem real verificar vedação, tubo e alvo; no simulador as falhas injetadas. |
| Uma falha não se limpa. | `still_active`: o sensor continua a ler mal. |
| Uma definição não tem efeito. | Estava fora do intervalo ou em conflito; o grupo voltou às predefinições. |
| A calibração diz `disabled` ou `not_analog`. | Ative-a; um vacuostato não tem escala. |

## Limites

- A parte da máquina do firmware está desligada até ser ligada e nunca correu numa placa (sem referenciação, suporte, trocador nem verificação no arranque).
- Vácuo, ruído e atrasos simulados são inventados; nada está afinado.
- O plugin do servidor ainda não usa este nó; aqui não há câmara.
- HTTP em claro: só rede de oficina.

## Não experimentado em hardware

Nada. Os ensaios de bancada H-01 a H-16 em HARDWARE.md dizem o que executar na primeira cabeça real.
