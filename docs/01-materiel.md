# 1. Matériel

[![🇬🇧 English](https://img.shields.io/badge/%F0%9F%87%AC%F0%9F%87%A7%20English-2456A6?style=for-the-badge)](01-materiel.en.md) [![🇫🇷 Français](https://img.shields.io/badge/%F0%9F%87%AB%F0%9F%87%B7%20Fran%C3%A7ais-41644A?style=for-the-badge)](01-materiel.md)

## Liste d'achat

| Qté | Élément | Notes |
|---|---|---|
| 1 | **Elecrow CrowPanel Advance 7"** (ESP32-S3 N16R8, écran IPS 800×480, tactile, référence DIS02170A) | version **V1.5** de la carte (c'est la mienne). 16 Mo de flash, 8 Mo de PSRAM. |
| 1 | **Module CC1101 433 MHz avec antenne** (type E07-M1101D ou équivalent) | la radio. Vérifier que c'est bien un module **433 MHz** avec antenne. Alimentation **3,3 V uniquement**. |
| 7 | fils Dupont femelle-femelle (ou soudés) | des fils qui bougent font du bruit radio : à fixer (ruban, colle chaude, soudure) |
| 1 | sonde **DHT22** (module 3 broches) | pour le thermostat (modes AUTO/ECO). Je la fixe juste sous la carte, et je compense la légère chaleur de la carte avec la **correction de la sonde** (Réglages). |
| 1 | alimentation **USB 5 V, 2 A** conseillé (1 A minimum) | la carte s'alimente par son port USB-5V-IN |
| 1 | câble USB de données | pour le premier envoi du programme |
| — | **la télécommande d'origine (MAX LCD)** | indispensable pour capturer l'adresse et vérifier les trames |
| 1 | support mural de tablette **à pinces** (facultatif) | le mien : « Support mural iPad 360° en aluminium, tablettes 4,7-13" » de la marque **Lucrave** (Amazon, version **support mural court**, 19,99 €). Base en aluminium vissée au mur, rotule 360°, pinces réglables (tablettes de 4,7 à 13 pouces) : la carte est tenue par ses deux petits côtés. Voir chapitre 2, fixation murale. |

Coût : la carte CrowPanel m'a coûté 69 € sur Amazon et le support 19,99 € ; le CC1101, le DHT22 et les fils coûtent quelques euros chacun. Le détail est au [chapitre 12](12-resultat-final.md#ce-que-ça-coûte).

| Le support mural (base en aluminium, rotule 360°) | Ses dimensions |
|---|---|
| <img src="photos/materiel/support-lucrave-base.jpg" width="300" alt="Support mural Lucrave, base en aluminium"> | <img src="photos/materiel/support-lucrave-dimensions.jpg" width="300" alt="Dimensions du support Lucrave"> |

*Figure 1.1 : le support mural que j'utilise (photos du vendeur Lucrave, sur Amazon).*


> **À savoir sur cet écran.** La CrowPanel Advance 7" (DIS02170A) est une bonne affaire pour le prix, mais son écran est **délicat à rendre parfaitement stable**. L'image est rangée dans une mémoire externe un peu lente, et l'écran la lit en continu : avec des réglages standard, il peut scintiller, ou l'image peut se décaler (la barre du menu remonte en haut). Le firmware de ce dépôt contient les réglages qui corrigent ces deux défauts, au terme de pas mal d'essais. Si vous partez de zéro avec cette carte, prévoyez du temps pour l'affichage. Détails dans [PIEGES.md](PIEGES.md#écran-de-la-crowpanel).

## Le matériel en photos

| Télécommande MAX LCD | Module CC1101 avec antenne | CC1101, face arrière |
|---|---|---|
| <img src="photos/telecommande/telecommande-mcz-max-lcd.jpg" width="230" alt="Télécommande MAX LCD"> | <img src="photos/materiel/cc1101-avec-antenne.jpg" width="230" alt="CC1101 avec antenne"> | <img src="photos/materiel/cc1101-vu-de-dessous.jpg" width="230" alt="CC1101 vu de dessous"> |

## La carte CrowPanel Advance 7" (dos)

| Vue d'ensemble | Les deux rangées de trous J9 et J11 |
|---|---|
| <img src="photos-carte/01-carte-entiere-dos.jpg" width="330" alt="Dos de la carte"> | <img src="photos-carte/02-wireless-module-J9-J11.jpg" width="330" alt="Trous J9 et J11"> |

Les éléments à repérer : le port **USB-5V-IN** (alimentation et programmation), l'interrupteur **S1 S0** (« Function Select »), les deux rangées de 7 trous **J9** et **J11** (là où se branche le CC1101), la prise **UART1-OUT** (là où se branche le DHT22).

## Avant de continuer : vérifier que la carte vit

1. Branchez la carte en USB-5V-IN sur l'alimentation : elle doit afficher quelque chose (le programme d'usine d'Elecrow). Si l'écran reste noir, vérifiez le câble et l'alimentation.
2. **Sauvegardez le firmware d'usine** avant de l'écraser, si vous voulez pouvoir revenir en arrière (je l'ai fait ; la procédure est dans la documentation d'Elecrow).

Suite : [2. Câblage](02-cablage.md)
