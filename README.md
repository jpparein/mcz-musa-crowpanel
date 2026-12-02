# Télécommande tactile pour poêle à pellets MCZ : CrowPanel 7" + CC1101

Une seule carte, un écran tactile 7", une puce radio à quelques euros : elle **remplace la télécommande d'origine** d'un poêle à pellets MCZ (Musa / Club Comfort Air 2.0, télécommande « MAX LCD », 434,5 MHz) et sert en plus une **application web** pour le téléphone et la tablette.

Ce dépôt est un **tutoriel complet, de zéro** : il part de la télécommande d'origine, on **capture ses trames radio**, on les **décode**, puis on construit et on installe le firmware. À la fin, vous avez le même résultat que l'auteur, avec **votre** poêle et **votre** télécommande.

| Écran de la carte | Application sur téléphone | Onglet Extérieur |
|---|---|---|
| <img src="docs/photos-ecran/25-ecran-accueil.jpg" width="330" alt="Écran de la carte, page Accueil"> | <img src="docs/photos-web/poele-telephone-clair.png" width="230" alt="Application, onglet Poêle"> | <img src="docs/photos-web/exterieur-telephone-clair.png" width="230" alt="Onglet Extérieur"> |

## Ce que ça fait

- **Marche / arrêt**, flamme de 1 à 5, 3 ventilateurs (0 à 5 ou AUTO), modes **MAN, AUTO, ECO**, **NO AIR** (la lune) et **SLEEP**.
- **Thermostat dans la carte** (sonde DHT22) : les règles AUTO et ECO de la télécommande d'origine sont reproduites à l'identique.
- **Programmes de la semaine** exécutés par la carte elle-même (le poêle ne dépend ni d'un serveur ni d'internet).
- **Application web** servie par la carte (téléphone, tablette, PC), thème clair et sombre, aide intégrée, journal des actions avec *qui* a fait quoi.
- **Écran qui s'éteint la nuit** (un toucher le rallume), luminosité jusqu'à 1 %.
- Mise à jour du firmware **par Wi-Fi** (OTA), chien de garde, reprise automatique du Wi-Fi.
- **Courbe de température** (6 h, 24 h, 7 jours) sur l'écran et sur le web, humidité de la sonde, **sauvegarde et restauration** des réglages depuis le web.
- Onglet **Extérieur** (météo, air, UV, prévisions) si vous avez une API compatible (facultatif).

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

Pour la théorie de la méthode : [docs/PROTOCOLE.md](docs/PROTOCOLE.md) (les trames) et [docs/PIEGES.md](docs/PIEGES.md) (les erreurs de la première version, toujours valables côté radio).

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

- Validé en réel sur **un** poêle MCZ Musa Comfort Air 2.0 (l'auteur) : émission, modes AUTO/ECO/NO AIR, programmes.
- La compatibilité avec d'autres modèles ou d'autres générations de télécommande est **non testée** : le chapitre 5 explique comment la vérifier avant d'émettre quoi que ce soit.
- L'outil de capture (`firmware/capture_trames`) est une reprise de la méthode de la première version (ESP32 classique) : il compile pour la CrowPanel, mais son **premier essai réel avec la carte est à confirmer** par la première personne qui suit ce tuto (voir [docs/10-depannage.md](docs/10-depannage.md)).

## Avertissement

Un poêle est un appareil de chauffage. Faites chaque premier essai **en étant présent**, une fonction à la fois, et ne laissez jamais un automatisme allumer le poêle sans surveillance tant qu'il n'est pas éprouvé. Projet personnel de rétro-ingénierie sur du matériel qui appartient à l'auteur, sans lien avec le fabricant MCZ ; « MCZ », « Musa », « Club » et « MAX LCD » sont des noms de leurs propriétaires, cités uniquement pour désigner le matériel compatible. Aucune garantie : vous l'utilisez à vos risques.

## Comment ce projet a été fait

Ce projet est celui de **Jean-Philippe PAREIN** : le matériel, le choix des fonctions, l'architecture, les captures radio, les essais sur le poêle et **toutes les validations en réel** sont de lui, sur son propre matériel.

Pour aller plus vite, l'auteur s'est fait aider par **Claude Code** (l'assistant d'IA d'Anthropic) à qui il a **délégué certaines tâches** : écriture et mise au point de morceaux de code, scripts d'analyse des trames, rédaction et mise en page de la documentation, captures d'écran. L'auteur a dirigé le travail, relu et testé chaque étape ; rien n'a été mis en service sur le poêle sans son essai en personne.

La première version (ESP32 classique + Raspberry Pi) reste disponible dans le dépôt [mcz-musa-esp32-telecommande](https://github.com/jpparein/mcz-musa-esp32-telecommande).

## Licences

- Code (`firmware/`, `analyse/`, `outils/`) : **MIT**, voir [LICENSE](LICENSE).
- Documentation et photos (`docs/`, ce README) : **CC BY 4.0**, voir [LICENSE-DOCS.md](LICENSE-DOCS.md).

Merci de citer l'auteur : **Jean-Philippe PAREIN** (GitHub : jpparein), avec un lien vers ce dépôt.
