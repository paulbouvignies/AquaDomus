#pragma once

// ── Version ────────────────────────────────────────────────────────────────
#define FW_VERSION "1.0.0"

// ── GPIO — Relais (actifs LOW) ─────────────────────────────────────────────
#define RELAY_ZONE_1  26
#define RELAY_ZONE_2  27
#define RELAY_ZONE_3  14
#define RELAY_ZONE_4  13
#define RELAY_COUNT    4

// Tableau des pins dans l'ordre des zones (1-based → index 0-3)
static const uint8_t RELAY_PINS[RELAY_COUNT] = {
    RELAY_ZONE_1, RELAY_ZONE_2, RELAY_ZONE_3, RELAY_ZONE_4
};

// ── GPIO — LED status ──────────────────────────────────────────────────────
#define LED_PIN       2   // LED bleue intégrée DevKit

// ── GPIO — Bouton arrêt d'urgence ─────────────────────────────────────────
#define STOP_BTN_PIN  4   // NO câblé entre GPIO4 et GND (INPUT_PULLUP, actif LOW)

// ── WiFi ───────────────────────────────────────────────────────────────────
#define WIFI_BOOT_WAIT_MS   20000UL  // attente max au démarrage, puis on continue sans réseau
#define WIFI_RETRY_MS       30000UL  // délai entre deux tentatives de reconnexion

// ── Heure ──────────────────────────────────────────────────────────────────
#define NTP_SERVER       "pool.ntp.org"
#define DEFAULT_TIMEZONE "Europe/Paris"

// ── Météo ──────────────────────────────────────────────────────────────────
#define WEATHER_INTERVAL  1800000UL   // fetch OWM toutes les 30 min (ms)
#define WEATHER_RETRY     300000UL    // après un échec, nouvel essai dans 5 min (ms)
#define WEATHER_MAX_AGE   21600000UL  // au-delà de 6 h, la prévision est ignorée (ms)

// ── Mise à jour par WiFi ───────────────────────────────────────────────────
#define OTA_CONFIRM_MS   30000UL   // WiFi stable 30 s : la nouvelle version est validée
#define OTA_ROLLBACK_MS  300000UL  // pas de WiFi en 5 min : retour à la version précédente

// ── Ajustement saisonnier (%) ──────────────────────────────────────────────
#define SEASON_MIN  10
#define SEASON_MAX  200

// ── Watchdog ───────────────────────────────────────────────────────────────
#define LOOP_WDT_SECONDS  30          // redémarre (vannes fermées) si loop() se fige

// ── Fichiers LittleFS ──────────────────────────────────────────────────────
#define FILE_CONFIG    "/config.json"
#define FILE_SCHEDULES "/schedules.json"
#define FILE_HISTORY   "/history.json"
#define FILE_SKIPS     "/skips.json"
#define FILE_PAUSE     "/pause.json"

// ── Limites ────────────────────────────────────────────────────────────────
#define MAX_SCHEDULES  20
#define MAX_HISTORY    50
#define MAX_SKIPS      20
#define MAX_ZONE_DURATION  2400    // 40 min max par zone (secondes)
