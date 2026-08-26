#!/usr/bin/env bash
#
# Assembles the documentation site in docs/ from the fragments in docs/_src/.
#
# Every page is the same shell - top bar, sidebar, footer - wrapped around one
# content fragment. Keeping the shell here means the navigation exists once
# instead of once per page; the generated .html files are committed so that
# GitHub Pages needs no build step of its own.
#
# Run after editing anything in docs/_src/.
#
set -euo pipefail

root="$(cd "$(dirname "$0")/.." && pwd)"
src="$root/docs/_src"
out="$root/docs"

VERSION="1.5.6"

# slug|output path|title|description
PAGES="
index|index.html|birdbox|A presence-triggered birdsong box on an ESP32. 24 GHz radar behind a closed panel, WAV playback from SD, a web dashboard, Home Assistant over MQTT.
firmware|firmware/index.html|Firmware and flashing|Flash the birdbox from the browser, build it from source in the Arduino IDE, or let it update itself from GitHub releases.
guide|guide/index.html|Build guide|From loose parts to a finished box in twelve phases. Breadboard and test first, solder second.
hardware|hardware/index.html|Hardware and wiring|Parts list, pinout, every connection, power supply and enclosure dimensions for the birdbox.
sensor|sensor/index.html|Radar sensor|How the LD2410C gates work, what the sensitivity numbers mean, and how to tune the range.
dashboard|dashboard/index.html|Dashboard|The six tabs of the web dashboard, the setup wizard, backup, and what is inside the firmware.
home-assistant|home-assistant/index.html|Home Assistant and MQTT|Broker setup, entity list, device triggers, commands and example automations.
troubleshooting|troubleshooting/index.html|Troubleshooting|Symptom and the first place to look, from common to rare.
changelog|changelog/index.html|Changelog|Release history of the birdbox firmware.
"

nav() {   # $1 = relative prefix, $2 = current slug
  local r="$1" cur="$2"
  item() { # $1 href, $2 slug, $3 label
    if [ "$2" = "$cur" ]; then
      printf '    <li><a href="%s" aria-current="page">%s</a></li>\n' "$1" "$3"
    else
      printf '    <li><a href="%s">%s</a></li>\n' "$1" "$3"
    fi
  }
  echo '  <h4>Start here</h4>'
  echo '  <ul>'
  item "$r"                    index          'Overview'
  item "${r}firmware/"         firmware       'Firmware &amp; flashing'
  item "${r}guide/"            guide          'Build guide'
  echo '  </ul>'
  echo '  <h4>Reference</h4>'
  echo '  <ul>'
  item "${r}hardware/"         hardware       'Hardware &amp; wiring'
  item "${r}sensor/"           sensor         'Radar sensor'
  item "${r}dashboard/"        dashboard      'Dashboard'
  item "${r}home-assistant/"   home-assistant 'Home Assistant &amp; MQTT'
  echo '  </ul>'
  echo '  <h4>Project</h4>'
  echo '  <ul>'
  item "${r}troubleshooting/"  troubleshooting 'Troubleshooting'
  item "${r}changelog/"        changelog       'Changelog'
  echo '    <li><a href="https://github.com/leotrax3d/birdbox">Source on GitHub</a></li>'
  echo '  </ul>'
}

echo "$PAGES" | while IFS='|' read -r slug path title desc; do
  [ -n "$slug" ] || continue
  frag="$src/$slug.html"
  [ -f "$frag" ] || { echo "missing fragment: $frag" >&2; exit 1; }

  dest="$out/$path"
  mkdir -p "$(dirname "$dest")"

  # Pages in a subdirectory reach the shared assets one level up.
  if [ "$path" = "index.html" ]; then rel=""; canon=""; pagetitle="$title"; else rel="../"; canon="${path%index.html}"; pagetitle="$title · birdbox"; fi

  # esp-web-tools is only pulled in where the install button actually is.
  if grep -q "esp-web-install-button" "$frag"; then
    espjs="<script type=\"module\" src=\"${rel}esp-web-tools/install-button.js\"></script>"
  else
    espjs=""
  fi

  {
    cat <<HEAD
<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>$pagetitle</title>
<meta name="description" content="$desc">
<meta name="theme-color" content="#ffffff" media="(prefers-color-scheme:light)">
<meta name="theme-color" content="#15191d" media="(prefers-color-scheme:dark)">
<meta property="og:type" content="website">
<meta property="og:title" content="$pagetitle">
<meta property="og:description" content="$desc">
<meta property="og:url" content="https://leotrax3d.github.io/birdbox/$canon">
<link rel="canonical" href="https://leotrax3d.github.io/birdbox/$canon">
<link rel="icon" href="data:image/svg+xml,<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 100 100'><text y='.9em' font-size='90'>&#128038;</text></svg>">
<link rel="stylesheet" href="${rel}fonts.css">
<link rel="stylesheet" href="${rel}assets/site.css">
</head>
<body>

<header class="topbar">
  <button class="iconbtn" id="menuBtn" aria-label="Toggle navigation" aria-expanded="false">
    <svg viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.6"><path d="M2 4h12M2 8h12M2 12h12"/></svg>
  </button>
  <a class="brand" href="${rel:-./}">birdbox <span class="ver">$VERSION</span></a>
  <nav>
    <a class="hide-sm" href="${rel}guide/">Build guide</a>
    <a href="https://github.com/leotrax3d/birdbox">GitHub</a>
    <button class="iconbtn" id="themeBtn" aria-label="Toggle dark mode">
      <svg viewBox="0 0 16 16" fill="none" stroke="currentColor" stroke-width="1.4"><path d="M13.5 9.5A5.5 5.5 0 0 1 6.5 2.5a5.5 5.5 0 1 0 7 7z"/></svg>
    </button>
  </nav>
</header>

<div class="shell">

<aside class="sidebar">
HEAD

    nav "${rel:-./}" "$slug"

    cat <<MID
</aside>

<div class="main">
MID

    cat "$frag"

    cat <<FOOT

<aside class="onthispage"><strong>On this page</strong></aside>

<footer class="site">
  <span>MIT licensed</span>
  <a href="https://github.com/leotrax3d/birdbox">Source</a>
  <a href="${rel}changelog/">Changelog</a>
  <a href="https://leotrax3d.dev/impressum.html">Impressum</a>
  <a href="https://leotrax3d.dev/datenschutzerklaerung.html">Datenschutz</a>
  <span>Fonts and installer are served from this site. No third-party requests.</span>
</footer>

</div>
</div>

$espjs
<script src="${rel}assets/site.js"></script>
</body>
</html>
FOOT
  } > "$dest"

  printf '%-16s -> docs/%s\n' "$slug" "$path"
done

echo "done."
