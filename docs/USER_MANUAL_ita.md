# EH3D-NODE-PNP-HEAD: manuale utente

[English](USER_MANUAL.md) · [Español](USER_MANUAL_spa.md) · [Deutsch](USER_MANUAL_deu.md) · [Français](USER_MANUAL_fra.md) · **Italiano** · [日本語](USER_MANUAL_jpn.md) · [中文](USER_MANUAL_zho.md) · [Português](USER_MANUAL_por.md)

**[Guida al cablaggio e alla programmazione](WIRING_AND_FLASHING_ita.md)**

La logica di un nodo per la testa di una macchina pick and place: pompa a vuoto e una valvola per ugello (da 1 a 6), sensore di pressione o vacuostato, soffio d'aria, Z e rotazione di ogni ugello, due luci e gli interblocchi. Il programma pick and place pianifica; questo nodo eseguirebbe e rifiuta ciò che non è sicuro.

Stato: **la parte macchina ha funzionato solo nel simulatore. Il firmware contiene pannello, rete, aggiornamento firmato e la parte macchina, spenta finché non la si accende; non ha mai girato su una scheda e nulla è stato collegato a pompa, valvola, sensore o motore.**

## Cablaggio

**Il codice non definisce alcun cablaggio.** I numeri di pin sono impostazioni, nessuno di fabbrica; la parte macchina li comanda solo quando è accesa. Le parti seguenti sono preliminari e non verificate.

| Parte | Significato |
|---|---|
| Controllore | Previsto un modulo ESP32-S3. |
| Pompa e valvole | Piccola pompa a membrana, un'elettrovalvola con driver per ugello, una valvola di soffio. |
| Rilevamento del vuoto | Per ugello: sensore di pressione (analogico) o vacuostato (digitale). |
| Z e rotazione | Un motore per asse e ugello; modello non scelto. |
| Luci | LED in PWM per le telecamere verso l'alto e verso il basso. |
| Attuatori | Da `actuator_1_pin` a `actuator_4_pin`, tutti `-1`. |
| Linea ugelli alzati | `xy_clear_pin = -1`, `xy_clear_active_high = 1`. |

## Prima configurazione

Il firmware si scrive sulla scheda con `esptool`, come spiega la [guida di cablaggio e scrittura](WIRING_AND_FLASHING_ita.md); nessuna scheda è stata provata. La parte macchina si attiva poi nel pannello (pagina Sistema) con un token e dei pin propri, e risponde sulla porta `8080`. La logica si può eseguire anche con il suo simulatore, su un computer con compilatore C++17 e CMake 3.16 o successivo:

```text
cmake -S tests -B build/host
cmake --build build/host
ctest --test-dir build/host --output-on-failure
```

1. Copiare `head.cfg.example` in `head.cfg` e modificarlo.
2. Impostare `token` (da 8 a 64 caratteri). Senza, ogni ordine che muove o cambia è rifiutato.
3. Impostare `nozzles` e il tipo di sensore di ciascuno.
4. Calibrare i sensori analogici solo con `calibration_enabled = 1`: zero all'aria, poi un vuoto noto. Ogni ugello conserva la sua calibrazione anche dopo un riavvio, finché `pressure_zero` o `pressure_scale` non vengono cambiati nelle impostazioni.

## Pannello web

Il firmware della parte macchina ha un pannello di amministrazione (FIRMWARE.md), provato solo su un computer. Su una testa con motori comandati, la pagina Riepilogo ha la scheda **Ugelli parcheggiati**: dopo ogni avvio, guarda la testa, spunta la casella e premi **Ugelli parcheggiati** (solo amministratori). Un arresto fisico la fa rifiutare finché l'arresto non è confermato (`POST /api/ack`), anche dopo un riavvio. Fa lo stesso di `POST /api/parked`. Il riavvio, il ripristino di fabbrica e l'aggiornamento dal pannello sono rifiutati mentre la testa tiene un pezzo, si muove o ha la pompa accesa, salvo spuntare **anche se la testa è occupata**.

Un amministratore può esportare tutte le impostazioni in un file dalla pagina Sistema, dopo aver digitato di nuovo la password (`POST /api/v1/config/export`), e caricare quel file su un'altra scheda: i valori vengono proposti nella pagina Rete e nella scheda della macchina, e non si salva nulla finché non si preme **Salva** lì. Il file contiene password e il token.

## Interfacce

A queste richieste risponde la parte macchina del firmware sulla porta `8080` (e anche il simulatore); nessun programma server è stato provato con essa. Una riga JSON per risposta; token come `Authorization: Bearer`. CONTRACT.md elenca tutti i campi.

| Richiesta | Significato |
|---|---|
| `GET /api/status` | Testa e tutti gli ugelli (senza token). |
| `GET /api/nozzle?n=N` | Un ugello. |
| `POST /api/nozzle/pick?n=N` | Apre la valvola e riferisce `held` o `vacuum_not_reached`. |
| `POST /api/nozzle/place?n=N` | Rilascia con un soffio, solo in basso. |
| `POST /api/nozzle/blow?n=N` | Solo soffio; non mentre tiene. |
| `POST /api/z?n=N&mm=H` | Andare all'altezza H. |
| `POST /api/rotate?n=N&deg=D` | Ruotare all'angolo D, solo in alto. |
| `POST /api/light?up=P&down=Q` | Luci in percentuale. |
| `POST /api/stop` | Ferma ogni movimento e spegne gli attuatori; il vuoto resta. |
| `POST /api/ack[?n=N]` | Cancella il guasto di un ugello o, senza `n`, lo stato sicuro. |
| `POST /api/vacuum/calibrate?n=N&kind=zero\|scale[&kpa=K]` | Zero o scala di un sensore analogico. |
| `POST /api/xy?moving=1\|0` | La macchina chiede di muoversi in X e Y, o dice di essersi fermata. |
| `GET\|POST /api/actuator?id=I[&percent=P]` | Un attuatore generico. |
| `GET /api/dispenser, POST /api/dispenser/pulse\|prime\|stop` | Profilo dosatore di pasta (simulatore). |
| `POST /api/selftest` | Il controllo della testa su sé stessa: apre ogni valvola. |

## Impostazioni

In `head.cfg`; un valore fuori intervallo o una chiave ignota è segnalato e resta il predefinito.

| Chiave | Predefinito | Significato |
|---|---|---|
| `token` | — | Token di accesso. |
| `port` | `80` | Porta HTTP. |
| `nozzles` | `2` | Da 1 a 6. |
| `z_min_mm / z_max_mm / z_safe_mm` | `0 / 40 / 35` | Corsa e altezza sicura. |
| `z_speed_mm_s / rot_speed_deg_s` | `30 / 360` | Velocità degli assi. |
| `rot_min_deg / rot_max_deg` | `-180 / 180` | Limiti di rotazione. |
| `rotate_min_z_mm / release_max_z_mm` | `10 / 5` | Altezza minima per ruotare; massima per rilasciare. |
| `vacuum_target_kpa / vacuum_hold_min_kpa` | `50 / 35` | Vuoto per tenere; sotto il secondo il pezzo è perso. |
| `vacuum_settle_ms / vacuum_loss_ms / blow_ms` | `600 / 100 / 80` | Assestamento, perdita, soffio. |
| `release_check_ms` | `500` | Dopo il rilascio, il tempo massimo perché il vuoto cada; poi l'ugello ha `HEAD-V03`. |
| `pump_max_run_s` | `600` | Marcia massima della pompa, s. |
| `nozzle_1_sensor .. nozzle_6_sensor` | `analog` | `analog` o `digital`. |
| `pressure_zero / pressure_scale` | `0 / 0.1` | kPa = (grezzo - zero) x scala. Una scala sotto 0 serve per un segnale che scende con il vuoto. |
| `calibration_enabled` | `0` | Consentire la calibrazione. |
| `link_lost_ms` | `2000` | Silenzio del server prima dello stato sicuro. |
| `ack_min_heartbeats / ack_min_window_ms` | `3 / 3000` | Serie di letture dello stato richiesta prima di poter uscire dallo stato sicuro; `0 / 0` non ne richiede. |
| `safe_vacuum / safe_z_retract` | `off / 1` | Vuoto `off` o `hold`; alzare gli ugelli. |
| `open_stop / open_stop_gap_ms` | `1 / 250` | Arresto senza token e limite di frequenza. |
| `stop_input / stop_pin / stop_release_ms` | `off / -1 / 50` | Pulsante di arresto: `off` o `nc` (un filo rotto ferma), il suo pin e per quanto l'anello deve restare chiuso. |
| `token_brake_tries` | `5` | Token errati prima del blocco. |

## Sicurezza e comportamento all'arresto

- Senza ordini la pompa è spenta e le valvole chiuse.
- Nessuna richiesta con token per `link_lost_ms`: stato sicuro. Pompa spenta, valvole chiuse (un pezzo può cadere, salvo `safe_vacuum = hold`), ugelli alzati, luci spente, fino al riconoscimento. Continuare a interrogare, anche durante un ordine. Prima che `POST /api/ack` chiuda lo stato sicuro, leggere `GET /api/status` con il token circa una volta al secondo per tre secondi (`ack_min_heartbeats`, `ack_min_window_ms`); fino ad allora la risposta è `still_active`.
- Un arresto non fa cadere il pezzo e di fabbrica non richiede token.
- Un ugello guasto o in stato sicuro non scende mai; salire è consentito.
- Permesso X/Y solo con tutti gli ugelli alzati; intanto nessuno scende.
- Pulsante di arresto facoltativo (contatto NC, `stop_input = nc` e `stop_pin`, spento di fabbrica): una pressione o un filo rotto porta subito la testa nello stato sicuro, senza alcun movimento, e resta memorizzato finché l'anello non è chiuso e non si invia `POST /api/ack`. Solo simulatore: non provato su scheda.
- **Dopo ogni avvio** (accensione, riavvio, aggiornamento) di una testa con motori comandati, il nodo non sa dove sono gli ugelli: controlla che siano in alto e le rotazioni a zero, poi invia `POST /api/parked` con il token. Fino ad allora nessun ugello si muove e X e Y non sono consentiti.
- **Non è un sistema di sicurezza**: arresto di emergenza e limiti sono della macchina.

## Codici di errore

Codici di autodiagnosi (in `selfcheck_codes`; il verdetto è `ok`, `warn` o `fail`):

| Codice | Gravità | Significato |
|---|---|---|
| `HDN-S01` | warn | Nessun token. |
| `HDN-S02` | fail | Stato sicuro. |
| `HDN-M01` | fail | Un motore è in stallo; riavviare il nodo. |
| `HDN-F01` | warn | Un ugello in guasto. |
| `HDN-V01` | info | Una presa senza vuoto. |
| `HDN-C01` | info | Calibrazione consentita. |

| Codice | Significato |
|---|---|
| `HEAD-V01` | Vuoto non raggiunto (allarme, non guasto). |
| `HEAD-V02` | Pezzo tenuto perso; guasto. |
| `HEAD-V03` | Pezzo non rilasciato: il vuoto non è caduto; guasto. |
| `HEAD-S01` | Il sensore legge l'impossibile; guasto. |
| `HEAD-S02` | Sensore bloccato; guasto. |
| `HEAD-P01` | Pompa troppo a lungo; guasto. |
| `HEAD-L01` | Testa in stato sicuro. |
| `HEAD-E01` | Pulsante di arresto premuto o anello aperto (memorizzato). |
| `HEAD-T01` | Controllo iniziale: sensore a riposo errato. |
| `HEAD-T02` | Controllo iniziale: vuoto insufficiente. |
| `HEAD-T03` | Controllo iniziale: vuoto resta dopo la chiusura. |
| `HEAD-T04` | Controllo iniziale: c'è un pezzo tenuto. |
| `HEAD-T05` | Controllo iniziale: le luci non obbediscono. |

Rifiuti delle richieste:

| Codice | Significato |
|---|---|
| `401 unauthorized` | Token mancante o errato. |
| `429 too_many_attempts / too_many_requests` | Bloccato dopo token errati, o arresti troppo ravvicinati. |
| `safe_state` | Riconoscere prima. |
| `fault / busy` | Ugello guasto o occupato, o un ordine in attesa. |
| `not_holding / holding` | Nessun pezzo tenuto, o uno tenuto. |
| `interlock_release_high` | Abbassare prima di rilasciare. |
| `interlock_rotate_low` | Alzare per ruotare. |
| `interlock_xy_nozzle_low / interlock_xy_moving` | Un ugello è basso, o la macchina si muove. |
| `out_of_range / bad_request` | Valore fuori limiti o illeggibile. |

## Risoluzione dei problemi

| Sintomo | Cosa controllare o fare |
|---|---|
| Tutto rifiutato con 401. | Impostare un token di almeno 8 caratteri e inviarlo nell'intestazione. |
| La testa torna di continuo in stato sicuro. | Interrogare con token più spesso di `link_lost_ms`, poi `POST /api/ack`. Prima leggere `GET /api/status` con il token circa una volta al secondo per tre secondi, altrimenti la risposta è `still_active`. |
| Sempre `vacuum_not_reached`. | Dal vero controllare tenuta, tubo e soglia; nel simulatore i guasti inseriti. |
| Un guasto non si cancella. | `still_active`: il sensore legge ancora male. |
| Un'impostazione non ha effetto. | Fuori intervallo o in conflitto; il gruppo è tornato ai predefiniti. |
| Calibrazione `disabled` o `not_analog`. | Abilitarla; un vacuostato non ha scala. |

## Limiti

- La parte macchina del firmware è spenta finché non la si accende e non ha mai girato su una scheda (senza azzeramento, rastrelliera, cambiatore né controllo all'avvio).
- Vuoto, rumore e ritardi simulati sono inventati; nulla è tarato.
- Il plugin del server non usa ancora il nodo; qui non c'è telecamera.
- HTTP in chiaro: solo rete di officina.

## Non provato su hardware

Nulla. Le prove al banco H-01 - H-16 di HARDWARE.md dicono cosa eseguire sulla prima testa reale.
