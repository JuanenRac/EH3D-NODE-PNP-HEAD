# EH3D-NODE-PNP-HEAD: manuel d'utilisation

[English](USER_MANUAL.md) · [Español](USER_MANUAL_spa.md) · [Deutsch](USER_MANUAL_deu.md) · **Français** · [Italiano](USER_MANUAL_ita.md) · [日本語](USER_MANUAL_jpn.md) · [中文](USER_MANUAL_zho.md) · [Português](USER_MANUAL_por.md)

**[Guide de câblage et de flashage](WIRING_AND_FLASHING_fra.md)**

La logique d'un nœud pour la tête d'une machine de placement : pompe à vide et une vanne par buse (1 à 6), capteur de pression ou vacuostat, souffle d'air, Z et rotation de chaque buse, deux lumières et les interverrouillages. Le programme de placement planifie ; ce nœud exécuterait et refuse ce qui n'est pas sûr.

État : **la partie machine n'a fonctionné qu'en simulateur. Le firmware contient le panneau, le réseau, la mise à jour signée et la partie machine, éteinte tant qu'elle n'est pas activée ; il n'a jamais tourné sur une carte et rien n'a été relié à une pompe, une vanne, un capteur ou un moteur.**

## Câblage

**Le code ne définit aucun câblage.** Les numéros de broche sont des réglages, aucun d'origine ; la partie machine ne les pilote que lorsqu'elle est activée. Les pièces ci-dessous sont provisoires et non vérifiées.

| Pièce | Signification |
|---|---|
| Contrôleur | Un module ESP32-S3 est prévu. |
| Pompe et vannes | Petite pompe à membrane, une électrovanne avec driver par buse, une vanne de souffle. |
| Détection du vide | Par buse : capteur de pression (analogique) ou vacuostat (numérique). |
| Z et rotation | Un moteur par axe et par buse ; modèle non choisi. |
| Lumières | LED en PWM pour les caméras vers le haut et vers le bas. |
| Actionneurs | `actuator_1_pin` à `actuator_4_pin`, tous à `-1`. |
| Ligne buses levées | `xy_clear_pin = -1`, `xy_clear_active_high = 1`. |

## Première mise en service

Le micrologiciel se flashe sur la carte avec `esptool`, comme l'indique le [guide de câblage et de flashage](WIRING_AND_FLASHING_fra.md) ; aucune carte n'a été essayée. La partie machine s'active ensuite dans le panneau (page Système) avec son propre jeton et ses broches, et répond sur le port `8080`. La logique peut aussi s'exécuter avec son simulateur, sur un ordinateur avec compilateur C++17 et CMake 3.16 ou plus :

```text
cmake -S tests -B build/host
cmake --build build/host
ctest --test-dir build/host --output-on-failure
```

1. Copier `head.cfg.example` en `head.cfg` et modifier.
2. Définir `token` (8 à 64 caractères). Sans lui tout ordre qui déplace ou modifie est refusé.
3. Fixer `nozzles` et le type de capteur de chacune.
4. Étalonner les capteurs analogiques seulement avec `calibration_enabled = 1` : zéro à l'air puis un vide connu. Chaque buse garde son étalonnage, même après un redémarrage, tant que `pressure_zero` et `pressure_scale` ne changent pas dans les réglages.

## Panneau web

Le micrologiciel de la partie machine a un panneau d'administration (FIRMWARE.md), essayé seulement sur un ordinateur. Sur une tête dont les moteurs sont pilotés, sa page Vue d'ensemble a la carte **Buses garées** : après chaque démarrage, regardez la tête, cochez la case et appuyez sur **Buses garées** (administrateurs seulement). Un arrêt physique le fait refuser jusqu'à l'acquittement de l'arrêt (`POST /api/ack`), même après un redémarrage. Cela fait la même chose que `POST /api/parked`. Le redémarrage, la réinitialisation d'usine et la mise à jour du panneau sont refusés tant que la tête tient une pièce, bouge ou fait tourner la pompe, sauf si **même si la tête est occupée** est coché.

Un administrateur peut exporter tous les réglages dans un fichier depuis la page Système, après avoir retapé le mot de passe (`POST /api/v1/config/export`), et charger ce fichier sur une autre carte : ses valeurs sont proposées dans la page Réseau et la carte de la machine, et rien n'est enregistré avant d'appuyer sur **Enregistrer** à ces endroits. Le fichier contient des mots de passe et le jeton.

## Interfaces

La partie machine du micrologiciel répond à ces requêtes sur le port `8080` (le simulateur aussi) ; aucun programme serveur n'a été essayé avec elle. Une ligne JSON par réponse ; jeton en `Authorization: Bearer`. CONTRACT.md liste tous les champs.

| Requête | Signification |
|---|---|
| `GET /api/status` | Tête et toutes les buses (sans jeton). |
| `GET /api/nozzle?n=N` | Une buse. |
| `POST /api/nozzle/pick?n=N` | Ouvre la vanne et dit `held` ou `vacuum_not_reached`. |
| `POST /api/nozzle/place?n=N` | Dépose avec un souffle, assez bas seulement. |
| `POST /api/nozzle/blow?n=N` | Souffle seul ; pas pendant la tenue. |
| `POST /api/z?n=N&mm=H` | Aller à la hauteur H. |
| `POST /api/rotate?n=N&deg=D` | Tourner à l'angle D, assez haut seulement. |
| `POST /api/light?up=P&down=Q` | Lumières en pourcent. |
| `POST /api/stop` | Arrête tout mouvement et coupe les actionneurs ; le vide reste. |
| `POST /api/ack[?n=N]` | Efface le défaut d'une buse ou, sans `n`, l'état sûr. |
| `POST /api/vacuum/calibrate?n=N&kind=zero\|scale[&kpa=K]` | Zéro ou échelle d'un capteur analogique. |
| `POST /api/xy?moving=1\|0` | La machine demande à bouger en X et Y, ou dit s'être arrêtée. |
| `GET\|POST /api/actuator?id=I[&percent=P]` | Un actionneur générique. |
| `GET /api/dispenser, POST /api/dispenser/pulse\|prime\|stop` | Profil doseur de pâte (simulateur). |
| `POST /api/selftest` | La vérification de la tête par elle-même : elle ouvre chaque vanne. |

## Réglages

Dans `head.cfg` ; une valeur hors plage ou une clé inconnue est signalée et le défaut reste.

| Clé | Défaut | Signification |
|---|---|---|
| `token` | — | Jeton d'accès. |
| `port` | `80` | Port HTTP. |
| `nozzles` | `2` | 1 à 6. |
| `z_min_mm / z_max_mm / z_safe_mm` | `0 / 40 / 35` | Course et hauteur sûre. |
| `z_speed_mm_s / rot_speed_deg_s` | `30 / 360` | Vitesses des axes. |
| `rot_min_deg / rot_max_deg` | `-180 / 180` | Limites de rotation. |
| `rotate_min_z_mm / release_max_z_mm` | `10 / 5` | Hauteur minimale pour tourner ; maximale pour déposer. |
| `vacuum_target_kpa / vacuum_hold_min_kpa` | `50 / 35` | Vide pour tenir ; sous le second la pièce est perdue. |
| `vacuum_settle_ms / vacuum_loss_ms / blow_ms` | `600 / 100 / 80` | Établissement, perte, souffle. |
| `release_check_ms` | `500` | Après une dépose, durée maximale pour que le vide tombe ; ensuite la buse porte `HEAD-V03`. |
| `pump_max_run_s` | `600` | Marche maximale de la pompe, s. |
| `nozzle_1_sensor .. nozzle_6_sensor` | `analog` | `analog` ou `digital`. |
| `pressure_zero / pressure_scale` | `0 / 0.1` | kPa = (brut - zéro) x échelle. Une échelle négative convient à un signal qui baisse avec le vide. |
| `calibration_enabled` | `0` | Autoriser l'étalonnage. |
| `link_lost_ms` | `2000` | Silence du serveur avant l'état sûr. |
| `ack_min_heartbeats / ack_min_window_ms` | `3 / 3000` | Suite de lectures de l'état exigée avant de pouvoir lever l'état sûr ; `0 / 0` n'en exige aucune. |
| `safe_vacuum / safe_z_retract` | `off / 1` | Vide `off` ou `hold` ; lever les buses. |
| `open_stop / open_stop_gap_ms` | `1 / 250` | Arrêt sans jeton et sa cadence limite. |
| `stop_input / stop_pin / stop_release_ms` | `off / -1 / 50` | Bouton d'arrêt : `off` ou `nc` (un fil coupé arrête), sa broche et la durée de boucle fermée exigée. |
| `token_brake_tries` | `5` | Mauvais jetons avant blocage. |

## Sécurité et comportement à l'arrêt

- Sans ordre, pompe coupée et vannes fermées.
- Aucune requête avec jeton pendant `link_lost_ms` : état sûr. Pompe coupée, vannes fermées (une pièce peut tomber, sauf `safe_vacuum = hold`), buses levées, lumières éteintes, jusqu'à acquittement. Continuer d'interroger, même pendant un ordre. Avant que `POST /api/ack` lève l'état sûr, lire `GET /api/status` avec le jeton environ une fois par seconde pendant trois secondes (`ack_min_heartbeats`, `ack_min_window_ms`) ; d'ici là la réponse est `still_active`.
- Un arrêt ne lâche pas la pièce et ne demande pas de jeton par défaut.
- Une buse en défaut ou en état sûr ne descend jamais ; monter reste permis.
- Permission X/Y seulement toutes buses levées ; aucune ne descend pendant ce temps.
- Bouton d'arrêt facultatif (contact NC, `stop_input = nc` et `stop_pin`, désactivé par défaut) : un appui ou un fil coupé met aussitôt la tête en état sûr, sans aucun mouvement, verrouillé jusqu'à ce que la boucle soit fermée et `POST /api/ack` envoyé. Simulateur seulement : non essayé sur une carte.
- **Après chaque démarrage** (mise sous tension, redémarrage, mise à jour) d'une tête dont les moteurs sont pilotés, le nœud ne sait pas où sont les buses : vérifiez qu'elles sont en haut et les rotations à zéro, puis envoyez `POST /api/parked` avec le jeton. Jusque-là aucune buse ne bouge et X et Y sont refusés.
- **Pas un système de sécurité** : arrêt d'urgence et limites appartiennent à la machine.

## Codes d'erreur

Codes d'auto-contrôle (dans `selfcheck_codes` ; le verdict est `ok`, `warn` ou `fail`) :

| Code | Gravité | Signification |
|---|---|---|
| `HDN-S01` | warn | Pas de jeton. |
| `HDN-S02` | fail | État sûr. |
| `HDN-M01` | fail | Un moteur a calé ; redémarrez le nœud. |
| `HDN-F01` | warn | Une buse en défaut. |
| `HDN-V01` | info | Une prise n'a pas atteint le vide. |
| `HDN-C01` | info | Étalonnage autorisé. |

| Code | Signification |
|---|---|
| `HEAD-V01` | Vide non atteint (alarme, pas de défaut). |
| `HEAD-V02` | Pièce tenue perdue ; défaut. |
| `HEAD-V03` | Pièce non relâchée : le vide n'est pas tombé ; défaut. |
| `HEAD-S01` | Le capteur lit l'impossible ; défaut. |
| `HEAD-S02` | Capteur figé ; défaut. |
| `HEAD-P01` | Pompe trop longtemps ; défaut. |
| `HEAD-L01` | Tête en état sûr. |
| `HEAD-E01` | Bouton d'arrêt enfoncé ou boucle ouverte (verrouillé). |
| `HEAD-T01` | Contrôle initial : capteur au repos faux. |
| `HEAD-T02` | Contrôle initial : vide insuffisant. |
| `HEAD-T03` | Contrôle initial : vide persistant après fermeture. |
| `HEAD-T04` | Contrôle initial : une pièce est tenue. |
| `HEAD-T05` | Contrôle initial : lumières sans réponse. |

Refus des requêtes :

| Code | Signification |
|---|---|
| `401 unauthorized` | Jeton absent ou faux. |
| `429 too_many_attempts / too_many_requests` | Bloqué après mauvais jetons, ou arrêts trop rapprochés. |
| `safe_state` | Acquitter d'abord. |
| `fault / busy` | Buse en défaut ou occupée, ou un ordre attend. |
| `not_holding / holding` | Aucune pièce tenue, ou une pièce tenue. |
| `interlock_release_high` | Descendre avant de déposer. |
| `interlock_rotate_low` | Monter pour tourner. |
| `interlock_xy_nozzle_low / interlock_xy_moving` | Une buse est basse, ou la machine bouge. |
| `out_of_range / bad_request` | Valeur hors limites ou illisible. |

## Dépannage

| Symptôme | Que vérifier ou faire |
|---|---|
| Tout est refusé en 401. | Définir un jeton d'au moins 8 caractères et l'envoyer en en-tête. |
| La tête repasse sans cesse en état sûr. | Interroger avec jeton plus souvent que `link_lost_ms`, puis `POST /api/ack`. Lisez d'abord `GET /api/status` avec le jeton environ une fois par seconde pendant trois secondes, sinon la réponse est `still_active`. |
| Toujours `vacuum_not_reached`. | En réel vérifier joint, tuyau et seuil ; en simulateur les défauts injectés. |
| Un défaut ne s'efface pas. | `still_active` : le capteur lit encore faux. |
| Un réglage sans effet. | Hors plage ou en conflit ; le groupe est revenu aux défauts. |
| Étalonnage `disabled` ou `not_analog`. | L'activer ; un vacuostat n'a pas d'échelle. |

## Limites

- La partie machine du firmware est éteinte tant qu'elle n'est pas activée et n'a jamais tourné sur une carte (sans prise d'origine, râtelier, changeur ni contrôle au démarrage).
- Vide, bruit et délais simulés sont inventés ; rien n'est réglé.
- Le module du serveur n'utilise pas encore ce nœud ; pas de caméra ici.
- HTTP en clair : réseau d'atelier seulement.

## Pas essayé sur du matériel

Rien. Les essais d'établi H-01 à H-16 de HARDWARE.md disent quoi faire sur la première tête réelle.
