# Birdbox – Firmware mit Web-Dashboard

Ergänzt Abschnitt 10 der Bauanleitung. Statt fester Konstanten im Sketch lässt sich
alles über einen Browser einstellen: Sounds, Lautstärke, Fade, Sperrzeit, Sensor-Gates,
Empfindlichkeit pro Gate, Sound-Sets, Tagesplan, MQTT und WLAN. Ein
Einrichtungsassistent prüft beim ersten Start alle Bauteile durch.

---

## 1. Was die Firmware macht

**Erster Start (kein WLAN gespeichert)**

1. Die Box öffnet einen Hotspot: **`Birdbox`**, Passwort **`birdbox123`**
2. Handy oder Laptop verbinden → das Einrichtungsfenster (Captive Portal) öffnet sich
   von selbst. Falls nicht: **http://192.168.4.1** aufrufen.
3. Reiter **WLAN** → Netze suchen → eigenes Netz wählen → Passwort → *Verbinden & speichern*
4. Die Box zeigt die neue Adresse an und ist ab dann erreichbar unter
   **http://\<neue-IP\>** oder **http://birdbox.local**

**Danach:** Die Box verbindet sich beim Einschalten ins Heim-WLAN. Klappt das nicht
(Router aus, Passwort geändert, Umzug), geht der Hotspot automatisch wieder auf – im
Hintergrund versucht sie weiter, das WLAN zu erreichen. Du bleibst also nie ausgesperrt.

**Werksreset:** BOOT-Taste beim Einschalten länger als 3 Sekunden gedrückt halten.
Die LED blinkt sechsmal zur Bestätigung.

---

## 2. Board-Einstellungen — wichtig, weicht von der Bauanleitung ab

`Werkzeuge → Board → ESP32 Dev Module`

| Einstellung | Wert |
|---|---|
| Partition Scheme | `Default 4MB with spiffs` reicht · empfohlen: **`Minimal SPIFFS (1.9MB APP with OTA)`** |
| PSRAM | Disabled |
| Flash Size | 4MB (32Mb) |
| Upload Speed | 921600 |
| Core Debug Level | None |

Die Firmware belegt **rund 1,16 MB**.

> **`Default 4MB with spiffs` genügt.** Das Schema hat entgegen einem verbreiteten
> Irrtum zwei App-Partitionen (`app0` und `app1`, je 1,25 MB), OTA funktioniert also.
> Die Firmware füllt es allerdings zu 88 % – für eigene Erweiterungen bleibt wenig Luft.
>
> **`Minimal SPIFFS (1.9MB APP with OTA)` ist die bessere Wahl:** gleiche Funktion,
> aber nur 59 % belegt. Der SPIFFS-Bereich wird ohnehin nicht gebraucht, die Sounds
> liegen auf der SD-Karte.
>
> **`Huge APP (3MB No OTA)`** aus der Bauanleitung geht auch, kostet aber das
> Firmware-Update über den Browser – es fehlt die zweite App-Partition.
>
> Zum Vergleich: mit ESP32-audioI2S statt des eigenen WAV-Players wären es rund
> 2,0 MB gewesen. Damit hätte nur noch `Huge APP` gepasst und OTA wäre weggefallen –
> das war der Grund für den Wechsel auf WAV (siehe Abschnitt 3).

---

## 3. Benötigte Bibliotheken

**Keine.** Es muss nichts installiert werden – alles kommt aus dem ESP32-Board-Paket
oder liegt in diesem Ordner.

### Warum WAV statt MP3

ESP32-audioI2S wäre die naheliegende Wahl gewesen, bringt aber Decoder für MP3, AAC,
FLAC, OPUS, Vorbis und M4A mit. Die werden alle mitgelinkt, auch wenn nur MP3 genutzt
wird – rund 700 kB. Damit landet der Sketch bei etwa 2,0 MB und passt nicht mehr in
eine 1,9-MB-Partition, also nicht mehr in ein Layout mit OTA-Reserve. Bei 4 MB Flash
sind 1,9 MB die Obergrenze pro App-Slot, da ist nichts zu holen.

WAV ist unkomprimiert: lesen, Lautstärke draufrechnen, in den I2S-Puffer schieben.
Das sind die rund 220 Zeilen in `wav_player.cpp`. Ergebnis: 1,16 MB Sketch,
OTA funktioniert, und es bleibt keine einzige Fremdbibliothek übrig.

Der Preis sind größere Dateien – siehe Abschnitt 8.

### Was aus dem ESP32-Core kommt (nichts zu installieren)

`WiFi` · `WebServer` · `DNSServer` · `ESPmDNS` · `SD` · `SPI` · `FS` ·
`Preferences` · `Update` · `ESP_I2S`

Diese Header sind Teil des Board-Pakets von Espressif. Wenn eines davon nicht gefunden
wird, ist nicht die Bibliothek das Problem, sondern das Board steht auf einem
Nicht-ESP32-Ziel.

### Was hier selbst geschrieben ist statt als Bibliothek eingebunden

| Statt | Selbst geschrieben in | Warum |
|---|---|---|
| `ESP32-audioI2S` (schreibfaul1) | `wav_player.cpp` | ~700 kB gespart, dadurch passt OTA mit ins Flash. Kostet MP3-Unterstützung. |
| `ld2410` (ncmreynolds) | `ld2410_driver.cpp` | Das Dashboard braucht den Engineering-Modus (Live-Energie pro Gate) und das Zurücklesen der Sensorkonfiguration. Über die Library ist das je nach Version nicht einheitlich erreichbar. |
| `ESPAsyncWebServer` + `AsyncTCP` | `web_api.cpp` auf Basis des Core-`WebServer` | Zwei Fremdbibliotheken gespart. Als Nebeneffekt läuft alles in derselben Task wie `loop()`, wodurch die Synchronisation zwischen Audio-Stream und Dateizugriff entfällt. |
| `ArduinoJson` | JSON von Hand in `web_api.cpp` | Die API nimmt Formularfelder entgegen und gibt nur JSON aus. Ausgeben ist trivial, ein Parser wird nirgends gebraucht. |
| `PubSubClient` | `mqtt.cpp` | MQTT 3.1.1 ist ein überschaubares Binärprotokoll. QoS 0 mit Last Will reicht für Home Assistant vollständig aus. |
| `WiFiManager` | `netmgr.cpp` | Hotspot-Fallback und Captive Portal sind rund 240 Zeilen und lassen sich so genau an das Dashboard anpassen. |

---

## 4. Dateien im Sketch-Ordner

Alle Dateien müssen im Ordner **`Birdbox/`** liegen, die Arduino IDE
kompiliert sie automatisch mit.

| Datei | Inhalt |
|---|---|
| `birdbox.ino` | Hauptprogramm: setup/loop, Auslöselogik |
| `config.h` | Pins, Grenzwerte, Struktur der Einstellungen |
| `settings.cpp` | Speichern/Laden in NVS, Statistikzähler |
| `player.h/.cpp` | Soundliste, Sound-Sets, Wiedergabe mit Fade, SD-Zugriffsschutz |
| `wav_player.h/.cpp` | WAV-Dekodierung, Prüfton und I2S-Ausgabe |
| `ld2410_driver.h/.cpp` | UART-Treiber für den LD2410C |
| `netmgr.h/.cpp` | WLAN, Hotspot-Fallback, Captive Portal, mDNS, NTP, Tagesplan |
| `mqtt.h/.cpp` | MQTT-Client und Home-Assistant-Autodiscovery |
| `web_api.h/.cpp` | HTTP-Routen, JSON-API, Upload, Selbsttest, Sicherung, OTA |
| `web_ui.h` | Dashboard und Einrichtungsassistent als eingebettetes HTML |

---

## 5. Verkabelung

Identisch zu Abschnitt 5 der Bauanleitung. Zwei Ergänzungen:

- **TX/RX des LD2410C werden hier gebraucht** (GPIO 16/17), sonst lassen sich Gates und
  Empfindlichkeit nicht im Browser einstellen. Ohne UART funktioniert die Box trotzdem –
  dann läuft sie über den OUT-Pin und du stellst den Sensor per Handy-App ein.
  Umschalten unter *Sensor → UART benutzen*.
- **GPIO 2** treibt die Onboard-LED: dauerhaft an bei Präsenz, schnelles Blinken beim
  Abspielen, langsames Blinken im Hotspot-Modus. Abschaltbar unter *System*.

---

## 6. Das Dashboard

| Reiter | Inhalt |
|---|---|
| **Status** | Präsenzanzeige, Distanz und Energie live, Master-Schalter, Grundlautstärke, Fade-Zeiten, Sperrzeit, Zähler |
| **Sounds** | Set-Auswahl, WAV-Dateien per Drag & Drop hochladen, einzeln an-/abschalten, umbenennen, löschen, probeweise abspielen |
| **Sensor** | UART an/aus, Auslösung (Bewegung/ruhend/Mindest-Energie), Reichweite in Gates, Empfindlichkeit für alle 9 Gates, Live-Balken im Engineering-Modus, distanzabhängige Lautstärke |
| **Zeitplan** | NTP und Zeitzone, Tagesplan mit vier Lautstärke-Fenstern, Ereignis-Log |
| **WLAN** | Netzsuche, Verbindung, Hostname, Hotspot-Name und -Passwort |
| **System** | Einrichtungsassistent, Speicher- und SD-Info, MQTT, Sicherung, optionaler Login, Firmware-Update, Neustart, Werksreset |

Alle Einstellungen werden sofort beim Ändern gespeichert (NVS, übersteht Stromausfall).

### Einrichtungsassistent

Startet beim allerersten Mal von selbst und ist danach über **System → Assistent starten**
erreichbar. Er geht in zehn Schritten alle Bauteile durch:

| Schritt | Was geprüft wird |
|---|---|
| Board und Strom | Chip, Flash, freier Speicher, **Grund des letzten Neustarts** |
| SD-Karte | Erkannt, plus echter Schreib-Lese-Test mit Vergleich |
| Sounds | Anzahl Dateien im aktiven Set |
| Audio | Prüfton, du bestätigst ob du ihn hörst |
| Radarsensor | Antwortet der LD2410C per UART, welche Firmware |
| Präsenz | Live-Anzeige, du gehst davor und siehst ob er anschlägt |
| Reichweite | Live-Balken pro Gate, Reichweite direkt einstellen |
| Netzwerk und Zeit | WLAN, Adresse, NTP, MQTT |
| Fertig | Zusammenfassung mit Ampel je Punkt |

Bei jedem Fehlschlag blendet er die typischen Ursachen ein – in der Reihenfolge, in der
sie erfahrungsgemäß auftreten. Beim Brownout zum Beispiel zuerst den Elko, beim
fehlenden Ton zuerst den SD-Pin des MAX98357A.

Der Prüfton wird in der Firmware erzeugt, nicht von der Karte gelesen. Du kannst Audio
also testen, bevor überhaupt eine Datei auf der SD liegt – und wenn er zu hören ist,
weißt du, dass Verstärker, Lautsprecher und I2S-Verdrahtung stimmen.

### Sound-Sets

Lege auf der SD-Karte Unterordner an, zum Beispiel `/fruehling`, `/sommer`, `/herbst`,
`/winter`. Im Dashboard wählst du eines aus; hochgeladene Dateien landen immer im
aktiven Set.

Mit **Automatisch nach Jahreszeit** wechselt die Box selbst: März–Mai `fruehling`,
Juni–August `sommer`, September–November `herbst`, Dezember–Februar `winter`. Geprüft
wird einmal pro Stunde. Fehlt der passende Ordner, bleibt das aktuelle Set stehen –
die Box wird nie stumm, nur weil ein Ordner fehlt.

### Tagesplan

Vier Zeitfenster mit je eigener Lautstärke. Es gilt immer das Fenster, dessen Startzeit
zuletzt erreicht wurde – dasselbe Prinzip wie bei einer Heizungssteuerung. Lautstärke `0`
bedeutet stumm, das ersetzt die frühere Nachtruhe.

Voreinstellung: ab 07:00 Lautstärke 10, ab 09:00 Lautstärke 14, ab 20:00 Lautstärke 8,
ab 22:00 stumm.

Ohne gültige Uhrzeit (kein WLAN, kein NTP) wird der Plan ignoriert und die
Grundlautstärke benutzt. Die Box bleibt lieber hörbar als versehentlich taub.

### Sensor einstellen — der praktische Weg

1. Reiter **Sensor** → *Live-Ansicht* einschalten
2. Vor die Box stellen, weggehen, wieder hingehen – die Balken zeigen, welche Gates
   ansprechen
3. Empfindlichkeit der Gates hochdrehen, die fälschlich anschlagen
   (**höherer Wert = unempfindlicher**)
4. *In den Sensor schreiben* – die Werte bleiben dauerhaft **im Sensor**, auch wenn
   der ESP32 später ohne UART läuft
5. Live-Ansicht wieder ausschalten (der Sensor sendet in diesem Modus deutlich mehr Daten)

---

## 7. Wie SD-Karte und Audio sich nicht in die Quere kommen

Der Audio-Stream liest permanent von der SD-Karte. Weil der Core-`WebServer` in
derselben Schleife bedient wird wie die Wiedergabe, kann nie gleichzeitig gestreamt und
geschrieben werden – das erledigt sich von selbst. `sdAcquire()` beendet lediglich eine
laufende Wiedergabe, damit der WAV-Player die Datei freigibt.

Praktisch heißt das: **beim Hochladen, Löschen, Umbenennen und beim OTA-Update bricht
ein gerade laufender Vogel ab.** Das ist die einzige Stelle, an der du es merkst.

Der Preis dieser Bauweise: während ein großer Upload läuft, kommt die Schleife nicht
zum Zug. Das ist unkritisch, weil ohnehin nichts abgespielt wird; der Sensor sammelt
seine Daten so lange im UART-Puffer.

---

## 7a. Home Assistant / MQTT

Unter **System → Home Assistant / MQTT** Broker eintragen und einschalten. Mit
aktivierter Autodiscovery meldet sich die Box selbst an und erscheint als Gerät
„Birdbox" mit vier Entitäten: Präsenz (Belegungssensor), Aktiv (Schalter),
Distanz und Läuft gerade.

| Topic | Richtung | Inhalt |
|---|---|---|
| `birdbox/status` | raus | `online` / `offline` (Last Will, retained) |
| `birdbox/state` | raus | JSON mit Präsenz, Lautstärke, Distanz, Set |
| `birdbox/cmd` | rein | `play`, `stop`, `on`, `off`, `volume 12`, `set sommer` |

Zum Ausprobieren ohne Home Assistant:

```bash
mosquitto_sub -h 192.168.1.10 -t 'birdbox/#' -v
```

```bash
mosquitto_pub -h 192.168.1.10 -t birdbox/cmd -m 'volume 8'
```

Der Client kann kein TLS. Für ein Heimnetz ist das in Ordnung; über das Internet
sollte die Box ohnehin nicht erreichbar sein.

---

## 7b. Einstellungen sichern

**System → Sicherung herunterladen** liefert eine Textdatei mit allen Einstellungen,
eine `schlüssel=wert`-Zeile pro Wert. Zum Zurückspielen dieselbe Datei ins Feld darunter
ziehen.

Die Datei ist bewusst lesbar und von Hand editierbar. Nicht enthalten sind das
WLAN-Passwort und das MQTT-Passwort – ein Backup soll nicht zum Schlüsselbund werden.
Die WLAN-Zugangsdaten lassen sich generell nur über den geprüften Verbindungsvorgang
setzen, damit sich die Box nicht durch einen Tippfehler selbst aussperrt.

Nützlich vor allem, weil die neun Gate-Empfindlichkeiten die eigentliche Fummelarbeit
sind. Für eine zweite Box: Sicherung einspielen, fertig.

---

## 8. Sounds

Wie in Abschnitt 4 der Bauanleitung: FAT32, Dateien im Wurzelverzeichnis, keine Umlaute,
keine Leerzeichen, 8–20 Sekunden pro Clip. **Format ist aber WAV, nicht MP3** – der
Grund steht in Abschnitt 3.

Konvertieren nach mono, 16 Bit, 22050 Hz, normalisiert:

```bash
for f in *.mp3; do ffmpeg -i "$f" -ac 1 -ar 22050 -sample_fmt s16 -af loudnorm "${f%.mp3}.wav"; done
```

Das ist die empfohlene Einstellung: 22050 Hz reichen für Vogelstimmen locker (die
liegen unter 10 kHz) und ergeben 44 kB pro Sekunde, also rund 880 kB für 20 Sekunden.

Wenn dir der Platz knapp wird oder du viele Sounds willst, geht auch 8 Bit – halbiert
die Dateigröße, rauscht aber leise im Hintergrund:

```bash
for f in *.mp3; do ffmpeg -i "$f" -ac 1 -ar 22050 -acodec pcm_u8 -af loudnorm "${f%.mp3}.wav"; done
```

| Format | pro Sekunde | 20-Sekunden-Clip | Klang |
|---|---|---|---|
| 22050 Hz, 16 Bit, mono | 44 kB | ~880 kB | empfohlen |
| 22050 Hz, 8 Bit, mono | 22 kB | ~440 kB | leises Grundrauschen |
| 44100 Hz, 16 Bit, mono | 88 kB | ~1,8 MB | kein hörbarer Gewinn |

Auf einer 8-GB-Karte ist selbst die große Variante kein Thema – 64 Clips à 880 kB sind
56 MB. Spürbar ist es nur beim Hochladen über WLAN: rechne mit etwa 10–20 Sekunden
pro Datei.

Zusätzlich gilt für diese Firmware:

- Erkannt wird ausschließlich `.wav` (PCM, 8 oder 16 Bit, mono oder stereo)
- Unterordner auf der Karte werden zu Sound-Sets (siehe Abschnitt 6)
- Die Samplerate wird pro Datei aus dem Header gelesen – du kannst also mischen
- Dateien, die mit `_` oder `.` beginnen, werden ignoriert
- Maximal 64 Sounds (`MAX_SOUNDS` in `config.h`)
- `/_disabled.txt` legt die Firmware selbst an: dort stehen die im Browser
  deaktivierten Sounds. Nicht von Hand löschen, sonst sind wieder alle aktiv.
- Beim Upload werden Leerzeichen automatisch zu `_`; andere Sonderzeichen
  werden abgelehnt

---

## 9. Wenn der Upload scheitert

Typische Meldung: `Connecting.......` gefolgt von
`A fatal error occurred: No more data to read from the serial port.`

Der Sketch ist dann bereits fertig kompiliert – es hakt nur an der Verbindung zum
Board. In dieser Reihenfolge durchgehen:

1. **Module vom 5-V-Strang trennen.** Der häufigste Fall bei diesem Aufbau: MAX98357A,
   LD2410C und SD-Modul hängen gemeinsam am `VIN`-Pin. Beim Flashen zieht der USB-Port
   ohnehin schon viel, und der Einbruch reißt den USB-Seriell-Wandler mit. Zum Flashen
   nur den nackten ESP32 anschließen, danach wieder verbinden.
2. **BOOT-Taste gedrückt halten**, sobald `Connecting......` erscheint – loslassen,
   wenn `Writing at 0x...` läuft.
3. **Upload Speed auf `115200`** stellen. 921600 ist für manche CP2102/CH340 zu schnell,
   besonders an langen oder billigen Kabeln.
4. **Serial Monitor schließen** und prüfen, dass kein anderes Programm COM6 belegt.
5. **Datenkabel statt Ladekabel.** Reine Ladekabel haben keine Datenadern – das Board
   taucht dann zwar als COM-Port auf, wenn ein Wandler im Kabel sitzt, überträgt aber nichts.
6. **10 µF Elko zwischen `EN` und `GND`**, falls die Auto-Reset-Schaltung des Boards
   unzuverlässig ist. Beim Flashen einstecken, danach kann er drinbleiben.

Erst wenn nichts davon hilft, lohnt der Blick auf den Treiber oder einen anderen
USB-Port. Am Sketch liegt es nicht – die Größenangabe vor der Fehlermeldung beweist,
dass das Kompilieren durchgelaufen ist.

---

## 10. Troubleshooting

Ergänzend zu Abschnitt 14 der Bauanleitung:

| Symptom | Ursache / Lösung |
|---|---|
| `Sketch zu groß` | Partition Scheme auf `Minimal SPIFFS (1.9MB APP with OTA)` stellen |
| `ESPAsyncWebServer.h: No such file` | Alte Fassung dieser Firmware. Der aktuelle Stand braucht die Bibliothek nicht mehr – `web_api.cpp` neu aus diesem Ordner übernehmen. |
| `Audio.h: No such file` | Alte Fassung. Der aktuelle Stand nutzt `wav_player.cpp` und braucht ESP32-audioI2S nicht mehr. |
| Datei wird nicht angezeigt oder abgelehnt | Es wird nur WAV gelesen. MP3 vorher konvertieren (Abschnitt 8). Im Ereignis-Log unter *Zeitplan* steht der genaue Grund, z. B. „Nur unkomprimiertes PCM“. |
| `WebServer.h: No such file` | Board steht nicht auf `ESP32 Dev Module` |
| `WebServer does not name a type` | Im Sketch-Ordner liegt noch die alte `webserver.h`. Windows unterscheidet keine Gross-/Kleinschreibung, deshalb verdeckt sie das `WebServer.h` des Cores. Loeschen – die Datei heisst jetzt `web_api.h`. |
| `multiple definition of 'webBegin()'` beim Linken | Verwaiste Objektdatei im Build-Cache nach einer Umbenennung. Die IDE räumt gelöschte Dateien dort nicht auf. `Sketch → Kompilierten Ordner leeren`, oder `%LOCALAPPDATA%\arduino\sketches\` löschen. |
| `Multiple libraries were found for "Audio.h"` | Tritt jetzt nicht mehr auf – die Firmware bindet `Audio.h` nicht mehr ein. Die Ordner `Audio` und `ESP32-audioI2S-master` in `Dokumente\Arduino\libraries` kannst du löschen. |
| `Multiple libraries were found for "SD.h"` | Gleiche Ursache. Die AVR-`SD` in `Dokumente\Arduino\libraries` löschen; die richtige kommt aus dem ESP32-Core. |
| Hotspot erscheint nicht | Läuft die Box schon im WLAN? Dann ist der Hotspot aus – IP im Router nachsehen oder `birdbox.local` probieren. Notfalls Werksreset per BOOT-Taste. |
| Captive Portal öffnet sich nicht | Manche Androids öffnen es nicht automatisch. `http://192.168.4.1` von Hand eingeben. |
| `birdbox.local` geht erst, dann nicht mehr | Der mDNS-Responder verlor beim Abschalten des Hotspots (nach 2 Minuten) seine Schnittstelle. Seit v1.1.1 wird er dabei neu aufgesetzt. Die IP-Adresse funktionierte in dem Zustand immer. |
| `birdbox.local` geht gar nicht | Android kann mDNS nicht ohne Hilfsapp. Direkt die IP nehmen – sie steht oben rechts im Dashboard. |
| Sensor-Reiter zeigt „keine Daten" | TX/RX vertauscht, oder UART unter *Sensor* aus. Die Firmware probiert beim Start 256000 und dann 115200 Baud. |
| Upload bricht bei großen Dateien ab | WLAN-Signal zu schwach, oder SD-Karte voll. Datei kleiner schneiden. |
| Box startet beim Abspielen neu | Brownout – 1000 µF Elko und Netzteil prüfen (Abschnitt 14 der Bauanleitung). Der Webserver erhöht die Grundlast um ~30 mA. |
| Dashboard reagiert träge, während Ton läuft | Normal. Der Audio-Stream hat Vorrang, das Statuspolling wartet ein paar hundert Millisekunden. |
| Login vergessen | Werksreset per BOOT-Taste |

---

## 11. Wenn du am Code weiterbaust

Die Konstanten aus der Bauanleitung leben jetzt in `struct Settings` (`config.h`).
Ein neues Feld hinzufügen heißt:

1. Feld in `struct Settings` ergänzen
2. Standardwert in `settingsDefaults()` setzen
3. `SETTINGS_VERSION` erhöhen (bestehende Einstellungen fallen dann auf Defaults zurück)
4. In `configJson()` (`web_api.cpp`) ausgeben und in `configApplyKV()` (`settings.cpp`)
   entgegennehmen – Web-API, MQTT und Sicherung nutzen alle diesen einen Punkt
6. Optional in `settingsExport()` ergänzen, damit es in der Sicherung landet
5. Bedienelement in `web_ui.h` mit `data-cfg="feldname"` versehen – Laden und
   Speichern passiert automatisch

Die API ist bewusst formularbasiert (kein JSON-Parser an Bord), du kannst also alles
direkt testen:

```bash
curl -X POST -d "volume=18" http://birdbox.local/api/config
```

```bash
curl http://birdbox.local/api/status
```

---

## 12. Was sich mit Version 1.1 geändert hat

| Neu | Wo |
|---|---|
| Fade-out greift jetzt auch **am Dateiende**, nicht nur beim manuellen Stopp | `player.cpp` |
| **Sound-Sets** in Unterordnern, wahlweise automatisch nach Jahreszeit | Reiter Sounds |
| **Tagesplan** mit vier Lautstärke-Fenstern statt binärer Nachtruhe | Reiter Zeitplan |
| **Einstellungen sichern** und zurückspielen als Textdatei | Reiter System |
| **MQTT / Home Assistant** mit Autodiscovery | Reiter System |
| **Einrichtungsassistent** mit Selbsttest aller Bauteile | System → Assistent starten |
| **Prüfton** im Player, testet Audio ohne Dateien auf der Karte | `wav_player.cpp` |

> **Beim ersten Start nach dem Update sind alle Einstellungen zurückgesetzt.**
> Die Konfigurationsstruktur hat sich geändert (`SETTINGS_VERSION` von 3 auf 4), deshalb
> fällt die Box auf die Standardwerte zurück. Das betrifft auch die WLAN-Zugangsdaten –
> die Box öffnet also wieder ihren Hotspot.
>
> Falls du schon eine Version 1.0 laufen hattest: Sicherung vorher ziehen geht nicht,
> die Funktion gab es dort noch nicht. Ab jetzt schon.

---

## 13. Version 1.1.1 — Dashboard war nach zwei Minuten weg

Symptom: Die Box lief normal weiter, aber `http://birdbox.local` antwortete
nach ein paar Minuten nicht mehr. Unter der **IP-Adresse** war sie die ganze Zeit
erreichbar.

Ursache: Der mDNS-Responder wird einmal beim Start an die vorhandenen
Netzwerkschnittstellen gebunden. Nach zwei Minuten (`AP_GRACE_MS`) schaltet die Box
ihren Hotspot ab, sobald sie im Heim-WLAN hängt — dabei verliert der Responder seine
Schnittstelle und verstummt, ohne einen Fehler zu melden.

Behoben, dazu drei weitere Härtungen an derselben Baustelle:

| Änderung | Warum |
|---|---|
| mDNS wird nach jedem Schnittstellenwechsel neu aufgesetzt | Der eigentliche Fehler |
| Kein `WiFi.mode()`-Wechsel mehr beim Abschalten des Hotspots | Der Moduswechsel konfiguriert die Schnittstellen neu und kann die Station-Verbindung mitreißen |
| Hotspot öffnet erst nach 20 s ohne WLAN, nicht sofort | Ein kurzer Aussetzer ist normal; sofortiges Umschalten stört genau die Wiederverbindung |
| Dashboard fragt alle 2 s statt jede Sekunde ab, ohne Überlappung, und pausiert bei verstecktem Tab | Der Core-`WebServer` bedient nur **einen** Client gleichzeitig und wartet auf einen stummen Client bis zu 5 s (`HTTP_MAX_DATA_WAIT`). Überlappende Abfragen lassen ihn hinterherhinken. |
| `SD.usedBytes()` nur noch alle 30 s statt bei jeder Statusabfrage | Läuft die FAT durch und kostet auf großen Karten spürbar Zeit |

Zusätzlich schreibt die Firmware alle 30 Sekunden eine Diagnosezeile auf die serielle
Schnittstelle:

```
[health] up=310s heap=142856 min=118204 wifi=ok ip=192.168.1.42 rssi=-58 ap=0
```

`min` ist der jemals niedrigste freie Speicher. Fällt der über Stunden kontinuierlich,
liegt ein Speicherleck vor — dann bitte diese Zeilen mitschicken.

> **Faustregel:** Wenn das Dashboard nicht antwortet, immer zuerst die **IP-Adresse**
> probieren. Klappt die, ist es ein Namensauflösungsproblem und nicht die Box.
