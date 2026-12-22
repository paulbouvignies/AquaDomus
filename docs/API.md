# API REST — AquaDomus

Base URL : `http://<IP_ESP32>/api`

Toutes les requêtes/réponses sont en `application/json`.

> **Note implémentation** : ESPAsyncWebServer-esphome ne supporte pas les path parameters (`{id}`) de manière fiable. Toutes les routes paramétrées utilisent des **query parameters**.

---

## Ping

### GET /api/ping

Vérifie que le serveur répond.

**Réponse 200**
```json
{ "ok": true }
```

---

## Status global

### GET /api/status

Retourne l'état complet du système : zones, météo résumée, prochain cycle.

**Réponse**
```json
{
  "zones": [
    { "id": 1, "name": "Gazon",   "active": true,  "remaining": 420, "total": 600 },
    { "id": 2, "name": "Potager", "active": false, "remaining": 0,   "total": 0   },
    { "id": 3, "name": "Haies",   "active": false, "remaining": 0,   "total": 0   },
    { "id": 4, "name": "Arbres",  "active": false, "remaining": 0,   "total": 0   }
  ],
  "queue": [2],
  "weather": {
    "temp": 22.5,
    "description": "Partiellement nuageux",
    "icon": "02d",
    "rainNext24h": 1.2,
    "updatedAt": "2026-05-18T08:30:00"
  },
  "nextSchedule": {
    "id": 1,
    "name": "Matin gazon",
    "at": "2026-05-19T06:00:00",
    "skipped": false
  }
}
```

| Champ | Type | Description |
|---|---|---|
| `zones[].remaining` | int | Secondes restantes avant extinction auto (0 si inactive) |
| `zones[].total` | int | Durée demandée en secondes (0 si inactive) |
| `queue` | int[] | Zones en attente, dans l'ordre d'arrosage |
| `weather.rainNext24h` | float | Pluie cumulée prévue sur les 24 prochaines heures (mm) |
| `nextSchedule` | object\|null | Prochain programme planifié — `null` si aucun |
| `nextSchedule.skipped` | bool | `true` si la météo va déclencher un skip |

---

## Zones

### POST /api/zones/on?id=\<1-4\>&duration=\<s\>

Active une zone. Une seule zone peut être active à la fois.

| Paramètre | Type | Requis | Description |
|---|---|---|---|
| `id` | int | oui | Numéro de zone (1 à 4) |
| `duration` | int | non | Durée en secondes. `0` = infini (arrêt manuel). Défaut : 600 |

**Réponse 200**
```json
{ "ok": true, "zone": 1 }
```

**Réponse 409** (une autre zone est déjà active)
```json
{ "ok": false, "error": "zone_busy" }
```

**Réponse 400** (paramètre manquant ou hors plage)
```json
{ "ok": false, "error": "bad_request" }
```

---

### POST /api/zones/off?id=\<1-4\>

Désactive une zone. Si d'autres zones attendent dans `queue`, la suivante démarre ; pour tout arrêter, utiliser `stop-all`.

| Paramètre | Type | Requis | Description |
|---|---|---|---|
| `id` | int | oui | Numéro de zone (1 à 4) |

**Réponse 200**
```json
{ "ok": true, "zone": 1 }
```

---

### POST /api/zones/stop-all

Arrête immédiatement toutes les zones et vide la queue de séquençage.

**Réponse 200**
```json
{ "ok": true }
```

---

## Pause

### POST /api/pause?resumeOn=\<YYYY-MM-DD\>

Suspend tous les programmes. Ils reprennent seuls à minuit (heure locale) le jour indiqué, qui doit être futur. L'arrosage en cours et le contrôle manuel ne sont pas concernés.

`400 invalid_date` si la date est absente, invalide ou passée.

### DELETE /api/pause

Reprend les programmes immédiatement.

> `GET /api/status` expose `resumeOn` (date ou `null`) et `seasonPercent` (ajustement du mois en cours).

---

## Programmes

### GET /api/schedules

Liste tous les programmes.

**Réponse**
```json
[
  {
    "id": 1,
    "name": "Matin gazon",
    "enabled": true,
    "days": [1, 3, 5],
    "time": "06:00",
    "zones": [
      { "id": 1, "duration": 600 },
      { "id": 2, "duration": 900 }
    ],
    "rainSkip": true,
    "rainThreshold": 5.0,
    "lastRun": "2026-05-15T06:00:00",
    "lastSkip": null
  }
]
```

| Valeur `days` | Jour |
|---|---|
| 0 | Dimanche |
| 1 | Lundi |
| 2 | Mardi |
| 3 | Mercredi |
| 4 | Jeudi |
| 5 | Vendredi |
| 6 | Samedi |

---

### POST /api/schedules

Crée un nouveau programme. L'`id` est assigné automatiquement.

**Body**
```json
{
  "name": "Soir potager",
  "enabled": true,
  "days": [2, 4, 6],
  "time": "19:30",
  "zones": [
    { "id": 2, "duration": 1200 },
    { "id": 3, "duration": 600 }
  ],
  "rainSkip": true,
  "rainThreshold": 3.0
}
```

**Réponse 201**
```json
{ "ok": true, "id": 2 }
```

---

### PUT /api/schedules?id=\<n\>

Met à jour un programme existant. Le body doit contenir l'objet complet (pas de mise à jour partielle).

**Réponse 200**
```json
{ "ok": true }
```

**Réponse 404**
```json
{ "ok": false, "error": "not_found" }
```

---

### DELETE /api/schedules?id=\<n\>

Supprime un programme.

**Réponse 200**
```json
{ "ok": true }
```

---

## Météo

### GET /api/weather

Retourne les données météo en cache (mises à jour toutes les 30 min).

**Réponse**
```json
{
  "current": {
    "temp": 22.5,
    "feelsLike": 21.0,
    "humidity": 58,
    "description": "Partiellement nuageux",
    "icon": "02d",
    "windSpeed": 3.2
  },
  "forecast": [
    { "dt": "2026-05-18T12:00:00", "rain": 0.0,  "temp": 24.0 },
    { "dt": "2026-05-18T15:00:00", "rain": 0.5,  "temp": 23.5 },
    { "dt": "2026-05-18T18:00:00", "rain": 2.1,  "temp": 20.0 },
    { "dt": "2026-05-18T21:00:00", "rain": 3.8,  "temp": 17.0 }
  ],
  "rainNext24h": 6.4,
  "updatedAt": "2026-05-18T10:00:00"
}
```

Le tableau `forecast` contient jusqu'à 8 créneaux de 3h (24h). `rain` est la pluie en mm sur le créneau. Si `valid = false` côté ESP32 (pas encore fetché ou erreur OWM), la réponse est `null`.

---

### GET /api/weather/skips

Historique des 20 derniers skips automatiques.

**Réponse**
```json
[
  {
    "scheduleId": 1,
    "scheduleName": "Matin gazon",
    "skippedAt": "2026-05-14T06:00:00",
    "rainMeasured": 7.2,
    "threshold": 5.0
  }
]
```

---

## Configuration

### GET /api/config

Retourne la configuration générale.

**Réponse**
```json
{
  "zones": [
    { "id": 1, "name": "Gazon" },
    { "id": 2, "name": "Potager" },
    { "id": 3, "name": "Haies" },
    { "id": 4, "name": "Arbres" }
  ],
  "weather": {
    "apiKey": "****",
    "city": "Paris",
    "lat": 48.8566,
    "lon": 2.3522
  },
  "timezone": "Europe/Paris",
  "ntpServer": "pool.ntp.org"
}
```

> La clé API est masquée en lecture (`****`). Elle est réécrite uniquement si un nouveau champ `apiKey` non vide est envoyé.

---

### POST /api/config

Sauvegarde la configuration. Déclenche un nouveau fetch météo si la ville ou la clé API change.

**Body** (tous les champs sont optionnels — mise à jour sélective)
```json
{
  "zones": [
    { "id": 1, "name": "Gazon devant" }
  ],
  "weather": {
    "apiKey": "abc123xyz",
    "city": "Aix-en-Provence",
    "lat": 43.5297,
    "lon": 5.4474
  },
  "timezone": "Europe/Paris"
}
```

**Réponse 200**
```json
{ "ok": true }
```

---

### Ajustement saisonnier

Champ `season` de la configuration. `percent` s'applique toute l'année, ou `months` (janvier en premier) si `monthly` vaut `true`. Valeurs limitées à 10–200 %, durée plafonnée à 40 min par zone. N'affecte que les programmes.

```json
{ "season": { "monthly": false, "percent": 70, "months": [30,30,50,50,70,100,100,100,70,50,20,20] } }
```

---

## Historique

### GET /api/history

Retourne les 50 dernières sessions d'arrosage (ring buffer persistant sur LittleFS).

**Réponse**
```json
[
  {
    "zone": 1,
    "zoneName": "Gazon",
    "startedAt": "2026-05-18T06:00:00",
    "endedAt": "2026-05-18T06:10:00",
    "duration": 600,
    "trigger": "schedule",
    "scheduleId": 1
  },
  {
    "zone": 2,
    "zoneName": "Potager",
    "startedAt": "2026-05-17T19:30:00",
    "endedAt": "2026-05-17T19:50:00",
    "duration": 1200,
    "trigger": "manual",
    "scheduleId": null
  }
]
```

| Valeur `trigger` | Description |
|---|---|
| `manual` | Activé manuellement depuis l'interface |
| `schedule` | Déclenché par un programme planifié |

---

## Codes d'erreur

| Code HTTP | `error` | Description |
|---|---|---|
| 400 | `bad_request` | Paramètre manquant, hors plage, ou JSON invalide |
| 404 | `not_found` | Ressource inexistante (schedule id inconnu) |
| 409 | `zone_busy` | Tentative d'activation d'une zone quand une autre est déjà active |
| 500 | `internal_error` | Erreur interne ESP32 (lecture/écriture LittleFS) |
