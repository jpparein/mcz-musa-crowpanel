# 6. Le firmware : régler, compiler, envoyer, connecter

[![🇬🇧 English](https://img.shields.io/badge/%F0%9F%87%AC%F0%9F%87%A7%20English-2456A6?style=for-the-badge)](06-firmware.en.md) [![🇫🇷 Français](https://img.shields.io/badge/%F0%9F%87%AB%F0%9F%87%B7%20Fran%C3%A7ais-41644A?style=for-the-badge)](06-firmware.md)

À ce stade vous avez : la carte câblée, les outils installés, **votre adresse** (chapitre 5). On installe maintenant le programme complet (`firmware/interface_v2`).

## 1. Ce qu'il y a dans le dossier

| Fichier | Rôle |
|---|---|
| `interface_v2.ino` | le programme : écran, radio, thermostat, programmes, serveur web, Wi-Fi |
| `mcz_decode.h` | lecture d'une trame : **votre adresse est ici** |
| `mcz_emission.h`, `mcz_tables.h` | fabrication d'une trame (calcul + tables de contrôle) |
| `mcz_autotest.h` | 12 cas de test rejoués au démarrage |
| `ecran_lovyan.h` | ancien pilote d'écran, gardé en secours (`PILOTE_ESP_LCD 0`) ; par défaut le programme utilise le pilote d'Espressif, réglé contre le scintillement et le décalage de l'image (voir [PIEGES.md](PIEGES.md#écran-de-la-crowpanel)) |
| `f_*.c`, `icones.h` | polices avec accents et icônes de l'écran |
| `web/telecommande.html` | l'application web (une seule page) |
| `web/manifest.webmanifest`, `web/sw.js`, `web/icons/` | ce qui permet d'installer l'application sur le téléphone (icône de la flamme, plein écran) |
| `page_web.h` | ces fichiers web **compressés**, générés par `outils/web_vers_h.py` |
| `partitions.csv` | découpage de la flash (2 cases de 3 Mo pour les mises à jour par Wi-Fi) |
| `secrets.example.h` | modèle de réglages privés |

## 2. Vos réglages : `secrets.h`

```powershell
cd firmware\interface_v2
Copy-Item secrets.example.h secrets.h
```

Ouvrez `secrets.h` et modifiez :

```cpp
#define OTA_MDP "un-mot-de-passe-de-votre-choix"   // mot de passe des mises à jour par Wi-Fi
#define EMISSION_AUTORISEE false                    // laissez false pour l'instant
// #define METEO_URL "http://192.168.1.50/meteo/api.php"   // facultatif, voir chapitre 9
```

`secrets.h` n'est jamais publié (il est dans `.gitignore`). Le mot de passe de votre Wi-Fi n'est **pas** dans ce fichier : on le tape plus tard sur l'écran ou sur le téléphone.

Vérifiez aussi trois choses dans le code (elles sont propres à mon installation) :

- votre **adresse** dans `mcz_decode.h` (chapitre 5) ;
- le **fuseau horaire** : `configTzTime("CET-1CEST,M3.5.0,M10.5.0/3", ...)` dans `interface_v2.ino` est celui de la France (heure d'été automatique). Changez-le si besoin ;
- le **nom du Wi-Fi temporaire** (« MCZ-Poele », mot de passe « poele1234 ») : il ne sert qu'à connecter la carte à votre box.

## 3. Compiler

Voir le [chapitre 3](03-outils-et-compilation.md), §5. Vous devez obtenir environ **1,7 Mo (9 %)**.

Si la page web a été modifiée, générez d'abord `page_web.h` (depuis la racine du dépôt) :

```powershell
python outils\web_vers_h.py
```

(inutile si vous ne touchez pas à `web/telecommande.html`.)

## 4. Envoyer par USB (première fois seulement)

```powershell
arduino-cli upload -p COM6 --fqbn "esp32:esp32:esp32s3:PSRAM=opi,FlashSize=16M,PartitionScheme=custom,FlashMode=qio120,UploadSpeed=115200" --input-dir C:\ard\build
```

(Fermez tout moniteur série avant.) Le premier envoi écrit aussi la table de partitions : c'est pour ça qu'il faut passer par l'USB cette fois. Ensuite, les mises à jour se font par le Wi-Fi.

## 5. Ce qu'il faut voir au premier démarrage

Ouvrez le moniteur série (`arduino-cli monitor -p COM6 -c baudrate=115200`) puis appuyez sur le bouton RESET. Vous devez voir, entre autres :

```
CC1101 : partnum 0x00, version 0x14 -> OK
AUTOTEST generateur : 12/12 ; EMISSION : BLOQUEE
```

| Ligne | Ce que ça dit |
|---|---|
| `CC1101 … -> OK` | la radio répond (câblage bon) |
| `AUTOTEST generateur : 12/12` | le calcul des trames est exact sur les 12 cas de test |
| `EMISSION : BLOQUEE` | rien n'est envoyé au poêle (c'est voulu pour l'instant) |

Si l'autotest n'est pas `12/12`, **ne passez pas à la suite** : revenez au chapitre 5 (tables et autotest).

Sur l'écran, l'interface tactile s'affiche (accueil, poêle, programmes, extérieur, réglages).

## 6. Connecter la carte au Wi-Fi

Au premier démarrage, la carte ne connaît pas votre box. Pour la connecter, elle crée un **Wi-Fi temporaire**, à votre demande :

1. Sur l'écran de la carte, ouvrez **Réglages**, touchez la case **Wi-Fi**, puis le bouton **« Connecter la carte à mon Wi-Fi avec mon téléphone »**. Le réseau « MCZ-Poele » apparaît.
2. Sur votre téléphone, connectez-vous au réseau **« MCZ-Poele »** (mot de passe `poele1234`).
3. Une page s'ouvre (sinon ouvrez `http://192.168.4.1` dans le navigateur).
4. Touchez le nom de **votre** réseau dans la liste, tapez son mot de passe, validez.

La carte se connecte et **mémorise** le réseau : elle y retourne toute seule après une coupure (et si le Wi-Fi reste absent plus de 5 minutes, elle redémarre pour retenter proprement). Si le mot de passe est faux, le réseau « MCZ-Poele » revient pour que vous recommenciez. Sans réglage, il se ferme seul au bout de 10 minutes.

Pour retrouver l'adresse IP de la carte : onglet **Réglages**, rubrique **Wi-Fi**, sur l'écran. Notez-la, et réservez-la dans votre box (« bail DHCP statique ») pour qu'elle ne change pas.

## 7. Ouvrir l'application web

Sur un téléphone ou un PC du même réseau : tapez `http://ADRESSE-IP-DE-LA-CARTE/` dans le navigateur.

| Poêle | Programmes | Réglages |
|---|---|---|
| <img src="photos-web/poele-telephone-clair.png" width="230" alt="Onglet Poêle"> | <img src="photos-web/programmes-telephone-clair.png" width="230" alt="Onglet Programmes"> | <img src="photos-web/reglages-telephone-clair.png" width="230" alt="Onglet Réglages"> |

(La carte parle en HTTP simple, pour le réseau de la maison. Pour l'utiliser de l'extérieur, n'ouvrez jamais la carte directement sur internet : passez par un VPN, ou par un reverse proxy avec HTTPS et mot de passe comme je le fais ([chapitre 8, §2](08-utilisation.md#2-lapplication-web)).)

## 8. Les mises à jour par Wi-Fi (OTA)

Après le premier envoi USB, plus besoin de câble. Compilez, puis :

```powershell
python "C:\ard\data\packages\esp32\hardware\esp32\3.0.7\tools\espota.py" -i ADRESSE-IP-DE-LA-CARTE -p 3232 -a le-mot-de-passe-OTA -f C:\ard\build\interface_v2.ino.bin -r
```

Le mot de passe est celui de `OTA_MDP` dans `secrets.h`. La barre de progression va à 100 % puis la carte redémarre. **Ne coupez pas le courant pendant l'envoi.**

> Pour des raisons de sécurité, ne mettez pas ce mot de passe dans un fichier du dépôt ni dans une commande que vous partagez.

Suite : [7. Premières émissions](07-premieres-emissions.md)
