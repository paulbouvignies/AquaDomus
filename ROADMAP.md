# Roadmap — AquaDomus

---

## v1 — Implémentation initiale ✅

### Phase 1 — Infrastructure firmware ✅

- [x] Projet PlatformIO (`esp32dev`, LittleFS, C++17)
- [x] `config.h` — GPIO mapping, constantes
- [x] Boot : Serial, LittleFS, WiFi (`secrets.h`), SNTP
- [x] LED status au démarrage
- [x] Page web servie depuis LittleFS

### Phase 2 — Contrôle des zones ✅

- [x] GPIO OUTPUT, état initial HIGH (relais inactif = vannes fermées)
- [x] `zoneOn(id, duration)` / `zoneOff(id)` / `stopAll()`
- [x] Tick timer dans `loop()` — extinction automatique
- [x] Support durée infinie (`UINT32_MAX` comme sentinel)
- [x] Persistance de l'historique dans `history.json` (ring buffer 50 entrées)

### Phase 3 — API REST ✅

- [x] `GET /api/ping` — health check
- [x] `GET /api/status` — état zones + météo + prochain cycle
- [x] `POST /api/zones/on?id=&duration=` — activation zone
- [x] `POST /api/zones/off?id=` — désactivation zone
- [x] `POST /api/zones/stop-all` — arrêt d'urgence
- [x] CRUD `/api/schedules` (GET, POST, PUT?id=, DELETE?id=)
- [x] `GET /api/config` / `POST /api/config`
- [x] `GET /api/history`

> Routes paramétrées en query params (pas de path args) — contrainte ESPAsyncWebServer-esphome.

### Phase 4 — Scheduler FIFO ✅

- [x] `checkSchedules()` — déclenché 1×/min dans `loop()`
- [x] Queue FIFO (`{ zoneId, duration, scheduleId }`, max 20 entrées)
- [x] Séquençage automatique des zones d'un programme
- [x] Log de chaque déclenchement dans `history.json`
- [x] Cache RAM `NextScheduleCache` — évite la lecture LittleFS toutes les 2 s

### Phase 5 — Automatisation météo ✅

- [x] Fetch OpenWeatherMap `/forecast` toutes les 30 min
- [x] Parser ArduinoJson v7 — 8 créneaux de 3h (24h)
- [x] `rainNext24h` = somme des `rain.3h`
- [x] Skip automatique si `rainNext24h >= schedule.rainThreshold`
- [x] Log des skips dans `skips.json`
- [x] `GET /api/weather` / `GET /api/weather/skips`
- [x] Localisation configurable (lat/lon/city) — défaut : Paris

### Phase 6 — Frontend Vue 3 ✅

- [x] Scaffold Vue 3 + TypeScript + Pinia + Tailwind + Vue Router
- [x] Proxy Vite vers ESP32 pour le dev
- [x] Client API TypeScript avec types stricts
- [x] **Dashboard** — prochain arrosage, 4 zones avec décompte, météo résumée, 7 derniers jours
- [x] **Programmes** — liste, toggle enabled, formulaire création/édition, suppression
- [x] **Météo** — conditions actuelles, graphe barres 24h (CSS pur), historique skips
- [x] **Paramètres** — noms zones, clé OWM, localisation, timezone
- [x] Responsive mobile + desktop

### Phase 7 — Déploiement ✅

- [x] `scripts/deploy.sh` — build frontend + uploadfs + upload firmware
- [x] `secrets.h` exclu du dépôt (`.gitignore`)
- [x] Mise à jour par WiFi (`deploy.sh --wifi`)

---

## v2 — Améliorations futures

Classées par impact / complexité.

---

### Zones à la volée

**Problème** : le nombre de zones est actuellement hardcodé (`RELAY_COUNT = 4` dans `config.h`). Ajouter une zone nécessite de recompiler.

**Proposition** :
- Stocker le mapping GPIO → zone dans `config.json` (tableau `[{"zone":1,"gpio":26}, ...]`)
- Permettre jusqu'à 8 zones (GPIO disponibles sur DevKit)
- L'UI Paramètres expose un formulaire "Ajouter une zone" avec sélection du GPIO
- La suppression d'une zone désactive et archive ses programmes

---

### Recommandation de durée d'arrosage

**Problème** : l'utilisateur choisit la durée à l'aveugle. Sous-arroser brûle les plantes ; sur-arroser gaspille l'eau et favorise les maladies fongiques.

**Proposition** : assistant de configuration dans l'UI qui calcule une durée recommandée.

Inputs :
- Surface de la zone (m²)
- Type de sol : sableux (s'égoutte vite) / limoneux (équilibré) / argileux (retient l'eau)
- Type d'arroseur : asperseur rotatif (~10 L/min) / micro-asperseur (~3 L/min) / goutte-à-goutte (~2 L/h/goutteur × N)
- Type de végétation : gazon / potager / arbustes méditerranéens / arbres

Références de besoin hydrique en été (Provence) :
| Végétation | Besoin hebdomadaire |
|---|---|
| Gazon | 25–35 mm/semaine |
| Potager | 20–30 mm/semaine |
| Arbustes méditerranéens | 10–15 mm/semaine |
| Arbres adultes | 5–10 mm/semaine (arrosage profond 1×/semaine) |

Calcul : `durée (min) = besoin_hebdo (mm) × surface (m²) / (débit_arroseur (L/min) × sessions_par_semaine)`

(1 mm = 1 L/m²)

---

### Ajustement saisonnier automatique (coefficient ET0) — ✅ pourcentage global ou mensuel

**Problème** : les durées configurées en juillet sont excessives en mars.

**Proposition** :
- Appliquer un coefficient mensuel aux durées de programmes (configurable ou table par défaut)
- Table exemple pour Provence :

| Mois | Coefficient |
|---|---|
| Jan–Fév | 0.3 |
| Mar–Avr | 0.5 |
| Mai | 0.7 |
| Jun–Août | 1.0 |
| Sep | 0.7 |
| Oct | 0.5 |
| Nov–Déc | 0.2 |

---

### Compteur de volume d'eau

**Problème** : aucune visibilité sur la consommation réelle.

**Proposition** :
- Champ "Débit" (L/min) configurable par zone dans les Paramètres
- Calcul volume = `durée × débit` pour chaque session
- Affichage cumulé dans l'Historique : volume journalier / hebdomadaire / mensuel
- Widget Dashboard "Eau consommée ce mois"

---

### Capteur de pluie (rain sensor)

**Problème** : OWM donne la pluie prévue, pas la pluie tombée localement.

**Proposition** :
- Capteur NC (normalement fermé) sur un GPIO libre (ex. GPIO 34)
- Si humide → override du skip, programme retardé de 2h
- Couplé au capteur sol capacitif pour éviter les faux positifs

---

### Capteur d'humidité sol

**Proposition** :
- Sonde capacitive (ex. STEMMA Soil Sensor I²C) par zone
- Lecture de l'humidité avant chaque déclenchement
- Skip si `humidity > seuil_sol` configuré par zone
- Historique de l'humidité pour calibration

---

### Notifications push

**Proposition** :
- Webhook configurable (ntfy.sh, Pushover, Telegram Bot)
- Événements : arrosage démarré, terminé, skipé, erreur WiFi
- Intégration optionnelle — aucun service cloud requis si ntfy self-hosted

---

### Intégration Home Assistant

**Proposition** :
- Autodiscovery MQTT (broker configurable dans Paramètres)
- Topics : `aquadomus/zone/1/state`, `aquadomus/zone/1/command`
- Entités HA : switch par zone, sensor pluie, sensor température

---

### Interface multilingue (i18n)

**Proposition** :
- Vue i18n (vue-i18n) avec FR/EN au minimum
- Locale configurable dans Paramètres
- Dates/heures formatées selon la locale

---

### Vue calendrier des programmes

**Proposition** :
- Page Programmes : basculer entre vue liste (actuelle) et vue calendrier hebdomadaire
- Visualisation des conflits potentiels entre programmes
- Drag & drop pour changer l'heure d'un programme

---

## Contraintes matérielles à garder en tête

| Ressource | Disponible | Usage actuel |
|---|---|---|
| Flash LittleFS | 1.5 Mo | ~200 Ko (assets + données) |
| RAM | 520 Ko | ~40 Ko peak (JSON parse) |
| GPIO OUTPUT libres | GPIO 32, 33, 34\*, 35\* | Disponibles pour capteurs |
| Connexions I²C | GPIO 21 (SDA), 22 (SCL) | Libres |

\* GPIO 34 et 35 sont input-only sur ESP32 DevKit v1.
