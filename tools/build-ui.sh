#!/usr/bin/env bash
#
# Packt firmware/birdbox/ui/index.html gzip-komprimiert nach web_ui.h.
#
# Das Dashboard ist rund 75 kB Text und laege unkomprimiert genauso gross im
# Flash. Gzip bringt es auf etwa ein Drittel - der gewonnene Platz ist der
# Grund, warum HTTPS fuer das Auto-Update und die zweite Sprache ueberhaupt
# noch hineinpassen. Der Browser packt es selbst aus, das kostet den ESP32
# nichts: er schiebt die Bytes nur durch.
#
# Nach jeder Aenderung an ui/index.html ausfuehren. Die erzeugte web_ui.h
# wird mit eingecheckt, damit ein Build in der Arduino IDE ohne dieses
# Skript funktioniert.
#
set -euo pipefail

here="$(cd "$(dirname "$0")/.." && pwd)"
src="$here/firmware/birdbox/ui/index.html"
out="$here/firmware/birdbox/web_ui.h"

[ -f "$src" ] || { echo "Fehlt: $src" >&2; exit 1; }

# Die Sprachdatei wird an die Marke /*I18N*/ einmontiert, damit das
# Dashboard eine einzige Datei bleibt.
tmp=$(mktemp)
awk -v f="$here/firmware/birdbox/ui/i18n.js" '
  index($0, "/*I18N*/") > 0 { while ((getline line < f) > 0) print line; next }
  { print }
' "$src" > "$tmp"
src="$tmp"

raw=$(wc -c < "$src")
gzip -9 -n -c "$src" > /tmp/birdbox-ui.gz
gz=$(wc -c < /tmp/birdbox-ui.gz)

{
  echo "/*"
  echo " * web_ui.h - das Dashboard, gzip-komprimiert."
  echo " *"
  echo " * ERZEUGT von tools/build-ui.sh - nicht von Hand bearbeiten."
  echo " * Die Quelle liegt in ui/index.html."
  echo " *"
  echo " * $raw Bytes roh, $gz Bytes komprimiert."
  echo " */"
  echo "#pragma once"
  echo
  echo "#include <Arduino.h>"
  echo
  echo "const uint8_t INDEX_HTML_GZ[] PROGMEM = {"
  xxd -i < /tmp/birdbox-ui.gz
  echo "};"
  echo
  echo "const size_t INDEX_HTML_GZ_LEN = sizeof(INDEX_HTML_GZ);"
} > "$out"

rm -f /tmp/birdbox-ui.gz "$tmp"
echo "web_ui.h: $raw -> $gz Bytes ($(( 100 - gz * 100 / raw )) % gespart)"
