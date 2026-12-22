<div align="center">

<img src="frontend/public/favicon.svg" width="72" alt="">

# AquaDomus

**Un programmateur d'arrosage à fabriquer soi-même, piloté depuis le navigateur.**<br>
Un ESP32, quatre relais, aucune application à installer, aucun abonnement.

[![Licence MIT](https://img.shields.io/badge/licence-MIT-0b6394)](LICENSE)
![ESP32](https://img.shields.io/badge/ESP32-PlatformIO-0b6394)
![Vue 3](https://img.shields.io/badge/Vue_3-TypeScript-0b6394)

[Démo en ligne](https://paulbouvignies.github.io/AquaDomus/) · [Essayer](#essayer-sans-matériel) · [Installer](#installer-sur-un-esp32) · [Câbler](docs/HARDWARE.md) · [API](docs/API.md) · [Contribuer](#contribuer)

</div>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/images/apercu-sombre.png">
  <img src="docs/images/apercu-clair.png" alt="Accueil sur ordinateur pendant un arrosage, et sur téléphone avec le prochain arrosage">
</picture>

AquaDomus remplace un programmateur d'arrosage classique. L'ESP32 ouvre les électrovannes, lance les programmes à l'heure et sert lui-même l'interface web sur votre réseau local. Internet ne sert qu'à régler l'horloge et à lire la météo.

## Ce qu'il fait

- **Arroser à la main** : une zone ou toutes à la suite, de 5 à 40 minutes.
- **Programmer** : jours, heure et durée par zone. Les zones s'arrosent l'une après l'autre pour garder la pression.
- **Tenir compte de la pluie** : un programme s'annule si la pluie prévue sous 24 h atteint son seuil.
- **Suivre les saisons** : un pourcentage par mois ajuste la durée de tous les programmes.
- **Faire une pause** : les programmes s'arrêtent jusqu'à la date choisie, puis reprennent seuls.
- **Garder une trace** : les 50 derniers arrosages et les 20 dernières annulations.
- **Se mettre à jour par WiFi** : avec mot de passe et retour automatique à la version précédente en cas d'échec.

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/images/mobile-sombre.png">
  <img src="docs/images/mobile-clair.png" alt="Sur téléphone : arrosage en cours, modification d'un programme, historique et réglages">
</picture>

<picture>
  <source media="(prefers-color-scheme: dark)" srcset="docs/images/programmes-sombre.png">
  <img src="docs/images/programmes-clair.png" alt="Liste des programmes sur ordinateur">
</picture>

<sub>Captures réalisées avec les données de démonstration.</sub>

## Essayer sans matériel

L'interface démarre avec un contrôleur simulé. Il faut Node.js 22.12 ou plus récent.

```bash
git clone https://github.com/paulbouvignies/AquaDomus.git
cd AquaDomus/frontend
npm ci
npm run dev
```

Ouvrez ensuite <http://localhost:5173>.

## Installer sur un ESP32

### Matériel

Un ESP32 DevKit v1 (4 Mo), un module de 4 relais actifs à l'état bas, un transformateur 24 V AC et une alimentation 5 V. La liste complète et les schémas sont dans [docs/HARDWARE.md](docs/HARDWARE.md).

| Fonction | GPIO |
|---|---|
| Zones 1 à 4 | 26, 27, 14, 13 |
| Bouton d'arrêt (vers GND) | 4 |
| LED d'état | 2 |

Ces valeurs viennent de [`config.h`](firmware/src/config.h), qui fait foi. Adaptez-les à votre câblage avant de flasher.

> [!WARNING]
> Le transformateur se branche sur le secteur 230 V. Coupez le courant avant toute intervention et faites appel à une personne qualifiée en cas de doute.

### Logiciel

Il faut [PlatformIO](https://platformio.org/), [nvm](https://github.com/nvm-sh/nvm) avec Node.js 22, et une clé gratuite [OpenWeatherMap](https://openweathermap.org/api) pour la météo.

1. Créez votre fichier d'identifiants, puis renseignez le WiFi et la clé météo :

   ```bash
   cp firmware/src/secrets.example.h firmware/src/secrets.h
   ```

2. Installez les dépendances de l'interface :

   ```bash
   cd frontend && npm ci && cd ..
   ```

3. Branchez l'ESP32 en USB et déployez :

   ```bash
   ./scripts/deploy.sh --sans-sauvegarde
   ```

4. Ouvrez <http://aquadomus.local>. Dans Réglages, nommez vos zones et indiquez la latitude et la longitude du jardin.

Si `aquadomus.local` ne répond pas, l'adresse IP s'affiche avec `pio device monitor`, lancé depuis `firmware/`.

### Mettre à jour

```bash
./scripts/deploy.sh                                # par USB
./scripts/deploy.sh --wifi                         # sans câble
AQUADOMUS_HOST=192.168.1.100 ./scripts/deploy.sh   # par adresse IP
```

Le script compile tout et sauvegarde programmes et réglages dans `backups/` avant d'écrire sur l'ESP32. Une compilation ou une sauvegarde ratée arrête tout.

La mise à jour par WiFi demande un `OTA_PASSWORD` d'au moins 12 caractères dans `secrets.h`, puis un premier déploiement par USB. Les vannes se ferment pendant l'opération.

<details>
<summary>Vous venez d'une version sans partition <code>userdata</code> ?</summary>

Les programmes et réglages ont maintenant leur propre partition. Le premier déploiement les efface : restaurez ensuite le fichier de `backups/` depuis Réglages > Sauvegarde > Importer. L'historique n'est pas restauré.

</details>

## En cas de panne

| Situation | Comportement |
|---|---|
| WiFi coupé | Les programmes continuent. Reconnexion tentée toutes les 30 s. |
| Météo indisponible | Les programmes arrosent normalement. Une prévision de plus de 6 h est ignorée. |
| Redémarrage | Vannes fermées. Les programmes attendent que l'heure soit synchronisée. |
| Firmware figé | Redémarrage automatique après 30 s, vannes fermées. |
| Durée excessive | Aucune zone n'arrose plus de 40 min d'affilée. |

## Sécurité

L'interface et l'API n'ont **pas de mot de passe** : toute personne sur votre réseau peut lancer un arrosage. N'ouvrez pas le port de l'ESP32 sur Internet. Pour un accès à distance, passez par un VPN.

`secrets.h` et `backups/` contiennent vos identifiants ou votre clé météo. Git les ignore : gardez-les hors du dépôt.

## Comment ça marche

```mermaid
flowchart LR
  N[Navigateur] <-->|WiFi local| E[ESP32]
  M[OpenWeatherMap] -->|toutes les 30 min| E
  E --> R[4 relais] --> V[Électrovannes 24 V AC]
```

```
firmware/    API REST, programmes, météo et vannes (C++, PlatformIO)
frontend/    interface web (Vue 3, TypeScript, Tailwind CSS)
scripts/     déploiement et sauvegarde
docs/        câblage, API, cahier des charges
```

## Contribuer

Les idées, corrections et retours d'installation sont bienvenus. La [feuille de route](ROADMAP.md) liste les pistes ouvertes : nombre de zones variable, capteurs de pluie et d'humidité, compteur d'eau.

1. Créez une branche depuis `main`.
2. Vérifiez l'interface avec `npm run build` dans `frontend/`.
3. Vérifiez le firmware avec `pio run` dans `firmware/`.
4. Ouvrez une pull request qui décrit le changement et la façon de le tester.

Pour développer avec un vrai contrôleur, créez `frontend/.env.development.local` :

```ini
VITE_MOCK_API=false
VITE_ESP32_IP=192.168.1.100
```

## Licence

[MIT](LICENSE). La police [Hanken Grotesk](https://github.com/marcologous/hanken-grotesk) est distribuée sous licence SIL OFL 1.1.
