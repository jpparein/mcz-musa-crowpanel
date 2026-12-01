# 8. Utiliser au quotidien

## L'écran de la carte

Quatre pages, en bas de l'écran : **Poêle**, **Programmes**, **Extérieur**, **Réglages**. Dans Réglages, le point d'interrogation **?** en haut à droite ouvre l'aide (modes expliqués en détail).

> *Photos de l'écran à venir : voir [PHOTOS-A-FAIRE.md](PHOTOS-A-FAIRE.md).*

### Page Poêle

- **Marche / arrêt**.
- **Modes** : **MAN** (vous choisissez la flamme de 1 à 5), **AUTO** (vous choisissez la température, le poêle règle sa puissance d'un cran par minute), **ECO** (comme AUTO, mais le poêle s'arrête quand la consigne est tenue 20 min, et se rallume 2 °C plus bas).
- **Flamme** (1 à 5) en MAN ; **consigne** en AUTO et ECO ; **3 ventilateurs** de 0 à 5 ou **A** (automatique, suit la flamme).
- **NO AIR** (la lune) : flamme à 1 et ventilateurs coupés au bout de 5 min, pour dormir au calme. Les autres réglages sont verrouillés.
- **SLEEP** : fixe une **heure** d'extinction (par pas de 10 min).

Réglage AUTO conseillé : mode AUTO, les 3 ventilateurs sur **A**, la température voulue. Des ventilateurs bas retiennent la flamme (la pièce chauffe mal) ; des ventilateurs à 5 sont bruyants.

### Page Programmes

Plusieurs programmes par semaine : jours, heure de début et de fin (la fin peut passer minuit), mode, consigne ou flamme, ventilateurs. **C'est la carte qui les exécute**, sans serveur ni internet.

### Page Extérieur

Météo, pression, qualité de l'air, UV, heure par heure et 7 jours (si une API est configurée, chapitre 9).

### Page Réglages

| Rubrique | Contenu |
|---|---|
| Luminosité | de 100 % à **1 %** |
| Écran noir | s'éteint la nuit (ou aussi le jour) ; un toucher le rallume 10 s, 30 s ou 1 min ; **le premier toucher ne fait que rallumer** (il ne déclenche aucun ordre par erreur) |
| Wi-Fi | l'adresse de la carte, reconnexion à la box depuis un téléphone |
| Historique | le **journal** des actions : quand, quoi, **qui** |
| Avancé | version du programme, redémarrage, **diagnostic** (mémoire libre, température de la puce, nombre de démarrages, cause du dernier) |

## L'application web

Sur le téléphone, la tablette ou le PC : `http://ADRESSE-DE-LA-CARTE/`. Cinq onglets : **Poêle** (la télécommande à l'écran), **Programmes**, **Extérieur**, **Réglages**, **Aide**.

| Poêle (sombre) | Extérieur | Réglages |
|---|---|---|
| <img src="photos-web/poele-telephone-sombre.png" width="230" alt="Poêle, thème sombre"> | <img src="photos-web/exterieur-telephone-clair.png" width="230" alt="Extérieur"> | <img src="photos-web/reglages-telephone-sombre.png" width="230" alt="Réglages"> |

| Aide (modes détaillés) | Poêle sur tablette |
|---|---|
| <img src="photos-web/aide-telephone-clair.png" width="230" alt="Aide"> | <img src="photos-web/poele-tablette-clair.png" width="330" alt="Poêle sur tablette"> |

- **Thème** clair ou sombre (selon l'appareil), réglable dans Réglages.
- **Nom de l'appareil** (Réglages) : c'est ce nom qui apparaît dans le journal (« Papa .23 ») pour savoir *qui* a fait une action. Sans nom, la carte le devine à partir du type de téléphone.
- **Aide** : les modes MAN, AUTO et ECO expliqués en détail, comme sur l'écran de la carte.

## Mises à jour et sauvegarde

- Mise à jour du firmware par Wi-Fi : [chapitre 6, §8](06-firmware.md).
- Le **chien de garde** redémarre la carte si le programme se bloque plus de 20 secondes ; le journal note les redémarrages et leur cause (Réglages, Avancé).
- Si le Wi-Fi disparaît plus de 5 minutes, la carte redémarre pour le retrouver ; pendant ce temps le thermostat et les programmes continuent de tourner.
- Gardez une copie de votre `secrets.h` et de votre `journal.txt` de captures (adresse et tables) : ce sont les deux éléments qui vous sont propres.

Suite : [9. Pour aller plus loin](09-aller-plus-loin.md)
