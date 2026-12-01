#pragma once
// Copier ce fichier en secrets.h (il n'est jamais publie : voir .gitignore) puis l'adapter.

// Mot de passe pour les mises a jour par Wi-Fi (OTA). A changer.
#define OTA_MDP "a-changer"

// false = la carte n'emet RIEN vers le poele (ecoute et simulation seulement).
// Passer a true seulement apres l'autotest 12/12 et les verifications du tuto (chapitre 7).
#define EMISSION_AUTORISEE false

// Facultatif : adresse d'une API meteo locale (format de la station du jardin de l'auteur, voir chapitre 9).
// Vide = onglet Exterieur sans donnees.
// #define METEO_URL "http://192.168.1.50/meteo/api.php"
