# 7. Premières émissions : piloter le poêle

[![🇬🇧 English](https://img.shields.io/badge/%F0%9F%87%AC%F0%9F%87%A7%20English-2456A6?style=for-the-badge)](07-premieres-emissions.en.md) [![🇫🇷 Français](https://img.shields.io/badge/%F0%9F%87%AB%F0%9F%87%B7%20Fran%C3%A7ais-41644A?style=for-the-badge)](07-premieres-emissions.md)

C'est le moment sensible : la carte va **envoyer des ordres au poêle**. On avance en petites étapes, **présent devant le poêle**, une fonction à la fois.

## Avant de commencer : la check-list

- [ ] Autotest `12/12` au démarrage (chapitre 6, §5).
- [ ] **Votre** adresse est dans `mcz_decode.h` (chapitre 5).
- [ ] Vos tables de contrôle ont été vérifiées sur vos captures (chapitre 5, §3 et §4).
- [ ] La télécommande d'origine est **éteinte ou sans piles** (sinon le poêle reçoit deux sources d'ordres).
- [ ] Vous êtes à côté du poêle, la carte à portée radio (quelques mètres pour un premier essai).
- [ ] Le poêle est dans un état **connu** : arrêté, ou en marche en MAN avec une flamme et des ventilateurs que vous connaissez.

## 1. Mettre l'écran dans le même état que le poêle

La carte n'a aucun moyen de **lire** l'état du poêle (il n'émet rien). Elle se souvient de ce qu'elle a envoyé. Au premier lancement, réglez donc l'écran sur l'état réel du poêle : mode, flamme, ventilateurs. Par exemple, poêle arrêté : le bouton marche/arrêt doit indiquer « arrêté ». Sans cela, le premier ordre enverra des valeurs que le poêle n'a pas.

Après un redémarrage, la carte **n'envoie aucun ordre de marche ou d'arrêt**. En AUTO et ECO, le thermostat reprend son réglage de puissance (trames sans bip).

## 2. Débloquer l'émission

Dans `secrets.h` :

```cpp
#define EMISSION_AUTORISEE true
```

Recompilez et envoyez (chapitre 6, §3 à §4 ou §8). Au redémarrage, le moniteur série doit afficher :

```
AUTOTEST generateur : 12/12 ; EMISSION : AUTORISEE
```

## 3. Les essais, dans l'ordre

Pour chaque ligne : faites l'action sur l'**écran de la carte** (ou sur la page web), **regardez et écoutez le poêle**.

| # | Action | Attendu | Si ça ne marche pas |
|---|---|---|---|
| 1 | **Marche** (bouton marche/arrêt) | le poêle **bipe** et démarre son cycle d'allumage | chapitre 10 : « Le poêle ne réagit pas » |
| 2 | Flamme + (en MAN) | bip ; la flamme change (avec 2 à 5 min de retard) | |
| 3 | Un ventilateur : niveau puis AUTO | bip ; le bruit change | |
| 4 | **Arrêt** | bip, le poêle lance son arrêt | |
| 5 | Mode **AUTO** puis **ECO** | bip à la sélection | |
| 6 | **NO AIR** (la lune) | flamme à 1 et, **5 minutes plus tard**, ventilateurs coupés | |

Le bip du poêle est votre **accusé de réception** : à chaque ordre venant de l'écran ou du téléphone, le poêle doit biper. Pas de bip = trame non reconnue.

> Une trame est envoyée **au plus toutes les 3 secondes** ; plusieurs touches rapprochées sont regroupées.

## 4. Ce qu'on teste ensuite (sur plusieurs jours)

| Test | Attendu |
|---|---|
| Thermostat **AUTO** | pièce plus froide que la consigne : la puissance monte d'**un cran par minute** jusqu'à 5. Pièce à la consigne ou plus chaude : elle descend d'un cran par minute jusqu'à 1 (le poêle **ne s'éteint pas**). |
| **ECO** | quand la consigne est tenue **20 minutes**, la carte envoie l'arrêt (veille). Le poêle se rallume quand la pièce perd **2 °C**, au moins 5 min après l'arrêt. |
| **Programme** de la semaine | à l'heure prévue, le poêle démarre/arrête, avec le mode, la flamme et les ventilateurs du programme |
| **Redémarrage** de la carte (débranchez-la un instant) | aucun ordre de marche ou d'arrêt au retour du courant ; en AUTO et ECO, le thermostat reprend son réglage (sans bip) |
| **Coupure Wi-Fi** | l'écran et le thermostat continuent de fonctionner ; l'application web revient dès que le Wi-Fi revient |

Le **journal** (Réglages, Journal, ou l'écran) garde les actions : qui (l'écran, un téléphone nommé, un programme, la carte) et quand.

## 5. Quand tout est bon

- Gardez `EMISSION_AUTORISEE true`.
- Réglez le **thermostat** à l'usage (consigne, ventilateurs en AUTO : réglage conseillé par la télécommande d'origine).
- N'oubliez pas les règles d'or : jamais de programme qui allume le poêle sans surveillance avant de l'avoir vu faire plusieurs jours.

Suite : [8. Utiliser au quotidien](08-utilisation.md)
