# 12. Le résultat final

Voici ce que donne l'installation de l'auteur, une fois tout terminé : la carte au mur du salon, l'écran tactile qui pilote le poêle, et l'application sur les téléphones de la maison.

## Au mur

<img src="photos-carte/26-montage-final-mur.jpg" width="420" alt="La carte fixée au mur, sous une horloge, à côté d'étagères">

*Figure 12.1 : la carte dans son support mural à pinces. L'antenne du CC1101 dépasse en haut, le câble USB descend vers une prise murale, et la sonde DHT22 pend sous la carte. L'horloge et les étagères donnent l'échelle : l'écran fait 7 pouces (environ 15 × 9 cm d'image).*

## Les pages de l'écran

| Accueil | Poêle |
|---|---|
| <img src="photos-ecran/25-ecran-accueil.jpg" width="400" alt="Page Accueil"> | <img src="photos-ecran/10-ecran-poele-auto.jpg" width="400" alt="Page Poêle"> |
| **Extérieur** | **Réglages** |
| <img src="photos-ecran/13-ecran-exterieur.jpg" width="400" alt="Page Extérieur"> | <img src="photos-ecran/14-ecran-reglages.jpg" width="400" alt="Page Réglages"> |

*Figure 12.2 : les pages de l'écran, au mur. L'utilisation de chaque page est expliquée au [chapitre 8](08-utilisation.md).*

## Sur le téléphone

| Poêle | Programmes | Extérieur |
|---|---|---|
| <img src="photos-web/poele-telephone-clair.png" width="230" alt="Application, onglet Poêle"> | <img src="photos-web/programmes-telephone-clair.png" width="230" alt="Application, onglet Programmes"> | <img src="photos-web/exterieur-telephone-clair.png" width="230" alt="Application, onglet Extérieur"> |

*Figure 12.3 : l'application web, servie par la carte elle-même. Elle s'installe sur l'écran d'accueil du téléphone, avec son icône, et fonctionne aussi depuis l'extérieur de la maison (chapitre 8, §2).*

## En vidéo

*(à venir : un ordre donné sur l'écran, puis le bip du poêle)*

## Ce que ça coûte

| Élément | Prix indicatif |
|---|---|
| Carte Elecrow CrowPanel Advance 7" (DIS02170A) | 50 à 60 € |
| Module radio CC1101 433 MHz avec antenne | quelques euros |
| Sonde DHT22 | quelques euros |
| Fils Dupont | quelques euros |
| Support mural Lucrave (facultatif) | environ 20 € |
| Alimentation USB 5 V | souvent déjà à la maison |
| **Total** | **environ 70 à 100 €** |

## Le temps qu'il faut compter

Environ **une journée de travail** en tout (câblage, outils, capture de la télécommande, firmware), puis **quelques jours d'observation** pour valider le thermostat et les programmes à l'usage. Le détail est au [chapitre 0](00-avant-de-commencer.md#temps-prévu).

Si vous partez de zéro avec une autre carte, prévoyez plus : l'écran de la CrowPanel a demandé de nombreux essais avant d'être parfaitement stable ([PIEGES.md](PIEGES.md#écran-de-la-crowpanel)). Avec le firmware de ce dépôt, ce travail est déjà fait.

## Ce que fait l'installation, au quotidien

- Le poêle se pilote **depuis le mur, le téléphone ou la tablette**, comme avec la télécommande d'origine (marche, modes, flamme, ventilateurs, NO AIR, SLEEP).
- Le **thermostat** est dans la carte : en AUTO et ECO, elle règle le poêle d'après la température de la pièce.
- Les **programmes de la semaine** tournent sans serveur ni internet.
- Le **journal** dit qui a fait quoi, et quand.
- L'écran **s'éteint la nuit** et se rallume au toucher.

Retour au [README](../README.md)
