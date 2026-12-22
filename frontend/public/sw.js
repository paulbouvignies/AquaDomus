// Service worker minimal — satisfait le critère d'installabilité PWA
// Pas de cache : l'app est servie depuis l'ESP32 sur le LAN local
self.addEventListener('install', () => self.skipWaiting())
self.addEventListener('activate', e => e.waitUntil(self.clients.claim()))
