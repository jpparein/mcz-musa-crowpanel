# Télécommande tactile pour poêle à pellets MCZ : CrowPanel 7" + CC1101 + sonde DHT22

[![🇬🇧 English](https://img.shields.io/badge/%F0%9F%87%AC%F0%9F%87%A7%20English-2456A6?style=for-the-badge)](README.md) [![🇫🇷 Français](https://img.shields.io/badge/%F0%9F%87%AB%F0%9F%87%B7%20Fran%C3%A7ais-41644A?style=for-the-badge)](README.fr.md)

![Télécommande tactile V2 pour poêle MCZ Musa, avec l’application sur smartphone et l’écran mural de 7 pouces](docs/mcz-musa-v2.jpg)

[![Licence du code : MIT](https://img.shields.io/badge/code-MIT-blue)](LICENSE) [![Licence de la documentation : CC BY 4.0](https://img.shields.io/badge/docs-CC%20BY%204.0-lightgrey)](LICENSE-DOCS.md) ![ESP32-S3](https://img.shields.io/badge/ESP32--S3-CrowPanel%207%22-E7352C) ![Arduino](https://img.shields.io/badge/Arduino-esp32%203.0.7-00979D?logo=arduino&logoColor=white) ![LVGL](https://img.shields.io/badge/LVGL-8.3-343839) ![Radio](https://img.shields.io/badge/radio-CC1101%20434%2C5%20MHz-orange) ![Testé en réel](https://img.shields.io/badge/test%C3%A9-en%20r%C3%A9el%20sur%20MCZ%20Musa-brightgreen)

Ce projet domotise mon poêle à pellets **MCZ Musa** (Comfort Air 2.0, télécommande « MAX LCD », 434,5 MHz). C'est la **deuxième version** (v2) de mon projet [mcz-musa-esp32-telecommande](https://github.com/jpparein/mcz-musa-esp32-telecommande).

**[Commencer le tutoriel](docs/00-avant-de-commencer.md)** · [Voir le résultat final](docs/12-resultat-final.md)

| Mon montage au mur | L'écran tactile, page Accueil |
|---|---|
| <img src="docs/photos-carte/26-montage-final-mur.jpg" width="260" alt="La carte fixée au mur dans son support"> | <img src="docs/photos-ecran/25-ecran-accueil.jpg" width="460" alt="Page Accueil de l'écran"> |

## Pourquoi une deuxième version ?

La première version fonctionnait pleinement, mais elle avait un défaut : **sans la box ou sans internet, elle ne marchait plus**. Quand la box tombait en panne, il fallait connecter le téléphone au Wi-Fi de secours de l'ESP32 : pas besoin d'être technicien, mais ce n'est pas pratique, et quelqu'un qui n'est pas à l'aise avec l'informatique ne sait pas forcément le faire. Or je ne suis pas seul à la maison. Avec la V2, tout le monde peut régler le poêle directement au mur.

J'ai donc choisi une carte qui réunit **un écran tactile 7" et l'ESP32**, avec une puce radio à quelques euros. Elle parle **directement au poêle par radio**, depuis l'écran : elle reste **autonome**, même si la box ou internet tombe en panne. Elle remplace la télécommande d'origine, et l'écran tactile est **plus agréable à regarder et plus facile à utiliser** : tout se lit d'un coup d'œil (température, consigne, flamme, ventilateurs, météo) et chaque réglage se fait d'un toucher, sans enchaîner les appuis sur de petites touches.

Le poêle se pilote toujours depuis un **smartphone ou une tablette**, à la maison comme à l'extérieur. Si le réseau de la maison tombe, seuls les téléphones ne répondent plus : **l'écran mural, lui, continue de fonctionner**.

## Et le module Wi-Fi officiel de MCZ ?

MCZ vend un kit Wi-Fi pour ce poêle : le « Kit WiFi MCZ + câblage Musa 2.0 Comfort Air » (réf. 4015011), affiché à **499 € TTC** chez un revendeur en décembre 2026 ([La Centrale du Poêle](https://www.lacentraledupoele.com/produit/18113-kit-wi-fi-mcz-musa-20-c-air)). En face, cette deuxième version m'a coûté **88,99 €** (la carte 69 € et le support 19,99 €, la radio et la sonde venant de ma première version ; détail au [chapitre 12](docs/12-resultat-final.md#ce-que-ça-coûte)), soit **plus de 5 fois moins**.

Et pour ce prix, j'ai plus :

| | Kit Wi-Fi MCZ | Ce projet |
|---|---|---|
| Prix | 499 € | **88,99 €** (une centaine d'euros en partant de zéro) |
| Écran tactile mural | non (un module dans le poêle et une application) | **oui, 7"** |
| Pilotage depuis le téléphone | oui, par l'application du fabricant | oui, par l'application servie par la carte, à la maison et à l'extérieur |
| Fonctionne sans box ni internet | non annoncé | **oui, depuis l'écran** (la radio va directement au poêle) |
| Thermostat et programmes de la semaine dans la carte | non annoncé | **oui** |
| Journal « qui a fait quoi », courbe de température, météo du jardin | non annoncé | **oui** |
| Évolutif | non, logiciel fermé du fabricant | **oui** : code ouvert, je peux ajouter ce que je veux |
| Installation | carte et câblage à poser dans le poêle | rien à ouvrir : la carte imite la télécommande |

« Non annoncé » : ni MCZ ni les revendeurs ne décrivent ces fonctions pour ce kit ; ils indiquent seulement le pilotage à distance depuis une application.

## Un tutoriel complet

Ce dépôt est un **tutoriel de zéro** : il part de la télécommande d'origine, on **capture ses trames radio**, on les **décode**, puis on construit et on installe le firmware. À la fin, vous avez le même résultat que moi, avec **votre** poêle et **votre** télécommande.

| Écran de la carte | Application sur téléphone | Onglet Extérieur |
|---|---|---|
| <img src="docs/photos-ecran/25-ecran-accueil.jpg" width="330" alt="Écran de la carte, page Accueil"> | <img src="docs/photos-web/poele-telephone-clair.png" width="230" alt="Application, onglet Poêle"> | <img src="docs/photos-web/exterieur-telephone-clair.png" width="230" alt="Onglet Extérieur"> |

## Ce que ça fait

### Piloter le poêle
- **Marche / arrêt**, **flamme** de 1 à 5, **3 ventilateurs** (0 à 5 ou AUTO, qui suit la flamme).
- Modes **MAN** (je choisis la flamme), **AUTO** (je choisis la température), **ECO** (comme AUTO, mais le poêle s'arrête quand la consigne est tenue 20 minutes et se rallume 2 °C plus bas).
- **NO AIR** (la lune) : flamme à 1 et ventilateurs coupés au bout de 5 minutes, pour dormir au calme.
- **SLEEP** : une heure d'extinction, par pas de 10 minutes.
- **Thermostat dans la carte** : les règles AUTO et ECO de la télécommande d'origine, reproduites à l'identique. Sans mesure récente de la sonde, il ne modifie plus la puissance (elle reste à son dernier niveau).
- Ordres envoyés par radio avec un minutage exact (périphérique RMT de la puce) : le poêle bipe à chaque ordre, comme avec sa télécommande.
- **Pas d'ordre de marche ou d'arrêt au redémarrage** : la carte ne rallume jamais le poêle parce qu'elle vient de redémarrer ; en AUTO et ECO, le thermostat reprend simplement son réglage, sans bip.

### Programmes de la semaine
- Plusieurs programmes : jours, heure de début et de fin (la fin peut passer minuit), mode, consigne ou flamme, ventilateurs.
- **Exécutés par la carte elle-même** : ni serveur, ni internet, ni téléphone nécessaire.
- Modifiables **depuis l'écran ou depuis le web** (la même liste des deux côtés) ; un programme peut être décoché sans être effacé.

### Température et humidité
- Sonde **DHT22** : température et humidité de la pièce, valeurs aberrantes écartées (médiane des 5 dernières mesures).
- **Correction de la sonde** réglable (− et + par 0,1 °C), gardée après un redémarrage.
- **Sonde relancée toute seule** si elle se fige : la carte lui coupe le courant 3 secondes.
- **Courbe de température** (pièce, extérieur, consigne) sur 6 h, 24 h ou 7 jours, sur l'écran et sur le web.

### L'écran tactile 7"
- Cinq pages : **Accueil** (tableau de bord), **Poêle** (la télécommande), **Programmes**, **Extérieur**, **Réglages**.
- **Barre d'état** en haut : « Poêle allumé, AUTO, flamme 1 ».
- **Luminosité** de 100 % à 1 %, et **luminosité de nuit** séparée.
- **Veille** : retour à l'accueil après un délai réglable ; **écran noir** la nuit (ou aussi le jour). Un toucher le rallume pour 10 s, 30 s ou 1 min, et ce premier toucher ne déclenche aucun ordre.
- **Bip des touches** activable.
- **Historique** des actions, filtrable (Principal, Réglages, Diag, Tout).
- **Aide** intégrée : les modes expliqués et les **codes d'alarme du poêle** (A01 à A14, SER).
- Image stable : ni scintillement, ni décalage.

### L'application web (téléphone, tablette, PC)
- Servie par la carte elle-même : onglets **Poêle**, **Programmes**, **Extérieur**, **Réglages**, **Aide**.
- **Installable** sur l'écran d'accueil du téléphone (icône de la flamme, plein écran).
- **Accessible depuis l'extérieur** de la maison, de façon sécurisée (HTTPS et mot de passe, à travers un reverse proxy), sans mot de passe à la maison.
- **Thème** automatique, clair ou sombre.
- **Journal** avec *qui* a fait quoi (« Écran », le nom du téléphone, « Programme », « Thermostat »).
- **Sauvegarde et restauration** des réglages et des programmes dans un fichier.

### Extérieur (complément facultatif)
- L'onglet Extérieur affiche les données de **ma station météo du jardin**, un autre de mes projets : [raspberry-pi-station-meteo](https://github.com/jpparein/raspberry-pi-station-meteo) (Raspberry Pi et capteurs).
- Météo du moment, humidité, pression, **qualité de l'air**, lever et coucher du soleil, **UV**, prévisions **heure par heure** et sur **7 jours**.
- Sans cette station (ou une API au même format, chapitre 9), l'onglet reste vide et tout le reste fonctionne.

### Fiabilité et entretien
- Connexion au Wi-Fi **sans toucher au code** (réseau « MCZ-Poele » et page de réglage).
- **Reprise automatique du Wi-Fi**, **chien de garde**, heure réglée par internet et gardée par la pile de la carte.
- Mise à jour du programme **par Wi-Fi** (OTA), protégée par mot de passe.
- Réglages, programmes, journal et courbe **conservés après un redémarrage**.
- Page **Diagnostic** : version, mémoire libre, température de la puce, nombre de démarrages et cause du dernier, signal Wi-Fi.

Le **protocole radio** de ces poêles n'était documenté nulle part : il est décrit en détail dans [docs/PROTOCOLE.md](docs/PROTOCOLE.md).

## Le tutoriel, dans l'ordre

| # | Chapitre | Vous y faites… |
|---|---|---|
| 0 | [Avant de commencer](docs/00-avant-de-commencer.md) | comprendre le principe, la sécurité, le temps nécessaire |
| 1 | [Matériel](docs/01-materiel.md) | acheter la liste, vérifier ce qu'on reçoit |
| 2 | [Câblage](docs/02-cablage.md) | souder/brancher le CC1101 et la sonde |
| 3 | [Installer les outils](docs/03-outils-et-compilation.md) | Arduino CLI, bibliothèques, le réglage qui supprime le scintillement |
| 4 | [Capturer les trames](docs/04-capturer-les-trames.md) | trouver la fréquence, enregistrer **votre** télécommande |
| 5 | [Décoder et vérifier](docs/05-decoder-et-verifier.md) | lire l'adresse, vérifier les tables de contrôle |
| 6 | [Le firmware](docs/06-firmware.md) | régler, compiler, envoyer, connecter au Wi-Fi |
| 7 | [Premières émissions](docs/07-premieres-emissions.md) | piloter le poêle, une fonction à la fois |
| 8 | [Utiliser au quotidien](docs/08-utilisation.md) | écran, application web, programmes, mises à jour |
| 9 | [Pour aller plus loin](docs/09-aller-plus-loin.md) | météo, sauvegarde, modifier l'interface |
| 10 | [Dépannage](docs/10-depannage.md) | quand ça ne marche pas |
| 11 | [Les fonctions du logiciel](docs/11-fonctions-logicielles.md) | comprendre le firmware en détail : radio, thermostat, programmes, journal, courbe, API web, mémoire |
| 12 | [Le résultat final](docs/12-resultat-final.md) | voir l'installation terminée : photos au mur, application, coût et temps |

Pour la théorie de la méthode : [docs/PROTOCOLE.md](docs/PROTOCOLE.md) (les trames) et [docs/PIEGES.md](docs/PIEGES.md) (les pièges rencontrés : radio, protocole, écran, réseau).

## Contenu du dépôt

| Dossier | Contenu |
|---|---|
| `firmware/capture_trames/` | **outil d'écoute** : balaye la fréquence, enregistre et décode votre télécommande (n'émet jamais) |
| `firmware/interface_v2/` | le **firmware complet** : écran, radio, thermostat, programmes, serveur web |
| `firmware/lv_conf.h` | réglages de la bibliothèque graphique LVGL |
| `firmware/test_minimal/`, `test_ecran/` | deux petits programmes pour vérifier la carte avant le gros |
| `analyse/` | scripts Python : décodage des captures, test de linéarité, génération des tables de contrôle |
| `outils/` | enregistreur du port série, compression de la page web |
| `docs/` | tutoriel, protocole, photos, captures brutes d'exemple |

## Statut honnête

- Validé en réel sur **un** poêle MCZ Musa Comfort Air 2.0 (le mien) : émission, modes AUTO/ECO/NO AIR, programmes.
- La compatibilité avec d'autres modèles ou d'autres générations de télécommande est **non testée** : le chapitre 5 explique comment la vérifier avant d'émettre quoi que ce soit.
- L'outil de capture (`firmware/capture_trames`) est une reprise de la méthode de la première version (ESP32 classique) : il compile pour la CrowPanel, mais son **premier essai réel avec la carte est à confirmer** par la première personne qui suit ce tuto (voir [docs/10-depannage.md](docs/10-depannage.md)).

## Avertissement

Un poêle est un appareil de chauffage. Faites chaque premier essai **en étant présent**, une fonction à la fois, et ne laissez jamais un automatisme allumer le poêle sans surveillance tant qu'il n'est pas éprouvé. Projet personnel de rétro-ingénierie sur du matériel qui m'appartient, sans lien avec le fabricant MCZ ; « MCZ », « Musa », « Club » et « MAX LCD » sont des noms de leurs propriétaires, cités uniquement pour désigner le matériel compatible. Aucune garantie : vous l'utilisez à vos risques.

## Comment ce projet a été fait

C'est mon projet, sur mon poêle et mon matériel : j'ai choisi les fonctions et l'architecture, fait les captures radio, les essais sur le poêle et **toutes les validations en réel**.

Pour gagner du temps sur certaines tâches, je me suis fait aider par Claude Code (l'assistant d'IA d'Anthropic).

La première version (ESP32 classique + Raspberry Pi) reste disponible dans le dépôt [mcz-musa-esp32-telecommande](https://github.com/jpparein/mcz-musa-esp32-telecommande).

## Licences

- Code (`firmware/`, `analyse/`, `outils/`) : **MIT**, voir [LICENSE](LICENSE).
- Documentation et photos (`docs/`, ce README) : **CC BY 4.0**, voir [LICENSE-DOCS.md](LICENSE-DOCS.md).

Merci de me citer : **Jean-Philippe PAREIN** (GitHub : jpparein), avec un lien vers ce dépôt.
