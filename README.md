# birdbox

*[Deutsche Fassung](README.de.md)*

A presence-triggered birdsong box. A 24 GHz radar notices someone walking past, and
the box answers with a bird call — through a closed front panel, with no visible sensor
and no camera in the room.

Runs on an ESP32 with **zero external libraries**. Everything — the radar driver, the
WAV player, the MQTT client, the web dashboard — is in this repository. Install the
ESP32 board package, open the sketch, press upload. That's the whole toolchain.

> The web interface and the build guide are in **German**. The code and this README are
> in English. If you need an English UI, open an issue — the strings all live in one file.

---

## What it does

- **Presence, not motion.** An HLK-LD2410C reads breathing and micro-movement through
  plastic. It sees someone standing still, and it doesn't need line of sight through a
  hole in the case.
- **Plays a WAV from a microSD card** over an I2S amplifier. No MP3 decoder, which is
  why the firmware still fits in an OTA-capable partition (see the [dashboard reference](https://leotrax3d.github.io/birdbox/dashboard/)).
- **Web dashboard** for everything: sound sets, volume schedule, sensor tuning with a
  live per-gate bar display, file upload, backup, and over-the-air firmware updates.
- **Setup wizard** that checks each part in turn — power, card, sounds, audio, radar,
  presence, range, network — so a wiring mistake surfaces before the case is closed.
- **Home Assistant** via MQTT autodiscovery, including proper device triggers.
- **Optional DHT11/DHT22** for temperature and humidity.

## Hardware

| Part | Notes |
|---|---|
| ESP32 DevKit V1 | 30-pin variant |
| MAX98357A | I2S class-D amplifier, 3.3 V native |
| microSD module | SPI, **3.3 V** — 5 V modules need level shifting |
| HLK-LD2410C | 24 GHz presence radar |
| Speaker | 4 or 8 Ω, 3 W |
| DHT11 or DHT22 | optional |

### Wiring

| Signal | ESP32 | |
|---|---|---|
| I2S DIN / BCLK / LRC | 22 / 26 / 25 | amplifier |
| SPI MISO / MOSI / SCK / CS | 19 / 23 / 18 / 5 | SD card |
| Radar OUT / RX / TX | 27 / 16 / 17 | LD2410C |
| DHT data | 4 | optional, `D4` on the board |
| Status LED | 2 | onboard |

The amplifier runs on 5 V (VIN), the SD module and the radar on **3.3 V**. Full
step-by-step assembly instructions, including the USB-C socket and the CC resistors:
the [build guide](https://leotrax3d.github.io/birdbox/guide/).

## Install without a toolchain

The project page can flash the board straight from a Chrome or Edge tab over USB:
**<https://leotrax3d.github.io/birdbox/>**. Nothing to install, and no reason to clone
this repository unless you want to change something.

## Building it yourself

```
git clone https://github.com/leotrax3d/birdbox.git
```

1. Install the **ESP32 board package** in the Arduino IDE
   (`https://espressif.github.io/arduino-esp32/package_esp32_index.json`).
2. Board **ESP32 Dev Module**, partition scheme **Minimal SPIFFS (1.9MB APP with OTA)**.
   The project never touches SPIFFS, and the default 1.2 MB app slot is too small for
   the TLS stack the self-updater needs.
3. Open `firmware/birdbox/birdbox.ino` and upload. No libraries to install.
4. Put WAV files on a FAT32 microSD card. Mono, 22050 Hz, 16 bit:
   ```
   ffmpeg -i in.mp3 -ac 1 -ar 22050 -c:a pcm_s16le -af loudnorm out.wav
   ```
5. On first boot the box opens the access point **Birdbox** (password `birdbox123`).
   Connect, and the setup wizard opens by itself — otherwise browse to `192.168.4.1`.

## Home Assistant

Enable MQTT in *System → MQTT* and switch on autodiscovery. A device **Birdbox**
appears with:

| Entity | |
|---|---|
| `binary_sensor.*_presence` | occupancy — the one you build automations on |
| `binary_sensor.*_moving` / `_still` | walking past vs. sitting there |
| `sensor.*_distance`, `_movdist`, `_stilldist` | centimetres |
| `sensor.*_movenergy`, `_stillenergy` | raw signal strength, diagnostic |
| `sensor.*_temperature`, `_humidity` | only if a DHT is connected |
| `sensor.*_triggers`, `_plays`, `_rssi` | counters, diagnostic |
| `switch.*_enabled` | mute the box without losing presence detection |
| `number.*_volume` | volume slider |

**Device triggers** show up directly in the automation editor under *When*:
motion detected, motion cleared, playback started, playback ended, duet reply.

Commands go to `birdbox/cmd`: `play`, `stop`, `on`, `off`, `volume 12`, `set winter`.

## Notable behaviour

- **Ambient mode** loops sound for as long as someone is in the room, instead of playing
  a single call, and fades out when they leave.
- **Auto-calibration** asks the radar to measure the empty room and set its own
  per-gate thresholds (needs sensor firmware V2.04 or newer).
- **Duet**: two boxes on the same MQTT topic answer each other. Only the triggered box
  announces itself, so they don't loop.
- **Settings survive updates.** New config fields are appended to the end of the stored
  struct, and older blobs are migrated as a prefix rather than discarded.

## Updating itself

With *Check for updates* on, the box asks GitHub once a day whether a newer release
exists and says so in the dashboard. Installing is a separate switch, deliberately off
by default: the connection to GitHub is encrypted but the certificate is not verified,
so someone able to intercept traffic on your network could in principle serve a
different image. Checking costs nothing; applying is your call.

A release needs `birdbox-app.bin` attached as an asset — that is the file the box looks
for. `tools/release.sh` builds it.

## Layout

```
firmware/birdbox/     the sketch — one .ino plus modules, no libraries
  ui/index.html       the dashboard, source form (edit this one)
  ui/i18n.js          German-to-English dictionary for the dashboard
  web_ui.h            generated: ui/ gzipped, do not edit
  ota_update.*        self-update from GitHub Releases
  ld2410_driver.*     radar protocol, engineering mode, auto-threshold
  wav_player.*        WAV parsing and I2S output
  player.*            sound sets, fades, SD arbitration, event log
  dht_sensor.*        DHT11/DHT22, type detected at runtime
  mqtt.*              MQTT 3.1.1 client and HA discovery
  netmgr.*            WiFi, access point, mDNS, NTP
  web_api.*           HTTP API, upload, OTA
docs/                 = the GitHub Pages site
  index.html          landing page with the web installer
  guide/              the build guide, twelve phases (German)
  firmware/           release binaries + manifest for the web installer
tools/                build-ui.sh, release.sh
```

## License

MIT — see [LICENSE](LICENSE).

The project page bundles esp-web-tools (Apache-2.0) and the web fonts rather than
loading them from a CDN, so visiting it contacts no third-party server. See
[THIRD-PARTY.md](THIRD-PARTY.md).

## Cutting a release

The web installer serves the binaries from `docs/firmware/`. To refresh them:

```
arduino-cli compile --fqbn esp32:esp32:esp32:PartitionScheme=default \
  --output-dir build firmware/birdbox

cp build/birdbox.ino.bin            docs/firmware/birdbox-app.bin
cp build/birdbox.ino.bootloader.bin docs/firmware/birdbox-bootloader.bin
cp build/birdbox.ino.partitions.bin docs/firmware/birdbox-partitions.bin
```

`boot_app0.bin` comes from the ESP32 core and only changes with the core version.
Then bump `version` in `docs/firmware/manifest.json`, `FW_VERSION` in `web_api.cpp`,
and the version in the page footer.

GitHub Pages is served from **main → /docs**.
