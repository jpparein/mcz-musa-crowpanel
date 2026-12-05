# 5. Décoder et vérifier

[![🇬🇧 English](https://img.shields.io/badge/%F0%9F%87%AC%F0%9F%87%A7%20English-2456A6?style=for-the-badge)](05-decoder-et-verifier.en.md) [![🇫🇷 Français](https://img.shields.io/badge/%F0%9F%87%AB%F0%9F%87%B7%20Fran%C3%A7ais-41644A?style=for-the-badge)](05-decoder-et-verifier.md)

Vous avez un `analyse/journal.txt` avec une trentaine de captures. Ce chapitre fait trois choses : (1) lire l'adresse, (2) décoder chaque capture, (3) **vérifier que les règles de calcul des trames du dépôt s'appliquent à votre poêle**. C'est la vérification qui vous évite d'envoyer au poêle des trames fausses.

> Les scripts sont en Python 3 (aucune bibliothèque à installer). On les lance **depuis le dossier `analyse/`**, où se trouve `journal.txt`.

## 1. Décoder les captures

```powershell
cd analyse
python dec.py
```

Une ligne par capture : numéro, heure, et les 7 blocs de 12 bits bruts.

```
0 16:47:48.600 000100000000 100010000100 011111001010 101100001010 011111100010 101100010100 11101011010
1 16:48:48.605 000100000000 100010000100 011111001010 101101101100 011111100010 000110110100 01001101001
```

À lire ainsi : les **3 premiers blocs sont les mêmes partout** (c'est l'adresse de la télécommande) ; les blocs 4 et 5 portent l'état (flamme, ventilateurs, mode) ; les blocs 6 et 7 sont le contrôle. Le dernier bloc est parfois coupé d'un bit en fin de capture : c'est normal (le firmware le complète).

## 2. Mettre votre adresse dans le firmware

Dans `firmware/interface_v2/mcz_decode.h`, remplacez les trois lignes par **vos** trois premiers blocs :

```cpp
static const char MCZ_M1[] = "000100000000";   // <- vos valeurs
static const char MCZ_M2[] = "100010000100";
static const char MCZ_M3[] = "011111001010";
```

(Les valeurs du dépôt sont celles de ma télécommande : sans changement, votre poêle n'obéira pas.) Le poêle ne réagit qu'à la télécommande qu'il a **appairée** : en réutilisant l'adresse de la vôtre, la carte est reconnue sans aucun appairage.

> **Une seule télécommande à la fois.** Si vous gardez la télécommande d'origine allumée en même temps que la carte, le poêle recevra les ordres des deux. Pour l'usage normal, mettez la vraie télécommande de côté (ou sans piles).

## 3. Vérifier que les règles s'appliquent à votre poêle

Le contrôle (blocs 6 et 7) est une fonction **XOR-linéaire** de l'état : changer un champ (flamme, ventilateur, mode) ajoute **toujours la même différence** au contrôle. Le firmware s'appuie sur des **tables de différences** (`mcz_tables.h`) établies sur ma télécommande. Chez vous, ces tables sont soit identiques (même génération de télécommande : tant mieux), soit différentes (il faut alors les régénérer).

Test de linéarité sur vos captures, avec vos propres trames uniquement :

```powershell
python lin.py
```

Résultat attendu (exemple sur mes captures) :

```
trames distinctes 46
rang 15 incoherences 0
paires : 2070 justes, 0 fausses, 0 hors espace
```

| Lecture | Signification |
|---|---|
| `incoherences 0` | vos trames **sont** XOR-linéaires : la méthode s'applique |
| `justes` grand, `fausses 0` | toutes les paires de trames sont reproduites à l'identique |
| `incoherences` > 0 | une capture est abîmée (trame tronquée, parasite) : repérez-la, supprimez-la de `journal.txt`, relancez |
| `fausses` > 0 de manière systématique | votre télécommande n'est pas de la même famille : retour au [PROTOCOLE.md](PROTOCOLE.md), §9 |

Plus il y a de captures différentes, plus le « rang » monte ; avec 30 captures variées, on atteint 15 (ma valeur).

## 4. Comparer vos tables à celles du dépôt

Le firmware contient mes tables (`mcz_tables.h`). Pour savoir si elles valent aussi pour vous, **générez les vôtres** et comparez :

```powershell
python gen_tables.py
```

Attention : ce script **écrit** `firmware/interface_v2/mcz_tables.h` et `mcz_autotest.h` à partir de *vos* captures (il écrase les fichiers du dépôt). Faites d'abord une copie de sauvegarde de ces deux fichiers (`git` suffit : `git diff` montre la différence). Mettez votre adresse dans `mcz_decode.h` (§2) **avant** de lancer le script : il la reprend dans l'autotest.

- Comparez les **valeurs entre guillemets** de `mcz_tables.h` (l'autotest, lui, change toujours : ses cas sont tirés de vos captures). Si elles sont identiques (ou s'il manque seulement des valeurs que vous n'avez pas capturées) : votre télécommande suit les mêmes règles. Revenez à `mcz_tables.h` du dépôt (`git checkout firmware/interface_v2/mcz_tables.h`) ou gardez le vôtre, c'est équivalent.
- Si les tables diffèrent : **gardez les vôtres**. Ce sont elles qui font foi pour votre poêle ; le firmware calculera donc des trames adaptées à vos mesures.

> Mes captures ont servi à fabriquer mes tables ; si vous voulez les ajouter aux vôtres pour combler des trous (sur une télécommande de même famille uniquement), définissez la variable `MCZ_AVEC_TRAMES_AUTEUR=1` avant de lancer les scripts. Par défaut, seules **vos** captures sont utilisées.

## 5. L'autotest du firmware

Le firmware rejoue au démarrage 12 cas « trame réelle A → un champ change → trame réelle B » (`mcz_autotest.h`) et affiche :

```
AUTOTEST generateur : 12/12 ; EMISSION : BLOQUEE
```

C'est la ligne que vous guettez au chapitre 6 : **12/12** veut dire que le calcul des trames est exact sur les cas de test. L'autotest ne compare pas l'adresse (blocs 1 à 3) : il reste valable avec la vôtre. Si vous avez régénéré `mcz_autotest.h` à partir de vos captures, c'est **votre** jeu de test.

Si le résultat n'est pas 12/12, **l'émission reste bloquée**, même avec `EMISSION_AUTORISEE true` : des tables fausses ne peuvent pas partir vers le poêle. Le journal de la carte le note (« Autotest radio … : émission bloquée »).

## 6. Pour aller plus loin

- La structure complète d'une trame, le détail de chaque champ, les tables et un exemple pas à pas : [PROTOCOLE.md](PROTOCOLE.md).
- Le comportement des modes AUTO, ECO et NO AIR (quand la télécommande envoie quoi) : PROTOCOLE.md §6.
- Les erreurs déjà rencontrées sur la radio et le protocole : [PIEGES.md](PIEGES.md).

Suite : [6. Le firmware](06-firmware.md)
