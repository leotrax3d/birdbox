# Changelog

## 1.5.10

- Fixed: the pin test from 1.5.9 started straight from the web server task, where it called
  `wav.end()` and `wav.begin()` while the loop task was streaming from the same object. Two
  tasks in the audio library at once crashes the ESP32, and a crashed board answers nothing —
  the dashboard showed `Failed to fetch`. Start and stop are queued now, like every other
  player command.
- Untested on real hardware.


## 1.5.9

- **Pin test** in the wizard's audio step. It shuts I2S down and drives `BCLK`, `LRC` and
  `DIN` one at a time to a fixed 3.3 V and 0 V, five seconds each, so a multimeter at the
  amplifier module can prove the line is really driven. A running I2S signal averages to
  roughly half the supply on a meter — and so does an input that is not connected at all,
  which makes the obvious measurement worthless. I2S is restarted automatically when the
  test ends.
- Corrected wrong advice: the wizard claimed the `SD` pin of the MAX98357A "must stay open".
  That only holds for boards carrying the 1 MΩ pull-up to Vin, such as Adafruit's. The chip
  itself has a 100 kΩ pulldown, so a clone without that resistor sits at 0 V and is in
  shutdown. The fix text now tells you to measure it: below 0.16 V means off.
- Untested on real hardware.


## 1.5.8

- **Bytes actually written to I2S** are counted and shown in the wizard's audio step. The
  player state says only that the state machine is running; this number says whether samples
  reach the DMA. About 130 kB per second of tone. If it climbs and there is still no sound,
  the fault is provably after GPIO 22.
- Fixed: a test tone set `gPlayStart` but not `gSessionStart`, so with a maximum play
  duration configured the stale value made it stop on the first loop iteration.
- The "now playing" name for a test tone was still the German `Prueftton`, which reached
  Home Assistant.


## 1.5.7

- **The test tone answers.** The request was only queued, so the button behaved identically
  whether the tone played or the I2S driver had never started. The route checks
  `playerAudioOk()` first and replies with the frequency, duration and volume it accepted,
  or with the reason it refused.
- **Playing right now** in the wizard's audio step, next to a line for I2S. If it flips
  while the tone runs, the ESP32 is doing its part and the fault is after GPIO 22: the
  amplifier, the wiring or the speaker. Without a multimeter that is the only way to draw
  that line.
- An 8 second tone at 440 Hz, long enough to hunt for the speaker by ear.


## 1.5.6

- **SD card diagnosis.** `SD.begin()` returns yes or no, which is useless when the answer is
  no. Mounting is now retried at 4 MHz, 2 MHz and 1 MHz, since breadboard jumpers often
  fail at the default clock. It stops at 1 MHz: 22 kHz stereo is 88 kB per second and 1 MHz
  gives about 125 gross, so anything slower would mount but stutter. If all three fail, a raw
  CMD0 over SPI decides the only question that matters: the card answers,
  so power and wiring are fine and the filesystem is not, or the card is silent, so it is
  the wiring. The verdict is shown in plain text instead of "not found".
- **Read the card again**, in the wizard and under System. `SD.begin()` used to run only in
  `setup()`, so every change to the wiring meant a restart, exactly when you want to try
  things quickly.


## 1.5.5

- **The update progress bar actually moves now.** 1.5.4 fixed the firmware half, but the
  dashboard set a rebooting flag the moment Install was pressed and gated every redraw on
  it, so the dialog was drawn once at 0 % and never again. The flag is split in two:
  installing, which keeps redrawing, and rebooting, which hands the dialog to the wait
  screen.
- Fixed: after installing, the wait screen never started for a user-initiated update. The
  dialog stayed on *Installing* with the close button hidden until the page was reloaded.
- Fixed: the Install button kept the handler assigned by the check-again branches, so after
  the dialog had shown any other state it ran a GitHub check instead of installing.
- Fixed: a browser upload already in flight when a self-update started had its SD-hold flag
  cleared without releasing the card, which silenced playback until the next restart. The
  guard now refuses only the first callback and lets a running upload unwind normally.
- The reboot screen waits for the new version number rather than any answer, and only
  starts after three failed polls in a row. A single dropped poll mid-download used to be
  reported as a successful update, naming the old version.


## 1.5.4

- **Fixed: the update progress bar stayed at zero.** `doInstall()` blocked `loop()` for the
  whole download and the web server runs in the same task, so the dashboard got no answer
  until the box restarted. The bar could never move. The server is serviced every 50 ms
  during the download now, and every mutating request is refused with 503 while the flash
  is being written, since a concurrent NVS or SD write during `Update.write()` is not safe.
- The update dialog shows the percentage as a number next to the bar.


## 1.5.3

- **Fixed: the climate sensor did nothing when switched on in the dashboard.** `begin()`
  ran only at boot, and only when the sensor was already enabled, so the pin stayed unset
  and `read()` bailed out before touching it. Enabling it in the dashboard produced no
  reading, no error and no Home Assistant entity. It is set up now as soon as the switch
  goes on, no restart needed.
- The setup wizard has a climate sensor step: switch it on, watch the first reading arrive,
  wiring help if it stays quiet. Note the 4.7k to 10k pull-up: the ESP32 internal one is
  about 45k and too weak for the DHT.
- Driver messages are English.


## 1.5.2

- **Ambient mode has its own signal.** Playback still triggers on movement only.
  Ambient now holds while somebody is in the room, moving or not. Before, the sound
  faded out as soon as a person stood still.
- **Two presence entities in Home Assistant.** `_presence` is occupancy, the new
  `_motion` is movement. `unique_id`s are unchanged, so existing entities are kept.
  Automations that want movement only should move to `_motion`.
- **Play and Stop buttons plus a sound set selector** in Home Assistant.
- **Advanced toggle** in the dashboard header. Off by default, hides eleven cards that
  normal operation does not need. Visual only, the settings stay active.
- **Update dialog.** Both versions, release date, download size and the release notes
  from GitHub. Waits through the restart and reports the running version. A dot on the
  System tab marks a waiting update.
- **Rollback after a self-update.** The new firmware has two minutes to reach WiFi. If
  it cannot, the box boots the previous partition again. Skipped when no WiFi is
  configured, since then there is nothing to prove.
- Fixed: the climate sensor never reached Home Assistant. Discovery required a valid
  reading, which is not there yet when MQTT connects.
- Fixed: the updater picked the first `.bin` in a release. Now `-app.bin` wins, so the
  bootloader can never land in the OTA slot.
- Temperature and humidity as tiles on the status tab.
- Auto-calibration reports the sensor firmware it actually read instead of guessing,
  and the button is disabled below V2.04.
- Language switch inside the setup wizard. It used to be covered by the dialog.
- Remaining German strings in the updater, the MQTT state and the status tiles.


## 1.5.1

- **Documentation site rewritten.** The build guide is no longer a separate HTML file
  but part of the site, alongside hardware, sensor, dashboard, Home Assistant,
  troubleshooting and changelog pages. Sidebar navigation, on-page contents, no
  third-party requests. Everything in English.
- **Firmware log output and Home Assistant entity names are English.** Entity
  `unique_id`s are unchanged, so existing Home Assistant entities and any names you
  customised there are kept.
- Typeface for code and labels is now JetBrains Mono, self-hosted like the rest.
- Removed `docs/firmware-notes.md`; its content is now the dashboard page.


## 1.5.0

- **Self-update from GitHub Releases.** The box asks the API for the newest release,
  compares versions and can write the firmware into the free OTA slot by itself.
  Checking is on by default, installing is not: the TLS connection is not certificate-
  verified, so anyone able to intercept traffic on your network could in theory push a
  foreign image. Looking and reporting is harmless; applying is your decision.
- **The dashboard speaks English and German.** A switch in the header; the German text is
  the source and English comes from a dictionary keyed on it, so an untranslated string
  stays readable German instead of turning into a missing key.
- **The dashboard is gzipped in flash** (89 kB -> 27 kB). That is what made room for the
  TLS stack and the second language, and it loads noticeably faster over WiFi.
- **Partition scheme is now `min_spiffs`** — 1.9 MB per app slot instead of 1.2 MB. The
  project never used SPIFFS (settings live in NVS, sounds on the SD card), so the space
  was simply going to waste. **This requires one USB flash**; it cannot be reached over
  the air from an older build.
- Fixed: the dashboard died on the first line if the browser blocked `localStorage`.

## 1.4.0

- **Climate sensor**: optional DHT11 or DHT22 on GPIO 4. The driver detects which of
  the two is connected at runtime — both speak the same one-wire protocol and differ
  only in how the five data bytes are interpreted. Configurable read interval and a
  temperature offset, because a sensor inside the case reads a degree or two high.
- **Much more over MQTT**: moving and stationary presence as separate binary sensors,
  both distances, both signal energies, trigger and playback counters, WiFi signal,
  the active sound set, and volume as a `number` slider rather than a read-only value.
- **Home Assistant device triggers**: `presence_on`, `presence_off`, `play_start`,
  `play_end`, `duet_reply` are announced through discovery and appear directly in the
  automation editor under *When*. Published without the retain flag, so restarting
  Home Assistant does not replay old events.
- Both additions can be switched off individually (*System → MQTT*).
- Discovery is now repeated when the set of entities changes. Previously it only ran
  on connect, so a climate sensor switched on afterwards never reached Home Assistant
  until the next reboot.

## 1.3.0

- **Maximum play duration** (`maxPlaySec`). The fade-out counts towards it rather than
  being appended, so the box is never audible longer than the number says. In ambient
  mode it limits the whole run, not each file.
- Reworked the playback timing card into a live timeline showing fade-in, call,
  fade-out and cooldown in proportion, with a plain-language summary above it.
- Fixed: `playerStop()` restarted the fade-out timer on every call, so a repeatedly
  requested stop never finished fading.

## 1.2.0

- **Auto-calibration** of the radar. The LD2410 measures the empty room and derives its
  own per-gate thresholds (command `0x000B`, progress polled via `0x001B`). Runs from
  the main loop so the web server stays responsive. Requires sensor firmware V2.04+.
- **Ambient mode**: continuous sound while someone is present, fading out when they
  leave. Loops one chosen file, or picks a new one each round.
- **Duet**: two boxes on a shared MQTT topic answer each other. Only the triggered box
  announces itself, so replies cannot cascade.
- **Settings migration**: new fields are appended to the end of the stored struct and an
  older blob is adopted as a prefix. Updating no longer wipes the WiFi credentials.

## 1.1.1

- mDNS re-registration after a WiFi reconnect.

## 1.1.0

- First release with the self-written WAV player, replacing ESP32-audioI2S. Drops the
  external library entirely and brings the sketch back under the 1.25 MB OTA partition.
