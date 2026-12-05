# 2. Câblage

[![🇬🇧 English](https://img.shields.io/badge/%F0%9F%87%AC%F0%9F%87%A7%20English-2456A6?style=for-the-badge)](02-cablage.en.md) [![🇫🇷 Français](https://img.shields.io/badge/%F0%9F%87%AB%F0%9F%87%B7%20Fran%C3%A7ais-41644A?style=for-the-badge)](02-cablage.md)

**Carte débranchée de l'alimentation pendant tout le câblage.**

## 1. L'interrupteur S1 S0

Au dos de la carte, l'interrupteur « Function Select » doit être sur **S1 = 0, S0 = 1** (mode WM, « module sans fil »). C'est ce qui relie les trous J9 et J11 aux broches de l'ESP32.

<img src="photos-carte/04-interrupteur-S1S0-UART0-IN-USB.jpg" width="420" alt="Interrupteur S1 S0">

*Figure 2.1 : l'interrupteur « Function Select » au dos de la carte, à régler sur S1 = 0, S0 = 1.*

## 2. Le CC1101 sur les trous J9 et J11

Les trous sont numérotés de haut en bas sur chaque rangée (carte tournée comme sur la photo).

- Rangée **gauche (J9)** : 1 IO20, 2 IO5, 3 IO4, 4 IO6, **5 3V3**, 6 GND, **7 5V**
- Rangée **droite (J11)** : 1 IO19, 2 IO16, 3 IO15, 4 NC, 5 IO2, 6 IO8, 7 NC

| Broche du CC1101 | Trou de la carte | Signal |
|---|---|---|
| **VCC** | J9, trou **5** | 3,3 V |
| **GND** | J9, trou 6 | masse |
| **SCK** | J9, trou 2 | IO5 |
| **MISO** (SO) | J9, trou 3 | IO4 |
| **MOSI** (SI) | J9, trou 4 | IO6 |
| **GDO0** | J11, trou 5 | IO2 |
| **CSN** | J11, trou 6 | IO8 |
| GDO2 | libre | non utilisé |

> **ATTENTION : ne branchez JAMAIS le CC1101 sur le trou 5V (J9, trou 7).** Le CC1101 n'accepte que 3,3 V : il serait détruit. Vérifiez au multimètre, carte alimentée, que le trou 5 de J9 est à 3,3 V et le trou 7 à 5 V *avant* de brancher le module.

| Trous J9 / J11 | Schéma du branchement |
|---|---|
| <img src="photos-carte/02-wireless-module-J9-J11.jpg" width="330" alt="Trous J9 et J11"> | <img src="schema-simple.png" width="330" alt="Schéma simple du câblage"> |

*Figure 2.2 : à gauche, les deux rangées de trous J9 et J11 ; à droite, le schéma simple du branchement.*

Le repérage imprimé sur la carte, à côté des trous (J9 à gauche, J11 à droite, numérotés de haut en bas : 1 à 7) :

<img src="photos-carte/23-tableau-broches-j9-j11.jpg" width="300" alt="Repérage des broches J9 et J11 sur la carte">

*Figure 2.3 : le repérage imprimé sur la carte à côté des trous (J9 à gauche, J11 à droite, de 1 à 7 de haut en bas). Le trou 5V (J9, dernier) ne doit jamais recevoir le CC1101.*

Le schéma détaillé est dans [schema-branchement.png](schema-branchement.png). Le tableau des broches du CC1101 (numérotées 1 à 8, broche 1 en bas à gauche, côté puce) :

| Broches du CC1101 | Tableau des fils (première version) |
|---|---|
| <img src="photos/cablage/cc1101-cablage-annote.jpg" width="330" alt="Broches du CC1101"> | <img src="photos/cablage/tableau-des-fils.png" width="330" alt="Tableau des fils"> |

Résultat une fois tout branché (CC1101 sur J9/J11 ; la sonde DHT22, décrite au §3, est visible aussi) :

<img src="photos-carte/06-cablage-termine-dos.jpg" width="640" alt="Câblage terminé, vu de dos">

*Figure 2.4 : le câblage terminé, vu de dos : le CC1101 (avec son antenne) sur J9/J11, la sonde DHT22 sur la prise UART1-OUT.*

<img src="photos-carte/07-cablage-cc1101-gros-plan.jpg" width="420" alt="Le CC1101 et ses fils">

*Figure 2.5 : le CC1101 et ses sept fils Dupont, côté module.*

### Conseils

- **Fixez les fils** (ruban, colle chaude, soudure). Un fil qui bouge ou une mauvaise broche donne un bruit radio constant et des captures illisibles.
- **L'antenne** : laissez-la dégagée, loin d'une grande surface métallique. La carte et le poêle sont à portée raisonnable (chez moi, ça passe à 7 m à travers des murs) mais l'écoute de la télécommande se fait mieux à moins de 2 m.
- Après tout rebranchement du CC1101, **redémarrez la carte**.
- **Fixation murale** : les blocs de fils Dupont dépassent du bord de la carte (photo ci-dessous). Avec un support de tablette à pinces, la carte tient bien et les fils restent sur le côté ; entourez les connecteurs de ruban isolant (type chatterton) pour qu'un tirage ne les débranche pas.

<img src="photos-carte/24-profil-fils-dupont.jpg" width="240" alt="Les fils Dupont dépassent du bord de la carte">

*Figure 2.6 : vue de profil : les blocs de fils Dupont dépassent du bord de la carte.*

Mon montage final : la carte est tenue par un support mural de tablette à pinces (Lucrave, « support mural court », 19,99 €, voir chapitre 1), dont les pinces serrent les deux petits côtés de la carte sans toucher l'écran, l'antenne du CC1101 dépasse en haut, l'alimentation USB part vers une prise murale, et la sonde DHT22 pend sous la carte.

<img src="photos-carte/26-montage-final-mur.jpg" width="360" alt="La carte fixée au mur dans son support à pinces">

*Figure 2.7 : le montage final au mur.*

> **La sonde sous la carte** : c'est le plus pratique, tout tient dans un seul boîtier au mur. Chez moi, la température affichée est proche de celle du thermomètre de la télécommande d'origine. L'écran et la puce chauffent un peu : si besoin, la **correction de la sonde** dans les Réglages de l'écran (boutons − et +, par 0,1 °C) permet de rectifier, en comparant avec un autre thermomètre une fois que tout est stable. La correction est gardée après un redémarrage.

## 3. La sonde DHT22

Sur la prise blanche **UART1-OUT** (ordre écrit sur la carte : IO19-RX1, IO20-TX1, 3V3, GND) :

| DHT22 | Prise UART1-OUT |
|---|---|
| `+` (VCC) | **IO19-RX1** (et non 3V3) |
| `OUT` (données) | **IO20-TX1** |
| `-` (GND) | GND |

<img src="photos-carte/03-prises-UART0-UART1-I2C.jpg" width="420" alt="Prises UART1-OUT">

*Figure 2.8 : les prises de la carte ; la sonde se branche sur UART1-OUT.*

<img src="photos-carte/08-dht22-branche.jpg" width="420" alt="La sonde DHT22 branchée">

*Figure 2.9 : la sonde DHT22 et ses trois fils (sur cette photo, le « + » est encore sur 3V3 : mettez-le sur IO19).*

Placez la sonde **sous la carte** (comme sur la figure 2.7), à l'abri du soleil et des courants d'air du poêle, puis réglez la **correction de la sonde** (voir ci-dessus). Sans sonde valide, l'écran affiche `--.-` et le thermostat (modes AUTO et ECO) ne modifie plus la puissance, qui reste à son dernier niveau ; le mode MAN fonctionne normalement.

> **Pourquoi le `+` sur IO19 et pas sur 3V3** : une DHT22 peut se figer (une nuit, je l'ai retrouvée muette, et une fois plusieurs heures sur la première version). Elle ne repart qu'en lui coupant le courant. Alimentée par IO19 (elle consomme à peine 1,5 mA), la carte le fait toute seule : après 2 minutes sans réponse, elle coupe la sonde 3 secondes puis la rallume, et le journal note « Sonde muette (ligne haute ou basse), courant coupé 3 s », puis « Sonde revenue après … échecs ». Si le `+` reste sur 3V3, tout marche aussi, mais une sonde figée le restera jusqu'au débranchement. Le firmware ignore aussi les valeurs aberrantes et affiche `--.-` si la sonde ne répond plus.

## 4. Vérification

Rien à vérifier tout de suite : le CC1101 est contrôlé au chapitre 4 (il doit répondre `version 0x14`), la sonde au chapitre 6 (la température s'affiche sur l'écran).

Suite : [3. Outils et compilation](03-outils-et-compilation.md)
