⏺ Phase 1 terminée — zéro warning, zéro erreur.

Structure créée :

firmware/
├── platformio.ini        — esp32dev, LittleFS, 5 libs, C++17
├── src/
│   ├── config.h          — GPIO, constantes, chemins fichiers
│   ├── Storage.h         — read/write JSON sur LittleFS
│   └── main.cpp          — boot : relais OFF, LittleFS, WiFiManager, NTP, HTTP
└── data/
└── index.html        — page de test (remplacée par le build Vue)

Pour flasher l'ESP32 :
cd firmware

# Premier flash (firmware + filesystem)
~/.platformio/penv/bin/pio run -t uploadfs && \
~/.platformio/penv/bin/pio run -t upload

# Surveiller le port série
~/.platformio/penv/bin/pio device monitor

Au boot tu verras l'IP dans le moniteur série, et http://<IP>/api/ping répond immédiatement. Si c'est le premier démarrage, le hotspot
AquaDomus-Setup apparaît pour configurer le WiFi.
