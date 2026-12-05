# 10. Dépannage

[![🇬🇧 English](https://img.shields.io/badge/%F0%9F%87%AC%F0%9F%87%A7%20English-2456A6?style=for-the-badge)](10-depannage.en.md) [![🇫🇷 Français](https://img.shields.io/badge/%F0%9F%87%AB%F0%9F%87%B7%20Fran%C3%A7ais-41644A?style=for-the-badge)](10-depannage.md)

Les problèmes les plus fréquents, classés par moment. Pour les pièges rencontrés (radio, protocole, écran), voir aussi [PIEGES.md](PIEGES.md).

## À l'installation

| Symptôme | Cause probable | Solution |
|---|---|---|
| `compile` échoue avec des chemins très longs | dossier de données trop profond (Windows) | utiliser `C:\ard` (chapitre 3, §2) |
| l'écran **scintille** | PSRAM à 80 MHz | copier les dossiers `qio_opi` et `opi_opi` d'Elecrow (chapitre 3, §4) ; compiler avec `FlashMode=qio120` |
| l'image **se décale** (la barre du menu remonte en haut, le tactile reste en bas), surtout quand on touche la page Poêle | l'écran reçoit sa part d'image trop tard quand la mémoire externe est occupée par un gros redessin | firmware à jour (tampon de l'écran de 20 lignes, copie par tranches, reprise au début de chaque image) ; voir [PIEGES.md](PIEGES.md#écran-de-la-crowpanel) |
| `upload` : « port occupé » | un moniteur série ou un enregistreur tient le port | le fermer (y compris `journaliser.py`) |
| `upload` : rien ne se passe | câble USB « alimentation seule », ou carte pas en mode téléchargement | autre câble ; maintenir BOOT et appuyer sur RESET |
| `board list` ne montre pas la carte | pilote USB | essayer un autre port USB de l'ordinateur |
| erreur de compilation sur `lvgl.h` ou `lv_conf.h` | `lv_conf.h` mal placé | il doit être dans `Documents\Arduino\libraries\`, à côté du dossier `lvgl` |
| mise à jour OTA : « Authentication Failed » | mauvais mot de passe | celui de `OTA_MDP` dans `secrets.h` |

## Radio et capture

| Symptôme | Cause probable | Solution |
|---|---|---|
| `CC1101 … PAS DE REPONSE` | câblage ou S1 S0 | vérifier les 7 fils (chapitre 2), S1 S0 = `0 1` ; **redémarrer** après tout rebranchement |
| rien ne se déclenche à l'appui sur la télécommande | trop loin, seuil trop sévère, mauvaise fréquence | rapprocher, `S-80`, refaire `SCAN` |
| la carte se déclenche en permanence | bruit : fil mal fixé, mauvaise broche | refixer les fils, vérifier le câblage, `S-60` |
| « aucune trame valide » | signal faible, parasites | se rapprocher de l'antenne ; refaire l'appui |
| `lin.py` donne des incohérences | une capture est abîmée (trame coupée) | la retirer de `journal.txt`, relancer |
| `lin.py` donne des « fausses » | autre génération de télécommande | [PROTOCOLE.md](PROTOCOLE.md), §9 |

## Au démarrage de la carte

| Symptôme | Cause probable | Solution |
|---|---|---|
| `AUTOTEST generateur : 0/12` (ou moins de 12), émission bloquée | tables d'une autre génération de télécommande, ou tables modifiées | régénérer `mcz_tables.h` et `mcz_autotest.h` avec `gen_tables.py` à partir de vos captures (chapitre 5) |
| `EMISSION : BLOQUEE` alors que vous voulez émettre | `EMISSION_AUTORISEE false` | le passer à `true` dans `secrets.h` (chapitre 7) |
| la carte redémarre en boucle | alimentation insuffisante, ou programme bloqué (chien de garde) | alimentation 5 V, 2 A conseillé ; regarder le port série ; le journal indique la cause (Réglages, Avancé) |
| le Wi-Fi « MCZ-Poele » n'apparaît pas | il ne s'ouvre que sur demande | sur l'écran : Réglages, Wi-Fi, bouton « Connecter la carte à mon Wi-Fi avec mon téléphone » (il se ferme seul au bout de 10 minutes) |
| connexion Wi-Fi impossible | mot de passe faux, ou box en 5 GHz seulement | l'ESP32 n'utilise que le 2,4 GHz |

## À l'émission

| Symptôme | Cause probable | Solution |
|---|---|---|
| le poêle **ne réagit pas** (alors que le journal dit « Radio : envoyé ») | CC1101 non calibré (corrigé dans ce dépôt : `MCSM0 = 0x14`), ou adresse fausse | vérifier que le firmware est à jour ; chaque trame envoyée ajoute « Radio : envoyé (… impulsions) » au journal ; « ÉCHEC d'envoi » signale un problème du périphérique RMT |
| le poêle **rate certains ordres** (pas de bip une fois sur deux) | impulsions radio minutées par le processeur, retardées par l'écran (anciennes versions) | firmware à jour : les impulsions sont produites par le périphérique RMT, à la microseconde près |
| le poêle **ne réagit pas** | mauvaise adresse, trop loin, télécommande d'origine en conflit | vérifier l'adresse (chapitre 5), rapprocher la carte, éteindre la télécommande d'origine |
| le poêle réagit **sans bip** | drapeau d'action de l'utilisateur à 0 | les ordres venant de l'écran doivent biper ; sinon vérifier `mcz_emission.h` (PROTOCOLE.md, bit `x9`) |
| le poêle fait autre chose que demandé | tables de contrôle d'une autre télécommande | régénérer vos tables (chapitre 5, §4) |
| ça marche de près et plus de loin | puissance ou antenne | dégager l'antenne ; rapprocher la carte du poêle |
| les ventilateurs ne se coupent pas en NO AIR | la trame des 5 minutes n'est pas partie | regarder le port série (`RADIO : NO AIR …`) ; vérifier `EMISSION_AUTORISEE` |
| écran de la carte ≠ état réel du poêle | quelqu'un a utilisé la télécommande ou le panneau de secours | le poêle n'émet rien : la carte ne peut pas le savoir ; ressynchroniser l'écran à la main |

## Thermostat et sonde

| Symptôme | Cause probable | Solution |
|---|---|---|
| l'écran affiche `--.-` | sonde non branchée, mal branchée, ou figée | vérifier IO20, IO19 (le `+`), GND (chapitre 2, §3) ; le journal dit si la carte a coupé et rallumé la sonde (« Sonde muette … courant coupé 3 s ») ; si elle reste muette, la changer |
| la puissance ne change plus en AUTO ou ECO | pas de mesure valide de la sonde : le thermostat garde la dernière puissance | idem ; le mode MAN fonctionne sans sonde |
| température un peu trop haute ou trop basse | la carte chauffe un peu la sonde placée dessous, ou la sonde est près du poêle | régler la **correction de la sonde** (Réglages, − et + par 0,1 °C) en comparant avec un autre thermomètre ; éloigner la sonde du poêle et du soleil |

## Application web

| Symptôme | Cause probable | Solution |
|---|---|---|
| « site inaccessible » | adresse mal tapée (tiret au lieu d'un point), autre réseau | retaper l'adresse ; même Wi-Fi que la carte |
| l'application montre une ancienne version | cache du navigateur | recharger sans cache, ou ajouter `?v=2` à l'adresse |
| téléphone très ancien : page cassée | le navigateur ne connaît pas des fonctions récentes | mettre à jour le navigateur ou utiliser un autre appareil |
| iPhone : refusé depuis l'extérieur (erreur 401) avec l'application de l'écran d'accueil | iOS n'affiche pas la fenêtre de mot de passe du reverse proxy dans une application installée | dehors, ouvrir la page depuis un **favori Safari** (chapitre 8, §2) |

## Première utilisation de `capture_trames`

Cet outil compile pour la CrowPanel et reprend le réglage radio du firmware complet (qui a été validé en réel), mais son **premier essai réel avec la carte reste à confirmer** par la première personne qui suit ce tuto. S'il y a un souci, ouvrez une *issue* avec la sortie du moniteur série : les registres du CC1101 sont dans la fonction `config_reception()` de `capture_trames.ino` (ce sont ceux de la première version, validés en réel).

Pour comprendre le fonctionnement interne : [11. Les fonctions du logiciel](11-fonctions-logicielles.md).
