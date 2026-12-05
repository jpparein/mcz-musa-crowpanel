# 9. Pour aller plus loin

[![🇬🇧 English](https://img.shields.io/badge/%F0%9F%87%AC%F0%9F%87%A7%20English-2456A6?style=for-the-badge)](09-aller-plus-loin.en.md) [![🇫🇷 Français](https://img.shields.io/badge/%F0%9F%87%AB%F0%9F%87%B7%20Fran%C3%A7ais-41644A?style=for-the-badge)](09-aller-plus-loin.md)

## L'onglet Extérieur (facultatif)

L'onglet Extérieur est un **complément** : il affiche les données de ma station météo du jardin, un autre de mes projets, publié ici : [raspberry-pi-station-meteo](https://github.com/jpparein/raspberry-pi-station-meteo) (Raspberry Pi et capteurs). Si vous l'installez, la carte la lit directement ; sinon, n'importe quelle API au même format convient (voir le tableau ci-dessous). Pour l'activer, dans `secrets.h` :

```cpp
#define METEO_URL "http://192.168.1.50/meteo/api.php"
```

La carte appelle ensuite quatre adresses, avec un délai court (1,5 s à la connexion, 3 s à la lecture : une API qui ne répond pas ne fige rien) :

| Adresse appelée | Contenu attendu (JSON) |
|---|---|
| `METEO_URL?action=current` | température, humidité, … |
| `METEO_URL?action=pressure` | pression, variation sur 1 h et 24 h |
| `METEO_URL?action=air_quality` | indice de qualité de l'air, PM2,5, PM10, niveau |
| `METEO_URL?action=forecast` | prévisions **heure par heure** (`time`, `temp`, `pprob`, `code`, `uv`) et **sur 7 jours** (`date`, `max`, `min`, `code`, `pprob`, `sunrise`, `sunset`) |

Les codes météo (`code`) sont les codes numériques **WMO** (ceux d'Open-Meteo) : 0-1 soleil, 2 éclaircies, 3 couvert, 45-48 brouillard, 51-67 et 80-82 pluie ou bruine, 71-77 et 85-86 neige, 95 et plus orage. Sans `METEO_URL`, l'onglet Extérieur reste vide et le reste du système n'est pas touché. Si vous avez une autre source de données, le plus simple est d'écrire un petit script (PHP, Python…) qui reproduit ce format.

| Extérieur (téléphone) | Extérieur (tablette) |
|---|---|
| <img src="photos-web/exterieur-telephone-clair.png" width="230" alt="Extérieur sur téléphone"> | <img src="photos-web/exterieur-tablette-clair.png" width="330" alt="Extérieur sur tablette"> |

## Modifier la page web

La page est **un seul fichier** : `firmware/interface_v2/web/telecommande.html` (HTML, CSS et JavaScript). Après toute modification :

```powershell
python outils\web_vers_h.py     # depuis la racine du dépôt : compresse la page dans page_web.h
```

puis recompilez et envoyez (chapitre 6). La page est servie compressée par la carte ; elle tient en environ 25 Ko.

Les adresses de l'API de la carte, si vous voulez écrire votre propre application :

| Adresse | Méthode | Rôle |
|---|---|---|
| `/api/etat` | GET | état du poêle (mode, flamme, ventilateurs, consigne, température) |
| `/api/commande` | POST | envoyer un ordre |
| `/api/consigne`, `/api/nuit`, `/api/sleep` | POST | consigne, NO AIR, SLEEP |
| `/api/prog` | GET / POST | programmes de la semaine |
| `/api/reglages` | GET | réglages |
| `/api/exterieur` | GET | données météo |
| `/api/info`, `/api/journal`, `/api/courbe` | GET | informations de la carte, journal, courbe de température |
| `/api/sauvegarde`, `/api/restaurer` | GET, POST | sauvegarde et restauration des réglages et des programmes |
| `/api/redemarrer` | POST | redémarre la carte |

> Cette API n'est **pas protégée par mot de passe** : elle est faite pour le réseau de la maison. Ne l'exposez jamais directement sur internet ; pour l'extérieur, passez par un reverse proxy avec mot de passe ([chapitre 8, §2](08-utilisation.md#2-lapplication-web)).

## Modifier l'écran

Le programme `interface_v2.ino` dessine l'écran avec LVGL 8 (polices avec accents `f_*.c`, icônes `icones.h`). Deux conseils :

- n'utilisez que des caractères présents dans les polices fournies (les tirets longs `—`, les apostrophes courbes `’` ou les points de suspension `…` s'affichent en carrés) ;
- gardez **un seul fil** qui touche à l'affichage : les ordres venant du réseau passent par une file d'attente vers la boucle de l'écran.

## Idées pour la suite

- **Alertes sur le téléphone** (sonde perdue, poêle arrêté en ECO, carte redémarrée) : possible avec un service de notifications (ntfy, Telegram). Ne mettez jamais un jeton dans un fichier du dépôt.
- **Page de connexion dans la carte**, pour que l'application installée sur un iPhone fonctionne aussi depuis l'extérieur (iOS n'affiche pas la fenêtre de mot de passe du reverse proxy dans une application de l'écran d'accueil).

## Retour d'expérience

Si vous réussissez (ou échouez) avec un autre modèle de poêle ou une autre génération de télécommande, ouvrez une *issue* sur le dépôt avec : modèle du poêle, modèle de la télécommande, résultat du test de linéarité (`lin.py`), et ce qui a marché ou non. C'est précieux.

Suite : [10. Dépannage](10-depannage.md)

Le détail de chaque fonction du firmware : [11. Les fonctions du logiciel](11-fonctions-logicielles.md).
