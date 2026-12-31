# EH3D-NODE-PNP-HEAD: guide de câblage et de flashage

[English](WIRING_AND_FLASHING.md) · [Español](WIRING_AND_FLASHING_spa.md) · [Deutsch](WIRING_AND_FLASHING_deu.md) · **Français** · [Italiano](WIRING_AND_FLASHING_ita.md) · [日本語](WIRING_AND_FLASHING_jpn.md) · [中文](WIRING_AND_FLASHING_zho.md) · [Português](WIRING_AND_FLASHING_por.md)

[Manuel d'utilisation](USER_MANUAL_fra.md)

> **Rien de ce qui est décrit ici n'a été essayé sur une carte, un module ou une machine.** Tout vient du code source, de ses réglages et des fichiers publiés. Vérifiez chaque broche avec le schéma de votre carte et un multimètre, retirez l'outil et gardez une main sur l'interrupteur général. Rien de cela n'est un système de sécurité.

*Traduction non relue par un locuteur natif ; la page anglaise fait référence.*

La logique du nœud de la tête d'une machine de placement.

## 1. Ce qu'il faut

- Un ordinateur avec un compilateur C++17 et CMake 3.16 ou plus récent. Aucun matériel.

## 2. Carte et alimentation

**Le firmware de ce nœud contient le panneau, le réseau, la configuration Wi-Fi par USB, la mise à jour signée et la partie machine ([FIRMWARE.md](FIRMWARE.md)). La partie machine est éteinte tant qu'elle n'est pas activée, ne pilote que les broches nommées et n'a jamais tourné sur une carte.** La carte est proposée (ESP32-S3-WROOM-1 N16R8, ou Waveshare ESP32-S3-ETH avec câble) ; les pilotes, moteurs, capteurs et l'alimentation ne sont pas choisis.

## 3. Câblage : entrées et sorties

Ce qui suit est la forme préliminaire du matériel ([HARDWARE.md](HARDWARE.md)), pas un schéma de câblage :

| Élément | Remarques |
|---|---|
| Pompe à vide et une vanne par buse (1 à 6) | chacune demande son étage de puissance |
| Capteur de vide par buse | capteur de pression analogique ou contacteur numérique |
| Z et rotation par buse | moteurs non choisis |
| Éclairages haut et bas | pilotes LED PWM |

Les réglages ne nomment aucune broche d'origine. Les broches de la partie machine sont des réglages à part (voir [FIRMWARE.md](FIRMWARE.md)) ; elles ne sont pilotées que tant que la partie machine est activée. Au reset, toutes les broches flottent : les pilotes de la pompe, des vannes et des moteurs ont besoin de leurs propres résistances pour rester éteints.

**Broches proposées, vérifiées sur aucune carte.** Elles sont libres dans les deux profils de carte si ni caméra ni carte SD ne sont utilisées. D'origine, le firmware n'en configure aucune : chacune est un réglage de la partie machine.

| Signal | GPIO |
|---|---|
| Pompe à vide | 15 |
| Vanne, buses 1 / 2 | 16 / 17 |
| Capteur de vide (analogique), buses 1 / 2 | 1 / 2 |
| Z pas / sens, buse 1 | 4 / 5 |
| Z pas / sens, buse 2 | 6 / 7 |
| Rotation pas / sens, buse 1 | 39 / 40 |
| Ligne série des pilotes (`pin_uart_tx`) | 41 |
| Signal de calage (`pin_motor_diag`) | 42 |
| Activation des pilotes moteur | 8 |
| Vanne de soufflage (`pin_blow_N`), buses 1 / 2 | 18 / 21 |
| Bouton d'arrêt (`stop_pin`) | 38 |
| Buses relevées (`xy_clear_pin`) | 47 |

Ce tableau ne laisse aucune broche libre pour les deux éclairages ni pour la rotation de la buse 2 : choisissez-les selon votre carte.

## 4. Arrêt physique

- **Bouton d'arrêt facultatif, désactivé par défaut.** `stop_input = nc` et `stop_pin = <GPIO>` (`off` et `-1` d'origine). Câblez un contact normalement fermé (NC) entre cette broche et GND ; la broche demande un pull-up (3,3 V). Boucle fermée : le nœud travaille. Bouton enfoncé, fil coupé ou connecteur débranché : le nœud s'arrête.
- Au déclenchement, tout mouvement s'arrête sur place (rien ne remonte non plus), les vannes se ferment et la pompe s'arrête (sauf `safe_vacuum = hold`), les souffles cessent, actionneurs, doseur et lumières s'éteignent, et l'arrêt reste verrouillé. Relâcher le bouton n'acquitte rien : laissez la boucle fermée pendant `stop_release_ms` (50) puis envoyez `POST /api/ack` avec le jeton. Lisez d'abord `GET /api/status` avec le jeton environ une fois par seconde pendant trois secondes, sinon la réponse est `still_active`.
- Avec `stop_input = nc` et sans broche, le nœud reste arrêté. **Jamais essayé sur une carte** ; le firmware ne lit la broche que la partie machine activée ; seul le simulateur l'a exécuté. L'essai sur banc est H-17 de [HARDWARE.md](HARDWARE.md).
- Sur une machine réelle, l'arrêt d'urgence matériel doit couper moteurs, pompe et variateurs par lui-même.

## 5. Flashage

Les releases de ce dépôt à partir de la 0.0.9 contiennent des images du firmware. **Elles sont expérimentales : jamais essayées sur une carte.** Téléchargez `eh3d-node-pnp-head-<version>-s3-eth-complete.bin` et `eh3d-node-pnp-head-<version>-s3-eth-complete.bin.sha256` depuis la dernière release dans un même dossier (`s3-wifi` pour la carte Wi-Fi).

Vérifiez le téléchargement dans PowerShell. Les deux valeurs doivent être égales ; sinon, n'utilisez pas le fichier.

```powershell
(Get-FileHash .\eh3d-node-pnp-head-*-s3-eth-complete.bin -Algorithm SHA256).Hash.ToLower()
Get-Content .\eh3d-node-pnp-head-*-s3-eth-complete.bin.sha256
```

Branchez la carte avec un câble USB de données et écrivez l'image à l'adresse `0x0` (`COM5` est un exemple). Cela **écrase les réglages et les utilisateurs enregistrés**. Le fichier `-app.bin` ne sert qu'à la mise à jour du firmware depuis le panneau, une fois le nœud en marche.

```powershell
py -m pip install esptool
py -m esptool --chip esp32s3 -p COM5 write_flash 0x0 (Get-Item .\eh3d-node-pnp-head-*-s3-eth-complete.bin).FullName
```

### Images sans marque de carte et récupération par câble

La mise à jour depuis le panneau refuse toute image qui n'indique pas sa carte (`wrong_firmware`). Les images des releases portent la marque ; une image compilée à partir des sources avant que la marque y soit conservée n'en a pas et est refusée : utilisez l'image d'une release ou compilez les sources actuelles. Un nœud avec une compilation plus ancienne se met à jour comme d'habitude.

Pour mettre n'importe quelle image sur un nœud par câble (une ancienne, ou pour récupérer un nœud qui ne peut pas être mis à jour par le réseau), branchez le câble USB et lancez ceci sur ces sources (`s3-wifi` pour la carte Wi-Fi ; `COM5` est un exemple). Le câble ne vérifie pas la marque. Non essayé sur une carte.

```powershell
idf.py -p COM5 -D "SDKCONFIG_DEFAULTS=sdkconfig.defaults;sdkconfig.board.s3-eth" flash
```

## 6. Premier démarrage

Téléchargez le code source de la release (lien « Source code (zip) » de sa page), décompressez-le et, dans son dossier, compilez et exécutez la logique contre le simulateur :

```powershell
cmake -S tests -B build/host
cmake --build build/host
ctest --test-dir build/host --output-on-failure
```

## 7. Comment vérifier

`ctest` doit indiquer que tous les tests réussissent. Cela vérifie la logique sur un ordinateur, rien du matériel. Les essais au banc à faire quand le matériel existera sont dans [HARDWARE.md](HARDWARE.md).

## 8. Ce qui n'est pas connu

- La carte, toutes les broches, les tensions, les connecteurs et l'alimentation.
- Les moteurs, capteurs et pilotes, et donc toute valeur qui en dépend.
