# 3. Installer les outils et compiler

[![🇬🇧 English](https://img.shields.io/badge/%F0%9F%87%AC%F0%9F%87%A7%20English-2456A6?style=for-the-badge)](03-outils-et-compilation.en.md) [![🇫🇷 Français](https://img.shields.io/badge/%F0%9F%87%AB%F0%9F%87%B7%20Fran%C3%A7ais-41644A?style=for-the-badge)](03-outils-et-compilation.md)

Tout est en **ligne de commande** avec Arduino CLI : c'est reproductible et ça évite les mauvaises surprises de versions. (Testé sous Windows 11. Sous Linux ou macOS, les commandes sont les mêmes, seuls les chemins changent.)

> **Versions imposées** : ne mettez pas à jour ces trois éléments sans raison. Ce sont celles avec lesquelles tout a été validé.
> - noyau **esp32 : 3.0.7** (et pas 3.3.x : c'est celui de la première version)
> - **LVGL 8.3.11** (la 9.x change toute l'interface de programmation)
> - **LovyanGFX 1.3.0**

## 1. Arduino CLI

Téléchargez-le sur <https://arduino.github.io/arduino-cli/> (ou utilisez celui qui accompagne l'IDE Arduino : `...\Arduino IDE\resources\app\lib\backend\resources\arduino-cli.exe`). Dans la suite, on l'appelle `arduino-cli`.

## 2. Un dossier de travail court

Sous Windows, les chemins trop longs font échouer la compilation. Créez un dossier **court**, par exemple `C:\ard`, et dites à Arduino CLI de s'y installer. En PowerShell :

```powershell
$env:ARDUINO_DIRECTORIES_DATA = "C:\ard\data"
$env:ARDUINO_DIRECTORIES_DOWNLOADS = "C:\ard\dl"
$env:ARDUINO_BOARD_MANAGER_ADDITIONAL_URLS = "https://espressif.github.io/arduino-esp32/package_esp32_index.json"
```

(à retaper à chaque nouvelle fenêtre PowerShell, ou à mettre dans votre profil.) Évitez aussi les dossiers sur un lecteur réseau : la compilation y est lente et peut échouer.

## 3. Le noyau ESP32 et les bibliothèques

```powershell
arduino-cli core update-index
arduino-cli core install esp32:esp32@3.0.7
arduino-cli lib install "lvgl@8.3.11" "LovyanGFX@1.3.0"
```

Les bibliothèques vont dans `Documents\Arduino\libraries`. Copiez-y ensuite **à côté du dossier `lvgl`** (pas dedans) le fichier de réglages du dépôt :

```powershell
Copy-Item firmware\lv_conf.h "$HOME\Documents\Arduino\libraries\lv_conf.h"
```

## 4. Le réglage qui supprime le scintillement (important)

Avec les réglages standard d'Arduino, l'écran de la CrowPanel **scintille**. La cause : la mémoire PSRAM est cadencée à **80 MHz**, trop lente pour l'écran. Elecrow publie des bibliothèques précompilées à **120 MHz**. Il faut les copier par-dessus celles du noyau :

1. Téléchargez le dépôt Elecrow (bouton *Code → Download ZIP*) :
   <https://github.com/Elecrow-RD/CrowPanel-Advance-7-HMI-ESP32-S3-AI-Powered-IPS-Touch-Screen-800x480>
2. Dans le zip, ouvrez `ESP32S3_120M\esp32s3\`. Vous y trouvez les deux dossiers utiles : **`qio_opi`** et **`opi_opi`**.
3. Allez dans le dossier du noyau installé :
   `C:\ard\data\packages\esp32\tools\esp32-arduino-libs\idf-release_v5.1-632e0c2a\esp32s3\`
4. **Faites une copie de sauvegarde** des deux dossiers `qio_opi` et `opi_opi` qui s'y trouvent, puis **remplacez-les** par ceux d'Elecrow.

À refaire si vous réinstallez ou changez de version du noyau. Dans la suite, l'option `FlashMode=qio120` de la commande de compilation est ce qui active ce réglage.

## 5. La commande de compilation

Les réglages de la carte sont regroupés dans le « FQBN » :

```
esp32:esp32:esp32s3:PSRAM=opi,FlashSize=16M,PartitionScheme=custom,FlashMode=qio120,UploadSpeed=115200
```

- `PSRAM=opi` : la PSRAM de la carte (8 Mo) ; `FlashSize=16M` ; `FlashMode=qio120` : flash et PSRAM à 120 MHz ;
- `PartitionScheme=custom` : le firmware utilise le découpage du fichier `firmware/interface_v2/partitions.csv` (deux cases de 3 Mo pour les mises à jour par Wi-Fi, 9,6 Mo de données). Pour les petits programmes d'essai qui n'ont pas de `partitions.csv`, utilisez `PartitionScheme=huge_app`.

Pour le firmware complet (depuis le dossier `firmware\interface_v2`, après avoir créé `secrets.h`, voir le chapitre 6) :

```powershell
arduino-cli compile --fqbn "esp32:esp32:esp32s3:PSRAM=opi,FlashSize=16M,PartitionScheme=custom,FlashMode=qio120,UploadSpeed=115200" `
  --build-property "compiler.cpp.extra_flags=-MMD -c -DCONFIG_NETWORK_PROV_NETWORK_TYPE_WIFI=1 -DCONFIG_LWIP_HOOK_IP6_INPUT_CUSTOM=1" `
  --build-path C:\ard\build .
```

Les deux `-D...` sont les options que j'utilise pour le Wi-Fi/IPv6 du noyau 3.0.7 ; gardez-les telles quelles. Résultat attendu (environ 1,7 Mo, soit 9 % de la flash) :

```
Le croquis utilise 1670861 octets (9%) de l'espace de stockage de programmes.
```

La première compilation dure plusieurs minutes (LVGL est gros) ; les suivantes sont beaucoup plus rapides si vous gardez le même `--build-path`.

## 6. Trouver le port de la carte

Branchez la carte par le port USB-5V-IN :

```powershell
arduino-cli board list
```

Notez le port (par exemple `COM6`). Si rien n'apparaît : autre câble USB (certains ne font que l'alimentation), ou maintenez le bouton **BOOT** pendant que vous appuyez sur **RESET** (boutons au dos, en haut à gauche) pour entrer en mode téléchargement.

## 7. Premier essai : `test_minimal`

Ce petit programme écrit « Bonjour, je tourne ! » chaque seconde. Il vérifie le câble, le port et l'outil.

```powershell
cd firmware\test_minimal
arduino-cli compile --fqbn "esp32:esp32:esp32s3:PSRAM=opi,FlashSize=16M,PartitionScheme=huge_app,FlashMode=qio120,UploadSpeed=115200" --build-path C:\ard\build_test .
arduino-cli upload -p COM6 --fqbn "esp32:esp32:esp32s3:PSRAM=opi,FlashSize=16M,PartitionScheme=huge_app,FlashMode=qio120,UploadSpeed=115200" --input-dir C:\ard\build_test
arduino-cli monitor -p COM6 -c baudrate=115200
```

Vous devez voir « Bonjour, je tourne ! » défiler. (Quittez le moniteur avec Ctrl+C.)

## 8. Deuxième essai : `test_ecran`

Même chose avec le dossier `firmware\test_ecran` : l'écran doit s'allumer, **sans scintillement**. S'il scintille, retournez à l'étape 4 : les fichiers Elecrow n'ont pas été copiés au bon endroit.

> **Attention aux programmes qui tiennent le port série** : un moniteur série ouvert, ou un enregistreur oublié, empêche l'envoi du programme (« port occupé »). Fermez-les avant `upload`.

Suite : [4. Capturer les trames](04-capturer-les-trames.md)
