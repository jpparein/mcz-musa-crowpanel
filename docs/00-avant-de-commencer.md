# 0. Avant de commencer

[![🇬🇧 English](https://img.shields.io/badge/%F0%9F%87%AC%F0%9F%87%A7%20English-2456A6?style=for-the-badge)](00-avant-de-commencer.en.md) [![🇫🇷 Français](https://img.shields.io/badge/%F0%9F%87%AB%F0%9F%87%B7%20Fran%C3%A7ais-41644A?style=for-the-badge)](00-avant-de-commencer.md)

## Le principe en 4 phrases

1. Votre télécommande parle au poêle en **radio** (434,5 MHz), avec des trames qui contiennent l'**adresse** de la télécommande, la **flamme**, les **ventilateurs** et le **mode**.
2. Un module radio **CC1101** sait **écouter** ces trames (et en **émettre**).
3. On écoute **votre** télécommande, on lit son adresse, on vérifie que les règles de calcul des trames sont les mêmes que celles décrites ici.
4. Le firmware de la carte rejoue ensuite les mêmes trames avec la **même adresse** : le poêle croit que c'est sa télécommande. Il n'y a **rien à appairer**.

```
 Télécommande d'origine ──radio 434,5 MHz──▶ Poêle          (avant)

 CrowPanel + CC1101 ─────radio 434,5 MHz──▶ Poêle          (après)
   │  écran tactile
   └─ Wi-Fi ─▶ téléphone, tablette (application web servie par la carte)
```

## Ce dont vous avez besoin comme compétences

- Brancher quelques fils (7 pour la radio, 3 pour la sonde) : soudure conseillée mais pas obligatoire.
- Installer un logiciel en ligne de commande (Arduino CLI) et copier-coller des commandes.
- Rien d'autre : tout le code est fourni.

## Temps prévu

| Étape | Durée |
|---|---|
| Achat du matériel | quelques jours de livraison |
| Câblage | 1 heure |
| Outils + premier programme | 1 à 2 heures |
| Capture et décodage de la télécommande | 1 à 2 heures |
| Firmware, Wi-Fi, premiers essais | 2 heures |
| Validation de chaque fonction sur le poêle | quelques jours (le thermostat se juge à l'usage) |

## Sécurité : à lire vraiment

- Un poêle à pellets est un **appareil de chauffage avec une flamme**. Pendant tous les essais d'émission, **soyez présent**, le poêle sous les yeux, une fonction à la fois : marche/arrêt d'abord, puis la flamme, puis un ventilateur (à l'oreille).
- Le firmware est livré avec l'émission **bloquée** (`EMISSION_AUTORISEE false`). Vous ne la débloquez qu'au chapitre 7, après avoir vérifié l'autotest.
- Ne laissez **jamais** un automatisme (programme, thermostat) allumer le poêle sans surveillance tant que vous ne l'avez pas vu faire plusieurs jours de suite ce que vous attendez.
- Le poêle **n'émet rien** : la carte ne peut pas connaître son état réel. Elle affiche ce qu'elle a envoyé. Si quelqu'un appuie sur le panneau de secours du poêle, la carte ne le sait pas. Elle ne remplace pas les sécurités du poêle, qui restent actives.
- **Garde-fous à connaître** : après un redémarrage, la carte **n'envoie aucun ordre de marche ou d'arrêt** (en AUTO et ECO, le thermostat reprend simplement son réglage de puissance, sans bip) ; une trame est envoyée au plus toutes les 3 s.
- N'ouvrez pas le poêle et ne touchez pas à sa carte électronique : ce projet n'en a pas besoin.
- Ce projet n'a **aucun lien avec le fabricant**. Vérifiez que l'usage d'une télécommande alternative est compatible avec votre garantie.

## Ce que ce tuto ne couvre pas

- Le mode **TIMER** de la télécommande d'origine (non décodé). Les programmes horaires sont faits par la carte.
- Les autres marques de poêles : la **méthode** (chapitres 4 et 5, et [PROTOCOLE.md](PROTOCOLE.md)) est la même, mais les valeurs seront différentes.

Suite : [1. Matériel](01-materiel.md)
