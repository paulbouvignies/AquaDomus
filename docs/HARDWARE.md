# Hardware — AquaDomus

![Vue 3D du boîtier ouvert, avec les composants câblés](../hardware/boitier-v3/apercu-v3.png)

<sub>Rendu 3D à titre indicatif. L'ordre des bornes et des broches varie selon les cartes : suivez les inscriptions sur les vôtres.</sub>

## Liste de matériel (BOM)

### Électronique

| Quantité | Composant | Référence indicative | Rôle |
|---|---|---|---|
| 1 | ESP32 DevKit v1 | 30 broches, 4 Mo | Microcontrôleur principal |
| 2 | Module relais 2 canaux 5V, optocoupleur, déclenchement à l'état bas | AZDelivery, relais SRD-05VDC | Commuter les 24V AC |
| 1 | Transformateur 24V AC | 1A min, boîtier fermé | Alimentation électrovannes |
| 1 | Chargeur USB 5V | 2A min | Alimentation ESP32 + relais |
| 1 | Porte-fusible en ligne et fusible | 1A temporisé | Protection de la ligne 24V AC |
| 4 | Électrovanne 24V AC | Hunter PGV / Orbit | Contrôle zones |
| 4 | Condensateur 100nF | Film, 100V min (ou X2 275V AC) | Snubber AC (protection relais) |
| 4 | Résistance 100Ω | 1/4W | Snubber AC |
| 1 | LED status | 3mm, bleue | Indicateur visuel |
| 1 | Résistance 330Ω | 1/4W | Série LED |
| 1 | Bouton-poussoir à visser | 12mm, momentané, NO | Arrêt de l'arrosage |

Un module de 4 relais convient aussi pour le câblage, mais pas pour les plots du boîtier v3.

### Câblage et montage

| Quantité | Composant | Référence indicative | Rôle |
|---|---|---|---|
| 4 | Borne à leviers 5 entrées | Wago 221-415 | Points communs 24V et 5V |
| 6 | Presse-étoupe avec écrou | PG7 (câble de 3 à 6,5mm) | Entrées de câbles |
| - | Câble rond 2 fils | 0.75mm² | Vannes et arrivée 24V AC |
| - | Fil souple | 0.25 à 0.5mm² | 5V et GND |
| - | Fils Dupont femelle-femelle | 20cm | Signaux ESP32 → relais |
| 12 | Vis | M2,5 × 6mm | Fixation des cartes |
| 4 | Vis à tête cylindrique et chevilles | 4mm | Fixation murale |

---

## Schéma de connexion ESP32 → Modules relais

```
ESP32 DevKit v1                  Module relais A (2 canaux)
┌─────────────────┐              ┌──────────────────────┐
│  GPIO 26 ───────┼──────────────┼─── IN1 (Zone 1)      │
│  GPIO 27 ───────┼──────────────┼─── IN2 (Zone 2)      │
│                 │              └──────────────────────┘
│                 │              Module relais B (2 canaux)
│                 │              ┌──────────────────────┐
│  GPIO 14 ───────┼──────────────┼─── IN1 (Zone 3)      │
│  GPIO 13 ───────┼──────────────┼─── IN2 (Zone 4)      │
│                 │              └──────────────────────┘
│  GPIO 2  ───────┼─── [330Ω] ──── [LED] ─── GND
│  GPIO 4  ───────┼─── [Bouton NO] ───────── GND
└─────────────────┘
```

Le 5V et le GND sont distribués par les bornes Wago, voir [Alimentation](#alimentation).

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
| GPIO 4  | Bouton d'arrêt | Input (pull-up interne) | LOW (vers GND) |

> **À vérifier avant de brancher le 24V** : lancez chaque zone depuis l'interface. Le relais doit cliquer au départ et à l'arrêt, car l'ESP32 commande en 3,3V des modules alimentés en 5V.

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
├── Fil A → Fusible 1A → Wago 1 → COM des 4 relais
└── Fil B → Wago 2 → Fil commun des 4 vannes

Relais Zone 1:
├── COM  → Fil A transfo
└── NO   → Fil zone Vanne 1
```

---

## Circuit snubber (protection relais)

Pour les charges AC inductives (solénoïdes), un snubber RC limite les pics de tension au moment de la coupure :

```
COM ──┬────── contact relais ──────┬── NO ── vanne
      └── [R 100Ω] ── [C 100nF] ───┘
```

Placer un snubber (résistance et condensateur en série) entre COM et NO de chaque relais utilisé, directement dans les bornes à vis du module. Il n'a pas de sens de branchement. L'arrosage fonctionne sans, mais les contacts s'usent plus vite et les parasites peuvent faire redémarrer l'ESP32.

Ne pas utiliser de condensateur électrolytique : il ne supporte pas l'AC.

---

## Alimentation

```
Secteur 230V AC
├── [Transformateur 24V AC 1A] → [Fusible 1A] → Relais → Électrovannes
└── [Chargeur USB 5V 2A]
        ├── 5V  → Wago 3 → ESP32 (VIN), modules relais A et B (VCC)
        └── GND → Wago 4 → ESP32 (GND), modules relais A et B (GND)
```

Le câble du chargeur est coupé, puis ses fils 5V et GND vont sur les bornes Wago. Vérifier la polarité au multimètre : les couleurs habituelles (rouge et noir) ne sont pas garanties. La LED et le bouton utilisent la deuxième broche GND de l'ESP32.

> Ne pas alimenter l'ESP32 par sa prise USB en production : utiliser VIN (5V). Débrancher le chargeur avant de connecter l'ESP32 à un ordinateur.

### Une seule prise pour tout ?

Le 24V AC ne doit **jamais** aller directement sur l'ESP32 ou les relais. Il faut un convertisseur **AC** 24V vers DC 5V, 2A. Un convertisseur DC-DC ne convient pas : une fois redressé, le 24V AC atteint environ 34V, et davantage quand le transformateur est à vide. Choisir un modèle qui accepte au moins 30V AC et, si sa sortie est réglable, la régler à 5,0V avant de brancher l'ESP32.

---

## Boîtier à imprimer

Les fichiers sont dans [`hardware/boitier-v3/`](../hardware/boitier-v3/).

| Fichier | Usage |
|---|---|
| `base-v3.stl` | Base |
| `couvercle-une-couleur.stl` | Couvercle, logo et nom gravés |
| `couvercle-multicouleur.3mf` | Couvercle, logo et nom en couleur |
| `boitier-v3.sc`, `boitier-v3.step` | Modèle modifiable (SolidCraft, autres logiciels de CAO) |

- **Dimensions** : 170 × 135 × 60 mm
- **Couvercle** : 6 clips. Pour l'ouvrir, glisser un tournevis plat dans l'encoche du bas.
- **Façade** : trou de 3,2 mm pour la LED, trou de 12,2 mm pour le bouton
- **Bas** : 6 trous de 12,8 mm pour 4 vannes, le 24V AC et le 5V
- **Fond** : 4 trous de 4,5 mm pour la fixation murale, à visser avant de monter les cartes
- **ESP32** : monté à l'envers, broches vers le haut

> **Usage intérieur ou abrité uniquement.** Ce boîtier n'a pas de joint et n'est pas étanche. Dehors, utiliser un boîtier du commerce IP65 d'au moins 170 × 135 × 60 mm. Aucun 230V dans le boîtier.

### Avant d'imprimer

Les plots suivent des entraxes courants, à comparer avec vos cartes :

| Carte | Entraxes des trous |
|---|---|
| Module 2 relais | 44,5 × 33,25 mm |
| ESP32 DevKit v1 | 47 × 23,5 mm |

Imprimez d'abord les 10 premiers millimètres de la base et posez vos cartes dessus. Pour corriger, modifiez `relay_px`, `relay_py`, `esp_px` et `esp_py` dans `boitier-v3.sc`, puis réexportez la base.

### Impression

- PETG conseillé, le PLA risque de casser au niveau des clips
- Buse de 0,4 mm, 4 parois, 30 % de remplissage
- Sans support, pièces déjà orientées (couvercle face contre plateau)

L'ajustement, les clips et l'impression n'ont pas encore été testés sur une pièce réelle.

---

## Notes de sécurité

- Le 24V AC est une tension basse — peu dangereux mais éviter les courts-circuits
- Le 230V secteur est dangereux — utiliser un transformateur avec boîtier fermé
- Placer un fusible 1A sur la ligne 24V AC, avant la borne qui alimente les relais
- Ne jamais mélanger 24V AC et 5V dans une même borne Wago, ni relier le GND 5V au commun des vannes
- Connecter la masse des modules relais à la masse ESP32 (GND commun)
- En cas de coupure WiFi ou reboot, toutes les vannes restent fermées (relais au repos = NO ouvert)
