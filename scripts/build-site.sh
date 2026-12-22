#!/usr/bin/env bash
# Assemble le site GitHub Pages dans _site/ : page de présentation + démo simulée
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT="$ROOT/_site"

rm -rf "$OUT"
mkdir -p "$OUT"
cp "$ROOT/site/"* "$OUT/"
cp "$ROOT/frontend/public/"{favicon.svg,favicon.ico,apple-touch-icon.png} "$OUT/"
cp "$ROOT/docs/images/apercu-clair.png" "$OUT/apercu.png"
cp "$ROOT/frontend/node_modules/@fontsource-variable/hanken-grotesk/files/hanken-grotesk-latin-wght-normal.woff2" "$OUT/hanken-grotesk.woff2"

cd "$ROOT/frontend"
npm run type-check
npm run build-demo
echo "✓ Site prêt dans _site/"
