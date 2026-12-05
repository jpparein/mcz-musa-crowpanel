# 4. Capturer les trames de votre télécommande

[![🇬🇧 English](https://img.shields.io/badge/%F0%9F%87%AC%F0%9F%87%A7%20English-2456A6?style=for-the-badge)](04-capturer-les-trames.en.md) [![🇫🇷 Français](https://img.shields.io/badge/%F0%9F%87%AB%F0%9F%87%B7%20Fran%C3%A7ais-41644A?style=for-the-badge)](04-capturer-les-trames.md)

But : enregistrer ce que **votre** télécommande envoie, trouver son **adresse** et collecter de quoi vérifier les règles de calcul des trames.

On utilise pour cela `firmware/capture_trames`. Ce programme **n'émet jamais rien** : il écoute et affiche.

> Pour la théorie (pourquoi 434,5 MHz, OOK, biphase mark, blocs de 12 bits…), lisez en parallèle [PROTOCOLE.md](PROTOCOLE.md) §1 à §3. Ici on pratique.

| Télécommande MAX LCD | Écran allumé | Rétroéclairage |
|---|---|---|
| <img src="photos/telecommande/telecommande-mcz-max-lcd.jpg" width="200" alt="MAX LCD"> | <img src="photos/telecommande/telecommande-mcz-allumee.jpg" width="200" alt="Écran allumé"> | <img src="photos/telecommande/telecommande-mcz-retroeclairage.jpg" width="200" alt="Rétroéclairage"> |

## 1. Envoyer le programme d'écoute

```powershell
cd firmware\capture_trames
arduino-cli compile --fqbn "esp32:esp32:esp32s3:PSRAM=opi,FlashSize=16M,PartitionScheme=huge_app,FlashMode=qio120,UploadSpeed=115200" --build-path C:\ard\build_capture .
arduino-cli upload -p COM6 --fqbn "esp32:esp32:esp32s3:PSRAM=opi,FlashSize=16M,PartitionScheme=huge_app,FlashMode=qio120,UploadSpeed=115200" --input-dir C:\ard\build_capture
arduino-cli monitor -p COM6 -c baudrate=115200
```

(Le programme inclut `../interface_v2/mcz_decode.h` : ne déplacez pas les dossiers l'un par rapport à l'autre.)

L'écran de la carte reste noir (ce programme n'utilise pas l'écran). Dans le moniteur, vous devez voir :

```
=== Capture des trames MCZ : ecoute seule, aucune emission ===
CC1101 : partnum 0x00, version 0x14 -> OK
Ecoute a 434.50 MHz, seuil -70 dBm. Appuyez sur une touche de la telecommande.
```

Si vous lisez `PAS DE REPONSE : verifiez le cablage` : le CC1101 ne répond pas. Revoyez le [câblage](02-cablage.md) (S1 S0 sur `0 1`, VCC sur le trou 5 de J9, CSN sur J11 trou 6, MISO/MOSI pas inversés) et **redémarrez** la carte.

## 2. Trouver la fréquence (si vous ne la connaissez pas)

La notice des télécommandes MAX LCD indique **434,5 MHz** (et non 433,92 comme beaucoup d'appareils). Vérifiez-le quand même :

1. Placez la télécommande à 20-50 cm de l'antenne.
2. Dans le moniteur, tapez `SCAN` puis Entrée.
3. **Appuyez en boucle** sur une touche de la télécommande (flamme + puis −, par exemple) pendant les 25 secondes du balayage. La carte écoute 600 ms à chaque pas de 50 kHz entre 433,00 et 435,00 MHz.
4. À la fin elle affiche la meilleure fréquence :

```
434.45 MHz : -88 dBm
434.50 MHz : -41 dBm <<<
434.55 MHz : -85 dBm
Meilleure frequence : 434.50 MHz (-41 dBm). ...
```

Si la meilleure fréquence est différente, fixez-la avec `F` suivi de la valeur (par exemple `F433.92`) puis recompilez en changeant `freq_mhz` au début du programme. La **modulation** est du OOK (« tout ou rien », registre `MDMCFG2 = 0x30`) : avec du 2-FSK, on ne voit que du bruit.

## 3. Enregistrer la télécommande

Fermez le moniteur et lancez l'enregistreur (il note l'heure devant chaque ligne, c'est ce que lisent les scripts d'analyse) :

```powershell
pip install pyserial
python outils\journaliser.py COM6 analyse\journal.txt
```

Appuyez sur une touche de la télécommande. Chaque appui donne un bloc comme celui-ci :

```
================ CAPTURE ================
Nombre de changements : 630
Duree totale (ms)     : 410
--- Histogramme (duree en us : nombre) ---
420-439 : 299
840-859 : 120
1240-1259 : 12
--- Premieres impulsions (H=haut, B=bas, en us) ---
B421 H1258 B853 H843 B826 H427 B424 H840 B841 H859 B825 H808 B844 H830 B812 ...
--- Decodage : trame valide ---
bloc 1 : 000100000000   <- adresse (identique a chaque appui)
bloc 2 : 100010000100   <- adresse (identique a chaque appui)
bloc 3 : 011111001010   <- adresse (identique a chaque appui)
bloc 4 : 101100100010
...
ADRESSE A COPIER DANS mcz_decode.h :
  MCZ_M1 = "000100000000"
  ...
etat lu : mode=MAN flamme=2 ventilo1=4 ventilo2=0 ventilo3=1 (trame complete)
```

(Les valeurs ci-dessus sont celles de ma télécommande ; les vôtres seront différentes pour l'adresse.)

**Ce que vous devez retrouver** si votre télécommande est de la même famille :

| Observation | Valeur attendue |
|---|---|
| Histogramme des durées | trois groupes : environ **422**, **843** et **1265 µs** (1, 2 et 3 « unités ») |
| Nombre de changements | environ 630 pour un appui |
| Durée totale | environ 410 ms |
| Blocs | 7 blocs de 12 bits ; les 3 premiers **identiques à chaque appui** |
| Décodage | « trame valide » |

Si le décodage dit « aucune trame valide » : rapprochez-vous, éloignez les fils de l'antenne, vérifiez qu'aucun fil ne bouge. Un appui court sur une touche envoie 5 répétitions de la trame ; la télécommande envoie ses réglages environ **7 secondes après le dernier appui** (plusieurs appuis rapides = une seule émission).

### Réglages du déclenchement

Le seuil est de −70 dBm par défaut : il entend la télécommande à quelques mètres. Si la carte se déclenche toute seule sur du bruit, baissez la sensibilité (`S-60`) ; si elle n'entend rien, augmentez-la (`S-80`). Un fil mal fixé ou une mauvaise broche donne un bruit permanent.

## 4. Quoi capturer : le tableau à remplir

Le principe : **un seul réglage à la fois**. Pour chaque capture, notez ce qu'affiche l'écran de la télécommande. Une trentaine de captures suffisent.

Recopiez ce tableau dans un fichier et remplissez-le au fur et à mesure (la ligne « n° » correspond au numéro de capture dans `journal.txt`) :

| n° | Mode | Flamme | V1 | V2 | V3 | Ce que j'ai fait |
|---|---|---|---|---|---|---|
| 0 | MAN | 3 | 1 | 1 | 1 | état de départ |
| 1 | MAN | 4 | 1 | 1 | 1 | flamme + |
| … | | | | | | |

À capturer au minimum :

1. **Flamme** : 1, 2, 3, 4, 5 (en MAN, autres réglages inchangés).
2. **Chaque ventilateur** de 0 à 5 puis AUTO (V1, V2, V3 séparément).
3. **Les modes** : MAN, AUTO, ECO, et l'**arrêt** du poêle (puis la marche).
4. **NO AIR** (la lune) : activation, puis les 5 minutes plus tard (une trame silencieuse coupe les ventilateurs), puis la sortie.
5. Une trame d'**envoi automatique du thermostat** en mode AUTO (attendre qu'elle monte ou descende d'un cran : drapeau d'action à 0).

Entre deux captures, laissez passer les 7 secondes de la télécommande. Gardez le `journal.txt` : il est précieux, et c'est lui qu'on utilise au chapitre suivant.

Un exemple de capture complète, la mienne : [captures/journal_captures_brutes.txt](captures/journal_captures_brutes.txt).

Suite : [5. Décoder et vérifier](05-decoder-et-verifier.md)
