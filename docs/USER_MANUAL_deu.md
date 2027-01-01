# EH3D-NODE-PNP-HEAD: Benutzerhandbuch

[English](USER_MANUAL.md) · [Español](USER_MANUAL_spa.md) · **Deutsch** · [Français](USER_MANUAL_fra.md) · [Italiano](USER_MANUAL_ita.md) · [日本語](USER_MANUAL_jpn.md) · [中文](USER_MANUAL_zho.md) · [Português](USER_MANUAL_por.md)

**[Anleitung zum Verdrahten und Flashen](WIRING_AND_FLASHING_deu.md)**

Die Logik eines Knotens für den Kopf einer Bestückungsmaschine: Vakuumpumpe und ein Ventil je Düse (1 bis 6), Drucksensor oder Vakuumschalter, Blasstoß, Z und Drehung jeder Düse, zwei Lichter und Verriegelungen. Das Bestückprogramm plant; dieser Knoten würde ausführen und Unsicheres ablehnen.

Stand: **der Maschinenteil lief nur im Simulator. Die Firmware enthält Panel, Netzwerk, signierte Aktualisierung und den Maschinenteil, der bis zum Einschalten aus ist; sie lief nie auf einer Platine, und nichts war an Pumpe, Ventil, Sensor oder Motor angeschlossen.**

## Verdrahtung

**Der Code legt keine Verdrahtung fest.** Pinnummern sind Einstellungen, ab Werk keine; der Maschinenteil steuert sie nur an, wenn er eingeschaltet ist. Die Teile unten sind vorläufig und ungeprüft.

| Teil | Bedeutung |
|---|---|
| Steuerung | Ein ESP32-S3-Modul ist vorgesehen. |
| Pumpe und Ventile | Kleine Membranpumpe, je Düse Magnetventil mit Treiber, ein Blasventil. |
| Vakuumerfassung | Je Düse: Drucksensor (analog) oder Vakuumschalter (digital). |
| Z und Drehung | Ein Motor je Achse und Düse; Modell offen. |
| Lichter | PWM-LEDs für die Kameras nach oben und unten. |
| Aktoren | `actuator_1_pin` bis `actuator_4_pin`, alle `-1`. |
| Leitung Düsen oben | `xy_clear_pin = -1`, `xy_clear_active_high = 1`. |

## Erste Einrichtung

Die Firmware wird mit `esptool` auf die Platine geschrieben, wie die [Verdrahtungs- und Flash-Anleitung](WIRING_AND_FLASHING_deu.md) beschreibt; auf keiner Platine erprobt. Danach wird der Maschinenteil in der Oberfläche (Seite System) mit eigenem Token und eigenen Pins eingeschaltet und antwortet auf Port `8080`. Die Logik läuft auch mit ihrem Simulator auf einem Rechner mit C++17-Compiler und CMake ab 3.16:

```text
cmake -S tests -B build/host
cmake --build build/host
ctest --test-dir build/host --output-on-failure
```

1. `head.cfg.example` nach `head.cfg` kopieren und anpassen.
2. `token` setzen (8 bis 64 Zeichen). Ohne Token wird jeder bewegende oder ändernde Befehl abgelehnt.
3. `nozzles` und die Sensorart je Düse setzen.
4. Analogsensoren nur mit `calibration_enabled = 1` kalibrieren: Nullpunkt an Luft, dann bekanntes Vakuum. Jede Düse behält ihre Kalibrierung auch über einen Neustart, bis `pressure_zero` oder `pressure_scale` in den Einstellungen geändert wird.

## Web-Oberfläche

Die Firmware des Maschinenteils hat eine Verwaltungsoberfläche (FIRMWARE.md), nur auf einem Rechner erprobt. Bei einem Kopf mit angetriebenen Motoren hat die Übersichtsseite die Karte **Geparkte Düsen**: nach jedem Start den Kopf prüfen, das Kästchen ankreuzen und **Düsen geparkt** drücken (nur Administratoren). Nach einem physischen Stopp wird dies abgelehnt, bis der Stopp quittiert ist (`POST /api/ack`), auch nach einem Neustart. Es wirkt wie `POST /api/parked`. Neustart, Werksreset und Firmware-Update der Oberfläche werden abgelehnt, solange der Kopf ein Teil hält, sich bewegt oder die Pumpe läuft, außer **auch wenn der Kopf beschäftigt ist** ist angekreuzt.

Ein Administrator kann auf der Seite System alle Einstellungen in eine Datei exportieren, nachdem er das Passwort erneut eingegeben hat (`POST /api/v1/config/export`), und die Datei auf einer anderen Platine laden: Die Werte werden auf der Seite Netzwerk und in der Maschinenkarte vorgeschlagen, und gespeichert wird erst mit **Speichern** dort. Die Datei enthält Passwörter und das Token.

## Schnittstellen

Diese Anfragen beantwortet der Maschinenteil der Firmware auf Port `8080` (ebenso der Simulator); noch kein Serverprogramm wurde damit erprobt. Eine JSON-Zeile je Antwort; Token als `Authorization: Bearer`. CONTRACT.md führt alle Felder auf.

| Anfrage | Bedeutung |
|---|---|
| `GET /api/status` | Kopf und alle Düsen (ohne Token). |
| `GET /api/nozzle?n=N` | Eine Düse. |
| `POST /api/nozzle/pick?n=N` | Ventil öffnen, `held` oder `vacuum_not_reached` melden. |
| `POST /api/nozzle/place?n=N` | Mit Blasstoß ablegen, nur tief genug. |
| `POST /api/nozzle/blow?n=N` | Nur Blasstoß; nicht beim Halten. |
| `POST /api/z?n=N&mm=H` | Auf Höhe H fahren. |
| `POST /api/rotate?n=N&deg=D` | Auf Winkel D drehen, nur hoch genug. |
| `POST /api/light?up=P&down=Q` | Lichter in Prozent. |
| `POST /api/stop` | Jede Bewegung stoppen und die Aktoren ausschalten; Vakuum bleibt. |
| `POST /api/ack[?n=N]` | Düsenfehler löschen, ohne `n` den sicheren Zustand. |
| `POST /api/vacuum/calibrate?n=N&kind=zero\|scale[&kpa=K]` | Nullpunkt oder Steigung eines Analogsensors. |
| `POST /api/xy?moving=1\|0` | Maschine bittet um X/Y-Fahrt oder meldet Stillstand. |
| `GET\|POST /api/actuator?id=I[&percent=P]` | Ein allgemeiner Aktor. |
| `GET /api/dispenser, POST /api/dispenser/pulse\|prime\|stop` | Pastendosierer-Profil (Simulator). |
| `POST /api/selftest` | Die Selbstprüfung des Kopfes: sie öffnet jedes Ventil. |

## Einstellungen

In `head.cfg`; Werte außerhalb des Bereichs oder unbekannte Schlüssel werden gemeldet, die Vorgabe bleibt.

| Schlüssel | Vorgabe | Bedeutung |
|---|---|---|
| `token` | — | Zugriffstoken. |
| `port` | `80` | HTTP-Port. |
| `nozzles` | `2` | 1 bis 6. |
| `z_min_mm / z_max_mm / z_safe_mm` | `0 / 40 / 35` | Weg und sichere Höhe. |
| `z_speed_mm_s / rot_speed_deg_s` | `30 / 360` | Achsgeschwindigkeiten. |
| `rot_min_deg / rot_max_deg` | `-180 / 180` | Drehgrenzen. |
| `rotate_min_z_mm / release_max_z_mm` | `10 / 5` | Mindesthöhe zum Drehen; Höchsthöhe zum Ablegen. |
| `vacuum_target_kpa / vacuum_hold_min_kpa` | `50 / 35` | Vakuum zum Halten; unter dem zweiten ist das Teil verloren. |
| `vacuum_settle_ms / vacuum_loss_ms / blow_ms` | `600 / 100 / 80` | Aufbauzeit, Verlustzeit, Blasstoß. |
| `release_check_ms` | `500` | Nach dem Ablegen die längste Zeit, bis das Vakuum fallen muss; sonst hat die Düse `HEAD-V03`. |
| `pump_max_run_s` | `600` | Längster Pumpenlauf, s. |
| `nozzle_1_sensor .. nozzle_6_sensor` | `analog` | `analog` oder `digital`. |
| `pressure_zero / pressure_scale` | `0 / 0.1` | kPa = (Rohwert - Null) x Faktor. Ein Faktor unter 0 ist für ein Signal, das mit dem Vakuum fällt. |
| `calibration_enabled` | `0` | Kalibrierung erlauben. |
| `link_lost_ms` | `2000` | Stille des Servers bis zum sicheren Zustand. |
| `ack_min_heartbeats / ack_min_window_ms` | `3 / 3000` | Folge von Statusabfragen, die vor dem Aufheben des sicheren Zustands nötig ist; `0 / 0` verlangt keine. |
| `safe_vacuum / safe_z_retract` | `off / 1` | Vakuum `off` oder `hold`; Düsen heben. |
| `open_stop / open_stop_gap_ms` | `1 / 250` | Stopp ohne Token und seine Ratengrenze. |
| `stop_input / stop_pin / stop_release_ms` | `off / -1 / 50` | Stopptaster: `off` oder `nc` (Kabelbruch stoppt), sein Pin und wie lange der Kreis geschlossen bleiben muss. |
| `token_brake_tries` | `5` | Falsche Tokens bis zur Sperre. |

## Sicherheit und Stoppverhalten

- Ohne Befehl ist die Pumpe aus und die Ventile zu.
- Keine Token-Anfrage für `link_lost_ms`: sicherer Zustand. Pumpe aus, Ventile zu (ein Teil kann fallen, außer `safe_vacuum = hold`), Düsen oben, Licht aus, bis quittiert. Weiter abfragen, auch während ein Befehl läuft. Bevor `POST /api/ack` den sicheren Zustand aufhebt, etwa drei Sekunden lang einmal pro Sekunde `GET /api/status` mit Token abfragen (`ack_min_heartbeats`, `ack_min_window_ms`); bis dahin lautet die Antwort `still_active`.
- Ein Stopp lässt kein Teil fallen und braucht ab Werk kein Token.
- Eine Düse mit Fehler oder im sicheren Zustand wird nie gesenkt; Heben ist erlaubt.
- X/Y-Erlaubnis nur mit allen Düsen oben; währenddessen wird keine gesenkt.
- Optionaler Stopptaster (Öffner, `stop_input = nc` und `stop_pin`, ab Werk aus): Drücken oder Kabelbruch versetzt den Kopf sofort und ohne jede Bewegung in den sicheren Zustand, verriegelt, bis der Kreis geschlossen ist und `POST /api/ack` gesendet wird. Nur im Simulator: nicht auf einer Platine erprobt.
- **Nach jedem Start** (Einschalten, Neustart, Aktualisierung) eines Kopfes mit angetriebenen Motoren weiß der Knoten nicht, wo die Düsen sind: prüfen, dass sie oben und die Drehungen auf null sind, dann `POST /api/parked` mit dem Token senden. Bis dahin bewegt sich keine Düse, und X und Y sind nicht erlaubt.
- **Kein Sicherheitssystem**: Not-Halt und Grenzen gehören zur Maschine.

## Fehlercodes

Codes der Selbstprüfung (in `selfcheck_codes`; das Urteil ist `ok`, `warn` oder `fail`):

| Code | Schwere | Bedeutung |
|---|---|---|
| `HDN-S01` | warn | Kein Token. |
| `HDN-S02` | fail | Sicherer Zustand. |
| `HDN-M01` | fail | Ein Motor blockiert; Knoten neu starten. |
| `HDN-F01` | warn | Eine Düse hat einen Fehler. |
| `HDN-V01` | info | Aufnahme ohne Vakuum. |
| `HDN-C01` | info | Kalibrierung erlaubt. |

| Code | Bedeutung |
|---|---|
| `HEAD-V01` | Vakuum nicht erreicht (Alarm, kein Fehler). |
| `HEAD-V02` | Gehaltenes Teil verloren; Fehler. |
| `HEAD-V03` | Teil nicht abgelegt: das Vakuum fiel nicht; Fehler. |
| `HEAD-S01` | Sensor liest Unmögliches; Fehler. |
| `HEAD-S02` | Sensor eingefroren; Fehler. |
| `HEAD-P01` | Pumpe lief zu lang; Fehler. |
| `HEAD-L01` | Kopf im sicheren Zustand. |
| `HEAD-E01` | Stopptaster gedrückt oder Kreis offen (verriegelt). |
| `HEAD-T01` | Startprüfung: Ruhewert falsch. |
| `HEAD-T02` | Startprüfung: zu wenig Vakuum. |
| `HEAD-T03` | Startprüfung: Vakuum bleibt nach Schließen. |
| `HEAD-T04` | Startprüfung: Teil wird gehalten. |
| `HEAD-T05` | Startprüfung: Lichter folgen nicht. |

Ablehnungen der Anfragen:

| Code | Bedeutung |
|---|---|
| `401 unauthorized` | Token fehlt oder ist falsch. |
| `429 too_many_attempts / too_many_requests` | Nach falschen Tokens gesperrt oder Stopps zu dicht. |
| `safe_state` | Zuerst quittieren. |
| `fault / busy` | Düse fehlerhaft oder beschäftigt, oder ein Befehl wartet. |
| `not_holding / holding` | Kein Teil gehalten, oder eines gehalten. |
| `interlock_release_high` | Düse vor dem Ablegen senken. |
| `interlock_rotate_low` | Düse zum Drehen heben. |
| `interlock_xy_nozzle_low / interlock_xy_moving` | Eine Düse ist unten, oder die Maschine fährt. |
| `out_of_range / bad_request` | Wert außerhalb der Grenzen oder unlesbar. |

## Fehlersuche

| Symptom | Was prüfen oder tun |
|---|---|
| Alles wird mit 401 abgelehnt. | Token mit mindestens 8 Zeichen setzen und im Header senden. |
| Der Kopf geht immer wieder in den sicheren Zustand. | Häufiger als `link_lost_ms` mit Token anfragen, dann `POST /api/ack`. Vorher etwa drei Sekunden lang einmal pro Sekunde `GET /api/status` mit Token abfragen, sonst lautet die Antwort `still_active`. |
| Immer `vacuum_not_reached`. | Real: Dichtung, Schlauch, Zielwert prüfen; im Simulator die eingespielten Fehler. |
| Fehler lässt sich nicht löschen. | `still_active`: der Sensor liest noch falsch. |
| Einstellung wirkt nicht. | Außerhalb des Bereichs oder im Widerspruch; die Gruppe fiel auf die Vorgaben zurück. |
| Kalibrierung meldet `disabled` oder `not_analog`. | Freigeben; ein Schalter hat keine Skala. |

## Grenzen

- Der Maschinenteil der Firmware ist bis zum Einschalten aus und lief nie auf einer Platine (ohne Referenzfahrt, Magazin, Wechsler und Prüfung beim Start).
- Simuliertes Vakuum, Rauschen und Verzögerungen sind erfunden; nichts ist abgestimmt.
- Das Server-Plugin nutzt den Knoten noch nicht; keine Kamera hier.
- Unverschlüsseltes HTTP: nur Werkstattnetz.

## Nicht an Hardware erprobt

Nichts. Die Werkbanktests H-01 bis H-16 in HARDWARE.md nennen, was am ersten echten Kopf zu prüfen ist.
