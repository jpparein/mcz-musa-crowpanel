// Poele MCZ : necessaire pour que le telephone propose d'installer l'application.
// Rien n'est garde en copie : la page et les donnees viennent toujours de la carte (jamais d'etat perime).
self.addEventListener('install', function () { self.skipWaiting(); });
self.addEventListener('activate', function (e) { e.waitUntil(self.clients.claim()); });
self.addEventListener('fetch', function () { /* tout passe par le reseau */ });
