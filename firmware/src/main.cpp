#include <Arduino.h>
#include <WiFi.h>
#include "esp_task_wdt.h"
#include "esp_ota_ops.h"
#include <ArduinoOTA.h>
#include <ESPmDNS.h>
#include <HTTPClient.h>
#include <ESPAsyncWebServer.h>
#include <time.h>
#include "esp_sntp.h"
#include "config.h"
#include "Storage.h"
#include "secrets.h"

#ifndef OTA_PASSWORD
#define OTA_PASSWORD "" // vide = mise à jour par WiFi désactivée
#endif

// Une version reçue par WiFi n'est validée qu'après vérification (checkNewFirmware)
extern "C" bool verifyRollbackLater() { return true; }

// ── Objets globaux ─────────────────────────────────────────────────────────
AsyncWebServer server(80);

// Le serveur web, loop() et la tâche météo tournent en parallèle.
// Tout accès à l'état partagé (zones, file, météo, fichiers) prend ce verrou.
static SemaphoreHandle_t stateMutex = nullptr;

struct StateLock {
    StateLock()  { xSemaphoreTakeRecursive(stateMutex, portMAX_DELAY); }
    ~StateLock() { xSemaphoreGiveRecursive(stateMutex); }
    StateLock(const StateLock&) = delete;
    StateLock& operator=(const StateLock&) = delete;
};

static volatile bool timeConfigDirty = false; // fuseau / NTP à réappliquer
static volatile bool weatherForce    = false; // fetch météo demandé
static volatile bool otaRunning      = false; // mise à jour en cours : aucun arrosage

static String resumeOn;            // pause des programmes : date de reprise, vide = pas de pause
static int    seasonPercent = 100; // ajustement saisonnier du mois en cours

// ── Zone state ─────────────────────────────────────────────────────────────
struct ZoneState {
    String name;
    bool active;
    uint32_t remaining;    // seconds remaining
    uint32_t total;        // durée demandée, pour afficher la progression
    unsigned long lastMs;  // millis() at last tick
    unsigned long startMs; // millis() when zone was turned on (for history)
    int scheduleId;           // -1 = manual, >0 = triggered by schedule
};

static ZoneState zones[RELAY_COUNT];

// ── Weather cache ──────────────────────────────────────────────────────────
struct ForecastSlot { String dt; float rain; float temp; };

struct WeatherCache {
    bool valid = false;
    float temp = 0, feelsLike = 0, windSpeed = 0;
    int humidity = 0;
    String description, icon, updatedAt;
    ForecastSlot forecast[8];
    int forecastCount = 0;
    float rainNext24h = 0;
    unsigned long lastSuccessMs = 0;
};

static WeatherCache weather;

// ── FIFO zone queue ─────────────────────────────────────────────────────────
struct QueueEntry { int zoneId; uint32_t duration; int scheduleId; };

static const int QUEUE_MAX = 20;
static QueueEntry zoneQueue[QUEUE_MAX];
static int qHead = 0, qTail = 0, qCount = 0;

bool queueEnqueue(QueueEntry e) {
    if (qCount >= QUEUE_MAX) return false;
    zoneQueue[qTail] = e;
    qTail = (qTail + 1) % QUEUE_MAX;
    qCount++;
    return true;
}

QueueEntry queueDequeue() {
    QueueEntry e = zoneQueue[qHead];
    qHead = (qHead + 1) % QUEUE_MAX;
    qCount--;
    return e;
}

void queueClear() { qHead = qTail = qCount = 0; }

// ── Scheduler state ─────────────────────────────────────────────────────────
static time_t lastScheduleMinute = -1;
void refreshNextScheduleCache(JsonDocument&); // forward declaration

// Cache du prochain arrosage — mis à jour 1×/min dans checkSchedules()
struct NextScheduleCache {
    bool    valid   = false;
    int     id      = -1;
    String  name;
    String  at;
    bool    skipped = false;
};
static NextScheduleCache cachedNext;

// ── Helpers ────────────────────────────────────────────────────────────────
void ledBlink(int times, int onMs = 100, int offMs = 100) {
    for (int i = 0; i < times; i++) {
        digitalWrite(LED_PIN, HIGH);
        delay(onMs);
        digitalWrite(LED_PIN, LOW);
        if (i < times - 1) delay(offMs);
    }
}

// L'horloge système démarre en 1970 : elle est valide une fois synchronisée
bool timeIsSet() { return time(nullptr) > 1700000000; }

// Epoch UTC → heure locale ISO 8601 (fuseau et heure d'été appliqués)
String toISO(time_t t) {
    struct tm tm;
    localtime_r(&t, &tm);
    char buf[32];
    strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%S", &tm);
    return String(buf);
}

// "HH:MM" → heure et minute ; false si le format est invalide
bool parseTime(const char* ts, int& hour, int& minute) {
    if (strlen(ts) < 5 || ts[2] != ':') return false;
    hour   = (ts[0] - '0') * 10 + (ts[1] - '0');
    minute = (ts[3] - '0') * 10 + (ts[4] - '0');
    return hour >= 0 && hour <= 23 && minute >= 0 && minute <= 59;
}

// Une prévision trop ancienne ne doit plus annuler d'arrosage
void expireWeather() {
    if (weather.valid && millis() - weather.lastSuccessMs > WEATHER_MAX_AGE) {
        weather.valid = false;
        Serial.println("[WEATHER] Prévision périmée, ignorée");
    }
}

bool anyZoneActive() {
    for (int i = 0; i < RELAY_COUNT; i++)
        if (zones[i].active) return true;
    return false;
}

int activeZoneId() {
    for (int i = 0; i < RELAY_COUNT; i++)
        if (zones[i].active) return i + 1;
    return 0;
}

void zonesToJson(JsonArray arr) {
    for (int i = 0; i < RELAY_COUNT; i++) {
        JsonObject z = arr.add<JsonObject>();
        z["id"]        = i + 1;
        z["name"]      = zones[i].name;
        z["active"]    = zones[i].active;
        z["remaining"] = zones[i].remaining;
        z["total"]     = zones[i].total;
    }
}

// ── History / skip logging ──────────────────────────────────────────────────
void appendHistory(int zoneIdx, uint32_t duration, int scheduleId) {
    if (!timeIsSet()) return;
    JsonDocument doc;
    if (!Storage::readArray(FILE_HISTORY, doc)) return;
    JsonArray arr = doc.as<JsonArray>();
    while ((int)arr.size() >= MAX_HISTORY) arr.remove(0);

    time_t end = time(nullptr);
    JsonObject e = arr.add<JsonObject>();
    e["zone"]      = zoneIdx + 1;
    e["zoneName"]  = zones[zoneIdx].name;
    e["startedAt"] = toISO(end - (time_t)duration);
    e["endedAt"]   = toISO(end);
    e["duration"]  = duration;
    e["trigger"]   = scheduleId > 0 ? "schedule" : "manual";
    if (scheduleId > 0) e["scheduleId"] = scheduleId;
    else                e["scheduleId"] = nullptr;

    Storage::writeJson(FILE_HISTORY, doc);
    Serial.printf("[HIST] Zone %d enregistrée (%us)\n", zoneIdx + 1, duration);
}

void logSkip(int schedId, const String& name, float rain, float threshold) {
    JsonDocument doc;
    if (!Storage::readArray(FILE_SKIPS, doc)) return;
    JsonArray arr = doc.as<JsonArray>();
    while ((int)arr.size() >= MAX_SKIPS) arr.remove(0);

    JsonObject e = arr.add<JsonObject>();
    e["scheduleId"]   = schedId;
    e["scheduleName"] = name;
    e["skippedAt"]    = toISO(time(nullptr));
    e["rainMeasured"] = rain;
    e["threshold"]    = threshold;

    Storage::writeJson(FILE_SKIPS, doc);
    Serial.printf("[SKIP] Programme %d sauté (%.1fmm >= %.1fmm)\n",
        schedId, rain, threshold);
}

// ── Zone control ───────────────────────────────────────────────────────────
void zoneOff(int idx) {
    if (idx < 0 || idx >= RELAY_COUNT) return;
    if (!zones[idx].active) return;
    digitalWrite(RELAY_PINS[idx], HIGH); // relais actif LOW
    zones[idx].active = false;
    appendHistory(idx, (millis() - zones[idx].startMs) / 1000, zones[idx].scheduleId);
    zones[idx].remaining  = 0;
    zones[idx].total      = 0;
    zones[idx].scheduleId = -1;
}

void zoneOn(int idx, uint32_t duration, int scheduleId = -1) {
    if (idx < 0 || idx >= RELAY_COUNT) return;
    duration = min(duration, (uint32_t)MAX_ZONE_DURATION);
    zones[idx].active     = true;
    zones[idx].remaining  = duration;
    zones[idx].total      = duration;
    zones[idx].lastMs     = millis();
    zones[idx].startMs    = zones[idx].lastMs;
    zones[idx].scheduleId = scheduleId;
    digitalWrite(RELAY_PINS[idx], LOW);
}

void stopAll() {
    queueClear();
    for (int i = 0; i < RELAY_COUNT; i++) zoneOff(i);
}

void tickZones() {
    for (int i = 0; i < RELAY_COUNT; i++) {
        if (!zones[i].active) continue;
        unsigned long now = millis();
        uint32_t elapsed = (uint32_t)((now - zones[i].lastMs) / 1000);
        if (elapsed == 0) continue;
        zones[i].lastMs += (unsigned long)elapsed * 1000UL;
        if (elapsed >= zones[i].remaining) {
            Serial.printf("[ZONE] Zone %d terminée\n", i + 1);
            zoneOff(i);
        } else {
            zones[i].remaining -= elapsed;
        }
    }
}

// ── Scheduler ──────────────────────────────────────────────────────────────

// Activate the next queued zone if no zone is currently running
void processQueue() {
    while (qCount > 0 && !anyZoneActive()) {
        QueueEntry e = queueDequeue();
        int idx = e.zoneId - 1;
        if (idx < 0 || idx >= RELAY_COUNT) continue;
        Serial.printf("[SCHED] File → Zone %d (%us)\n", e.zoneId, e.duration);
        zoneOn(idx, e.duration, e.scheduleId);
    }
}

// ── Pause et ajustement saisonnier ──────────────────────────────────────────
// "YYYY-MM-DD" → minuit local ce jour-là ; -1 si la date est invalide
time_t parseDate(const char* s) {
    int y, m, d;
    if (strlen(s) != 10 || sscanf(s, "%4d-%2d-%2d", &y, &m, &d) != 3) return -1;
    struct tm tm = {};
    tm.tm_year = y - 1900; tm.tm_mon = m - 1; tm.tm_mday = d; tm.tm_isdst = -1;
    time_t t = mktime(&tm);
    if (tm.tm_mon != m - 1 || tm.tm_mday != d) return -1; // ex. 31 février
    return t;
}

void loadPause() {
    JsonDocument doc;
    resumeOn = "";
    if (Storage::readJson(FILE_PAUSE, doc)) resumeOn = doc["resumeOn"] | "";
}

// Les programmes reprennent seuls à minuit, le jour choisi
bool isPaused() {
    if (resumeOn.isEmpty()) return false;
    if (time(nullptr) < parseDate(resumeOn.c_str())) return true;
    Serial.println("[PAUSE] Terminée, les programmes reprennent");
    resumeOn = "";
    Storage::removeFile(FILE_PAUSE);
    return false;
}

// Pourcentage du mois, depuis config.json
void refreshSeason() {
    JsonDocument cfg;
    Storage::Read r = Storage::read(FILE_CONFIG, cfg);
    if (r == Storage::Read::NoMemory) return; // garder la dernière valeur
    time_t now = time(nullptr);
    struct tm tm;
    localtime_r(&now, &tm);
    JsonVariant season = cfg["season"];
    int pct = (season["monthly"] | false) ? (season["months"][tm.tm_mon] | 100)
                                          : (season["percent"] | 100);
    seasonPercent = max(SEASON_MIN, min(SEASON_MAX, pct));
}

// Déjà traité pendant cette minute locale ? Couvre un redémarrage juste après
// le déclenchement et l'heure répétée au passage à l'heure d'hiver.
bool alreadyHandled(JsonVariant s, const String& nowIso) {
    for (const char* key : {"lastRun", "lastSkip"}) {
        const char* last = s[key] | "";
        if (strncmp(last, nowIso.c_str(), 16) == 0) return true; // YYYY-MM-DDTHH:MM
    }
    return false;
}

// Called once per minute — triggers matching enabled schedules
void checkSchedules() {
    if (!timeIsSet()) return;

    time_t epoch  = time(nullptr);
    time_t minute = epoch / 60;
    if (minute == lastScheduleMinute) return;
    lastScheduleMinute = minute;

    struct tm tmNow;
    localtime_r(&epoch, &tmNow);
    const String nowIso = toISO(epoch);
    int nowHour = tmNow.tm_hour, nowMin = tmNow.tm_min, nowWday = tmNow.tm_wday;

    JsonDocument doc;
    if (!Storage::readArray(FILE_SCHEDULES, doc)) {
        lastScheduleMinute = -1; // mémoire insuffisante : réessayer, ne pas rater l'heure
        return;
    }

    refreshSeason();
    const bool paused = isPaused();

    bool dirty = false;
    for (JsonVariant s : doc.as<JsonArray>()) {
        if (paused || !s["enabled"].as<bool>()) continue;

        int sHour, sMin;
        if (!parseTime(s["time"] | "", sHour, sMin)) continue;
        if (sHour != nowHour || sMin != nowMin) continue;

        bool dayMatch = false;
        for (JsonVariant d : s["days"].as<JsonArray>())
            if (d.as<int>() == nowWday) { dayMatch = true; break; }
        if (!dayMatch || alreadyHandled(s, nowIso)) continue;

        int schedId   = s["id"];
        String name   = s["name"] | "";
        bool rainSkip = s["rainSkip"] | false;
        float thresh  = s["rainThreshold"] | 5.0f;

        if (rainSkip && weather.valid && weather.rainNext24h >= thresh) {
            logSkip(schedId, name, weather.rainNext24h, thresh);
            s["lastSkip"] = nowIso;
            dirty = true;
            continue;
        }

        Serial.printf("[SCHED] Déclenchement programme %d (%s)\n", schedId, name.c_str());
        for (JsonVariant z : s["zones"].as<JsonArray>()) {
            uint32_t dur = z["duration"] | 0u;
            if (dur == 0) continue;
            dur = max(1u, dur * (uint32_t)seasonPercent / 100); // plafonné à 40 min par zoneOn
            queueEnqueue({z["id"] | 1, dur, schedId});
        }

        s["lastRun"] = nowIso;
        dirty = true;
    }

    if (dirty) Storage::writeJson(FILE_SCHEDULES, doc);

    // Mise à jour du cache nextSchedule (1 seule lecture fichier par minute)
    refreshNextScheduleCache(doc);
}

// Recalcule et met en cache le prochain arrosage (appelé 1×/min depuis checkSchedules)
void refreshNextScheduleCache(JsonDocument& schedDoc) {
    cachedNext.valid = false;
    if (!timeIsSet()) return;

    time_t now = time(nullptr);
    // Pendant une pause, chercher à partir du jour de reprise
    time_t from = now;
    if (!resumeOn.isEmpty()) from = max(now, parseDate(resumeOn.c_str()));
    struct tm tmFrom;
    localtime_r(&from, &tmFrom);

    int bestId = -1;
    time_t bestAt = 0;
    String bestName;
    bool bestSkipped = false;

    for (JsonVariant s : schedDoc.as<JsonArray>()) {
        if (!s["enabled"].as<bool>()) continue;
        int sHour, sMin;
        if (!parseTime(s["time"] | "", sHour, sMin)) continue;

        for (int d = 0; d <= 7; d++) {
            struct tm cand = tmFrom;
            cand.tm_mday += d;
            cand.tm_hour  = sHour;
            cand.tm_min   = sMin;
            cand.tm_sec   = 0;
            cand.tm_isdst = -1; // mktime choisit heure d'été ou d'hiver
            time_t at = mktime(&cand);
            if (at <= now) continue;

            bool dayMatch = false;
            for (JsonVariant day : s["days"].as<JsonArray>())
                if (day.as<int>() == cand.tm_wday) { dayMatch = true; break; }
            if (!dayMatch) continue;

            if (bestId < 0 || at < bestAt) {
                bestAt      = at;
                bestId      = s["id"];
                bestName    = s["name"] | "";
                // La prévision ne couvre que les prochaines 24 h
                bestSkipped = at - now <= 86400 &&
                              (s["rainSkip"] | false) && weather.valid &&
                              weather.rainNext24h >= (s["rainThreshold"] | 5.0f);
            }
            break;
        }
    }

    if (bestId >= 0) {
        cachedNext.valid   = true;
        cachedNext.id      = bestId;
        cachedNext.name    = bestName;
        cachedNext.at      = toISO(bestAt);
        cachedNext.skipped = bestSkipped;
    }
}

// ── Bouton arrêt d'urgence ─────────────────────────────────────────────────
static bool     btnLastState = HIGH;
static unsigned long btnLastMs  = 0;

// Retourne true si un arrêt d'urgence vient d'être déclenché
bool checkStopButton() {
    bool current = digitalRead(STOP_BTN_PIN);
    if (current == btnLastState) return false;
    if (millis() - btnLastMs < 50) return false; // anti-rebond 50 ms
    btnLastMs    = millis();
    btnLastState = current;
    if (current == LOW) { // front descendant = appui
        Serial.println("[BTN] Arrêt d'urgence physique");
        stopAll();
        return true;
    }
    return false;
}

// ── Init GPIO relais ────────────────────────────────────────────────────────
void initRelays() {
    for (int i = 0; i < RELAY_COUNT; i++) {
        digitalWrite(RELAY_PINS[i], HIGH); // OFF (actif LOW) avant de passer en sortie
        pinMode(RELAY_PINS[i], OUTPUT);
        digitalWrite(RELAY_PINS[i], HIGH);
    }
    Serial.println("[RELAY] 4 relais initialisés (OFF)");
}

// ── Init zones ─────────────────────────────────────────────────────────────
void initZones() {
    const char* defaults[RELAY_COUNT] = {"Zone 1", "Zone 2", "Zone 3", "Zone 4"};
    JsonDocument cfg;
    bool hasCfg = Storage::readJson(FILE_CONFIG, cfg);
    for (int i = 0; i < RELAY_COUNT; i++) {
        zones[i].name = (hasCfg && cfg["zones"][i]["name"].is<const char*>())
            ? cfg["zones"][i]["name"].as<String>() : defaults[i];
        zones[i].active     = false;
        zones[i].remaining  = 0;
        zones[i].total      = 0;
        zones[i].lastMs     = 0;
        zones[i].startMs    = 0;
        zones[i].scheduleId = -1;
    }
    Serial.println("[ZONE] Zones initialisées");
}

// ── WiFi ────────────────────────────────────────────────────────────────────
void initWiFi() {
    WiFi.mode(WIFI_STA);
    WiFi.onEvent([](WiFiEvent_t event, WiFiEventInfo_t info) {
        if (event == ARDUINO_EVENT_WIFI_STA_DISCONNECTED)
            Serial.printf("[WiFi] déconnecté raison %d\n",
                info.wifi_sta_disconnected.reason);
    });
    WiFi.setAutoReconnect(true);
    ledBlink(2, 300, 300);
    Serial.printf("[WiFi] Connexion à '%s'...\n", WIFI_SSID);
    WiFi.begin(WIFI_SSID, WIFI_PASS);
    unsigned long start = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - start < WIFI_BOOT_WAIT_MS)
        delay(250);
    if (WiFi.status() != WL_CONNECTED) {
        // Pas de redémarrage : zones, bouton et programmes doivent continuer
        Serial.println("[WiFi] Échec — démarrage sans réseau, nouvelles tentatives en fond");
        return;
    }
    Serial.printf("[WiFi] Connecté : %s  IP : %s\n",
        WiFi.SSID().c_str(), WiFi.localIP().toString().c_str());
    ledBlink(3, 80, 80);
}

// Relance la connexion si elle reste coupée (non bloquant)
void maintainWiFi() {
    static unsigned long lastTryMs = millis();
    if (WiFi.status() == WL_CONNECTED) { lastTryMs = millis(); return; }
    if (millis() - lastTryMs < WIFI_RETRY_MS) return;
    lastTryMs = millis();
    Serial.println("[WiFi] Nouvelle tentative de connexion");
    WiFi.disconnect();
    WiFi.begin(WIFI_SSID, WIFI_PASS);
}

// ── Heure (SNTP système, synchronisation en arrière-plan) ───────────────────
// Règles POSIX des fuseaux proposés dans Paramètres, heure d'été comprise
const char* posixTimezone(const String& name) {
    if (name == "Europe/London")       return "GMT0BST,M3.5.0/1,M10.5.0";
    if (name == "America/New_York")    return "EST5EDT,M3.2.0,M11.1.0";
    if (name == "America/Los_Angeles") return "PST8PDT,M3.2.0,M11.1.0";
    return "CET-1CEST,M3.5.0,M10.5.0/3"; // Europe/Paris, Europe/Berlin
}

void applyTimeConfig() {
    static char ntpServer[64]; // SNTP garde le pointeur : doit rester valide
    StateLock lock;
    JsonDocument cfg;
    Storage::readJson(FILE_CONFIG, cfg);
    String tz  = cfg["timezone"]  | DEFAULT_TIMEZONE;
    String ntp = cfg["ntpServer"] | NTP_SERVER;
    if (ntp.isEmpty() || ntp.length() >= sizeof(ntpServer)) ntp = NTP_SERVER;
    sntp_stop();
    strlcpy(ntpServer, ntp.c_str(), sizeof(ntpServer));
    configTzTime(posixTimezone(tz), ntpServer, NTP_SERVER);
    lastScheduleMinute = -1; // recalcule le prochain arrosage
    Serial.printf("[NTP] Fuseau %s, serveur %s\n", tz.c_str(), ntpServer);
}

// ── Weather fetch ───────────────────────────────────────────────────────────
// Télécharge la prévision dans doc. Retourne le code HTTP, ou -1 si JSON invalide.
int requestForecast(const String& apiKey, float lat, float lon, JsonDocument& doc) {
    String url = "http://api.openweathermap.org/data/2.5/forecast?lat=" +
                 String(lat, 4) + "&lon=" + String(lon, 4) +
                 "&appid=" + apiKey + "&units=metric&lang=fr&cnt=8";
    HTTPClient http;
    http.useHTTP10(true); // pas de réponse chunked : lecture directe du flux
    http.setConnectTimeout(5000);
    http.setTimeout(8000);
    http.begin(url);
    int code = http.GET();
    if (code == 200) {
        DeserializationError err = deserializeJson(doc, http.getStream());
        if (err || doc["list"][0].isNull()) {
            Serial.printf("[WEATHER] Réponse invalide : %s\n", err.c_str());
            code = -1;
        }
    } else {
        Serial.printf("[WEATHER] HTTP %d\n", code);
    }
    http.end();
    return code;
}

// Le verrou n'est jamais tenu pendant l'appel réseau
bool fetchWeather() {
    String apiKey = OWM_API_KEY;
    float lat = 48.8566f, lon = 2.3522f; // Paris
    {
        StateLock lock;
        JsonDocument cfg;
        if (Storage::readJson(FILE_CONFIG, cfg)) {
            lat = cfg["weather"]["lat"] | 48.8566f;
            lon = cfg["weather"]["lon"] | 2.3522f;
            String uiKey = cfg["weather"]["apiKey"] | "";
            if (!uiKey.isEmpty()) apiKey = uiKey;
        }
    }
    if (apiKey.isEmpty()) {
        Serial.println("[WEATHER] Aucune clé API (Paramètres ou secrets.h)");
        return false;
    }

    JsonDocument doc;
    int code = requestForecast(apiKey, lat, lon, doc);
    if (code == 401 && apiKey != OWM_API_KEY && strlen(OWM_API_KEY) > 0) {
        Serial.println("[WEATHER] Clé de Paramètres refusée, essai avec secrets.h");
        code = requestForecast(OWM_API_KEY, lat, lon, doc);
    }
    if (code != 200) return false;

    StateLock lock;
    JsonObject first = doc["list"][0];
    weather.temp        = first["main"]["temp"]       | 0.0f;
    weather.feelsLike   = first["main"]["feels_like"] | 0.0f;
    weather.humidity    = first["main"]["humidity"]   | 0;
    weather.windSpeed   = first["wind"]["speed"]      | 0.0f;
    weather.description = first["weather"][0]["description"] | "N/A";
    weather.icon        = first["weather"][0]["icon"]        | "01d";

    weather.rainNext24h  = 0;
    weather.forecastCount = 0;
    for (int i = 0; i < 8 && !doc["list"][i].isNull(); i++) {
        JsonObject slot = doc["list"][i];
        float rain = slot["rain"]["3h"] | 0.0f;
        weather.rainNext24h += rain;
        weather.forecast[i] = {
            toISO((time_t)(slot["dt"] | 0UL)),
            rain,
            slot["main"]["temp"] | 0.0f
        };
        weather.forecastCount++;
    }

    weather.updatedAt     = toISO(time(nullptr));
    weather.valid         = true;
    weather.lastSuccessMs = millis();
    Serial.printf("[WEATHER] T=%.1f°C pluie24h=%.1fmm\n",
        weather.temp, weather.rainNext24h);
    return true;
}

// Tâche dédiée : un appel lent ne retarde ni les vannes ni le bouton d'arrêt
void weatherTask(void*) {
    unsigned long lastTryMs = 0, waitMs = 0;
    for (;;) {
        bool due = weatherForce || millis() - lastTryMs >= waitMs;
        if (due && WiFi.status() == WL_CONNECTED && timeIsSet()) {
            weatherForce = false;
            waitMs    = fetchWeather() ? WEATHER_INTERVAL : WEATHER_RETRY;
            lastTryMs = millis();
        }
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

// ── Mise à jour par WiFi ────────────────────────────────────────────────────
// Version reçue par WiFi et pas encore validée ?
bool firmwarePending() {
    esp_ota_img_states_t state;
    return esp_ota_get_state_partition(esp_ota_get_running_partition(), &state) == ESP_OK &&
           state == ESP_OTA_IMG_PENDING_VERIFY;
}

// Valide la nouvelle version si le WiFi tient, sinon revient à la précédente.
// Un plantage avant validation provoque aussi ce retour (bootloader).
void checkNewFirmware() {
    static bool done = false;
    static unsigned long connectedMs = 0;
    if (done) return;
    if (!firmwarePending()) { done = true; return; }

    if (WiFi.status() != WL_CONNECTED) {
        connectedMs = 0;
        if (millis() > OTA_ROLLBACK_MS) {
            done = true;
            Serial.println("[OTA] Pas de WiFi : retour à la version précédente");
            { StateLock lock; stopAll(); }
            esp_ota_mark_app_invalid_rollback_and_reboot();
        }
        return;
    }
    if (connectedMs == 0) connectedMs = millis();
    if (millis() - connectedMs < OTA_CONFIRM_MS) return;
    done = true;
    esp_ota_mark_app_valid_cancel_rollback();
    Serial.println("[OTA] Nouvelle version validée");
}

void handleOTA() {
    static bool started = false;
    if (strlen(OTA_PASSWORD) < 12) return; // désactivée sans vrai mot de passe
    if (started) { ArduinoOTA.handle(); return; }
    if (WiFi.status() != WL_CONNECTED) return;

    ArduinoOTA.setPassword(OTA_PASSWORD);
    ArduinoOTA.setPartitionLabel("spiffs"); // interface web, jamais "userdata"
    ArduinoOTA.setMdnsEnabled(false);       // déjà géré par initWebServer
    ArduinoOTA.onStart([]() {
        StateLock lock;
        otaRunning = true;
        stopAll(); // vannes fermées pendant toute la mise à jour
        if (ArduinoOTA.getCommand() == U_SPIFFS) LittleFS.end(); // partition réécrite
        Serial.println("[OTA] Mise à jour en cours");
    });
    ArduinoOTA.onProgress([](unsigned int, unsigned int) { esp_task_wdt_reset(); });
    ArduinoOTA.onError([](ota_error_t e) {
        if (ArduinoOTA.getCommand() == U_SPIFFS) LittleFS.begin();
        otaRunning = false;
        Serial.printf("[OTA] Échec (%u)\n", e);
    });
    ArduinoOTA.begin();
    started = true;
    Serial.println("[OTA] Mise à jour par WiFi active");
}

// ── Serveur web ─────────────────────────────────────────────────────────────
void initWebServer() {
    // Les routes /api/* doivent être enregistrées AVANT serveStatic,
    // sinon le handler statique intercepte toutes les requêtes en premier.

    // GET /api/ping
    server.on("/api/ping", HTTP_GET, [](AsyncWebServerRequest* req) {
        req->send(200, "application/json",
            "{\"ok\":true,\"version\":\"" FW_VERSION "\",\"uptime\":" +
            String(millis() / 1000) +
            ",\"slot\":\"" + esp_ota_get_running_partition()->label +
            "\",\"confirmed\":" + (firmwarePending() ? "false" : "true") + "}");
    });

    // GET /api/status
    server.on("/api/status", HTTP_GET, [](AsyncWebServerRequest* req) {
        StateLock lock;
        JsonDocument doc;
        zonesToJson(doc["zones"].to<JsonArray>());
        JsonArray waiting = doc["queue"].to<JsonArray>(); // zones en attente, dans l'ordre
        for (int i = 0; i < qCount; i++)
            waiting.add(zoneQueue[(qHead + i) % QUEUE_MAX].zoneId);

        doc["seasonPercent"] = seasonPercent;
        if (resumeOn.isEmpty()) doc["resumeOn"] = nullptr;
        else                    doc["resumeOn"] = resumeOn;

        // nextSchedule — depuis le cache RAM (mis à jour 1×/min)
        if (cachedNext.valid) {
            doc["nextSchedule"]["id"]      = cachedNext.id;
            doc["nextSchedule"]["name"]    = cachedNext.name;
            doc["nextSchedule"]["at"]      = cachedNext.at;
            doc["nextSchedule"]["skipped"] = cachedNext.skipped;
        } else {
            doc["nextSchedule"] = nullptr;
        }

        // weather summary (simplified for status)
        if (weather.valid) {
            doc["weather"]["temp"]        = weather.temp;
            doc["weather"]["description"] = weather.description;
            doc["weather"]["icon"]        = weather.icon;
            doc["weather"]["rainNext24h"] = weather.rainNext24h;
            doc["weather"]["updatedAt"]   = weather.updatedAt;
        } else {
            doc["weather"] = nullptr;
        }
        String out;
        serializeJson(doc, out);
        req->send(200, "application/json", out);
    });

    // POST /api/zones/stop-all
    server.on("/api/zones/stop-all", HTTP_POST, [](AsyncWebServerRequest* req) {
        StateLock lock;
        stopAll();
        Serial.println("[ZONE] Arrêt urgence toutes zones");
        req->send(200, "application/json", "{\"ok\":true}");
    });

    // POST /api/zones/on?id=<1-4>&duration=<s>   (40 min max)
    server.on("/api/zones/on", HTTP_POST, [](AsyncWebServerRequest* req) {
        StateLock lock;
        if (!req->hasParam("id")) {
            req->send(400, "application/json", "{\"error\":\"missing id\"}");
            return;
        }
        int idx = req->getParam("id")->value().toInt() - 1;
        if (idx < 0 || idx >= RELAY_COUNT) {
            req->send(400, "application/json", "{\"error\":\"invalid zone\"}");
            return;
        }
        if (otaRunning) {
            req->send(503, "application/json", "{\"error\":\"updating\"}");
            return;
        }
        if (anyZoneActive()) {
            req->send(409, "application/json",
                "{\"ok\":false,\"error\":\"zone_busy\",\"activeZone\":" +
                String(activeZoneId()) + "}");
            return;
        }
        uint32_t duration = 600;
        if (req->hasParam("duration")) {
            int d = req->getParam("duration")->value().toInt();
            duration = (d > 0) ? (uint32_t)d : 600;
        }
        zoneOn(idx, duration);
        Serial.printf("[ZONE] Zone %d ON %us (manuel)\n", idx + 1, duration);
        req->send(200, "application/json",
            "{\"ok\":true,\"zone\":" + String(idx + 1) + "}");
    });

    // POST /api/zones/off?id=<1-4>
    server.on("/api/zones/off", HTTP_POST, [](AsyncWebServerRequest* req) {
        StateLock lock;
        if (!req->hasParam("id")) {
            req->send(400, "application/json", "{\"error\":\"missing id\"}");
            return;
        }
        int idx = req->getParam("id")->value().toInt() - 1;
        if (idx < 0 || idx >= RELAY_COUNT) {
            req->send(400, "application/json", "{\"error\":\"invalid zone\"}");
            return;
        }
        zoneOff(idx);
        Serial.printf("[ZONE] Zone %d OFF\n", idx + 1);
        req->send(200, "application/json",
            "{\"ok\":true,\"zone\":" + String(idx + 1) + "}");
    });

    // POST /api/zones/run-all?duration=<s>   — lance toutes les zones en séquence
    server.on("/api/zones/run-all", HTTP_POST, [](AsyncWebServerRequest* req) {
        StateLock lock;
        uint32_t duration = 600;
        if (req->hasParam("duration")) {
            int d = req->getParam("duration")->value().toInt();
            duration = (d > 0) ? (uint32_t)d : 600;
        }
        if (otaRunning) {
            req->send(503, "application/json", "{\"error\":\"updating\"}");
            return;
        }
        stopAll();
        for (int i = 0; i < RELAY_COUNT; i++)
            queueEnqueue({i + 1, duration, -1});
        Serial.printf("[ZONE] Run-all: %d zones × %us\n", RELAY_COUNT, duration);
        req->send(200, "application/json",
            "{\"ok\":true,\"zones\":" + String(RELAY_COUNT) +
            ",\"duration\":" + String(duration) + "}");
    });

    // POST /api/pause?resumeOn=<YYYY-MM-DD>   — suspend les programmes
    // L'arrosage en cours et le contrôle manuel ne sont pas concernés
    server.on("/api/pause", HTTP_POST, [](AsyncWebServerRequest* req) {
        StateLock lock;
        String date = req->hasParam("resumeOn") ? req->getParam("resumeOn")->value() : String();
        time_t resume = parseDate(date.c_str());
        if (resume < 0 || resume <= time(nullptr)) {
            req->send(400, "application/json", "{\"error\":\"invalid_date\"}");
            return;
        }
        JsonDocument doc;
        doc["resumeOn"] = date;
        if (!Storage::writeJson(FILE_PAUSE, doc)) {
            req->send(500, "application/json", "{\"error\":\"storage_error\"}");
            return;
        }
        resumeOn = date;
        lastScheduleMinute = -1; // recalcule le prochain arrosage
        Serial.printf("[PAUSE] Programmes suspendus, reprise le %s\n", date.c_str());
        req->send(200, "application/json", "{\"ok\":true}");
    });

    // DELETE /api/pause   — reprend tout de suite
    server.on("/api/pause", HTTP_DELETE, [](AsyncWebServerRequest* req) {
        StateLock lock;
        Storage::removeFile(FILE_PAUSE);
        resumeOn = "";
        lastScheduleMinute = -1;
        req->send(200, "application/json", "{\"ok\":true}");
    });

    // GET /api/schedules
    server.on("/api/schedules", HTTP_GET, [](AsyncWebServerRequest* req) {
        StateLock lock;
        JsonDocument doc;
        if (!Storage::readArray(FILE_SCHEDULES, doc)) {
            req->send(500, "application/json", "{\"error\":\"storage_error\"}");
            return;
        }
        String out;
        serializeJson(doc, out);
        req->send(200, "application/json", out);
    });

    // POST /api/schedules
    server.on("/api/schedules", HTTP_POST,
        [](AsyncWebServerRequest* req) {},
        nullptr,
        [](AsyncWebServerRequest* req, uint8_t* data, size_t len,
           size_t index, size_t total) {
            if (index + len < total) return;
            StateLock lock;
            JsonDocument body;
            if (deserializeJson(body, data, len) != DeserializationError::Ok) {
                req->send(400, "application/json", "{\"error\":\"invalid_body\"}");
                return;
            }
            JsonDocument doc;
            if (!Storage::readArray(FILE_SCHEDULES, doc)) {
                req->send(500, "application/json", "{\"error\":\"storage_error\"}");
                return;
            }
            int maxId = 0;
            for (JsonVariant v : doc.as<JsonArray>())
                if (v["id"].as<int>() > maxId) maxId = v["id"].as<int>();
            int newId = maxId + 1;
            body["id"]       = newId;
            body["lastRun"]  = nullptr;
            body["lastSkip"] = nullptr;
            doc.as<JsonArray>().add(body);
            if (!Storage::writeJson(FILE_SCHEDULES, doc)) {
                req->send(500, "application/json", "{\"error\":\"storage_error\"}");
                return;
            }
            lastScheduleMinute = -1; // recalcule le prochain arrosage
            req->send(201, "application/json",
                "{\"ok\":true,\"id\":" + String(newId) + "}");
        }
    );

    // PUT /api/schedules?id=<n>
    server.on("/api/schedules", HTTP_PUT,
        [](AsyncWebServerRequest* req) {},
        nullptr,
        [](AsyncWebServerRequest* req, uint8_t* data, size_t len,
           size_t index, size_t total) {
            if (index + len < total) return;
            StateLock lock;
            if (!req->hasParam("id")) {
                req->send(400, "application/json", "{\"error\":\"missing id\"}");
                return;
            }
            int id = req->getParam("id")->value().toInt();
            JsonDocument body;
            if (deserializeJson(body, data, len) != DeserializationError::Ok) {
                req->send(400, "application/json", "{\"error\":\"invalid_body\"}");
                return;
            }
            JsonDocument doc;
            if (!Storage::readArray(FILE_SCHEDULES, doc)) {
                req->send(500, "application/json", "{\"error\":\"storage_error\"}");
                return;
            }
            bool found = false;
            for (JsonVariant v : doc.as<JsonArray>()) {
                if (v["id"].as<int>() == id) {
                    body["id"] = id;
                    // Le formulaire n'envoie pas ces champs : ne pas les perdre
                    if (body["lastRun"].isNull())  body["lastRun"]  = v["lastRun"];
                    if (body["lastSkip"].isNull()) body["lastSkip"] = v["lastSkip"];
                    v.set(body);
                    found = true;
                    break;
                }
            }
            if (!found) {
                req->send(404, "application/json", "{\"ok\":false,\"error\":\"not_found\"}");
                return;
            }
            if (!Storage::writeJson(FILE_SCHEDULES, doc)) {
                req->send(500, "application/json", "{\"error\":\"storage_error\"}");
                return;
            }
            lastScheduleMinute = -1; // recalcule le prochain arrosage
            req->send(200, "application/json", "{\"ok\":true}");
        }
    );

    // DELETE /api/schedules?id=<n>
    server.on("/api/schedules", HTTP_DELETE, [](AsyncWebServerRequest* req) {
        StateLock lock;
        if (!req->hasParam("id")) {
            req->send(400, "application/json", "{\"error\":\"missing id\"}");
            return;
        }
        int id = req->getParam("id")->value().toInt();
        JsonDocument doc;
        if (!Storage::readArray(FILE_SCHEDULES, doc)) {
            req->send(500, "application/json", "{\"error\":\"storage_error\"}");
            return;
        }
        JsonArray arr = doc.as<JsonArray>();
        for (int i = 0; i < (int)arr.size(); i++) {
            if (arr[i]["id"].as<int>() == id) {
                arr.remove(i);
                if (!Storage::writeJson(FILE_SCHEDULES, doc)) {
                    req->send(500, "application/json", "{\"error\":\"storage_error\"}");
                    return;
                }
                lastScheduleMinute = -1; // recalcule le prochain arrosage
                req->send(200, "application/json", "{\"ok\":true}");
                return;
            }
        }
        req->send(404, "application/json", "{\"ok\":false,\"error\":\"not_found\"}");
    });

    // GET /api/config
    server.on("/api/config", HTTP_GET, [](AsyncWebServerRequest* req) {
        StateLock lock;
        JsonDocument doc;
        if (!Storage::readJson(FILE_CONFIG, doc)) {
            doc["weather"]["city"] = "Paris";
            doc["weather"]["lat"]  = 48.8566;
            doc["weather"]["lon"]  = 2.3522;
            doc["timezone"]  = "Europe/Paris";
            doc["ntpServer"] = NTP_SERVER;
            JsonArray arr = doc["zones"].to<JsonArray>();
            for (int i = 0; i < RELAY_COUNT; i++) {
                JsonObject z = arr.add<JsonObject>();
                z["id"]   = i + 1;
                z["name"] = zones[i].name;
            }
        }
        String out;
        serializeJson(doc, out);
        req->send(200, "application/json", out);
    });

    // POST /api/config
    server.on("/api/config", HTTP_POST,
        [](AsyncWebServerRequest* req) {},
        nullptr,
        [](AsyncWebServerRequest* req, uint8_t* data, size_t len,
           size_t index, size_t total) {
            if (index + len < total) return;
            StateLock lock;
            JsonDocument body;
            if (deserializeJson(body, data, len) != DeserializationError::Ok) {
                req->send(400, "application/json", "{\"error\":\"invalid_body\"}");
                return;
            }
            if (!Storage::writeJson(FILE_CONFIG, body)) {
                req->send(500, "application/json", "{\"error\":\"storage_error\"}");
                return;
            }
            timeConfigDirty = true;
            if (body["zones"].is<JsonArray>())
                for (int i = 0; i < RELAY_COUNT; i++)
                    if (body["zones"][i]["name"].is<const char*>())
                        zones[i].name = body["zones"][i]["name"].as<String>();
            weatherForce = true;
            req->send(200, "application/json", "{\"ok\":true}");
        }
    );

    // GET /api/weather  (full WeatherData shape)
    server.on("/api/weather", HTTP_GET, [](AsyncWebServerRequest* req) {
        StateLock lock;
        if (!weather.valid) {
            req->send(200, "application/json", "null");
            return;
        }
        JsonDocument doc;
        JsonObject cur = doc["current"].to<JsonObject>();
        cur["temp"]        = weather.temp;
        cur["feelsLike"]   = weather.feelsLike;
        cur["humidity"]    = weather.humidity;
        cur["description"] = weather.description;
        cur["icon"]        = weather.icon;
        cur["windSpeed"]   = weather.windSpeed;

        JsonArray fc = doc["forecast"].to<JsonArray>();
        for (int i = 0; i < weather.forecastCount; i++) {
            JsonObject s = fc.add<JsonObject>();
            s["dt"]   = weather.forecast[i].dt;
            s["rain"] = weather.forecast[i].rain;
            s["temp"] = weather.forecast[i].temp;
        }
        doc["rainNext24h"] = weather.rainNext24h;
        doc["updatedAt"]   = weather.updatedAt;

        String out;
        serializeJson(doc, out);
        req->send(200, "application/json", out);
    });

    // GET /api/weather/skips
    server.on("/api/weather/skips", HTTP_GET, [](AsyncWebServerRequest* req) {
        StateLock lock;
        JsonDocument doc;
        if (!Storage::readArray(FILE_SKIPS, doc)) {
            req->send(500, "application/json", "{\"error\":\"storage_error\"}");
            return;
        }
        String out;
        serializeJson(doc, out);
        req->send(200, "application/json", out);
    });

    // GET /api/history
    server.on("/api/history", HTTP_GET, [](AsyncWebServerRequest* req) {
        StateLock lock;
        JsonDocument doc;
        if (!Storage::readArray(FILE_HISTORY, doc)) {
            req->send(500, "application/json", "{\"error\":\"storage_error\"}");
            return;
        }
        String out;
        serializeJson(doc, out);
        req->send(200, "application/json", out);
    });

    // Fichiers statiques — enregistré APRÈS les routes /api/*
    server.serveStatic("/", LittleFS, "/").setDefaultFile("index.html");

    // SPA fallback / 404
    server.onNotFound([](AsyncWebServerRequest* req) {
        if (req->method() == HTTP_GET && !req->url().startsWith("/api/"))
            req->send(LittleFS, "/index.html", "text/html");
        else
            req->send(404, "application/json", "{\"error\":\"not_found\"}");
    });

    server.begin();

    if (MDNS.begin("aquadomus"))
        Serial.println("[mDNS] aquadomus.local actif");
    else
        Serial.println("[mDNS] Échec");
    MDNS.addService("http", "tcp", 80);

    Serial.printf("[HTTP] Serveur démarré — http://%s  (aquadomus.local)\n",
        WiFi.localIP().toString().c_str());
}

// ═══════════════════════════════════════════════════════════════════════════
void setup() {
    initRelays(); // en premier : vannes fermées avant toute attente

    Serial.begin(115200);
    delay(200);
    Serial.println("\n\n=== AquaDomus v" FW_VERSION " ===");

    stateMutex = xSemaphoreCreateRecursiveMutex();

    pinMode(LED_PIN, OUTPUT);
    digitalWrite(LED_PIN, LOW);

    pinMode(STOP_BTN_PIN, INPUT_PULLUP);
    Serial.printf("[BTN] Bouton arrêt d'urgence initialisé (GPIO %d)\n", STOP_BTN_PIN);

    if (!Storage::begin()) {
        while (true) { ledBlink(3, 100, 100); delay(500); }
    }
    Storage::listFiles();

    initZones();
    loadPause();
    initWiFi();
    applyTimeConfig();
    initWebServer();
    xTaskCreate(weatherTask, "weather", 10240, nullptr, 1, nullptr);

    esp_task_wdt_init(LOOP_WDT_SECONDS, true);
    esp_task_wdt_add(nullptr); // surveille loop()

    digitalWrite(LED_PIN, HIGH);
    Serial.println("[BOOT] Prêt.");
}

// ═══════════════════════════════════════════════════════════════════════════
void loop() {
    esp_task_wdt_reset();

    bool stopPressed;
    {
        StateLock lock;
        stopPressed = checkStopButton();
        tickZones();
        processQueue();
        expireWeather();
        checkSchedules();
    }
    if (stopPressed) {
        ledBlink(3, 60, 60);
        digitalWrite(LED_PIN, HIGH);
    }
    if (timeConfigDirty) {
        timeConfigDirty = false;
        applyTimeConfig();
    }
    maintainWiFi();
    checkNewFirmware();
    handleOTA();

    delay(10);
}
