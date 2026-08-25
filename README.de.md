# birdbox

*[English version](README.md)*

Eine Box, die merkt, wenn jemand vorbeigeht, und mit einem Vogelruf antwortet. Der Radar
schaut dabei durch die geschlossene Frontplatte — kein Loch, keine Linse, keine Kamera
im Raum.

Läuft auf einem ESP32 **ohne eine einzige Fremdbibliothek**. Radartreiber, WAV-Player,
MQTT-Client und Web-Dashboard stehen alle in diesem Repository. ESP32-Board-Paket
installieren, Sketch öffnen, hochladen — mehr Werkzeug braucht es nicht.

## Ohne alles installieren

Die Projektseite flasht die Box direkt aus einem Chrome- oder Edge-Tab über USB:
**<https://leotrax3d.github.io/birdbox/>**. Das Repository brauchst du nur, wenn du
etwas ändern willst.

## Was sie kann

- **Anwesenheit, nicht Bewegung.** Ein HLK-LD2410C nimmt Atmung und kleinste Regungen
  wahr und sieht durch Kunststoff hindurch. Er merkt also auch jemanden, der still
  dasitzt, und braucht keine Öffnung im Gehäuse.
- **Spielt WAV-Dateien von einer microSD-Karte** über einen I2S-Verstärker. Kein
  MP3-Decoder — deshalb passt die Firmware überhaupt noch neben eine OTA-Reserve.
- **Web-Dashboard** für alles: Sound-Sets, Tagesplan, Sensorabgleich mit Live-Balken je
  Gate, Dateiupload, Sicherung und Firmware-Update über den Browser. **Deutsch und
  Englisch**, umschaltbar in der Kopfzeile.
- **Einrichtungsassistent**, der Strom, Karte, Sounds, Audio, Radar, Präsenz, Reichweite
  und Netzwerk der Reihe nach durchgeht — ein Verdrahtungsfehler fällt so auf, bevor das
  Gehäuse zu ist.
- **Home Assistant** über MQTT-Autodiscovery, samt echter Geräte-Auslöser.
- **Aktualisiert sich selbst** aus den GitHub-Releases.
- **Optionaler DHT11/DHT22** für Temperatur und Luftfeuchte.

## Bauteile

| Teil | Anmerkung |
|---|---|
| ESP32 DevKit V1 | 30-Pin-Variante |
| MAX98357A | I2S-Verstärker, 3,3 V nativ |
| microSD-Modul | SPI, **3,3 V** — 5-V-Module brauchen Pegelwandler |
| HLK-LD2410C | 24-GHz-Präsenzradar |
| Lautsprecher | 4 oder 8 Ω, 3 W |
| DHT11 oder DHT22 | optional |

### Verdrahtung

| Signal | ESP32 | |
|---|---|---|
| I2S DIN / BCLK / LRC | 22 / 26 / 25 | Verstärker |
| SPI MISO / MOSI / SCK / CS | 19 / 23 / 18 / 5 | SD-Karte |
| Radar OUT / RX / TX | 27 / 16 / 17 | LD2410C |
| DHT Daten | 4 | optional, auf dem Board `D4` |
| Status-LED | 2 | onboard |

Der Verstärker läuft an 5 V (VIN), SD-Modul und Radar an **3,3 V**. Die vollständige
Bauanleitung in zwölf Phasen, samt USB-C-Buchse und CC-Widerständen:
**[Build guide](https://leotrax3d.github.io/birdbox/guide/)** (englisch).

## Selbst bauen

```
git clone https://github.com/leotrax3d/birdbox.git
```

1. **ESP32-Board-Paket** in der Arduino IDE installieren
   (`https://espressif.github.io/arduino-esp32/package_esp32_index.json`).
2. Board **ESP32 Dev Module**, Partitionsschema **Minimal SPIFFS (1.9MB APP with OTA)**.
   Das Projekt benutzt kein SPIFFS, und der übliche 1,2-MB-Slot ist für den TLS-Stack
   des Selbstupdaters zu klein.
3. `firmware/birdbox/birdbox.ino` öffnen und hochladen. Keine Bibliotheken nötig.
4. WAV-Dateien auf eine FAT32-Karte. Mono, 22050 Hz, 16 Bit:
   ```
   ffmpeg -i in.mp3 -ac 1 -ar 22050 -c:a pcm_s16le -af loudnorm out.wav
   ```
5. Beim ersten Start öffnet die Box den Hotspot **Birdbox**, Passwort `birdbox123`.
   Verbinden — der Assistent öffnet sich von selbst, sonst `192.168.4.1` aufrufen.

Wird am Dashboard etwas geändert, ist die Quelle `firmware/birdbox/ui/index.html`;
danach `tools/build-ui.sh` laufen lassen, das die komprimierte `web_ui.h` erzeugt.

## Home Assistant

MQTT unter *System → MQTT* eintragen und Autodiscovery einschalten. Es erscheint ein
Gerät **Birdbox** mit Präsenz, Bewegung und Ruhe getrennt, beiden Distanzen, den
Signalstärken, Temperatur und Feuchte (falls ein DHT dranhängt), Zählern, einem
Master-Schalter und einem Lautstärkeregler.

**Geräte-Auslöser** stehen direkt im Automations-Editor unter *Wenn*: Bewegung erkannt,
Bewegung vorbei, Ruf gestartet, Ruf beendet, Duett-Antwort.

Kommandos gehen an `birdbox/cmd`: `play`, `stop`, `on`, `off`, `volume 12`, `set winter`.

## Selbstaktualisierung

Mit *Nach Updates suchen* fragt die Box einmal täglich bei GitHub nach und sagt im
Dashboard Bescheid, wenn es etwas Neueres gibt. **Installieren ist ein eigener Schalter
und bewusst aus:** Die Verbindung ist zwar verschlüsselt, das Zertifikat wird aber nicht
geprüft — wer in deinem Netz mitschneiden kann, könnte der Box theoretisch ein fremdes
Abbild unterschieben. Nachsehen ist gefahrlos, Einspielen ist deine Entscheidung.

Ein Release braucht `birdbox-app.bin` als Anhang; genau diese Datei sucht die Box.

## Lizenz

MIT — siehe [LICENSE](LICENSE). Die Projektseite bringt esp-web-tools (Apache-2.0) und
die Schriften selbst mit, statt sie von einem CDN zu laden; ein Besuch kontaktiert also
keinen fremden Server. Siehe [THIRD-PARTY.md](THIRD-PARTY.md).
