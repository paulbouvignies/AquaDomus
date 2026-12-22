#pragma once
#include <Arduino.h>
#include <LittleFS.h>
#include <ArduinoJson.h>
#include "config.h"

// ── Lecture / écriture JSON sur LittleFS ────────────────────────────────────
// LittleFS : interface web (réécrite par uploadfs)
// UserFS   : programmes, réglages, historique (jamais touchés par uploadfs)
static fs::LittleFSFS UserFS;

class Storage {
public:
    // Monte le filesystem — appeler une fois dans setup()
    static bool begin() {
        if (!LittleFS.begin(true)) {  // true = format si vierge
            Serial.println("[FS] Échec montage LittleFS");
            return false;
        }
        if (!UserFS.begin(true, "/userdata", 5, "userdata")) {
            Serial.println("[FS] Échec montage des données utilisateur");
            return false;
        }
        Serial.println("[FS] LittleFS monté");
        return true;
    }

    enum class Read { Ok, Missing, Invalid, NoMemory };

    static Read read(const char* path, JsonDocument& doc) {
        if (!UserFS.exists(path)) return Read::Missing;
        File f = UserFS.open(path, "r");
        if (!f) return Read::Missing;
        DeserializationError err = deserializeJson(doc, f);
        f.close();
        if (!err) return Read::Ok;
        Serial.printf("[FS] Lecture impossible (%s) : %s\n", path, err.c_str());
        return err == DeserializationError::NoMemory ? Read::NoMemory : Read::Invalid;
    }

    // Retourne false si le fichier n'existe pas ou si le JSON est invalide.
    static bool readJson(const char* path, JsonDocument& doc) {
        return read(path, doc) == Read::Ok;
    }

    // Charge un tableau JSON, vide si le fichier est absent ou invalide.
    // Retourne false si la mémoire manque : ne surtout pas réécrire le fichier.
    static bool readArray(const char* path, JsonDocument& doc) {
        Read r = read(path, doc);
        if (r == Read::NoMemory) return false;
        if (r != Read::Ok || !doc.is<JsonArray>()) doc.to<JsonArray>();
        return true;
    }

    // Écrit dans un fichier temporaire puis renomme : l'ancien contenu reste
    // intact si l'écriture échoue ou si le courant est coupé.
    static bool writeJson(const char* path, const JsonDocument& doc) {
        if (doc.overflowed()) {
            Serial.printf("[FS] Mémoire insuffisante, écriture annulée : %s\n", path);
            return false;
        }
        String tmp = String(path) + ".tmp";
        File f = UserFS.open(tmp.c_str(), "w");
        if (!f) {
            Serial.printf("[FS] Impossible d'ouvrir en écriture : %s\n", path);
            return false;
        }
        size_t expected = measureJson(doc);
        size_t written  = serializeJson(doc, f);
        f.close();
        if (written != expected || !UserFS.rename(tmp.c_str(), path)) {
            Serial.printf("[FS] Échec d'écriture : %s\n", path);
            UserFS.remove(tmp.c_str());
            return false;
        }
        Serial.printf("[FS] Écrit : %s (%u octets)\n", path, (unsigned)written);
        return true;
    }

    static void removeFile(const char* path) { UserFS.remove(path); }

    // Affiche les fichiers à la racine (debug)
    static void listFiles() {
        Serial.println("[FS] Contenu LittleFS :");
        File root = LittleFS.open("/");
        File file = root.openNextFile();
        while (file) {
            Serial.printf("  %-30s  %u octets\n", file.name(), (unsigned)file.size());
            file = root.openNextFile();
        }
    }
};
