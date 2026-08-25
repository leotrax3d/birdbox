# Third-party components

Everything bundled with this project, and why it is bundled rather than loaded
from a CDN: a page that pulls files from someone else's server hands that server
the IP address of every visitor. Vendoring keeps the site self-contained.

## esp-web-tools 10.4.0

`docs/esp-web-tools/` — the browser flasher behind the install button.
Copyright ESPHome contributors, **Apache License 2.0**, full text in
`docs/esp-web-tools/LICENSE`. Upstream: <https://github.com/esphome/esp-web-tools>.

Unmodified copy of the published `dist/web/` directory. To update it, replace the
directory with a newer release and keep the LICENSE file.

## Fonts

`docs/fonts/` — Latin subsets only.

| Family | License |
|---|---|
| Bricolage Grotesque | SIL Open Font License 1.1 |
| IBM Plex Sans | SIL Open Font License 1.1 |
| IBM Plex Mono | SIL Open Font License 1.1 |

## Not bundled

The firmware itself uses no third-party libraries at all — the radar driver, WAV
player, MQTT client and web interface are part of this repository. The only
external dependency for building is the ESP32 Arduino core.
