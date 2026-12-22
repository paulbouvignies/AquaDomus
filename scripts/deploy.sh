#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
FRONTEND="$ROOT/frontend"
FIRMWARE="$ROOT/firmware"
HOST="${AQUADOMUS_HOST:-aquadomus.local}"
BACKUP=true
WIFI=false
for arg in "$@"; do
  case "$arg" in
    --sans-sauvegarde) BACKUP=false ;;
    --wifi) WIFI=true ;;
    *) echo "Usage : $0 [--wifi] [--sans-sauvegarde]" >&2; exit 2 ;;
  esac
done

# Lit un champ de /api/ping (vide si l'ESP32 ne répond pas)
ping_field() {
  curl -fsS -m 5 "http://$HOST/api/ping" 2>/dev/null |
    node -e 'let s="";process.stdin.on("data",d=>s+=d).on("end",()=>{try{console.log(JSON.parse(s)[process.argv[1]]??"")}catch{}})' "$1"
}

PIO_ENV=esp32dev
if $WIFI; then
  PIO_ENV=wifi
  OTA_PASS="$(sed -nE 's/^[[:space:]]*#define[[:space:]]+OTA_PASSWORD[[:space:]]+"([^"]*)".*/\1/p' "$FIRMWARE/src/secrets.h")"
  if [ "${#OTA_PASS}" -lt 12 ]; then
    echo "✗ Définir OTA_PASSWORD (12 caractères min.) dans firmware/src/secrets.h." >&2
    exit 1
  fi
  export AQUADOMUS_HOST="$HOST" AQUADOMUS_OTA_PASSWORD="$OTA_PASS"
  SLOT_BEFORE="$(ping_field slot || true)"
  if [ -z "$SLOT_BEFORE" ]; then
    echo "✗ $HOST injoignable, ou version trop ancienne : premier déploiement par USB requis." >&2
    exit 1
  fi
fi

echo "═══════════════════════════════════════"
echo "  AquaDomus — déploiement complet"
echo "═══════════════════════════════════════"

# ── 1. Build frontend ──────────────────────────────────────────────────────
echo ""
echo "▶ Build frontend Vue 3..."
cd "$FRONTEND"
export NVM_DIR="${NVM_DIR:-$HOME/.nvm}"
# shellcheck source=/dev/null
[ -s "$NVM_DIR/nvm.sh" ] && source "$NVM_DIR/nvm.sh"
nvm use 22
npm run build

# ── 2. Copie dans firmware/data ────────────────────────────────────────────
echo ""
echo "▶ Copie du build dans firmware/data/..."
rm -rf "$FIRMWARE/data"
mkdir -p "$FIRMWARE/data"
cp -r "$FRONTEND/dist/." "$FIRMWARE/data/"
echo "  Fichiers copiés :"
find "$FIRMWARE/data" -type f | sort | sed 's/^/    /'

# ── 3. Compilation (avant de toucher à l'ESP32) ────────────────────────────
echo ""
echo "▶ Compilation firmware et image web..."
cd "$FIRMWARE"
export PATH="$HOME/.platformio/penv/bin:$PATH"
pio run -e "$PIO_ENV"
pio run -e "$PIO_ENV" -t buildfs

# ── 4. Sauvegarde programmes + réglages ────────────────────────────────────
if $BACKUP; then
  echo ""
  echo "▶ Sauvegarde depuis http://$HOST..."
  TMP="$(mktemp -d)"
  trap 'rm -rf "$TMP"' EXIT
  if ! curl -fsS -m 15 "http://$HOST/api/config" -o "$TMP/config.json" ||
     ! curl -fsS -m 15 "http://$HOST/api/schedules" -o "$TMP/schedules.json"; then
    echo "✗ ESP32 injoignable : rien n'a été flashé." >&2
    echo "  Préciser AQUADOMUS_HOST=<ip>, ou utiliser --sans-sauvegarde." >&2
    exit 1
  fi
  mkdir -p "$ROOT/backups"
  FILE="$ROOT/backups/aquadomus-$(date +%Y%m%d-%H%M%S).json"
  # Même format que l'export de la page Réglages
  node -e '
    const fs = require("fs"), [dir, out] = process.argv.slice(1)
    const read = f => JSON.parse(fs.readFileSync(`${dir}/${f}.json`, "utf8"))
    const config = read("config"), schedules = read("schedules")
    if (!config || !Array.isArray(schedules)) throw new Error("réponse inattendue")
    fs.writeFileSync(out, JSON.stringify({ exportedAt: new Date().toISOString(), version: "1", config, schedules }, null, 2))
    console.log(`  ${schedules.length} programme(s) dans ${out}`)
  ' "$TMP" "$FILE"
fi

# ── 5. Upload firmware (en USB : avec la table de partitions) ──────────────
echo ""
echo "▶ Upload firmware..."
pio run -e "$PIO_ENV" -t upload

if $WIFI; then
  # La nouvelle version se valide après 30 s de WiFi stable. Sinon l'ESP32
  # revient seul à la précédente : ne pas envoyer l'interface avant.
  echo "  Redémarrage et vérification (jusqu'à 3 min)..."
  OK=false
  DEADLINE=$((SECONDS + ${AQUADOMUS_OTA_WAIT:-180}))
  while [ "$SECONDS" -lt "$DEADLINE" ]; do
    sleep 3
    SLOT="$(ping_field slot || true)"
    if [ -n "$SLOT" ] && [ "$SLOT" != "$SLOT_BEFORE" ] && [ "$(ping_field confirmed || true)" = "true" ]; then
      OK=true; break
    fi
  done
  if ! $OK; then
    echo "✗ Nouvelle version non validée. L'interface web n'a pas été envoyée." >&2
    echo "  Vérifier que l'ESP32 répond : http://$HOST" >&2
    exit 1
  fi
fi

# ── 6. Upload interface web ────────────────────────────────────────────────
echo ""
echo "▶ Upload de l'interface web..."
pio run -e "$PIO_ENV" -t uploadfs

echo ""
echo "✓ Déploiement terminé."
if $BACKUP && ! $WIFI; then
  echo "  Si les programmes ont disparu (premier passage à la nouvelle partition),"
  echo "  importer $FILE depuis Réglages > Importer une sauvegarde."
fi
