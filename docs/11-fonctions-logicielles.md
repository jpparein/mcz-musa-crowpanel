# 11. Les fonctions du logiciel, en détail

[![🇬🇧 English](https://img.shields.io/badge/%F0%9F%87%AC%F0%9F%87%A7%20English-2456A6?style=for-the-badge)](11-fonctions-logicielles.en.md) [![🇫🇷 Français](https://img.shields.io/badge/%F0%9F%87%AB%F0%9F%87%B7%20Fran%C3%A7ais-41644A?style=for-the-badge)](11-fonctions-logicielles.md)

Ce chapitre est la **visite guidée du firmware** (`firmware/interface_v2/`). Il ne sert pas à installer (chapitres 2 à 8) mais à **comprendre ce que fait chaque morceau**, pour le modifier ou le réutiliser. Les noms de fonctions sont ceux du fichier `interface_v2.ino`.

## 1. Vue d'ensemble

| Élément | Rôle |
|---|---|
| `interface_v2.ino` | tout le programme (écran, radio, thermostat, programmes, réseau, serveur web) |
| `mcz_decode.h`, `mcz_tables.h`, `mcz_emission.h`, `mcz_autotest.h` | le **protocole du poêle** : construire une trame, tables de contrôle, vérification au démarrage |
| `page_web.h` | la page web et les fichiers de l'application installable, **compressés** (générés par `outils/web_vers_h.py` à partir du dossier `web/`) |
| `ecran_lovyan.h` | ancien pilote d'écran (LovyanGFX), gardé en secours avec `PILOTE_ESP_LCD 0` ; par défaut, l'écran est piloté par le pilote d'Espressif |
| `f_*.c`, `icones.h` | polices et icônes de l'interface (générées, ne pas modifier à la main) |
| `secrets.h` | vos choix personnels : mot de passe OTA, émission autorisée ou non, adresse météo |
| `partitions.csv` | découpage de la mémoire flash (2 partitions de programme pour l'OTA + le système de fichiers) |

**Deux « tâches » tournent en parallèle** :

1. la **boucle principale** : dessine l'écran (LVGL), lit le tactile, applique les ordres, fait tourner le thermostat et les programmes, envoie les trames radio ;
2. une **tâche réseau** (`tache_reseau`, sur l'autre cœur) : Wi-Fi, météo, serveur web. Ainsi un réseau lent ou une API qui ne répond pas **ne fige jamais l'écran**.

Les ordres venant du web ne touchent pas directement le poêle : ils sont **déposés dans une file** et appliqués par la boucle principale, exactement comme un appui sur l'écran (fonction `appliquer_web2`). Il n'y a donc qu'un seul chemin vers la radio.

## 2. L'écran et l'interface

- **LVGL 8.3** dessine l'interface ; l'écran 800×480 est piloté par le pilote **`esp_lcd`** d'Espressif, avec un **tampon intermédiaire de 20 lignes** en mémoire interne, une copie de l'image par tranches et une reprise au début de chaque image. Avec les bibliothèques à 120 MHz (chapitre 3, §4), c'est ce qui rend l'image stable, sans scintillement ni décalage ([PIEGES.md](PIEGES.md#écran-de-la-crowpanel)).
- Cinq pages : **Accueil** (tableau de bord), **Poêle** (la télécommande), **Programmes**, **Extérieur**, **Réglages**. Sous-pages : SLEEP, Veille, Écran éteint, Wi-Fi, Avancé, Diagnostic, Historique, Courbe, Aide.
- Les **valeurs affichées** sont rafraîchies par une seule fonction (`rafraichir`) qui relit l'état courant : un bouton ne dessine rien lui-même, il change l'état puis demande un rafraîchissement.
- En mode **AUTO**, les curseurs de ventilateur sont **grisés et sans bouton** (la carte ne les règle pas : ils suivent la flamme).
- **Écran noir** : la nuit, le rétro-éclairage s'éteint ; un toucher le rallume (10 s, 30 s ou 1 min) et **ce premier toucher ne fait que rallumer** : il ne déclenche aucun ordre par erreur.
- **Luminosité** de 100 % à 1 % (réglage PWM du rétro-éclairage), bip des touches facultatif.

## 3. L'émission radio vers le poêle

| Étape | Où | Ce qui se passe |
|---|---|---|
| Vérification | démarrage | le CC1101 répond-il (`version 0x14`) ? l'**autotest** calcule 12 trames connues : 12/12 ou l'émission reste bloquée |
| Construction | `mcz_emission.h`, `mcz_tables.h` | une trame = 7 blocs de 12 bits : l'**adresse** de la télécommande (`mcz_decode.h`), l'**état** (marche, mode, flamme, ventilateurs) et le **contrôle**, calculé avec les tables |
| Émission | `radio_emettre` | modulation OOK à 434,5 MHz ; les impulsions sont produites par le **périphérique RMT** de l'ESP32-S3, à la microseconde près, sans dépendre du processeur (occupé aussi par l'écran) ; **chaque trame envoyée ajoute une ligne au journal** |
| Calibration | initialisation radio | `MCSM0 = 0x14` : sans calibration automatique le poêle ne réagit pas (leçon de la première version) |

Sécurités :

- **`EMISSION_AUTORISEE`** (dans `secrets.h`) : à `false`, la carte **n'émet rien**, elle simule. C'est le réglage par défaut.
- **Pas d'ordre de marche ou d'arrêt au redémarrage** : la carte reprend l'état mémorisé sans rien envoyer ; seul le thermostat (AUTO, ECO) reprend son réglage de puissance, sans bip.
- **Autotest obligatoire** : si l'autotest du démarrage n'est pas à 12/12, l'émission reste bloquée, même avec `EMISSION_AUTORISEE true`, et le journal le note.
- Les trames « de maintien » (thermostat, NO AIR) sont envoyées **sans bip** (drapeau d'action à 0) ; seuls les ordres venant d'une personne font biper le poêle.

## 4. Le thermostat (modes AUTO et ECO)

Fonction `radio_thermo`, qui reproduit **la règle mesurée sur la vraie télécommande** :

- une fois par minute, on compare la consigne à la température **entière** (virgule ignorée) : en dessous, la flamme monte d'un cran ; au-dessus, elle descend d'un cran (de 1 à 5) ;
- la trame est **renvoyée au moins toutes les 20 minutes** (le poêle l'attend) ;
- **ECO** : si la consigne est tenue 20 minutes, le poêle s'arrête ; il se rallume à consigne − 2 °C (au moins 5 minutes après l'arrêt) ;
- **NO AIR** : flamme à 1 (aussi en MAN, comme la vraie télécommande ; la flamme d'avant revient à la sortie) et ventilateurs coupés après 5 minutes ; les autres réglages sont verrouillés ;
- **sécurité** : sans mesure de sonde récente (`sonde_valide`), le thermostat **ne modifie plus la puissance** (elle reste à son dernier niveau, renvoyée toutes les 20 minutes) et ECO ne déclenche ni arrêt ni rallumage. Le mode MAN n'en dépend pas.

## 5. La sonde de température et d'humidité (DHT22)

- Une tâche dédiée (`tache_dht`) lit la sonde toutes les **5 secondes** sur **IO20** (une seule ligne de données, protocole propre au DHT22). La sonde est alimentée par **IO19** : après 2 minutes sans réponse, la carte lui coupe le courant 3 secondes pour la débloquer, et le note au journal.
- Les valeurs **aberrantes** sont rejetées (température hors de −10 à 45 °C, humidité hors de 0 à 100 %, saut de plus de 3 °C d'une lecture à l'autre) ; la valeur utilisée est la **médiane des 5 dernières mesures**, ce qui élimine les parasites isolés.
- Si la sonde ne répond plus, l'écran affiche `--.-` et le thermostat ne modifie plus la puissance (voir §4).
- La **correction de la sonde** (Réglages) ajoute un décalage fixe à la température affichée et utilisée par le thermostat.
- L'**humidité** s'affiche à côté de la température, sur l'écran et sur le web.

## 6. Les programmes de la semaine

- Jusqu'à **8 programmes** ; chacun a : un nom, des **jours** (7 cases L M M J V S D), une **heure de début** et une **heure de fin** (la fin peut passer minuit), un **mode** (MAN, AUTO ou ECO), une **consigne** ou une **flamme**, et les **ventilateurs**.
- **C'est la carte qui les exécute** (fonction `programmes_executer`, appelée régulièrement ; seules les **transitions** comptent : au démarrage de la carte ou après une modification de la liste, rien n'est déclenché) : à l'heure de début, elle allume avec les bons réglages ; à l'heure de fin, elle éteint. Ni serveur, ni internet, ni téléphone n'est nécessaire.
- Un programme peut être **décoché** sans être effacé.
- Les programmes sont enregistrés dans la mémoire de la carte (`/prog.bin`) et font partie de la **sauvegarde** (§10). Le journal note « Programme » comme origine d'un démarrage automatique.

## 7. Le journal des actions

- Chaque action est enregistrée avec **l'heure, le type, la valeur et qui l'a faite** : « Écran », le nom de l'appareil (« Papa .23 »), « Programme », « Thermostat »…
- Types : marche/arrêt, flamme, ventilateurs, consigne, SLEEP et NO AIR, programme et divers, mode.
- **Filtres** (écran et web) : **Principal** (marche, arrêt, mode : le réglage par défaut), **Réglages**, **Diag** (technique) et **Tout**.
- Le journal est conservé dans le fichier `/journal.bin` et **survit au redémarrage** ; l'écran Avancé permet de le vider.
- Le *nom de l'appareil* qui apparaît vient de la page web (Réglages, « Cet appareil »). Sans nom, la carte déduit un nom du type de téléphone et des derniers chiffres de son adresse.

## 8. La courbe de température

- Une mesure toutes les **5 minutes** (pièce, extérieur, consigne), **7 jours** gardés, affichés sur **6 h, 24 h ou 7 jours**, sur l'écran (bouton *Courbe*) et sur le web (icône à côté d'*Ambiance*).
- Le tableau de mesures est placé dans la **PSRAM** (mémoire externe) pour ne pas voler de mémoire interne, nécessaire au Wi-Fi.
- Pour survivre à un redémarrage, la courbe est **écrite en mémoire flash toutes les 2 heures** et juste avant une mise à jour OTA. Un arrêt brutal peut donc perdre au plus 2 heures de courbe.

## 9. Le réseau

| Fonction | Comportement |
|---|---|
| Première connexion | sur demande (écran : Réglages, Wi-Fi), la carte ouvre un Wi-Fi **« MCZ-Poele »** avec une page de configuration (choix du réseau, mot de passe) ; il se ferme seul au bout de 10 minutes |
| Réseau enregistré | la carte s'y reconnecte seule ; si le réseau disparaît plus de **5 minutes**, elle **redémarre** pour le retrouver (thermostat et programmes continuent pendant ce temps) |
| Chien de garde | redémarrage si le programme est bloqué plus de 20 secondes (`esp_task_wdt`) ; la **cause du dernier redémarrage** est notée (Avancé, Diagnostic) |
| OTA | mise à jour du firmware **par Wi-Fi**, protégée par `OTA_MDP` (chapitre 6, §8) |
| Météo | 4 appels à la station météo du jardin ou à votre API (facultatif, chapitre 9) avec délai court : une API muette ne fige rien |
| Heure | réglée par internet (NTP, fuseau Paris avec heure d'été) ; la pile de l'horloge de la carte la garde entre deux démarrages ; elle sert aux programmes, au journal et à l'écran noir |

## 10. L'application web et son API

La page `telecommande.html` (un seul fichier HTML + CSS + JavaScript, sans bibliothèque) est servie par la carte. Elle parle à la carte avec une petite API :

| Adresse | Méthode | Rôle |
|---|---|---|
| `/` | GET | la page web |
| `/api/etat` | GET | état du poêle (marche, mode, flamme, ventilos, consigne, température, humidité…) |
| `/api/commande` | POST | un ordre : marche/arrêt, mode, flamme, ventilateur, NO AIR |
| `/api/consigne` | POST | la consigne |
| `/api/sleep` | POST | l'heure d'extinction |
| `/api/prog` | GET / POST | lire ou modifier les programmes |
| `/api/exterieur` | GET | météo, air, UV, prévisions |
| `/api/reglages` | GET | réglages d'affichage (luminosité, écran noir) |
| `/api/nuit` | POST | réglages de l'écran noir |
| `/api/info` | GET | version, heure, adresse, Wi-Fi, mémoire, état radio et sonde |
| `/api/journal` | GET | le journal, avec filtre (`?g=0` à `3`) |
| `/api/courbe` | GET | les mesures de la courbe (`?h=6`, `24` ou `168` heures) |
| `/api/sauvegarde` | GET | télécharge un fichier de **sauvegarde** des réglages et programmes |
| `/api/restaurer` | POST | restaure un fichier de sauvegarde |
| `/api/redemarrer` | POST | redémarre la carte |
| `/manifest.webmanifest`, `/sw.js`, `/icon-192.png`, `/icon-512.png`, `/apple-touch-icon.png` | GET | installation de l'application sur l'écran d'accueil du téléphone |

Le serveur (celui d'Espressif, `esp_http_server`) accepte **4 connexions simultanées** : largement assez pour la famille (3 personnes au plus), mais pas pour un site public. **Il n'y a pas de mot de passe sur l'API** : la carte doit rester sur votre réseau local, jamais ouverte directement sur internet (pour l'extérieur : reverse proxy avec mot de passe, chapitre 8, §2).

Dans la page : thème clair, sombre ou automatique, **nom de l'appareil**, journal filtrable, **courbe** en graphique SVG dessiné par la page elle-même, **exporter / importer** les réglages (fichier sur le PC ou le téléphone) une aide intégrée, et l'installation sur l'écran d'accueil du téléphone (icône, plein écran).

## 11. Ce qui est enregistré, et où

Tout est dans le système de fichiers **LittleFS** de la carte (survit au redémarrage et à l'OTA) :

| Fichier | Contenu |
|---|---|
| `/reglages.bin` | luminosité, écran noir, bip, correction sonde, nom des appareils |
| `/etat.bin` | dernier état connu (mode, consigne, flamme, ventilos) |
| `/prog.bin` | programmes de la semaine |
| `/journal.bin` | journal des actions |
| `/courbe.bin` | courbe de température |

La **sauvegarde** (§10) regroupe les réglages et les programmes dans un seul fichier avec une somme de contrôle : un fichier abîmé ou d'un autre type est **refusé** sans rien modifier. Le journal et la courbe n'y sont pas inclus (ce sont des historiques).

## 12. Budget mémoire (à lire avant d'ajouter une fonction)

L'ESP32-S3 a peu de mémoire **interne**, et le Wi-Fi en a besoin. Règles suivies :

- tout **grand tableau** (courbe, tampons) va dans la **PSRAM** (`heap_caps_malloc` avec `MALLOC_CAP_SPIRAM`) ;
- l'écran `Avancé → Diagnostic` et `/api/info` (bloc `av`) donnent la mémoire libre et le **plus grand bloc libre** : si la mémoire interne libre baisse nettement après l'ajout d'une fonction, c'est qu'un tableau doit aller en PSRAM ;
- après toute modification, regardez ces chiffres avant et après.

## 13. Pièges de programmation rencontrés

- Arduino génère automatiquement les déclarations de fonctions : une **structure utilisée en paramètre** doit être définie **avant** la première fonction, sinon erreur de compilation incompréhensible.
- Les ordres venant du web ne doivent **jamais** appeler la radio directement : toujours par la file (§1).
- Les *timers* de l'interface s'exécutent dans la boucle LVGL : aucune attente bloquante (`delay`) n'y est permise.
- Après toute modification de `telecommande.html`, relancer `outils/web_vers_h.py` pour régénérer `page_web.h`, puis recompiler.

Suite : [12. Le résultat final](12-resultat-final.md) · Retour au [README](../README.fr.md)
