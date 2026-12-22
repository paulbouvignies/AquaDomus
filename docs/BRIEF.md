# Brief — AquaDomus

## Contexte

Remplacement d'un panneau de contrôle Orbit existant par un système embarqué ESP32 avec interface web. Le système pilote 4 zones d'arrosage via électrovannes 24V AC. L'objectif est d'obtenir plus de flexibilité, un accès depuis n'importe quel appareil sur le réseau, et une automatisation intelligente basée sur la météo.

---

## Objectifs

| Priorité | Objectif |
|---|---|
| P0 | Contrôle manuel ON/OFF de chaque zone depuis le navigateur |
| P0 | Programmation d'arrosages planifiés (jours + heure + durée) |
| P1 | Skip automatique si pluie prévue (API météo) |
| P1 | Interface mobile-friendly accessible depuis le réseau local |
| P2 | Historique des arrosages |
| P2 | Mise à jour firmware OTA (sans câble USB) |

---

## Fonctionnalités détaillées

### Contrôle manuel

- Bouton ON/OFF par zone, activation immédiate
- Durée configurable avant extinction automatique (ex: 5, 10, 15, 30 min)
- Timer visible en temps réel dans l'interface
- Une seule zone active à la fois (protection pression réseau)
- Arrêt d'urgence toutes zones

### Programmation

- Plusieurs programmes possibles (ex: "Matin gazon", "Soir potager")
- Par programme :
  - Nom personnalisable
  - Jours de la semaine (ex: Lun / Mer / Ven)
  - Heure de déclenchement (ex: 06:30)
  - Durée par zone (chaque zone peut avoir une durée différente)
  - Activation / désactivation sans suppression
- Séquençage automatique : les zones s'arrosent l'une après l'autre

### Automatisation météo

- Source : OpenWeatherMap API (gratuit, 1000 appels/jour)
- Fetch toutes les 30 minutes des prévisions sur 24h
- Calcul de la pluie cumulée prévue (mm)
- Si pluie prévue > seuil configuré → le programme est sauté
- Le seuil est configurable par programme (défaut : 5 mm)
- Log de chaque skip avec raison et date

### Interface web

- SPA (Single Page Application) Vue 3 servie depuis l'ESP32
- Pages :
  - **Dashboard** — état en temps réel des 4 zones, météo résumée, prochain cycle
  - **Programmes** — liste et gestion des plannings
  - **Météo** — prévisions + historique des skips automatiques
  - **Paramètres** — noms des zones, clé OWM, timezone, WiFi
- Responsive (mobile + desktop)
- Pas de connexion internet requise pour l'UI (tout est sur l'ESP32)

### Connectivité

- L'ESP32 se connecte au WiFi de la maison (réseau local)
- Accès via IP locale : `http://192.168.x.x`
- Premier démarrage : hotspot de configuration (captive portal WiFiManager)
- Credentials WiFi sauvegardés sur LittleFS (persistants après reboot)

---

## Contraintes techniques

| Contrainte | Détail |
|---|---|
| Mémoire Flash ESP32 | 4 Mo — LittleFS alloué à 1.5 Mo, firmware ~1 Mo |
| RAM ESP32 | 520 Ko — JSON léger, pas de buffers inutiles |
| Courant GPIO | Max 12 mA par pin — driver relais obligatoire |
| Vannes | 24V AC, 0.25A par vanne — relais AC-rated |
| Une zone à la fois | Pas d'arrosage simultané (surpression) |
| Connexion internet | Requise uniquement pour OWM (fetch météo) |
| Stockage schedules | JSON sur LittleFS, max ~50 programmes |

---

## Hors périmètre (v1)

- Accès depuis internet (pas de reverse proxy / tunnel)
- Application mobile native
- Capteurs d'humidité sol
- Contrôle par voix (Alexa / Google Home)
- Multi-ESP32 / multi-zones > 4

---

## Définition de "terminé" (DoD)

- [ ] Les 4 zones se contrôlent manuellement depuis l'interface web
- [ ] Un programme planifié se déclenche à l'heure et s'arrête automatiquement
- [ ] Si pluie > seuil, le programme est skippé et l'événement est loggé
- [ ] L'interface est accessible depuis un téléphone sur le même WiFi
- [ ] Les programmes persistent après un reboot de l'ESP32
- [ ] Le firmware peut être mis à jour sans câble USB (OTA)
