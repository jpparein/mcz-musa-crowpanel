# Photos et vidéos à faire (liste de l'auteur)

Ce tuto est complet sans elles, mais elles le rendent beaucoup plus clair. Les captures de l'application web sont déjà faites automatiquement (`photos-web/`). Il reste ce qui demande un appareil photo ou un téléphone.

Format conseillé : photos **JPEG**, largeur 1600 px environ, bien éclairées, sans reflet sur l'écran. Nom du fichier = celui indiqué.

## Indispensables

| Fichier à créer (dans `docs/photos-carte/` sauf indication) | Contenu | Pour quel chapitre |
|---|---|---|
| `06-cablage-termine-dos.jpg` (FAIT) | le dos de la carte avec le CC1101 branché, fils fixés, vu de face | 2 |
| `07-cablage-cc1101-gros-plan.jpg` (FAIT) | le CC1101 et ses 7 fils, bien lisibles (une étiquette de couleur par fil si possible) | 2 |
| `08-dht22-branche.jpg` (FAIT) | la sonde DHT22 branchée sur UART1-OUT | 2 |
| `09-multimetre-3v3.jpg` | multimètre sur le trou 5 de J9 (3,3 V), **avant** de brancher le CC1101 | 2 |
| `10-ecran-poele-auto.jpg` (FAIT) | l'écran allumé, page Poêle en mode AUTO | 8 |
| `11-ecran-poele-man.jpg` | idem en MAN (flamme visible) | 8 |
| `12-ecran-programmes.jpg` | la page Programmes avec un programme créé | 8 |
| `13-ecran-exterieur.jpg` (FAIT) | la page Extérieur | 8 |
| `14-ecran-reglages.jpg` (FAIT) | la page Réglages | 8 |
| `15-ecran-wifi-portail.jpg` | l'écran qui explique la connexion au Wi-Fi « MCZ-Poele » | 6 |
| `16-installation-complete.jpg` | la carte, le poêle et la télécommande d'origine dans la même pièce (vue d'ensemble) | 0 ou 7 |

Autres photos déjà ajoutées : `23-tableau-broches-j9-j11.jpg`, `24-profil-fils-dupont.jpg`, `26-montage-final-mur.jpg` (photos-carte/), `25-ecran-accueil.jpg` (photos-ecran/). Les écrans sont dans `docs/photos-ecran/`.

## Utiles

| Fichier | Contenu | Chapitre |
|---|---|---|
| `17-telecommande-et-carte.jpg` | la télécommande d'origine à côté de la carte | 4 |
| `18-moniteur-serie-capture.png` | une **capture d'écran** du moniteur série pendant une capture réelle (`=== CAPTURE ===` + décodage) | 4 |
| `19-moniteur-serie-demarrage.png` | capture d'écran du démarrage : `CC1101 OK`, `AUTOTEST 12/12` | 6 |
| `20-poele-afficheur.jpg` | l'afficheur du poêle (flamme, ventilateurs) au moment d'un bip de confirmation | 7 |
| `21-poele-secours.jpg` | le panneau de secours du poêle et son sélecteur REMOTE / OFF (pour la sécurité) | 0 |
| `22-sonde-emplacement.jpg` | la sonde à son emplacement final dans la pièce | 2 |

## Vidéos courtes (30 s à 1 min, format paysage, téléphone en main)

1. **Premier appui** sur la télécommande avec le moniteur série visible : on voit la capture apparaître.
2. **Marche du poêle depuis l'écran** : on filme l'écran puis l'afficheur du poêle (bip + démarrage).
3. **Changement de flamme et de ventilateurs** depuis le téléphone (l'écran de la carte suit).
4. **Écran qui s'éteint la nuit** et qui se rallume au toucher.
5. **Mise à jour par Wi-Fi** : la commande `espota.py` qui monte à 100 %.

Ne montrez jamais à l'écran un mot de passe Wi-Fi ou le contenu de `secrets.h`.
