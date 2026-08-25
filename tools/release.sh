#!/usr/bin/env bash
#
# Baut die Firmware und legt die Dateien ab, die der Web-Installer
# ausliefert. Vorher tools/build-ui.sh laufen lassen, falls sich am
# Dashboard etwas geaendert hat.
#
# Das Partitionsschema ist nicht beliebig: min_spiffs gibt 1,9 MB je
# App-Slot statt 1,2 MB. Das Projekt nutzt kein SPIFFS - Einstellungen
# liegen in NVS, Sounds auf der SD-Karte - der Platz waere sonst
# verschenkt, und HTTPS fuer das Auto-Update passt ohne ihn nicht hinein.
#
set -euo pipefail
here="$(cd "$(dirname "$0")/.." && pwd)"
cd "$here"

bash tools/build-ui.sh

arduino-cli compile \
  --fqbn esp32:esp32:esp32:PartitionScheme=min_spiffs \
  --output-dir build firmware/birdbox

cp build/birdbox.ino.bin            docs/firmware/birdbox-app.bin
cp build/birdbox.ino.bootloader.bin docs/firmware/birdbox-bootloader.bin
cp build/birdbox.ino.partitions.bin docs/firmware/birdbox-partitions.bin

v=$(grep -oE '"[0-9]+\.[0-9]+\.[0-9]+"' firmware/birdbox/config.h | head -1 | tr -d '"')
echo
echo "Version laut config.h: $v"
echo "Noch anzupassen: docs/firmware/manifest.json, die Fusszeile von docs/index.html,"
echo "CHANGELOG.md - und danach ein GitHub-Release mit birdbox-app.bin als Anhang,"
echo "sonst findet die Box das Update nicht."
