# Hardware — AquaDomus

## Liste de matériel (BOM)

| Quantité | Composant | Référence indicative | Rôle |
|---|---|---|---|
| 1 | ESP32 DevKit v1 | ESP32-WROOM-32 | Microcontrôleur principal |
| 1 | Module relais 4 canaux | SRD-05VDC-SL-C | Commuter les 24V AC |
| 1 | Transformateur 24V AC | 1A min | Alimentation électrovannes |
| 1 | Alimentation 5V DC | 2A | Alimentation ESP32 + relais |
| 4 | Électrovanne 24V AC | Hunter PGV / Orbit | Contrôle zones |
| 4 | Condensateur 100nF | Céramique | Snubber AC (protection relais) |
| 4 | Résistance 100Ω | 1/4W | Snubber AC |
| 1 | LED status | 3mm, bleue | Indicateur visuel |
| 1 | Résistance 330Ω | 1/4W | Série LED |
| - | Câble 2 fils | 0.75mm² | Connexion vannes |
| - | Bornier à vis | 5 positions | Connexions terrain |

---

## Schéma de connexion ESP32 → Module relais

```
ESP32 DevKit v1                  Module Relais 4 canaux
┌─────────────────┐              ┌──────────────────────┐
│                 │              │                      │
│  GPIO 26 ───────┼──────────────┼─── IN1 (Zone 1)      │
│  GPIO 27 ───────┼──────────────┼─── IN2 (Zone 2)      │
│  GPIO 14 ───────┼──────────────┼─── IN3 (Zone 3)      │
│  GPIO 13 ───────┼──────────────┼─── IN4 (Zone 4)      │
│                 │              │                      │
│  GND ───────────┼──────────────┼─── GND               │
│  VIN (5V) ──────┼──────────────┼─── VCC               │
│                 │              │                      │
│  GPIO 2  ───────┼─── [330Ω] ──── [LED] ─── GND       │
│                 │              │                      │
└─────────────────┘              └──────────────────────┘
                                          │
                              ┌───────────┴───────────┐
                              │  Contacts NO/COM       │
                              │  (normalement ouverts) │
                              └───────────┬───────────┘
                                          │
                         ┌────────────────┴────────────────┐
                         │         24V AC (transformateur)  │
                         │                                  │
                    Zone 1 ── [Vanne 1]                     │
                    Zone 2 ── [Vanne 2]                     │
                    Zone 3 ── [Vanne 3]                     │
                    Zone 4 ── [Vanne 4]                     │
                         │                                  │
                         └──────────────────────────────────┘
                                    Fil commun (COM)
```

---

## GPIO mapping

### Utilisés (v1)

| GPIO | Fonction | Type | Niveau actif |
|---|---|---|---|
| GPIO 26 | Relais Zone 1 | Output | LOW (actif bas) |
| GPIO 27 | Relais Zone 2 | Output | LOW (actif bas) |
| GPIO 14 | Relais Zone 3 | Output | LOW (actif bas) |
| GPIO 13 | Relais Zone 4 | Output | LOW (actif bas) |
| GPIO 2  | LED status    | Output | HIGH           |

> **Actif bas** : le module relais s'active quand le signal GPIO passe à 0V. Le code initialise toutes les pins à HIGH au démarrage pour éviter une activation accidentelle.

### Disponibles pour extensions (v2)

| GPIO | Capacité | Usage suggéré |
|---|---|---|
| GPIO 32 | Output / ADC | Relais Zone 5 |
| GPIO 33 | Output / ADC | Relais Zone 6 |
| GPIO 34 | Input only (ADC) | Capteur de pluie (NC) |
| GPIO 35 | Input only (ADC) | Capteur humidité sol (analogique) |
| GPIO 21 | SDA (I²C) | Capteur humidité sol I²C (STEMMA) |
| GPIO 22 | SCL (I²C) | Capteur humidité sol I²C (STEMMA) |

---

## Câblage des électrovannes (24V AC)

Les électrovannes 24V AC standard (Hunter, Rain Bird, Orbit) ont 2 fils :
- **Fil commun** — partagé par toutes les vannes → branché sur un fil du transformateur 24V AC
- **Fil de zone** — un par vanne → branché sur le contact NO (Normally Open) du relais correspondant

L'autre fil du transformateur 24V AC est connecté au contact COM de chaque relais.

```
Transformateur 24V AC
├── Fil A → COM de tous les relais (via bornier)
└── Fil B → Fil commun de toutes les vannes

Relais Zone 1:
├── COM  → Fil A transfo
└── NO   → Fil zone Vanne 1
```

---

## Circuit snubber (protection relais)

Pour les charges AC inductives (solénoïdes), un snubber RC limite les pics de tension au moment de la coupure :

```
Contact relais
    ├──────────────────────┤
    │                      │
   [R 100Ω]           [Charge 24VAC]
    │                      │
   [C 100nF]               │
    │                      │
    └──────────────────────┘
```

Placer un snubber RC en parallèle sur chaque contact de relais.

---

## Alimentation

```
Secteur 230V AC
├── [Transformateur 24V AC 1A] → Électrovannes
└── [Alimentation 5V DC 2A]
        ├── ESP32 DevKit (via VIN)
        └── Module relais (VCC)
```

> Ne pas alimenter l'ESP32 via USB en production — utiliser VIN (5V).

---

## Boîtier recommandé

- Boîtier étanche IP65 minimum (installation extérieure ou garage)
- Dimensions minimales : 150 × 100 × 60 mm
- Presse-étoupes pour les câbles de vannes
- Fixation murale à proximité du collecteur de vannes

---

## Notes de sécurité

- Le 24V AC est une tension basse — peu dangereux mais éviter les courts-circuits
- Le 230V secteur est dangereux — utiliser un transformateur avec boîtier fermé
- Fusible 1A sur la ligne 24V AC recommandé
- Connecter la masse du module relais à la masse ESP32 (GND commun)
- En cas de coupure WiFi ou reboot, toutes les vannes restent fermées (relais au repos = NO ouvert)
