# 8. Utiliser au quotidien

[![🇬🇧 English](https://img.shields.io/badge/%F0%9F%87%AC%F0%9F%87%A7%20English-2456A6?style=for-the-badge)](08-utilisation.en.md) [![🇫🇷 Français](https://img.shields.io/badge/%F0%9F%87%AB%F0%9F%87%B7%20Fran%C3%A7ais-41644A?style=for-the-badge)](08-utilisation.md)

Ce chapitre présente chaque page, **d'abord sur l'écran de la carte, puis dans l'application web**, avec ce qu'on y fait et ce qu'il faut savoir. Pour le fonctionnement interne, voir le [chapitre 11](11-fonctions-logicielles.md).

## 1. L'écran de la carte

Cinq pages, choisies par la barre du bas : **Accueil**, **Poêle**, **Programmes**, **Extérieur**, **Réglages**. En haut à gauche de chaque page, l'**heure**.

### 1.1 Accueil : le tableau de bord

<img src="photos-ecran/25-ecran-accueil.jpg" width="560" alt="Page Accueil de l'écran de la carte">

*Figure 8.1 : la page Accueil. En haut, l'état du poêle (ici « Poêle allumé - AUTO - flamme 1 ») ; au centre, la température de la pièce, la consigne et l'humidité de la sonde ; le bouton **Courbe** ouvre l'évolution de la température.*

C'est la page de repos : on lit tout d'un coup d'œil sans rien toucher. Le bouton **Courbe** affiche la température de la pièce, de l'extérieur et la consigne sur **6 h, 24 h ou 7 jours** (une mesure toutes les 5 minutes ; la courbe survit au redémarrage, elle est enregistrée toutes les 2 h).

### 1.2 Poêle : la télécommande

<img src="photos-ecran/10-ecran-poele-auto.jpg" width="560" alt="Page Poêle en mode AUTO">

*Figure 8.2 : la page Poêle en mode AUTO. Les ventilateurs V1 et V3 sont en automatique : leur curseur est **grisé et sans bouton**. V2 est coupé (0).*

| Commande | Effet |
|---|---|
| **Marche / arrêt** | allume ou éteint le poêle |
| **MAN** | vous choisissez la **flamme** de 1 à 5 |
| **AUTO** | vous choisissez la **température** ; le poêle règle sa puissance d'un cran par minute |
| **ECO** | comme AUTO, mais le poêle s'arrête quand la consigne est tenue 20 minutes, et se rallume 2 °C plus bas |
| **Ventilateurs V1 à V3** | de 0 à 5, ou **A** (automatique : le ventilateur suit la flamme) |
| **NO AIR** (la lune) | flamme à 1 et ventilateurs coupés au bout de 5 minutes, pour dormir au calme ; les autres réglages sont verrouillés |
| **SLEEP** | fixe une **heure d'extinction**, par pas de 10 minutes |

**Réglage conseillé** : mode AUTO, les 3 ventilateurs sur **A**, la température voulue. Des ventilateurs trop bas retiennent la flamme (la pièce chauffe mal) ; à 5 ils sont bruyants.

### 1.3 Programmes

Plusieurs programmes par semaine : **jours**, **heure de début et de fin** (la fin peut passer minuit), **mode**, **consigne** ou **flamme**, **ventilateurs**. **C'est la carte qui les exécute**, sans serveur ni internet. Un programme peut être décoché sans être effacé. L'onglet Programmes de l'application web montre la même liste (figure 8.6).

### 1.4 Extérieur

<img src="photos-ecran/13-ecran-exterieur.jpg" width="560" alt="Page Extérieur">

*Figure 8.3 : la page Extérieur : température et ciel du moment, prévisions **heure par heure** (ici de 14 h à 20 h) et sur **7 jours**, avec la probabilité de pluie.*

Cette page affiche les données de ma station météo du jardin ([raspberry-pi-station-meteo](https://github.com/jpparein/raspberry-pi-station-meteo)), ou de toute API au même format (facultatif, [chapitre 9](09-aller-plus-loin.md)). Sans elle, la page reste vide et le reste du système fonctionne normalement.

### 1.5 Réglages

<img src="photos-ecran/14-ecran-reglages.jpg" width="560" alt="Page Réglages">

*Figure 8.4 : la page Réglages. Le point d'interrogation **?** en haut à droite ouvre l'aide (modes expliqués en détail).*

| Rubrique | Contenu |
|---|---|
| Luminosité | de 100 % à **1 %** |
| Veille écran | délai avant le retour à l'accueil ; **écran noir** la nuit (ou aussi le jour). Un toucher le rallume 10 s, 30 s ou 1 min ; **le premier toucher ne fait que rallumer** (il ne déclenche aucun ordre par erreur) |
| Bip des touches | un petit bip à chaque appui (facultatif) |
| Correction sonde | décalage ajouté à la température mesurée, réglé avec les boutons **−** et **+** par 0,1 °C (de −5 à +5 °C) ; gardé après un redémarrage. À régler après quelques heures, en comparant avec un autre thermomètre |
| Wi-Fi | réseau et **adresse de la carte** (à taper dans le navigateur du téléphone) ; reconnexion à la box |
| Avancé | version du programme, redémarrage, **diagnostic** (mémoire libre, température de la puce, nombre de démarrages, cause du dernier), **historique** |

L'**historique** est le journal des actions : quand, quoi, **qui**. Quatre filtres : **Principal** (marche, arrêt, mode : le réglage par défaut), **Réglages**, **Diag**, **Tout**.

## 2. L'application web

Sur le téléphone, la tablette ou le PC : `http://ADRESSE-DE-LA-CARTE/` (l'adresse est affichée dans Réglages, Wi-Fi). Cinq onglets en bas : **Poêle**, **Programmes**, **Extérieur**, **Réglages**, **Aide**. La page s'adapte à l'appareil (téléphone, tablette, PC) et au thème clair ou sombre.

**L'installer comme une application** (icône de la flamme sur l'écran d'accueil, ouverture en plein écran) : sur Android, ouvrez la page dans Chrome, puis menu **⋮**, **Installer l'application** (ou **Ajouter à l'écran d'accueil**) ; sur iPhone, dans Safari, **Partager**, **Sur l'écran d'accueil**. Rien n'est gardé en copie sur le téléphone : l'application montre toujours l'état réel de la carte.

**Depuis l'extérieur de la maison** : la carte ne doit jamais être ouverte directement sur internet (n'importe qui pourrait allumer le poêle). Je passe par un **reverse proxy** (Nginx Proxy Manager sur un Raspberry Pi) avec une adresse DuckDNS, un certificat HTTPS Let's Encrypt et un **mot de passe** ; à la maison, le réseau local passe sans mot de passe. Dans Nginx Proxy Manager : un *Proxy Host* vers `http://ADRESSE-DE-LA-CARTE:80`, une *Access List* avec un utilisateur et « allow » sur votre réseau local (par exemple `192.168.1.0/24`, avec *Satisfy Any*), et un certificat SSL avec *Force SSL*. Sur Android, l'application installée demande ce mot de passe et le retient. **Sur iPhone**, une application ajoutée à l'écran d'accueil n'affiche pas la fenêtre de mot de passe du serveur : à l'extérieur, ouvrez plutôt la page depuis un **favori Safari**, où le mot de passe est demandé et retenu normalement.

### 2.1 Poêle

| Téléphone | Tablette |
|---|---|
| <img src="photos-web/poele-telephone-sombre.png" width="230" alt="Onglet Poêle sur téléphone"> | <img src="photos-web/poele-tablette-clair.png" width="420" alt="Onglet Poêle sur tablette"> |

*Figure 8.5 : l'onglet Poêle, une télécommande à l'écran identique à celle de la carte. L'icône courbe, à côté d'« Ambiance », ouvre l'évolution de la température.*

Les touches **−** et **+** règlent la consigne en AUTO et ECO (la flamme en MAN) ; **MAN, AUTO, ECO** changent de mode ; **VENTILO** choisit un ventilateur puis la touche **lune** active NO AIR. Chaque ordre est noté dans le journal avec le **nom de l'appareil** qui l'a envoyé.

### 2.2 Programmes

| Téléphone | Tablette |
|---|---|
| <img src="photos-web/programmes-telephone-clair.png" width="230" alt="Programmes sur téléphone"> | <img src="photos-web/programmes-tablette-sombre.png" width="420" alt="Programmes sur tablette"> |

*Figure 8.6 : l'onglet Programmes (trois programmes d'exemple, dont un décoché). Chacun se règle avec **Modifier** ; **Ajouter un programme** en crée un.*

La liste est **la même** que sur l'écran de la carte : une modification faite d'un côté apparaît de l'autre.

### 2.3 Extérieur

| Téléphone | Tablette |
|---|---|
| <img src="photos-web/exterieur-telephone-clair.png" width="230" alt="Extérieur sur téléphone"> | <img src="photos-web/exterieur-tablette-sombre.png" width="420" alt="Extérieur sur tablette"> |

*Figure 8.7 : l'onglet Extérieur : météo du moment, humidité, pression, qualité de l'air, soleil, UV, prévisions heure par heure et sur 7 jours.*

### 2.4 Réglages : carte, appareil, journal et sauvegarde

| En haut de page | Journal et sauvegarde |
|---|---|
| <img src="photos-web/reglages-telephone-clair.png" width="230" alt="Réglages, haut de page"> | <img src="photos-web/reglages2-telephone-sombre.png" width="230" alt="Réglages, journal et sauvegarde"> |

*Figure 8.8 : l'onglet Réglages. À gauche : thème, état de la carte (version, adresse, Wi-Fi, radio, sonde). À droite : le journal filtrable, avec l'origine de chaque action, puis la sauvegarde des réglages.*

- **Thème** : automatique, clair ou sombre.
- **Nom de l'appareil** (rubrique « Cet appareil ») : c'est ce nom qui apparaît dans le journal (« Papa .23 ») pour savoir *qui* a fait une action. Sans nom, la carte le devine à partir du type de téléphone.
- **Journal** : mêmes filtres que sur l'écran (Principal, Réglages, Diag, Tout).
- **Sauvegarde des réglages** : *Exporter* télécharge un fichier (réglages et programmes) ; *Importer* le remet sur la carte, par exemple après un remplacement. Un fichier invalide est refusé sans rien changer.

### 2.5 Aide

| Téléphone | Tablette |
|---|---|
| <img src="photos-web/aide-telephone-clair.png" width="230" alt="Aide sur téléphone"> | <img src="photos-web/aide-tablette-sombre.png" width="420" alt="Aide sur tablette"> |

*Figure 8.9 : l'onglet Aide : les modes MAN, AUTO et ECO expliqués en détail, comme sur l'écran de la carte.*

## 3. Mises à jour et entretien

- Mise à jour du firmware par Wi-Fi : [chapitre 6, §8](06-firmware.md).
- Le **chien de garde** redémarre la carte si le programme se bloque plus de 20 secondes ; le journal note les redémarrages et leur cause (Réglages, Avancé).
- Si le Wi-Fi disparaît plus de 5 minutes, la carte redémarre pour le retrouver ; pendant ce temps le thermostat et les programmes continuent de tourner.
- Gardez une copie de votre `secrets.h` et de votre `journal.txt` de captures (adresse et tables) : ce sont les deux éléments qui vous sont propres. Pour les réglages et programmes, utilisez la **sauvegarde** (§2.4).

Suite : [9. Pour aller plus loin](09-aller-plus-loin.md)
