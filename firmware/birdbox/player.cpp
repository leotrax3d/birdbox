#include "player.h"
#include "wav_player.h"
#include <SD.h>
#include <FS.h>
#include <stdarg.h>
#include <time.h>

// Datei auf der SD, in der deaktivierte Sounds vermerkt werden (eine je Zeile).
static const char *DISABLED_FILE = "/_disabled.txt";

static WavPlayer   wav;
static bool        gAudioOk = false;
static SoundEntry  gSounds[MAX_SOUNDS];
static int         gSoundCount = 0;

// ---------------- Wiedergabezustand ----------------
enum PlayState : uint8_t { PS_IDLE, PS_FADE_IN, PS_PLAYING, PS_FADE_OUT };

static PlayState     gState      = PS_IDLE;
static String        gCurrent    = "";
static String        gLastPlayed = "";
static int           gTargetVol  = 14;
static uint8_t       gCurVol     = 0;
static unsigned long gFadeStart  = 0;
static unsigned long gPlayStart  = 0;
static bool          gAmbient    = false;   // Dauerschleife statt Einzelruf
static unsigned long gSessionStart = 0;    // Beginn der Wiedergabe insgesamt.
                                           // Bleibt im Ambient-Modus ueber
                                           // Dateigrenzen hinweg stehen.

// ---------------- SD-Handshake ----------------
static volatile bool gSdRequested = false;   // Webserver moechte die SD
static volatile bool gSdGranted   = false;   // loop() hat freigegeben

// ---------------- Log-Ringpuffer ----------------
struct LogLine { char text[80]; unsigned long ms; time_t ts; };
static LogLine gLog[LOG_LINES];
static int     gLogHead  = 0;
static int     gLogCount = 0;

// ==========================================================================
// Hilfsfunktionen
// ==========================================================================

String jsonEscape(const String &s) {
  String o;
  o.reserve(s.length() + 8);
  for (size_t i = 0; i < s.length(); i++) {
    char c = s[i];
    switch (c) {
      case '"':  o += "\\\""; break;
      case '\\': o += "\\\\"; break;
      case '\n': o += "\\n";  break;
      case '\r': o += "\\r";  break;
      case '\t': o += "\\t";  break;
      default:
        if ((uint8_t)c < 0x20) { char b[8]; snprintf(b, sizeof(b), "\\u%04x", c); o += b; }
        else o += c;
    }
  }
  return o;
}

void logEvent(const char *fmt, ...) {
  LogLine &l = gLog[gLogHead];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(l.text, sizeof(l.text), fmt, ap);
  va_end(ap);
  l.ms = millis();
  time_t now = time(nullptr);
  l.ts = (now > 1700000000) ? now : 0;      // nur wenn NTP schon lief

  gLogHead = (gLogHead + 1) % LOG_LINES;
  if (gLogCount < LOG_LINES) gLogCount++;

  Serial.printf("[log] %s\n", l.text);
}

String logAsJson() {
  String o = "[";
  for (int i = 0; i < gLogCount; i++) {
    int idx = (gLogHead - 1 - i + LOG_LINES * 2) % LOG_LINES;   // neueste zuerst
    if (i) o += ",";
    o += "{\"ms\":" + String(gLog[idx].ms) +
         ",\"ts\":" + String((uint32_t)gLog[idx].ts) +
         ",\"t\":\"" + jsonEscape(String(gLog[idx].text)) + "\"}";
  }
  o += "]";
  return o;
}

void logClear() { gLogHead = 0; gLogCount = 0; }

// ==========================================================================
// Soundliste
// ==========================================================================

// Es wird nur WAV abgespielt - siehe wav_player.h zur Begruendung.
static bool isAudioName(const String &n) {
  String l = n; l.toLowerCase();
  return l.endsWith(".wav");
}

// ==========================================================================
// Sound-Sets
// ==========================================================================

static String gSets[MAX_SETS];
static int    gSetCount = 0;

void setsScan() {
  gSetCount = 0;
  File root = SD.open("/");
  if (!root) return;

  while (true) {
    File f = root.openNextFile();
    if (!f) break;
    if (f.isDirectory()) {
      String name = f.name();
      int slash = name.lastIndexOf('/');
      if (slash >= 0) name = name.substring(slash + 1);
      // System- und Hilfsordner ausblenden
      if (name.length() && !name.startsWith("_") && !name.startsWith(".") &&
          !name.equalsIgnoreCase("System Volume Information") && gSetCount < MAX_SETS) {
        gSets[gSetCount++] = name;
      }
    }
    f.close();
  }
  root.close();
}

int           setsCount()      { return gSetCount; }
const String &setAt(int i)     { return gSets[i]; }

bool setExists(const String &name) {
  for (int i = 0; i < gSetCount; i++) if (gSets[i].equalsIgnoreCase(name)) return true;
  return false;
}

String activeSetPath() {
  if (!gCfg.soundSet[0]) return "/";
  return "/" + String(gCfg.soundSet);
}

String seasonFolder() {
  struct tm ti;
  if (!getLocalTime(&ti, 5)) return "";
  int m = ti.tm_mon + 1;                       // 1..12
  if (m >= 3  && m <= 5)  return "fruehling";
  if (m >= 6  && m <= 8)  return "sommer";
  if (m >= 9  && m <= 11) return "herbst";
  return "winter";
}

bool setsApplyAuto() {
  if (!gCfg.autoSeason) return false;

  String want = seasonFolder();
  if (!want.length()) return false;            // ohne gueltige Uhrzeit nichts tun
  if (!setExists(want)) return false;          // Ordner gibt es nicht - beim Alten bleiben
  if (want.equalsIgnoreCase(gCfg.soundSet)) return false;

  strlcpy(gCfg.soundSet, want.c_str(), sizeof(gCfg.soundSet));
  settingsSave();
  soundsScan();
  logEvent("Seasonal set switched to /%s", gCfg.soundSet);
  return true;
}

static void loadEnabledList() {
  for (int i = 0; i < gSoundCount; i++) gSounds[i].enabled = true;
  if (!SD.exists(DISABLED_FILE)) return;

  File f = SD.open(DISABLED_FILE, FILE_READ);
  if (!f) return;
  while (f.available()) {
    String line = f.readStringUntil('\n');
    line.trim();
    if (!line.length()) continue;
    if (!line.startsWith("/")) line = "/" + line;
    int idx = soundIndexByPath(line);
    if (idx >= 0) gSounds[idx].enabled = false;
  }
  f.close();
}

void soundsSaveEnabledList() {
  File f = SD.open(DISABLED_FILE, FILE_WRITE);
  if (!f) { logEvent("Could not write %s", DISABLED_FILE); return; }
  for (int i = 0; i < gSoundCount; i++)
    if (!gSounds[i].enabled) { f.print(gSounds[i].path); f.print("\n"); }
  f.close();
}

void soundsScan() {
  gSoundCount = 0;
  setsScan();

  // Zeigt die Konfiguration auf einen Ordner, den es nicht mehr gibt,
  // still auf das Wurzelverzeichnis zurueckfallen.
  if (gCfg.soundSet[0] && !setExists(gCfg.soundSet)) {
    logEvent("Set /%s not found, using the root directory", gCfg.soundSet);
    gCfg.soundSet[0] = 0;
  }

  String dir = activeSetPath();
  File root = SD.open(dir.c_str());
  if (!root) { logEvent("Folder %s not readable", dir.c_str()); return; }

  String prefix = (dir == "/") ? "/" : dir + "/";

  while (true) {
    File f = root.openNextFile();
    if (!f) break;

    String name = f.name();
    String base = name.substring(name.lastIndexOf('/') + 1);

    // Punktdateien, Unterstrich-Praefix und Verzeichnisse ueberspringen
    if (!f.isDirectory() && isAudioName(base) &&
        !base.startsWith("_") && !base.startsWith(".") && gSoundCount < MAX_SOUNDS) {
      gSounds[gSoundCount].path    = prefix + base;
      gSounds[gSoundCount].size    = f.size();
      gSounds[gSoundCount].enabled = true;
      gSounds[gSoundCount].plays   = 0;
      gSoundCount++;
    }
    f.close();
  }
  root.close();

  loadEnabledList();
  logEvent("%s: %d sounds (%d enabled)", dir.c_str(), gSoundCount, soundsEnabledCount());
}

int         soundsCount()          { return gSoundCount; }
SoundEntry &soundAt(int i)         { return gSounds[i]; }

int soundIndexByPath(const String &path) {
  String p = path;
  if (!p.startsWith("/")) p = "/" + p;
  for (int i = 0; i < gSoundCount; i++) if (gSounds[i].path == p) return i;
  return -1;
}

void soundsSetEnabled(const String &path, bool enabled) {
  int i = soundIndexByPath(path);
  if (i >= 0) gSounds[i].enabled = enabled;
}

int soundsEnabledCount() {
  int n = 0;
  for (int i = 0; i < gSoundCount; i++) if (gSounds[i].enabled) n++;
  return n;
}

// ==========================================================================
// Wiedergabe
// ==========================================================================

void playerBegin() {
  gAudioOk = wav.begin(I2S_BCLK, I2S_LRC, I2S_DOUT);
  if (!gAudioOk)
    logEvent("ERROR: I2S failed to start (%s)", wav.lastError());
  wav.setVolume(0);
  gCurVol = 0;
  gState  = PS_IDLE;
}

uint8_t       playerVolume()  { return gCurVol; }
bool          playerIsBusy()  { return gState != PS_IDLE; }
const String &playerCurrent() { return gCurrent; }

bool playerPlay(const String &path, int targetVolume) {
  if (gSdGranted) return false;                 // SD gerade beim Webserver
  if (targetVolume < 1)  targetVolume = 1;
  if (targetVolume > 21) targetVolume = 21;

  wav.stop();
  wav.setVolume(0);
  gCurVol  = 0;
  gAmbient = false;

  if (!wav.open(SD, path.c_str())) {
    logEvent("Playback failed: %s (%s)", path.c_str(), wav.lastError());
    gState = PS_IDLE;
    return false;
  }

  gCurrent    = path;
  gLastPlayed = path;
  gTargetVol  = targetVolume;
  gFadeStart    = millis();
  gPlayStart    = millis();
  gSessionStart = millis();
  gState      = (gCfg.fadeInMs > 0) ? PS_FADE_IN : PS_PLAYING;
  if (gState == PS_PLAYING) { wav.setVolume(gTargetVol); gCurVol = gTargetVol; }

  int idx = soundIndexByPath(path);
  if (idx >= 0) gSounds[idx].plays++;
  gStats.plays++;
  statsMarkDirty();

  logEvent("Playing %s (volume %d)", path.c_str(), targetVolume);
  return true;
}

// Einen aktiven Sound ziehen, moeglichst nicht denselben zweimal.
static String pickRandomEnabled() {
  int n = soundsEnabledCount();
  if (n == 0) return String();

  for (int attempt = 0; attempt < 8; attempt++) {
    int target = random(n);
    int seen = 0;
    for (int i = 0; i < gSoundCount; i++) {
      if (!gSounds[i].enabled) continue;
      if (seen++ == target) {
        if (gCfg.shuffleNoRepeat && n > 1 && gSounds[i].path == gLastPlayed) break;
        return gSounds[i].path;
      }
    }
  }
  // Nach mehreren Fehlversuchen den ersten aktiven nehmen.
  for (int i = 0; i < gSoundCount; i++)
    if (gSounds[i].enabled) return gSounds[i].path;
  return String();
}

bool playerPlayRandom(int targetVolume) {
  String p = pickRandomEnabled();
  if (!p.length()) { logEvent("No enabled sounds"); return false; }
  return playerPlay(p, targetVolume);
}

// Welche Datei der Ambient-Modus als naechstes spielt.
static String ambientPath() {
  if (gCfg.ambientFile[0]) return String(gCfg.ambientFile);
  return pickRandomEnabled();
}

bool playerIsAmbient() { return gAmbient; }

bool playerPlayAmbient(int targetVolume) {
  String p = ambientPath();
  if (!p.length()) { logEvent("Ambient mode: no file found"); return false; }
  if (!playerPlay(p, targetVolume)) return false;
  gAmbient = true;
  return true;
}

// Naechsten Durchlauf anhaengen, ohne Fade und ohne neue Log-Zeile - sonst
// blendet der Klang bei jedem Dateiende auf und ab und das Log laeuft voll.
static bool ambientContinue() {
  String p = ambientPath();
  if (!p.length()) return false;
  if (!wav.open(SD, p.c_str())) return false;

  wav.setVolume(gCurVol);
  gCurrent    = p;
  gLastPlayed = p;
  gPlayStart  = millis();

  int idx = soundIndexByPath(p);
  if (idx >= 0) gSounds[idx].plays++;
  return true;
}

void playerStop(bool fade) {
  if (gState == PS_IDLE) return;
  // Schon am Ausblenden? Dann nicht erneut anstossen - sonst setzt jeder
  // weitere Aufruf den Startzeitpunkt zurueck und die Blende endet nie.
  if (gState == PS_FADE_OUT) return;
  if (fade && gCfg.fadeOutMs > 0) {
    gState     = PS_FADE_OUT;
    gFadeStart = millis();
  } else {
    wav.stop();
    wav.setVolume(0);
    gCurVol  = 0;
    gState   = PS_IDLE;
    gCurrent = "";
  }
}

static void finishPlayback() {
  gAmbient = false;
  wav.stop();
  wav.setVolume(0);
  gCurVol = 0;
  if (gPlayStart) {
    gStats.playSeconds += (millis() - gPlayStart) / 1000;
    statsMarkDirty();
  }
  gState   = PS_IDLE;
  gCurrent = "";
}

// ---- Auftraege aus der Webserver-Task ----
static volatile bool gReqPlay   = false;
static volatile bool gReqRandom = false;
static volatile bool gReqStop   = false;
static String        gReqPath;
static volatile int  gReqVol    = 14;

void playerRequestPlay(const String &path, int targetVolume) {
  gReqPath = path; gReqVol = targetVolume; gReqRandom = false; gReqPlay = true;
}
void playerRequestRandom(int targetVolume) {
  gReqVol = targetVolume; gReqPlay = false; gReqRandom = true;
}
void playerRequestStop() { gReqStop = true; }

static volatile bool     gReqTone     = false;
static volatile bool     gReqPinTest  = false;
static volatile bool     gReqPinStop  = false;
static volatile uint16_t gReqToneFreq = 880;
static volatile uint16_t gReqToneMs   = 1200;

void playerRequestTone(uint16_t freqHz, uint16_t durationMs, int targetVolume) {
  gReqToneFreq = freqHz;
  gReqToneMs   = durationMs;
  gReqVol      = targetVolume;
  gReqPlay = gReqRandom = false;
  gReqTone = true;
}

static void serviceRequests() {
  if (gReqStop)   { gReqStop = false;   playerStop(true); }
  if (gReqPlay)   { gReqPlay = false;   playerPlay(gReqPath, gReqVol); }
  if (gReqRandom) { gReqRandom = false; playerPlayRandom(gReqVol); }

  if (gReqTone) {
    gReqTone = false;
    int v = gReqVol;
    if (v < 1)  v = 1;
    if (v > 21) v = 21;

    if (wav.playTone(gReqToneFreq, gReqToneMs)) {
      wav.setVolume(v);
      gCurVol     = v;
      gTargetVol  = v;
      gCurrent    = "Test tone";
      gPlayStart  = millis();
      // Ohne das steht gSessionStart noch auf einem alten Wert, und mit
      // gesetzter Hoechstdauer wuerde der Ton sofort wieder abgebrochen.
      gSessionStart = millis();
      gState      = PS_PLAYING;          // kein Fade - der Ton blendet selbst
      logEvent("Test tone %d Hz", gReqToneFreq);
    } else {
      logEvent("Test tone failed (%s)", wav.lastError());
    }
  }
}

static void ptLoop();          // weiter unten definiert
extern bool gPtActive;

void playerLoop() {
  // Solange die SD beim Webserver liegt, laeuft kein Audio-Streaming.
  if (gSdGranted) return;

  // Waehrend des Pin-Tests liegt I2S still, die Pins sind normale Ausgaenge.
  ptLoop();
  if (gPtActive) return;

  serviceRequests();
  wav.loop();

  switch (gState) {
    case PS_FADE_IN: {
      unsigned long el = millis() - gFadeStart;
      uint8_t v = (el >= gCfg.fadeInMs)
                    ? gTargetVol
                    : (uint8_t)((uint32_t)gTargetVol * el / gCfg.fadeInMs);
      if (v != gCurVol) { gCurVol = v; wav.setVolume(v); }
      if (el >= gCfg.fadeInMs) gState = PS_PLAYING;
      // Sehr kurze Ambient-Dateien koennen schon waehrend der Einblende
      // durch sein - dann ebenfalls anhaengen statt abbrechen.
      if (!wav.isRunning() && !(gAmbient && ambientContinue())) finishPlayback();
      break;
    }

    case PS_PLAYING:
      if (!wav.isRunning()) {
        // Im Ambient-Modus nahtlos weiter, sonst ist die Wiedergabe zu Ende.
        if (gAmbient && ambientContinue()) break;
        if (gAmbient) logEvent("Ambient mode ended: no file left");
        else          logEvent("Playback finished");
        finishPlayback();
        break;
      }
      // Hoechstdauer erreicht? Dann ausblenden, egal wie lang die Datei ist.
      // Die Blende zaehlt zur Gesamtdauer, sonst waere die Box laenger zu
      // hoeren als eingestellt.
      if (gCfg.maxPlaySec > 0) {
        unsigned long grenze = (unsigned long)gCfg.maxPlaySec * 1000UL;
        unsigned long lauf   = millis() - gSessionStart;
        if (lauf + gCfg.fadeOutMs >= grenze) {
          playerStop(true);
          break;
        }
      }
      // Rechtzeitig vor dem Dateiende ausblenden. Ohne das bricht der Ton
      // hart ab, sobald die letzten Samples durch sind. Im Ambient-Modus
      // waere genau das falsch - dort soll die Naht nicht hoerbar sein.
      if (!gAmbient && gCfg.fadeOutMs > 0) {
        uint32_t total = wav.durationMs();
        uint32_t pos   = wav.positionMs();
        if (total > gCfg.fadeOutMs && total - pos <= gCfg.fadeOutMs) {
          gState     = PS_FADE_OUT;
          gFadeStart = millis();
        }
      }
      break;

    case PS_FADE_OUT: {
      unsigned long el = millis() - gFadeStart;
      if (el >= gCfg.fadeOutMs || !wav.isRunning()) {
        finishPlayback();
      } else {
        uint8_t v = (uint8_t)((uint32_t)gTargetVol * (gCfg.fadeOutMs - el) / gCfg.fadeOutMs);
        if (v != gCurVol) { gCurVol = v; wav.setVolume(v); }
      }
      break;
    }

    case PS_IDLE:
    default:
      break;
  }
}

// Lautstaerke im laufenden Betrieb nachziehen (z. B. distanzabhaengig).
void playerSetTargetVolume(int v) {
  if (v < 1)  v = 1;
  if (v > 21) v = 21;
  gTargetVol = v;
  if (gState == PS_PLAYING && gCurVol != v) { gCurVol = v; wav.setVolume(v); }
}

// ==========================================================================
// SD-Zugriffsschutz
// ==========================================================================

bool sdIsRequested() { return gSdRequested; }

// Der Webserver laeuft in derselben Task wie loop(), es kann also nie
// gleichzeitig gestreamt und geschrieben werden. Es genuegt, die laufende
// Wiedergabe zu beenden, damit der WAV-Player die Datei freigibt.
bool sdAcquire(uint32_t timeoutMs) {
  (void)timeoutMs;
  if (gState != PS_IDLE) {
    wav.stop();
    wav.setVolume(0);
    gCurVol  = 0;
    gState   = PS_IDLE;
    gCurrent = "";
  }
  // Ausstehende Auftraege verwerfen - sie wuerden sonst gleich wieder
  // auf die gerade bearbeitete Datei zugreifen.
  gReqPlay = gReqRandom = gReqStop = false;

  gSdRequested = true;
  gSdGranted   = true;
  return true;
}

void sdRelease() {
  gSdGranted   = false;
  gSdRequested = false;
}

// Bleibt als No-op erhalten, damit loop() unveraendert bleiben kann.
void sdServeFromLoop() {}

// Vom Einrichtungsassistenten benutzt.
bool playerAudioOk() { return gAudioOk; }
uint32_t playerBytesWritten() { return wav.bytesWritten(); }

// ==========================================================================
// Pin-Test
// ==========================================================================
/* Schaltet I2S ab und legt BCLK, LRC und DIN nacheinander fest auf 3,3 V
   und auf 0 V. Damit laesst sich mit einem Multimeter am Verstaerkermodul
   beweisen, dass der ESP die Leitungen wirklich treibt - ein laufendes
   I2S-Signal mittelt sich sonst auf halbe Betriebsspannung, und ein gar
   nicht angeschlossener Eingang tut genau dasselbe. */

static const uint8_t PT_PINS[3] = { I2S_BCLK, I2S_LRC, I2S_DOUT };
static const char   *PT_NAMES[3] = { "BCLK", "LRC", "DIN" };
static const uint32_t PT_STEP_MS = 5000;

bool                 gPtActive = false;
static uint8_t       gPtStep   = 0;         // 0..5, je Pin HIGH dann LOW
static unsigned long gPtStart  = 0;
static char          gPtMsg[48] = "";

static void ptApply() {
  uint8_t pin  = PT_PINS[gPtStep / 2];
  bool    high = (gPtStep % 2) == 0;
  for (int i = 0; i < 3; i++) {
    pinMode(PT_PINS[i], OUTPUT);
    digitalWrite(PT_PINS[i], LOW);
  }
  digitalWrite(pin, high ? HIGH : LOW);
  snprintf(gPtMsg, sizeof(gPtMsg), "%s auf %s", PT_NAMES[gPtStep / 2],
           high ? "3,3 V" : "0 V");
}

/* Aus der Webserver-Task aufrufen. Der Test fasst die Audio-Bibliothek an,
   das darf nur die loop()-Task tun - sonst greifen zwei Tasks gleichzeitig
   zu und der ESP stuerzt ab. */
bool playerPinTestStart() { gReqPinTest = true; return true; }

static void ptBegin() {
  if (gPtActive) return;
  playerStop(false);
  wav.end();
  gAudioOk  = false;
  gPtActive = true;
  gPtStep   = 0;
  gPtStart  = millis();
  ptApply();
  logEvent("Pin test started");
}

static void ptFinish() {
  gPtActive = false;
  gPtMsg[0] = 0;
  // I2S wieder hochfahren, sonst bleibt die Box bis zum Neustart stumm.
  gAudioOk = wav.begin(I2S_BCLK, I2S_LRC, I2S_DOUT);
  logEvent(gAudioOk ? "Pin test finished, audio back on"
                    : "Pin test finished, but I2S did not come back");
}

void playerPinTestStop() { gReqPinStop = true; }

static void ptLoop() {
  if (gReqPinStop) { gReqPinStop = gReqPinTest = false; if (gPtActive) ptFinish(); return; }
  if (gReqPinTest) { gReqPinTest = false; ptBegin(); return; }
  if (!gPtActive) return;
  if (millis() - gPtStart < PT_STEP_MS) return;
  gPtStart = millis();
  if (++gPtStep >= 6) { ptFinish(); return; }
  ptApply();
}

bool        playerPinTestActive() { return gPtActive; }
const char *playerPinTestMsg()    { return gPtMsg; }
uint8_t     playerPinTestStep()   { return gPtStep; }
