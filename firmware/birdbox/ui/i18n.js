/* ==========================================================================
 * Zweisprachigkeit
 * ==========================================================================
 *
 * Die Oberflaeche ist auf Deutsch geschrieben; Englisch entsteht daraus zur
 * Laufzeit. Das Woerterbuch bildet den deutschen Text direkt auf den
 * englischen ab - es gibt also keine Schluesselnamen, die man mitpflegen
 * muss, und ein noch nicht uebersetzter Text bleibt einfach deutsch stehen,
 * statt als "missing.key.42" zu erscheinen.
 *
 * Uebersetzt wird gezielt auf abgegrenzten Elementen (Ueberschriften,
 * Labels, Hinweise, Knoepfe), nicht auf einzelnen Textknoten: sonst
 * zerlegen inline gesetzte <b> und <code> die Saetze in Bruchstuecke, die
 * sich nicht sinnvoll uebersetzen lassen.
 * ======================================================================= */

/* localStorage kann fehlen oder werfen - privater Modus, blockierte
   Cookies, oder wenn die Seite nicht ueber http ausgeliefert wird. Ohne
   diese Absicherung stuerbe das gesamte Dashboard-Skript in der ersten
   Zeile ab und die Oberflaeche bliebe leer. */
function langStore(v) {
  try {
    if (v === undefined) return localStorage.getItem("birdbox.lang");
    localStorage.setItem("birdbox.lang", v);
  } catch (e) { /* dann eben nur fuer diese Sitzung */ }
  return null;
}

var LANG = langStore() ||
           ((navigator.language || "de").slice(0, 2) === "de" ? "de" : "en");

var EN = {
/* --- Reiter und Ueberschriften --- */
"Status":"Status", "Sounds":"Sounds", "Sensor":"Sensor", "Zeitplan":"Schedule",
"WLAN":"WiFi", "System":"System",
"Wiedergabe":"Playback", "Was passiert, wenn jemand kommt":"What happens when someone arrives",
"Zähler":"Counters", "Sound-Set":"Sound set", "Hochladen":"Upload",
"Sounds im aktiven Set":"Sounds in the active set", "Ambient-Modus":"Ambient mode",
"LD2410C":"LD2410C", "Auslösung":"Triggering", "Reichweite":"Range",
"Empfindlichkeit pro Gate":"Sensitivity per gate", "Auto-Kalibrierung":"Auto-calibration",
"Klimasensor":"Climate sensor", "Live-Ansicht (Engineering-Modus)":"Live view (engineering mode)",
"Distanzabhängige Lautstärke":"Volume by distance", "Sensor-Wartung":"Sensor maintenance",
"Uhrzeit":"Time", "Tagesplan":"Daily schedule", "Ereignisse":"Event log",
"Verbindung":"Connection", "Mit Heim-WLAN verbinden":"Connect to your WiFi",
"Eigener Hotspot":"Own access point", "Einrichtung":"Setup", "Gerät":"Device",
"Home Assistant / MQTT":"Home Assistant / MQTT", "Automatische Updates":"Automatic updates",
"Firmware-Update (OTA)":"Firmware update (OTA)", "Einstellungen sichern":"Back up settings",
"Zugangsschutz":"Access protection", "Neustart & Zurücksetzen":"Restart & reset",
"Neustart &amp; Zurücksetzen":"Restart &amp; reset",

/* --- Wiedergabe --- */
"Box aktiv":"Box active",
"Master-Schalter. Aus = die Box bleibt stumm.":"Master switch. Off keeps the box silent.",
"Grundlautstärke":"Base volume",
"0–21. Der Tagesplan kann sie überschreiben.":"0–21. The daily schedule can override it.",
"Zufällig abspielen":"Play at random", "Stopp":"Stop",
"Spieldauer":"Play duration", "Wie lange ein Ruf höchstens dauert":"How long a call lasts at most",
"0 = die Datei läuft ganz durch":"0 = play the whole file",
"Höchstdauer am Stück":"Maximum length in one go",
"Ruhe danach":"Quiet afterwards",
"Bis die Box wieder auslösen darf":"Until the box may trigger again",
"Einblenden":"Fade in", "Damit der Ruf nicht anspringt":"So the call doesn't jump at you",
"Ausblenden":"Fade out",
"Zählt zur Spieldauer, nicht obendrauf":"Counts towards the duration, not on top of it",
"Nicht zweimal dasselbe":"Never twice in a row",
"Wiederholung direkt hintereinander vermeiden":"Avoid repeating the same file",
"Dauerklang":"Continuous sound", "Ersetzt die Einzelauslösung":"Replaces the single call",
"Datei":"File",
"Leer = bei jedem Durchlauf eine andere aus dem Set":"Empty = a different one each round",
"Lautstärke":"Volume", "0 = Grundlautstärke übernehmen":"0 = use the base volume",
"Läuft gerade":"Now playing", "nichts":"nothing",

/* --- Sounds --- */
"Aktives Set":"Active set",
"Unterordner auf der SD-Karte. „Wurzelverzeichnis\" = alle Dateien direkt auf der Karte.":
  "Subfolder on the SD card. \"Root\" = every file directly on the card.",
"Automatisch nach Jahreszeit":"Follow the season", "Sucht Ordner":"Looks for folders",
"Neu einlesen":"Rescan",

/* --- Sensor --- */
"UART benutzen":"Use UART",
"Aus = nur der OUT-Pin wird ausgewertet.":"Off = only the OUT pin is evaluated.",
"UART liefert zusätzlich Distanz und Energie":"UART also provides distance and signal strength",
"Signalquelle":"Signal source",
"Auf Bewegung reagieren":"React to movement",
"Auf ruhende Person reagieren":"React to a still person",
"Löst auch aus, wenn jemand nur dasitzt":"Also triggers when someone just sits there",
"Mindest-Energie":"Minimum signal",
"0 = alles zählt. Höher = nur kräftige Signale.":"0 = everything counts. Higher = strong signals only.",
"Max. Gate Bewegung":"Max gate, movement", "Max. Gate ruhend":"Max gate, still",
"Ein Gate ≙ 0,75 m":"One gate = 0.75 m", "Inaktiv-Dauer":"Hold time",
"Wie lange Präsenz nach dem letzten Signal gehalten wird":
  "How long presence is held after the last signal",
"In den Sensor schreiben":"Write to the sensor", "Aus dem Sensor lesen":"Read from the sensor",
"Messdauer":"Measuring time",
"Sekunden, in denen der Raum leer bleiben muss":"Seconds the room has to stay empty",
"Kalibrierung starten":"Start calibration",
"Klimasensor benutzen":"Use the climate sensor",
"Leseabstand":"Read interval",
"Sekunden zwischen zwei Messungen":"Seconds between two readings",
"Temperatur-Korrektur":"Temperature offset",
"Zehntelgrad. Im Gehäuse misst er meist zu warm.":"Tenths of a degree. Inside the case it usually reads high.",
"Energie pro Gate anzeigen":"Show signal per gate",
"Nur zum Einstellen einschalten –":"Only switch on while tuning –",
"Aktiv":"Active",
"Je näher jemand steht, desto leiser zwitschert es":"The closer someone stands, the quieter it gets",
"Nah ab":"Near from", "Fern ab":"Far from",
"cm – hier gilt die Mindestlautstärke":"cm – minimum volume applies here",
"cm – hier gilt die volle Lautstärke":"cm – full volume applies here",
"Mindestlautstärke":"Minimum volume",
"Sensor neu starten":"Restart the sensor", "Werkseinstellungen":"Factory settings",

/* --- Zeit --- */
"Aktuelle Zeit der Box":"The box's current time", "Zeitzone":"Time zone",
"POSIX-TZ. Für Deutschland unverändert lassen.":"POSIX TZ. Leave as is for Germany.",
"NTP-Server":"NTP server",
"Setzt die Lautstärke je nach Uhrzeit. Aus = immer Grundlautstärke.":
  "Sets the volume by time of day. Off = always the base volume.",
"Log leeren":"Clear log", "Zähler zurücksetzen":"Reset counters",

/* --- Netzwerk --- */
"IP-Adresse":"IP address", "Signalstärke":"Signal strength",
"Netzwerkname (SSID)":"Network name (SSID)", "Passwort":"Password",
"Netze suchen":"Scan for networks", "Verbinden & speichern":"Connect & save",
"Verbinden &amp; speichern":"Connect &amp; save",
"Name":"Name", "Wird angezeigt, wenn kein WLAN erreichbar ist":"Shown when no WiFi is reachable",
"Leer oder unter 8 Zeichen = offenes Netz":"Empty or under 8 characters = open network",
"Hotspot jetzt öffnen":"Open the access point now",
"Hostname":"Host name", "Erreichbar als http://name.local":"Reachable as http://name.local",
"Nur nutzbar, wenn die Box im WLAN hängt":"Only usable while the box is on your WiFi",

/* --- System --- */
"Alle Bauteile prüfen":"Check every part",
"Führt Schritt für Schritt durch Strom, SD-Karte, Audio, Sensor und Netzwerk":
  "Walks through power, SD card, audio, sensor and network one at a time",
"Assistent starten":"Start the wizard",
"Firmware":"Firmware", "Laufzeit":"Uptime", "Freier Arbeitsspeicher":"Free memory",
"SD-Karte":"SD card", "Status-LED":"Status LED", "Blinkt bei Präsenz":"Blinks on presence",
"Broker":"Broker", "IP oder Hostname, z. B. 192.168.1.10":"IP or host name, e.g. 192.168.1.10",
"Port":"Port", "Benutzer":"User", "Benutzername":"User name",
"Leer lassen, wenn der Broker keinen Login verlangt":"Leave empty if the broker needs no login",
"Leer lassen = kein Login nötig":"Leave empty = no login required",
"Basis-Topic":"Base topic", "Autodiscovery":"Autodiscovery",
"Meldet die Box selbständig bei Home Assistant an":"Registers the box with Home Assistant on its own",
"Sensorwerte mitschicken":"Send sensor readings",
"Bewegung und Ruhe getrennt, Distanzen,":"Movement and stillness separately, distances,",
"Als Auslöser anmelden":"Announce as triggers",
"Erscheint in HA unter „Wenn“ – ohne Topic-Tipperei":"Shows up in HA under \"When\" – no topic to type",
"Duett":"Duet", "Antwortet, wenn eine zweite Box ruft":"Answers when a second box calls",
"Antwort nach":"Answer after", "Millisekunden Wartezeit":"Milliseconds to wait",
"Duett-Topic":"Duet topic", "Auf beiden Boxen gleich eintragen":"Enter the same on both boxes",
"Nach Updates suchen":"Check for updates",
"Auch selbst installieren":"Install them too",
"Ohne Nachfrage einspielen und neu starten":"Apply and reboot without asking",
"Abstand":"Interval", "Stunden zwischen zwei Abfragen":"Hours between two checks",
"Projekt auf GitHub":"Project on GitHub", "benutzer/repo":"user/repo",
"Jetzt nachsehen":"Check now", "Jetzt installieren":"Install now",
"Alle Einstellungen als Textdatei – ohne WLAN- und MQTT-Passwort":
  "All settings as a text file – without the WiFi and MQTT passwords",
"Sicherung herunterladen":"Download backup",
"Neu starten":"Restart", "Weiter":"Next", "Zurück":"Back", "–":"–",

/* --- ergaenzt in 1.5.1: alles, was vorher deutsch stehenblieb --- */
"Automatisch kalibrieren":"Auto-calibrate",
"Alle Einstellungen als Textdatei, ohne Passwörter":"All settings as a text file, without passwords",
"Alternativ: BOOT beim Einschalten 3 Sekunden halten.":"Alternatively hold BOOT for 3 seconds during power-up.",
"Arduino IDE: <i>Sketch → Kompilierte Binärdatei exportieren</i>. Nicht die <code>.bootloader.bin</code>. Box nicht ausschalten.":"Arduino IDE: <i>Sketch → Export compiled binary</i>. Not the <code>.bootloader.bin</code>. Do not power off during the update.",
"Aus = nur der OUT-Pin zählt, keine Gate-Einstellung im Browser.":"Off = only the OUT pin counts, no gate settings in the browser.",
"Auslöser auf <code id=\"mqttEventTopic\">birdbox/event</code>: Bewegung erkannt, Bewegung vorbei, Ruf gestartet, Ruf beendet, Duett-Antwort. Ohne Retain.":"Triggers on <code id=\"mqttEventTopic\">birdbox/event</code>: motion detected, motion stopped, playback started, playback finished, duet reply. Not retained.",
"Bewegung und Ruhe getrennt, Distanzen, Signalstärke, Zähler, Regler":"Movement and stillness separately, distances, signal strength, counters, slider",
"DHT11 oder DHT22 an <b>GPIO 4</b>, <code>VCC</code> an <b>3V3</b>, <code>GND</code> an <code>GND</code>. Den Typ erkennt die Box selbst.":"DHT11 or DHT22 on <b>GPIO 4</b>, <code>VCC</code> to <b>3V3</b>, <code>GND</code> to <code>GND</code>. The type is detected automatically.",
"Dauerklang, solange jemand da ist. Blendet beim Weggehen aus. Ohne Sperrzeit.":"Continuous sound while someone is present. Fades out when they leave. No cooldown.",
"Dauert bis zu 20 Sekunden. Der Hotspot bleibt offen.":"Takes up to 20 seconds. The access point stays open.",
"Die Werte bleiben im Sensor gespeichert.":"The values stay stored in the sensor.",
"Die Wiedergabe pausiert während des Uploads.":"Playback pauses during the upload.",
"Einfacher Schutz, keine echte Absicherung. Die Übertragung ist unverschlüsselt.":"Basic protection, not real security. The connection is unencrypted.",
"Erscheint in HA unter „Wenn“":"Appears in HA under <i>When</i>",
"Es gilt das Fenster, dessen Startzeit zuletzt erreicht wurde. Lautstärke 0 = stumm.":"The window whose start time was reached last applies. Volume 0 means muted.",
"Gleicher Broker, gleiches Topic, <b>verschiedene Gerätenamen</b>. Nur die ausgelöste Box meldet sich.":"Same broker, same topic, <b>different device names</b>. Only the triggered box answers.",
"Höherer Wert = <b>unempfindlicher</b>. Links Bewegung, rechts ruhend.":"Higher value = <b>less sensitive</b>. Movement left, stillness right.",
"Ich höre ihn":"I hear it",
"Kein Ton":"No sound",
"Kommandos an <code id=\"mqttCmdTopic\">birdbox/cmd</code>: <code>play</code>, <code>stop</code>, <code>on</code>, <code>off</code>, <code>volume 12</code>, <code>set sommer</code>. Zustand auf <code id=\"mqttStateTopic\">birdbox/state</code>.":"Commands on <code id=\"mqttCmdTopic\">birdbox/cmd</code>: <code>play</code>, <code>stop</code>, <code>on</code>, <code>off</code>, <code>volume 12</code>, <code>set summer</code>. State on <code id=\"mqttStateTopic\">birdbox/state</code>.",
"Leiser":"Quieter",
"Meldet ein Gerät <b>Birdbox</b> an, mit <b>Präsenz</b>, <b>Distanz</b>, <b>Aktiv</b> und <b>Läuft gerade</b>.":"Announces a device <b>Birdbox</b> with <b>Presence</b>, <b>Distance</b>, <b>Active</b> and <b>Now playing</b>.",
"Misst den leeren Raum und setzt alle Schwellwerte selbst. <b>Niemand darf im Erfassungsbereich sein</b>, auch nicht seitlich.":"Measures the empty room and sets all thresholds itself. <b>Nobody may be in the detection area</b>, sideways included.",
"Noch nicht ausgeführt.":"Not run yet.",
"Nur zum Einstellen einschalten. Der Sensor sendet dann mehr Daten.":"Switch on only while tuning. The sensor then sends much more data.",
"Nützlich für eine zweite Box.":"Useful when building a second box.",
"OUT-Pin (GPIO 27)":"OUT pin (GPIO 27)",
"Ohne UART keine Live-Balken. Reichweite dann per App (HLKRadarTool).":"No live bars without UART. Set the range with the phone app (HLKRadarTool) instead.",
"Ohne gültige Uhrzeit wird der Plan ignoriert und die Box spielt immer.":"Without a valid clock the schedule is ignored and the box always plays.",
"Ordner am PC auf der Karte anlegen. Fehlt einer, bleibt das aktuelle Set aktiv.":"Create the folders on the card from your computer. If one is missing, the current set stays active.",
"Prüft Strom, SD-Karte, Audio, Sensor und Netzwerk":"Checks power, SD card, audio, sensor and network",
"Prüfton abspielen":"Play test tone",
"Reichweite Bewegung":"Movement range",
"Richtwert: Gate 3, also 2,25 m.":"Rule of thumb: gate 3, which is 2.25 m.",
"Sucht Ordner <code>fruehling</code>, <code>sommer</code>, <code>herbst</code>, <code>winter</code>":"Looks for folders <code>fruehling</code>, <code>sommer</code>, <code>herbst</code>, <code>winter</code>",
"UART-Daten":"UART data",
"Unterordner auf der Karte. Wurzelverzeichnis = alle Dateien direkt darauf.":"Subfolder on the card. Root directory = all files directly on it.",
"Verschlüsselt, aber ohne Zertifikatsprüfung. Deshalb ist <b>Suchen</b> an und <b>Installieren</b> aus.":"Encrypted, but the certificate is not verified. That is why <b>check</b> is on and <b>install</b> is off.",
"warte…":"waiting…",

/* --- ergaenzt in 1.5.2 --- */
"Bewegung cm":"Moving cm", "Ruhend cm":"Still cm",
"Energie Bew.":"Moving signal", "Energie Ruhe":"Still signal",
"Temperatur":"Temperature", "Luftfeuchte":"Humidity",
"antwortet nicht":"not answering", "nicht angeschlossen":"not connected",
"Erweiterte Einstellungen ein- und ausblenden":"Show or hide advanced settings",

/* --- ergaenzt in 1.5.7: Audio-Diagnose --- */
"I2S läuft":"I2S is running", "Gibt gerade aus":"Playing right now",
"Langer Ton, 8 s":"Long tone, 8 s", "still":"silent",

/* --- ergaenzt in 1.5.6: SD-Diagnose --- */
"Karte neu einlesen":"Read the card again",
"Neu einlesen":"Read again",
"Karte":"Card",

/* --- ergaenzt in 1.5.3: Assistenten-Schritt Klimasensor --- */
"Klimasensor":"Climate sensor",
"Optional: Temperatur und Luftfeuchte":"Optional: temperature and humidity",
"Klimasensor einschalten":"Turn the climate sensor on",
"Habe keinen":"I do not have one",
"Doch keinen anschließen":"Not connecting one after all",
"Sensor antwortet":"Sensor answers",
"Keine Messwerte":"No readings",
"Updates verwalten":"Manage updates", "Update verfügbar":"Update available",
"Kein Update":"No update", "Sucht":"Checking", "Fertig":"Done",
"Fehlgeschlagen":"Failed", "Wird installiert":"Installing", "Startet neu":"Restarting",
"Installieren":"Install", "Nochmal suchen":"Check again", "Schließen":"Close",
"installiert":"installed", "neu":"new", "Datum":"Date", "Größe":"Size",
"auf GitHub":"on GitHub", "Version":"Version", "läuft.":"is running.",
"Frage bei GitHub nach…":"Asking GitHub…",
"Box antwortet nicht":"Box is not answering",
"Keine Beschreibung im Release":"No description in the release",
"Nicht ausschalten. Die Box startet danach von selbst neu.":"Do not power off. The box restarts by itself.",
"Warte, bis die Box wieder antwortet…":"Waiting for the box to answer again…",
"Die alte Firmware läuft unverändert weiter.":"The old firmware keeps running unchanged.",
"Die Box meldet sich nicht zurück. Strom aus und wieder an, dann Seite neu laden.":"The box did not come back. Power cycle it, then reload this page.",
"Verschlüsselt geladen, aber das Zertifikat wird nicht geprüft. Nur im eigenen Netz installieren.":"Downloaded encrypted, but the certificate is not verified. Install on your own network only.",
};

function t(s) {
  if (LANG !== "en" || s === undefined || s === null) return s;
  var k = String(s).trim();
  return (EN[k] !== undefined) ? EN[k] : s;
}

/* Uebersetzt alles, was seit dem letzten Aufruf neu im Dokument steht.
   Bereits uebersetzte Elemente werden markiert, damit ein zweiter Durchlauf
   nicht versucht, englischen Text noch einmal nachzuschlagen. */
function applyLang(root) {
  document.documentElement.lang = LANG;
  var sw = document.getElementById("langSw");
  if (sw) sw.textContent = (LANG === "de") ? "EN" : "DE";
  var wsw = document.getElementById("wizLang");
  if (wsw) wsw.textContent = (LANG === "de") ? "EN" : "DE";
  if (LANG !== "en") return;

  var scope = root || document;
  var sel = "h2, h3, .hint, .note, button, option, caption, label, legend, .t1, .t2, .stat span";
  scope.querySelectorAll(sel).forEach(function (el) {
    if (el.dataset.i18n === "1") return;

    /* Labels enthalten den Hinweis als Kindelement - nur den eigenen Text
       anfassen, sonst wird der Hinweis mit uebersetzt und doppelt ersetzt. */
    if (el.tagName === "LABEL") {
      var first = el.firstChild;
      if (first && first.nodeType === 3 && first.nodeValue.trim()) {
        var en = t(first.nodeValue);
        if (en !== first.nodeValue) first.nodeValue = en;
      }
      el.dataset.i18n = "1";
      return;
    }

    /* Enthaelt das Element weitere Elemente, nur den ganzen Block
       nachschlagen - Bruchstuecke waeren nicht uebersetzbar. */
    var en2 = t(el.innerHTML);
    if (en2 !== el.innerHTML) { el.innerHTML = en2; el.dataset.i18n = "1"; return; }
    var en3 = t(el.textContent);
    if (en3 !== el.textContent) { el.textContent = en3; }
    el.dataset.i18n = "1";
  });

  scope.querySelectorAll("[placeholder]").forEach(function (el) {
    el.placeholder = t(el.placeholder);
  });
}

function setLang(l) {
  LANG = l;
  langStore(l);
  location.reload();          // einfacher und zuverlaessiger als rueckwaerts uebersetzen
}
