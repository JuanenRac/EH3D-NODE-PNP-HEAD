# EH3D-NODE-PNP-HEAD: guida al cablaggio e alla programmazione

[English](WIRING_AND_FLASHING.md) · [Español](WIRING_AND_FLASHING_spa.md) · [Deutsch](WIRING_AND_FLASHING_deu.md) · [Français](WIRING_AND_FLASHING_fra.md) · **Italiano** · [日本語](WIRING_AND_FLASHING_jpn.md) · [中文](WIRING_AND_FLASHING_zho.md) · [Português](WIRING_AND_FLASHING_por.md)

[Manuale utente](USER_MANUAL_ita.md)

> **Nulla di quanto descritto qui è stato provato su una scheda, un modulo o una macchina.** Tutto viene dal codice sorgente, dalle sue impostazioni e dai file pubblicati. Verificare ogni pin con lo schema della scheda e con un multimetro, togliere l'utensile e tenere una mano sull'interruttore generale. Niente di questo è un sistema di sicurezza.

*Traduzione non rivista da un madrelingua; fa fede la pagina inglese.*

La logica del nodo per la testa di una pick and place.

## 1. Cosa serve

- Un computer con compilatore C++17 e CMake 3.16 o successivo. Nessun hardware.

## 2. Scheda e alimentazione

**Il firmware di questo nodo contiene pannello, rete, configurazione Wi-Fi via USB, aggiornamento firmato e la parte macchina ([FIRMWARE.md](FIRMWARE.md)). La parte macchina è spenta finché non la si accende, comanda solo i pin nominati e non ha mai girato su una scheda.** La scheda è proposta (ESP32-S3-WROOM-1 N16R8, o Waveshare ESP32-S3-ETH con cavo); driver, motori, sensori e alimentatore non sono scelti.

## 3. Cablaggio: ingressi e uscite

Quanto segue è la forma preliminare dell'hardware ([HARDWARE.md](HARDWARE.md)), non uno schema di cablaggio:

| Parte | Note |
|---|---|
| Pompa a vuoto e una valvola per ugello (1-6) | ognuna richiede il suo stadio di potenza |
| Sensore di vuoto per ugello | sensore di pressione analogico o interruttore digitale |
| Z e rotazione per ugello | motori non scelti |
| Luci superiore e inferiore | driver LED PWM |

Di fabbrica le impostazioni non nominano alcun pin. I pin della parte macchina sono impostazioni proprie (vedi [FIRMWARE.md](FIRMWARE.md)); vengono comandati solo mentre la parte macchina è accesa. Al reset tutti i pin restano flottanti: i driver di pompa, valvole e motori richiedono resistenze proprie per restare spenti.

**Pin proposti, non verificati su nessuna scheda.** Sono liberi in entrambi i profili di scheda se non si usano fotocamera né scheda SD. Di fabbrica il firmware non ne configura nessuno: ciascuno è un'impostazione della parte macchina.

| Segnale | GPIO |
|---|---|
| Pompa del vuoto | 15 |
| Valvola, ugelli 1 / 2 | 16 / 17 |
| Sensore del vuoto (analogico), ugelli 1 / 2 | 1 / 2 |
| Z passo / direzione, ugello 1 | 4 / 5 |
| Z passo / direzione, ugello 2 | 6 / 7 |
| Rotazione passo / direzione, ugello 1 | 39 / 40 |
| Linea seriale dei driver (`pin_uart_tx`) | 41 |
| Segnale di stallo (`pin_motor_diag`) | 42 |
| Abilitazione dei driver motore | 8 |
| Valvola di soffio (`pin_blow_N`), ugelli 1 / 2 | 18 / 21 |
| Pulsante di arresto (`stop_pin`) | 38 |
| Ugelli alzati (`xy_clear_pin`) | 47 |

In questa tabella non resta alcun pin libero per le due luci e per la rotazione dell'ugello 2: sceglieteli in base alla scheda.

## 4. Arresto fisico

- **Pulsante di arresto facoltativo, spento di fabbrica.** `stop_input = nc` e `stop_pin = <GPIO>` (di fabbrica `off` e `-1`). Collegare un contatto normalmente chiuso (NC) tra quel pin e GND; il pin richiede un pull-up (3,3 V). Anello chiuso: il nodo lavora. Pulsante premuto, filo rotto o connettore staccato: il nodo si ferma.
- Allo scatto ogni movimento si ferma dov'è (nulla sale), le valvole si chiudono e la pompa si ferma (salvo `safe_vacuum = hold`), i soffi terminano, attuatori, dosatore e luci si spengono e l'arresto resta memorizzato. Rilasciare il pulsante non riconosce nulla: tenere chiuso l'anello per `stop_release_ms` (50) e inviare `POST /api/ack` con il token. Prima leggere `GET /api/status` con il token circa una volta al secondo per tre secondi, altrimenti la risposta è `still_active`.
- Con `stop_input = nc` e senza pin il nodo resta fermo. **Mai provato su una scheda**; il firmware legge il pin solo con la parte macchina accesa; lo ha eseguito solo il simulatore. La prova al banco è H-17 di [HARDWARE.md](HARDWARE.md).
- In una macchina reale l'arresto di emergenza hardware deve interrompere da solo motori, pompa e azionamenti.

## 5. Programmazione del firmware

Le release di questo repository dalla 0.0.9 contengono immagini del firmware. **Sono sperimentali: mai provate su una scheda.** Scaricare `eh3d-node-pnp-head-<version>-s3-eth-complete.bin` e `eh3d-node-pnp-head-<version>-s3-eth-complete.bin.sha256` dall'ultima release in una stessa cartella (`s3-wifi` per la scheda Wi-Fi).

Verificare il download in PowerShell. I due valori devono essere uguali; altrimenti non usare il file.

```powershell
(Get-FileHash .\eh3d-node-pnp-head-*-s3-eth-complete.bin -Algorithm SHA256).Hash.ToLower()
Get-Content .\eh3d-node-pnp-head-*-s3-eth-complete.bin.sha256
```

Collegare la scheda con un cavo USB dati e scrivere l'immagine all'indirizzo `0x0` (`COM5` è un esempio). Questo **sovrascrive le impostazioni e gli utenti salvati**. Il file `-app.bin` serve solo per l'aggiornamento del firmware dal pannello, quando il nodo è in funzione.

```powershell
py -m pip install esptool
py -m esptool --chip esp32s3 -p COM5 write_flash 0x0 (Get-Item .\eh3d-node-pnp-head-*-s3-eth-complete.bin).FullName
```

### Immagini senza marca della scheda e recupero via cavo

L'aggiornamento dal pannello rifiuta ogni immagine che non indica la scheda (`wrong_firmware`). Le immagini delle release portano la marca; un'immagine compilata dal sorgente prima che la marca vi restasse non ce l'ha e viene rifiutata: usa l'immagine di una release o compila il sorgente attuale. Un nodo con una compilazione precedente si aggiorna come sempre.

Per mettere via cavo qualsiasi immagine su un nodo (una vecchia, o per recuperare un nodo che non si può aggiornare via rete), collega il cavo USB ed esegui questo su quel sorgente (`s3-wifi` per la scheda Wi-Fi; `COM5` è un esempio). Il cavo non controlla la marca. Non provato su una scheda.

```powershell
idf.py -p COM5 -D "SDKCONFIG_DEFAULTS=sdkconfig.defaults;sdkconfig.board.s3-eth" flash
```

## 6. Primo avvio

Scaricare il codice sorgente della release (link «Source code (zip)» della sua pagina), estrarlo e, nella sua cartella, compilare ed eseguire la logica con il simulatore:

```powershell
cmake -S tests -B build/host
cmake --build build/host
ctest --test-dir build/host --output-on-failure
```

## 7. Come verificare

`ctest` deve riportare che tutti i test passano. Questo verifica la logica su un computer, nulla dell'hardware. Le prove al banco da fare quando ci sarà l'hardware sono in [HARDWARE.md](HARDWARE.md).

## 8. Cosa non si sa

- La scheda, tutti i pin, le tensioni, i connettori e l'alimentazione.
- I motori, sensori e driver, e quindi ogni valore che ne dipende.
