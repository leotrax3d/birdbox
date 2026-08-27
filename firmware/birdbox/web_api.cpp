/*
 * web_api.cpp - HTTP-Dashboard, JSON-API, Datei-Upload und OTA.
 *
 * Heisst bewusst nicht "webserver.cpp": Windows unterscheidet keine Gross-
 * und Kleinschreibung, und weil der Sketch-Ordner im Include-Pfad liegt,
 * wuerde ein "webserver.h" daneben das <WebServer.h> des ESP32-Cores
 * verdecken. Der Compiler meldet dann "WebServer does not name a type".
 *
 * Nutzt den WebServer, der im ESP32-Core schon enthalten ist - es muss also
 * keine zusaetzliche Bibliothek installiert werden. Alle Handler laufen in
 * derselben Task wie loop(), deshalb ist kein Sperrmechanismus zwischen
 * Audio-Streaming und Dateizugriff noetig.
 */
#include "web_api.h"
#include "config.h"
#include "player.h"
#include "netmgr.h"
#include "ld2410_driver.h"
#include "mqtt.h"
#include "wav_player.h"
#include "dht_sensor.h"
#include "ota_update.h"
#include "web_ui.h"

#include <WiFi.h>
#include <SD.h>
#include <FS.h>
#include <Update.h>
#include <WebServer.h>
#include <esp_ota_ops.h>
#include <esp_system.h>

#define FW_VERSION FW_VERSION_STR

static WebServer server(80);

volatile bool          gRebootRequest  = false;
volatile bool          gFactoryRequest = false;
volatile unsigned long gRebootAt       = 0;

// Vom Hauptprogramm bereitgestellt (birdbox.ino)
extern unsigned long   gLastPlayEnd;
extern volatile bool   gPresenceNow;
extern volatile bool   gOccupiedNow;
extern uint16_t        gLastTriggerDist;

// Auto-Kalibrierung des Sensors, Ablauf siehe birdbox.ino
extern uint8_t gCalibState;
extern char    gCalibMsg[72];
extern uint8_t gCalibLeft;
bool radarCalibBegin(uint8_t seconds);

// SD-Karte neu einbinden, Ergebnis im Klartext. Siehe birdbox.ino
bool sdMount();
extern char gSdMsg[96];

// ==========================================================================
// Hilfen
// ==========================================================================

static void sendText(int code, const String &body);   // weiter unten definiert

/* Waehrend das Update in die Flash-Partition geschrieben wird, laeuft der
   Webserver weiter, damit der Dialog den Fortschritt zeigen kann. Aendern
   darf in dieser Zeit aber nichts - eine gleichzeitige Schreiboperation auf
   NVS oder SD waehrend Update.write() ist nicht abgesichert. Lesende
   Abfragen bleiben erlaubt. */
static bool updateLocked() {
  if (updateStatus() != UPD_DOWNLOADING) return false;
  sendText(503, "Update in progress");
  return true;
}

static bool needAuth() {
  if (!gCfg.webUser[0]) return false;
  if (server.authenticate(gCfg.webUser, gCfg.webPass)) return false;
  server.requestAuthentication();
  return true;
}

static String param(const char *name, const String &def = "") {
  return server.hasArg(name) ? server.arg(name) : def;
}
static bool hasParam(const char *name) {
  return server.hasArg(name);
}
static long paramL(const char *name, long def) {
  return server.hasArg(name) ? server.arg(name).toInt() : def;
}
static bool paramB(const char *name, bool def) {
  if (!server.hasArg(name)) return def;
  String v = server.arg(name);
  return (v == "1" || v == "true" || v == "on" || v == "yes");
}

static void copyStr(char *dst, size_t cap, const String &v) {
  strlcpy(dst, v.c_str(), cap);
}
static uint8_t clamp8(long v, long lo, long hi) {
  if (v < lo) v = lo;
  if (v > hi) v = hi;
  return (uint8_t)v;
}

// Nur harmlose Dateinamen zulassen (kein Pfadwechsel, keine Sonderzeichen).
static bool safeName(const String &n) {
  if (!n.length() || n.length() > 60) return false;
  if (n.indexOf('/') >= 0 || n.indexOf('\\') >= 0) return false;
  if (n.startsWith(".")) return false;
  for (size_t i = 0; i < n.length(); i++) {
    char c = n[i];
    bool ok = isalnum((int)c) || c == '.' || c == '-' || c == '_' || c == ' ';
    if (!ok) return false;
  }
  return true;
}

static void sendJson(int code, const String &body) {
  server.sendHeader("Cache-Control", "no-store");
  server.send(code, "application/json", body);
}
static void sendText(int code, const String &body) {
  server.send(code, "text/plain", body);
}

// ==========================================================================
// JSON-Erzeugung
// ==========================================================================

static String configJson() {
  String o = "{";
  o += "\"fw\":\"" FW_VERSION "\"";
  o += ",\"wifiSsid\":\"" + jsonEscape(String(gCfg.wifiSsid)) + "\"";
  o += ",\"apSsid\":\""   + jsonEscape(String(gCfg.apSsid))   + "\"";
  o += ",\"apPass\":\""   + jsonEscape(String(gCfg.apPass))   + "\"";
  o += ",\"hostname\":\"" + jsonEscape(String(gCfg.hostname)) + "\"";

  o += ",\"volume\":"          + String(gCfg.volume);
  o += ",\"fadeInMs\":"        + String(gCfg.fadeInMs);
  o += ",\"fadeOutMs\":"       + String(gCfg.fadeOutMs);
  o += ",\"cooldownMs\":"      + String(gCfg.cooldownMs);
  o += ",\"shuffleNoRepeat\":" + String(gCfg.shuffleNoRepeat ? "true" : "false");
  o += ",\"enabled\":"         + String(gCfg.enabled ? "true" : "false");

  o += ",\"triggerOnMoving\":"     + String(gCfg.triggerOnMoving ? "true" : "false");
  o += ",\"triggerOnStationary\":" + String(gCfg.triggerOnStationary ? "true" : "false");
  o += ",\"minEnergy\":"           + String(gCfg.minEnergy);
  o += ",\"useUartTrigger\":"      + String(gCfg.useUartTrigger ? 1 : 0);

  o += ",\"distanceVolume\":" + String(gCfg.distanceVolume ? "true" : "false");
  o += ",\"distNearCm\":"     + String(gCfg.distNearCm);
  o += ",\"distFarCm\":"      + String(gCfg.distFarCm);
  o += ",\"minVolume\":"      + String(gCfg.minVolume);

  o += ",\"radarUart\":"     + String(gCfg.radarUart ? "true" : "false");
  o += ",\"maxMovingGate\":" + String(gCfg.maxMovingGate);
  o += ",\"maxStillGate\":"  + String(gCfg.maxStillGate);
  o += ",\"holdSeconds\":"   + String(gCfg.holdSeconds);

  o += ",\"moveSens\":[";
  for (int i = 0; i < LD2410_GATES; i++) { if (i) o += ","; o += String(gCfg.moveSens[i]); }
  o += "],\"stillSens\":[";
  for (int i = 0; i < LD2410_GATES; i++) { if (i) o += ","; o += String(gCfg.stillSens[i]); }
  o += "]";

  o += ",\"scheduleEnabled\":" + String(gCfg.scheduleEnabled ? "true" : "false");
  o += ",\"slots\":[";
  for (int i = 0; i < SCHEDULE_SLOTS; i++) {
    if (i) o += ",";
    o += "{\"used\":"  + String(gCfg.slotUsed[i] ? "true" : "false");
    o += ",\"start\":" + String(gCfg.slotStart[i]);
    o += ",\"vol\":"   + String(gCfg.slotVolume[i]) + "}";
  }
  o += "]";
  o += ",\"tz\":\""        + jsonEscape(String(gCfg.tz))        + "\"";
  o += ",\"ntpServer\":\"" + jsonEscape(String(gCfg.ntpServer)) + "\"";

  // --- Sound-Sets ---
  o += ",\"soundSet\":\""  + jsonEscape(String(gCfg.soundSet)) + "\"";
  o += ",\"autoSeason\":"  + String(gCfg.autoSeason ? "true" : "false");
  o += ",\"season\":\""    + seasonFolder() + "\"";
  o += ",\"sets\":[";
  for (int i = 0; i < setsCount(); i++) {
    if (i) o += ",";
    o += "\"" + jsonEscape(setAt(i)) + "\"";
  }
  o += "]";

  // --- MQTT ---
  o += ",\"mqttEnabled\":"   + String(gCfg.mqttEnabled ? "true" : "false");
  o += ",\"mqttHost\":\""    + jsonEscape(String(gCfg.mqttHost)) + "\"";
  o += ",\"mqttPort\":"      + String(gCfg.mqttPort);
  o += ",\"mqttUser\":\""    + jsonEscape(String(gCfg.mqttUser)) + "\"";
  o += ",\"mqttPass\":\""    + jsonEscape(String(gCfg.mqttPass)) + "\"";
  o += ",\"mqttTopic\":\""   + jsonEscape(String(gCfg.mqttTopic)) + "\"";
  o += ",\"mqttDiscovery\":" + String(gCfg.mqttDiscovery ? "true" : "false");

  o += ",\"dhtEnabled\":"     + String(gCfg.dhtEnabled ? "true" : "false");
  o += ",\"dhtIntervalSec\":" + String(gCfg.dhtIntervalSec);
  o += ",\"dhtTempOffset\":"  + String(gCfg.dhtTempOffset);
  o += ",\"mqttDetail\":"     + String(gCfg.mqttDetail ? "true" : "false");
  o += ",\"mqttTriggers\":"   + String(gCfg.mqttTriggers ? "true" : "false");

  o += ",\"maxPlaySec\":"    + String(gCfg.maxPlaySec);
  o += ",\"ambientMode\":"   + String(gCfg.ambientMode ? "true" : "false");
  o += ",\"ambientFile\":\"" + jsonEscape(String(gCfg.ambientFile)) + "\"";
  o += ",\"ambientVolume\":" + String(gCfg.ambientVolume);
  o += ",\"duetEnabled\":"   + String(gCfg.duetEnabled ? "true" : "false");
  o += ",\"duetDelayMs\":"   + String(gCfg.duetDelayMs);
  o += ",\"duetTopic\":\""   + jsonEscape(String(gCfg.duetTopic)) + "\"";

  o += ",\"ledEnabled\":" + String(gCfg.ledEnabled ? "true" : "false");
  o += ",\"setupDone\":"  + String(gCfg.setupDone ? "true" : "false");
  o += ",\"webUser\":\""  + jsonEscape(String(gCfg.webUser)) + "\"";
  o += ",\"webPass\":\""  + jsonEscape(String(gCfg.webPass)) + "\"";
  o += "}";
  return o;
}

static String statusJson() {
  bool uart = gCfg.radarUart;
  bool ok   = gRadar.isConnected();

  unsigned long since = millis() - gLastPlayEnd;
  long cool = (long)gCfg.cooldownMs - (long)since;
  if (cool < 0 || gLastPlayEnd == 0) cool = 0;

  String o = "{";
  o += "\"net\":\""  + jsonEscape(netStatusText()) + "\"";
  o += ",\"ip\":\""  + netIpString() + "\"";
  o += ",\"sta\":"   + String(netStaConnected() ? "true" : "false");
  o += ",\"ap\":"    + String(netApActive() ? "true" : "false");
  o += ",\"rssi\":"  + String(netRssi());
  o += ",\"time\":\"" + timeString() + "\"";

  o += ",\"presence\":" + String(gPresenceNow ? "true" : "false");
  o += ",\"occupied\":" + String(gOccupiedNow ? "true" : "false");
  o += ",\"moving\":"   + String((uart && ok) ? (gRadar.movingDetected() ? "true" : "false") : "false");
  o += ",\"movDist\":"     + String((uart && ok) ? gRadar.movingDistance() : 0);
  o += ",\"movEnergy\":"   + String((uart && ok) ? gRadar.movingEnergy() : 0);
  o += ",\"stillDist\":"   + String((uart && ok) ? gRadar.stationaryDistance() : 0);
  o += ",\"stillEnergy\":" + String((uart && ok) ? gRadar.stationaryEnergy() : 0);
  o += ",\"radarOk\":"     + String(ok ? "true" : "false");
  o += ",\"radarUart\":"   + String(uart ? "true" : "false");
  o += ",\"radarFw\":\""   + String(gRadar.firmware) + "\"";

  o += ",\"eng\":" + String(gRadar.engineeringActive() ? "true" : "false");
  if (gRadar.engineeringActive()) {
    o += ",\"gm\":[";
    for (int i = 0; i < LD2410_GATES; i++) { if (i) o += ","; o += String(gRadar.gateMovingEnergy(i)); }
    o += "],\"gs\":[";
    for (int i = 0; i < LD2410_GATES; i++) { if (i) o += ","; o += String(gRadar.gateStationaryEnergy(i)); }
    o += "]";
  }

  o += ",\"playing\":\"" + jsonEscape(playerCurrent()) + "\"";
  o += ",\"busy\":"      + String(playerIsBusy() ? "true" : "false");
  o += ",\"i2sOk\":"     + String(playerAudioOk() ? "true" : "false");
  o += ",\"i2sBytes\":"  + String(playerBytesWritten());
  o += ",\"pinTest\":\""   + jsonEscape(playerPinTestMsg()) + "\"";
  o += ",\"vol\":"       + String(playerVolume());
  o += ",\"enabled\":"   + String(gCfg.enabled ? "true" : "false");
  // Einmal ermitteln statt viermal - jeder Aufruf geht ueber getLocalTime().
  int slot    = activeSlot();
  int slotVol = (slot < 0) ? -1 : gCfg.slotVolume[slot];

  o += ",\"quiet\":"     + String(slotVol == 0 ? "true" : "false");
  o += ",\"cooldown\":"  + String(cool / 1000);
  o += ",\"slot\":"      + String(slot);
  o += ",\"slotVol\":"   + String(slotVol);
  o += ",\"set\":\""     + jsonEscape(String(gCfg.soundSet)) + "\"";
  o += ",\"mqtt\":\""    + jsonEscape(String(mqttStatusText())) + "\"";
  o += ",\"mqttOk\":"    + String(mqttConnected() ? "true" : "false");

  o += ",\"triggers\":" + String(gStats.triggers);
  o += ",\"plays\":"    + String(gStats.plays);
  o += ",\"supQuiet\":" + String(gStats.suppressedQuiet);
  o += ",\"supCool\":"  + String(gStats.suppressedCooldown);
  o += ",\"boots\":"    + String(gStats.boots);

  o += ",\"uptime\":" + String(millis() / 1000);
  o += ",\"heap\":"   + String(ESP.getFreeHeap());
  o += ",\"sounds\":" + String(soundsCount());

  // SD.usedBytes() laeuft die FAT durch und kostet auf grossen Karten spuerbar
  // Zeit. Der Status wird sekuendlich abgefragt - deshalb nur alle 30 s neu
  // ermitteln und dazwischen den gemerkten Wert ausgeben.
  static uint32_t      sdSizeKb = 0, sdUsedKb = 0;
  static unsigned long sdStamp  = 0;
  if (sdStamp == 0 || millis() - sdStamp > 30000) {
    sdStamp  = millis();
    sdSizeKb = (uint32_t)(SD.cardSize()  / 1024ULL);
    sdUsedKb = (uint32_t)(SD.usedBytes() / 1024ULL);
  }
  o += ",\"sdOk\":"     + String(sdSizeKb > 0 ? "true" : "false");
  o += ",\"sdMsg\":\"" + jsonEscape(String(gSdMsg)) + "\"";
  o += ",\"sdSizeKb\":" + String(sdSizeKb);
  o += ",\"sdUsedKb\":" + String(sdUsedKb);
  o += "}";
  return o;
}

static String soundsJson() {
  String o = "[";
  for (int i = 0; i < soundsCount(); i++) {
    SoundEntry &s = soundAt(i);
    if (i) o += ",";
    o += "{\"path\":\"" + jsonEscape(s.path) + "\"";
    o += ",\"size\":"    + String(s.size);
    o += ",\"plays\":"   + String(s.plays);
    o += ",\"enabled\":" + String(s.enabled ? "true" : "false") + "}";
  }
  o += "]";
  return o;
}

// ==========================================================================
// Konfiguration entgegennehmen
// ==========================================================================

static void applyConfig() {
  bool radarChanged = false;
  int  applied      = 0;

  // Die eigentliche Pruefung und Zuweisung steckt in configApplyKV()
  // (settings.cpp), damit Web-API und Sicherungs-Import identisch arbeiten.
  for (int i = 0; i < server.args(); i++) {
    String k = server.argName(i);
    if (k == "plain") continue;
    if (k == "radarUart") radarChanged = true;
    if (configApplyKV(k, server.arg(i))) applied++;
  }

  if (applied) settingsSave();

  // Set gewechselt? Dann die Dateiliste neu einlesen.
  if (hasParam("soundSet")) soundsScan();

  // UART frisch eingeschaltet? Dann Sensordaten holen.
  if (radarChanged && gCfg.radarUart && gRadar.isConnected()) gRadar.readFirmwareVersion();
}

// ==========================================================================
// Selbsttest fuer den Einrichtungsassistenten
// ==========================================================================

// Schreibt eine kleine Datei, liest sie zurueck und loescht sie wieder.
// Erkennt schreibgeschuetzte, volle oder defekte Karten - ein reines
// SD.begin() sagt darueber nichts aus.
static bool sdWriteTest(String &detail) {
  const char *path = "/_selftest.tmp";
  const int   N    = 512;

  sdAcquire();
  bool ok = false;

  File f = SD.open(path, FILE_WRITE);
  if (!f) { detail = "Datei nicht anlegbar - Karte schreibgeschuetzt?"; sdRelease(); return false; }

  uint8_t pattern[N];
  for (int i = 0; i < N; i++) pattern[i] = (uint8_t)(i * 7 + 13);

  if (f.write(pattern, N) != N) { detail = "Schreiben fehlgeschlagen - Karte voll?"; f.close(); SD.remove(path); sdRelease(); return false; }
  f.close();

  f = SD.open(path, FILE_READ);
  if (!f) { detail = "Zurueckgeschriebene Datei nicht lesbar"; SD.remove(path); sdRelease(); return false; }

  uint8_t back[N];
  int got = f.read(back, N);
  f.close();

  if (got != N)                       detail = "Nur " + String(got) + " von 512 Bytes gelesen";
  else if (memcmp(pattern, back, N))  detail = "Daten kamen veraendert zurueck - Karte defekt";
  else { detail = "Schreiben und Lesen in Ordnung"; ok = true; }

  SD.remove(path);
  sdRelease();
  return ok;
}

static String selftestJson() {
  String o = "{";

  // --- Board ---
  o += "\"chip\":\""   + String(ESP.getChipModel()) + "\"";
  o += ",\"cores\":"   + String(ESP.getChipCores());
  o += ",\"mhz\":"     + String(ESP.getCpuFreqMHz());
  o += ",\"flashKb\":" + String(ESP.getFlashChipSize() / 1024);
  o += ",\"heap\":"    + String(ESP.getFreeHeap());
  o += ",\"sketchKb\":" + String(ESP.getSketchSize() / 1024);
  o += ",\"freeSketchKb\":" + String(ESP.getFreeSketchSpace() / 1024);
  o += ",\"reset\":\"" + String(esp_reset_reason() == ESP_RST_BROWNOUT ? "Brownout" :
                                esp_reset_reason() == ESP_RST_PANIC    ? "Absturz"  :
                                esp_reset_reason() == ESP_RST_POWERON  ? "Einschalten" :
                                esp_reset_reason() == ESP_RST_SW       ? "Neustart" : "sonstiges") + "\"";
  o += ",\"otaReady\":" + String(esp_ota_get_next_update_partition(NULL) != NULL ? "true" : "false");

  // --- Audio ---
  o += ",\"i2sOk\":" + String(playerAudioOk() ? "true" : "false");

  // --- SD-Karte ---
  uint64_t sz = SD.cardSize();
  o += ",\"sdOk\":"     + String(sz > 0 ? "true" : "false");
  o += ",\"sdSizeKb\":" + String((uint32_t)(sz / 1024ULL));
  o += ",\"sdUsedKb\":" + String((uint32_t)(SD.usedBytes() / 1024ULL));

  if (sz > 0) {
    String detail;
    bool wok = sdWriteTest(detail);
    o += ",\"sdWrite\":"     + String(wok ? "true" : "false");
    o += ",\"sdWriteMsg\":\"" + jsonEscape(detail) + "\"";
  } else {
    o += ",\"sdWrite\":false,\"sdWriteMsg\":\"Keine Karte erkannt\"";
  }

  // --- Sounds ---
  o += ",\"sounds\":"     + String(soundsCount());
  o += ",\"soundsOn\":"   + String(soundsEnabledCount());
  o += ",\"set\":\""      + jsonEscape(String(gCfg.soundSet)) + "\"";
  o += ",\"setCount\":"   + String(setsCount());

  // --- Sensor ---
  o += ",\"radarUart\":" + String(gCfg.radarUart ? "true" : "false");
  o += ",\"radarOk\":"   + String(gRadar.isConnected() ? "true" : "false");
  o += ",\"radarFw\":\"" + String(gRadar.firmware) + "\"";
  o += ",\"radarCalibOk\":" + String(gRadar.supportsAutoThreshold() ? "true" : "false");
  o += ",\"radarOut\":"  + String(digitalRead(RADAR_OUT) == HIGH ? "true" : "false");
  o += ",\"calib\":"     + String(gCalibState);
  o += ",\"calibLeft\":" + String(gCalibLeft);
  o += ",\"calibMsg\":\"" + jsonEscape(String(gCalibMsg)) + "\"";
  o += ",\"upd\":"      + String((int)updateStatus());
  o += ",\"updMsg\":\"" + jsonEscape(String(updateMessage())) + "\"";
  o += ",\"updNew\":\"" + jsonEscape(String(updateLatestVersion())) + "\"";
  o += ",\"updPct\":"   + String(updateProgress());
  o += ",\"ambient\":"   + String(playerIsAmbient() ? "true" : "false");
  o += ",\"dhtOk\":"     + String((gCfg.dhtEnabled && gDht.valid()) ? "true" : "false");
  o += ",\"dhtKind\":\"" + String(gDht.kindName()) + "\"";
  o += ",\"temp\":"      + String(gDht.valid() ? dhtTempCorrected() : 0.0f, 1);
  o += ",\"hum\":"       + String(gDht.valid() ? gDht.humidity() : 0.0f, 0);
  o += ",\"movDist\":"   + String(gRadar.isConnected() ? gRadar.movingDistance() : 0);
  o += ",\"stillDist\":" + String(gRadar.isConnected() ? gRadar.stationaryDistance() : 0);

  // --- Netzwerk und Zeit ---
  o += ",\"sta\":"      + String(netStaConnected() ? "true" : "false");
  o += ",\"ap\":"       + String(netApActive() ? "true" : "false");
  o += ",\"ip\":\""     + netIpString() + "\"";
  o += ",\"rssi\":"     + String(netRssi());
  o += ",\"hostname\":\"" + jsonEscape(String(gCfg.hostname)) + "\"";
  o += ",\"timeOk\":"   + String(timeIsValid() ? "true" : "false");
  o += ",\"time\":\""   + timeString() + "\"";

  // --- MQTT ---
  o += ",\"mqttEnabled\":" + String(gCfg.mqttEnabled ? "true" : "false");
  o += ",\"mqttOk\":"      + String(mqttConnected() ? "true" : "false");
  o += ",\"mqtt\":\""      + jsonEscape(String(mqttStatusText())) + "\"";

  o += "}";
  return o;
}

// ==========================================================================
// Upload von Audiodateien
// ==========================================================================

static File   upFile;
static bool   upOk      = false;
static String upError   = "";
static bool   upHoldsSd = false;

static void handleUploadData() {
  HTTPUpload &up = server.upload();

  // Siehe handleOtaData: hier folgen SD-Schreibzugriffe, und nur der erste
  // Rueckruf darf abgelehnt werden.
  if (up.status == UPLOAD_FILE_START && updateStatus() == UPD_DOWNLOADING) {
    upOk = false; upError = "Update in progress"; upHoldsSd = false;
    return;
  }

  if (up.status == UPLOAD_FILE_START) {
    upOk = false; upError = ""; upHoldsSd = false;

    String name = up.filename;
    int slash = name.lastIndexOf('/');
    if (slash < 0) slash = name.lastIndexOf('\\');
    if (slash >= 0) name = name.substring(slash + 1);
    name.replace(" ", "_");

    if (!safeName(name)) {
      upError = "Ungueltiger Dateiname - erlaubt sind Buchstaben, Ziffern, . - _";
      return;
    }

    // Wiedergabe anhalten, damit Audio-Stream und Schreibzugriff sich nicht
    // gegenseitig auf der SD-Karte behindern.
    sdAcquire();
    upHoldsSd = true;

    // Immer in das gerade aktive Set schreiben.
    String dir  = activeSetPath();
    String path = (dir == "/") ? ("/" + name) : (dir + "/" + name);

    if (SD.exists(path)) SD.remove(path);
    upFile = SD.open(path, FILE_WRITE);
    if (!upFile) {
      upError = "Datei konnte nicht angelegt werden - SD schreibgeschuetzt?";
      sdRelease(); upHoldsSd = false;
      return;
    }
    logEvent("Upload started: %s", path.c_str());

  } else if (up.status == UPLOAD_FILE_WRITE) {
    if (upError.length() || !upFile) return;
    if (upFile.write(up.buf, up.currentSize) != up.currentSize) {
      upError = "Schreibfehler - SD-Karte voll oder defekt";
      upFile.close();
      if (upHoldsSd) { sdRelease(); upHoldsSd = false; }
    }

  } else if (up.status == UPLOAD_FILE_END) {
    if (upFile) {
      upFile.close();
      if (!upError.length()) {
        upOk = true;
        logEvent("Upload finished (%u bytes)", (unsigned)up.totalSize);
      }
    }
    if (upHoldsSd) { sdRelease(); upHoldsSd = false; }

  } else if (up.status == UPLOAD_FILE_ABORTED) {
    if (upFile) upFile.close();
    upError = "Uebertragung abgebrochen";
    if (upHoldsSd) { sdRelease(); upHoldsSd = false; }
  }
}

// ==========================================================================
// Sicherung zurueckspielen
// ==========================================================================

static String restoreBuf;
static bool   restoreOk    = false;
static int    restoreCount = 0;

static void handleRestoreData() {
  HTTPUpload &up = server.upload();

  // Siehe handleOtaData: settingsImport() schreibt NVS, das darf nicht
  // parallel zu Update.write() laufen.
  if (updateStatus() == UPD_DOWNLOADING) {
    restoreOk = false; restoreCount = 0; restoreBuf = "";
    return;
  }

  if (up.status == UPLOAD_FILE_START) {
    restoreBuf   = "";
    restoreOk    = false;
    restoreCount = 0;
    restoreBuf.reserve(2560);

  } else if (up.status == UPLOAD_FILE_WRITE) {
    // Eine Sicherung ist gut 1,5 kB gross; alles darueber ist die falsche Datei.
    if (restoreBuf.length() + up.currentSize < 8192)
      for (size_t i = 0; i < up.currentSize; i++) restoreBuf += (char)up.buf[i];

  } else if (up.status == UPLOAD_FILE_END) {
    restoreCount = settingsImport(restoreBuf);
    restoreOk    = restoreCount > 0;
    restoreBuf   = "";
    if (restoreOk) {
      soundsScan();
      logEvent("Backup restored: %d values", restoreCount);
    }
  }
}

// ==========================================================================
// OTA-Update
// ==========================================================================

static bool   otaOk      = false;
static String otaError   = "";
static bool   otaHoldsSd = false;

static void handleOtaData() {
  HTTPUpload &up = server.upload();

  /* Die eigentliche Arbeit steckt hier, nicht im Abschluss-Lambda: dieser
     Rueckruf laeuft schon waehrend der Body ankommt. Eine Sperre neben
     needAuth() kaeme zu spaet. Ein zweites Update.begin() auf die laufende
     Sitzung wuerde das Abbild zerstoeren.

     Nur beim ersten Rueckruf ablehnen. Ein bereits laufender Upload haelt
     die SD-Karte und muss durch seine eigenen Zweige laufen, damit
     sdRelease() ueberhaupt noch ausgefuehrt wird - ein Abbruch mitten in
     der Uebertragung wuerde die Karte dauerhaft gesperrt lassen. */
  if (up.status == UPLOAD_FILE_START && updateStatus() == UPD_DOWNLOADING) {
    otaOk = false; otaError = "Update in progress"; otaHoldsSd = false;
    return;
  }

  if (up.status == UPLOAD_FILE_START) {
    otaOk = false; otaError = ""; otaHoldsSd = false;

    if (!up.filename.endsWith(".bin")) {
      otaError = "Es wird eine .bin-Datei erwartet";
      return;
    }
    logEvent("OTA update started: %s", up.filename.c_str());

    sdAcquire();                 // Wiedergabe stilllegen
    otaHoldsSd = true;

    if (!Update.begin(UPDATE_SIZE_UNKNOWN)) {
      otaError = Update.errorString();
      sdRelease(); otaHoldsSd = false;
    }

  } else if (up.status == UPLOAD_FILE_WRITE) {
    if (otaError.length()) return;
    if (Update.write(up.buf, up.currentSize) != up.currentSize) {
      otaError = Update.errorString();
      Update.abort();
      if (otaHoldsSd) { sdRelease(); otaHoldsSd = false; }
    }

  } else if (up.status == UPLOAD_FILE_END) {
    if (!otaError.length()) {
      if (Update.end(true)) {
        otaOk = true;
        logEvent("OTA successful, restarting");
      } else {
        otaError = Update.errorString();
      }
    }
    if (otaHoldsSd) { sdRelease(); otaHoldsSd = false; }

  } else if (up.status == UPLOAD_FILE_ABORTED) {
    Update.abort();
    otaError = "Uebertragung abgebrochen";
    if (otaHoldsSd) { sdRelease(); otaHoldsSd = false; }
  }
}

// ==========================================================================
// Routen
// ==========================================================================

// Das Dashboard liegt gzip-komprimiert im Flash und geht so auch raus - der
// Browser packt es selbst aus. Das spart rund 52 kB Programmspeicher und
// macht den Seitenaufbau im WLAN nebenbei spuerbar schneller.
static void serveIndex() {
  server.sendHeader("Cache-Control", "no-store");
  server.sendHeader("Content-Encoding", "gzip");
  server.send_P(200, "text/html", (const char *)INDEX_HTML_GZ, INDEX_HTML_GZ_LEN);
}

void webBegin() {

  // ---------- Seite ----------
  server.on("/", HTTP_GET, []() {
    if (needAuth()) return;
    serveIndex();
  });

  // ---------- Status & Konfiguration ----------
  server.on("/api/status", HTTP_GET, []() {
    if (needAuth()) return;
    sendJson(200, statusJson());
  });

  server.on("/api/config", HTTP_GET, []() {
    if (needAuth()) return;
    sendJson(200, configJson());
  });

  server.on("/api/config", HTTP_POST, []() {
    if (needAuth()) return;
    if (updateLocked()) return;
    applyConfig();
    sendJson(200, configJson());
  });

  // ---------- Wiedergabe ----------
  server.on("/api/play", HTTP_POST, []() {
    if (needAuth()) return;
    if (updateLocked()) return;
    if (soundsEnabledCount() == 0) { sendText(409, "keine aktiven Sounds vorhanden"); return; }
    playerRequestRandom(gCfg.volume);
    sendText(200, "ok");
  });

  server.on("/api/stop", HTTP_POST, []() {
    if (needAuth()) return;
    if (updateLocked()) return;
    playerRequestStop();
    sendText(200, "ok");
  });

  // ---------- Sounds ----------
  server.on("/api/sounds", HTTP_GET, []() {
    if (needAuth()) return;
    if (paramB("rescan", false)) { sdAcquire(); soundsScan(); sdRelease(); }
    sendJson(200, soundsJson());
  });

  server.on("/api/sounds/rescan", HTTP_POST, []() {
    if (needAuth()) return;
    if (updateLocked()) return;
    sdAcquire(); soundsScan(); sdRelease();
    sendJson(200, soundsJson());
  });

  /* Karte neu einbinden, ohne die Box neu zu starten. SD.begin() lief bisher
     nur in setup(), jede Aenderung an der Verkabelung verlangte also einen
     Neustart - genau in dem Moment, in dem man schnell probieren will. */
  server.on("/api/sd/mount", HTTP_POST, []() {
    if (needAuth()) return;
    if (updateLocked()) return;
    sdAcquire();
    bool ok = sdMount();
    sdRelease();
    sendText(ok ? 200 : 503, gSdMsg);
  });

  server.on("/api/sound/enable", HTTP_POST, []() {
    if (needAuth()) return;
    if (updateLocked()) return;
    String p = param("path");
    if (!p.length()) { sendText(400, "path fehlt"); return; }
    soundsSetEnabled(p, paramB("on", true));
    sdAcquire(); soundsSaveEnabledList(); sdRelease();
    sendText(200, "ok");
  });

  server.on("/api/sound/play", HTTP_POST, []() {
    if (needAuth()) return;
    if (updateLocked()) return;
    String p = param("path");
    if (soundIndexByPath(p) < 0) { sendText(404, "unbekannte Datei"); return; }
    playerRequestPlay(p, gCfg.volume);
    sendText(200, "ok");
  });

  server.on("/api/sound/delete", HTTP_POST, []() {
    if (needAuth()) return;
    if (updateLocked()) return;
    String p = param("path");
    if (soundIndexByPath(p) < 0) { sendText(404, "unbekannte Datei"); return; }
    sdAcquire();
    bool ok = SD.remove(p);
    if (ok) { soundsScan(); soundsSaveEnabledList(); logEvent("Deleted: %s", p.c_str()); }
    sdRelease();
    sendText(ok ? 200 : 500, ok ? "ok" : "Loeschen fehlgeschlagen");
  });

  server.on("/api/sound/rename", HTTP_POST, []() {
    if (needAuth()) return;
    if (updateLocked()) return;
    String p = param("path"), n = param("name");
    n.replace(" ", "_");
    if (soundIndexByPath(p) < 0) { sendText(404, "unbekannte Datei"); return; }
    if (!safeName(n))            { sendText(400, "Ungueltiger Name"); return; }
    // Im selben Ordner bleiben, in dem die Datei liegt.
    String dir    = p.substring(0, p.lastIndexOf('/'));
    String target = (dir.length() ? dir : String("")) + "/" + n;

    sdAcquire();
    bool ok = !SD.exists(target) && SD.rename(p, target);
    if (ok) { soundsScan(); soundsSaveEnabledList();
              logEvent("Renamed: %s to %s", p.c_str(), target.c_str()); }
    sdRelease();
    sendText(ok ? 200 : 500, ok ? "ok" : "Umbenennen fehlgeschlagen (Name schon vergeben?)");
  });

  // ---------- Upload ----------
  server.on("/api/upload", HTTP_POST,
    []() {
      if (upOk) {
        sdAcquire(); soundsScan(); sdRelease();
        sendText(200, "ok");
      } else {
        sendText(500, upError.length() ? upError : "Upload fehlgeschlagen");
      }
    },
    handleUploadData);

  // ---------- Sound-Sets ----------
  server.on("/api/set", HTTP_POST, []() {
    if (needAuth()) return;
    if (updateLocked()) return;
    String name = param("name");

    if (!name.length()) {                      // leer = Wurzelverzeichnis
      gCfg.soundSet[0] = 0;
    } else {
      setsScan();
      if (!setExists(name)) { sendText(404, "Ordner nicht gefunden"); return; }
      strlcpy(gCfg.soundSet, name.c_str(), sizeof(gCfg.soundSet));
    }

    gCfg.autoSeason = paramB("auto", gCfg.autoSeason);
    settingsSave();
    soundsScan();
    logEvent("Set switched to %s", activeSetPath().c_str());
    sendJson(200, soundsJson());
  });

  // ---------- Einrichtungsassistent ----------
  server.on("/api/selftest", HTTP_GET, []() {
    if (needAuth()) return;
    sendJson(200, selftestJson());
  });

  server.on("/api/test/tone", HTTP_POST, []() {
    if (needAuth()) return;
    if (updateLocked()) return;
    /* Vorher pruefen und im Klartext antworten. Der Auftrag wird sonst nur
       in die Warteschlange gelegt, und der Knopf meldet Erfolg, auch wenn
       das I2S gar nicht laeuft - genau die Rueckmeldung, die beim Suchen
       fehlt. */
    if (!playerAudioOk()) { sendText(503, "I2S is not running, check the serial log"); return; }
    if (sdIsRequested())  { sendText(409, "Card busy, try again"); return; }
    uint16_t f  = (uint16_t)constrain(paramL("freq", 880), 50, 8000);
    uint16_t ms = (uint16_t)constrain(paramL("ms", 1500), 100, 8000);
    int      v  = (int)constrain(paramL("vol", gCfg.volume), 1, 21);
    playerRequestTone(f, ms, v);
    sendText(200, String("Tone ") + f + " Hz, " + (int)(ms / 100) / 10.0 + " s, volume " + v + " of 21");
  });

  server.on("/api/test/pins", HTTP_POST, []() {
    if (needAuth()) return;
    if (updateLocked()) return;
    playerPinTestStart();
    sendText(200, "Pin test running, 30 s");
  });

  server.on("/api/test/pins/stop", HTTP_POST, []() {
    if (needAuth()) return;
    playerPinTestStop();
    sendText(200, "Pin test stopped");
  });

  server.on("/api/test/led", HTTP_POST, []() {
    if (needAuth()) return;
    if (updateLocked()) return;
    for (int i = 0; i < 6; i++) {
      digitalWrite(STATUS_LED, HIGH); delay(120);
      digitalWrite(STATUS_LED, LOW);  delay(120);
    }
    sendText(200, "ok");
  });

  server.on("/api/setup/done", HTTP_POST, []() {
    if (needAuth()) return;
    if (updateLocked()) return;
    gCfg.setupDone = paramB("done", true);
    settingsSave();
    logEvent(gCfg.setupDone ? "Einrichtung abgeschlossen" : "Einrichtung zurueckgesetzt");
    sendText(200, "ok");
  });

  // ---------- Sicherung ----------
  server.on("/api/backup", HTTP_GET, []() {
    if (needAuth()) return;
    server.sendHeader("Content-Disposition",
                      "attachment; filename=\"birdbox-einstellungen.txt\"");
    server.send(200, "text/plain", settingsExport());
  });

  server.on("/api/restore", HTTP_POST,
    []() {
      if (restoreOk) sendText(200, String(restoreCount));
      else           sendText(400, "Keine gueltigen Werte in der Datei gefunden");
    },
    handleRestoreData);

  // ---------- Sensor ----------
  server.on("/api/radar/read", HTTP_POST, []() {
    if (needAuth()) return;
    if (updateLocked()) return;
    if (!gCfg.radarUart) { sendText(409, "UART is off"); return; }
    if (!gRadar.readConfiguration()) { sendText(504, "Sensor antwortet nicht"); return; }

    gCfg.maxMovingGate = gRadar.cfgMaxMovingGate;
    gCfg.maxStillGate  = gRadar.cfgMaxStillGate;
    gCfg.holdSeconds   = (uint8_t)min<uint16_t>(gRadar.cfgHoldSeconds, 255);
    for (int i = 0; i < LD2410_GATES; i++) {
      gCfg.moveSens[i]  = gRadar.cfgMoveSens[i];
      gCfg.stillSens[i] = gRadar.cfgStillSens[i];
    }
    settingsSave();
    logEvent("Sensor configuration read");
    sendText(200, "ok");
  });

  server.on("/api/radar/write", HTTP_POST, []() {
    if (needAuth()) return;
    if (updateLocked()) return;
    if (!gCfg.radarUart) { sendText(409, "UART is off"); return; }

    gCfg.maxMovingGate = clamp8(paramL("maxMovingGate", gCfg.maxMovingGate), 2, 8);
    gCfg.maxStillGate  = clamp8(paramL("maxStillGate",  gCfg.maxStillGate),  2, 8);
    gCfg.holdSeconds   = clamp8(paramL("holdSeconds",   gCfg.holdSeconds),   0, 255);

    String mv = param("moveSens"), sv = param("stillSens");
    if (mv.length() && sv.length()) {
      int mi = 0, si = 0;
      for (int g = 0; g < LD2410_GATES; g++) {
        int mEnd = mv.indexOf(',', mi); if (mEnd < 0) mEnd = mv.length();
        int sEnd = sv.indexOf(',', si); if (sEnd < 0) sEnd = sv.length();
        gCfg.moveSens[g]  = clamp8(mv.substring(mi, mEnd).toInt(), 0, 100);
        gCfg.stillSens[g] = clamp8(sv.substring(si, sEnd).toInt(), 0, 100);
        mi = mEnd + 1; si = sEnd + 1;
      }
    }
    settingsSave();

    if (!gRadar.setMaxValues(gCfg.maxMovingGate, gCfg.maxStillGate, gCfg.holdSeconds)) {
      sendText(504, "Sensor hat die Reichweite nicht uebernommen");
      return;
    }
    for (int g = 0; g < LD2410_GATES; g++) {
      if (!gRadar.setGateSensitivity(g, gCfg.moveSens[g], gCfg.stillSens[g])) {
        sendText(504, "Sensor hat Gate " + String(g) + " nicht uebernommen");
        return;
      }
      delay(20);
    }
    logEvent("Sensor configuration written (gates %d/%d, hold %d s)",
             gCfg.maxMovingGate, gCfg.maxStillGate, gCfg.holdSeconds);
    sendText(200, "ok");
  });

  // Auto-Kalibrierung: startet nur, laeuft dann in loop() weiter. Der
  // Fortschritt steht in /api/status unter "calib".
  // ---------- Auto-Update ----------
  server.on("/api/update/check", HTTP_POST, []() {
    if (needAuth()) return;
    if (updateLocked()) return;
    updateRequestCheck();
    sendText(200, "ok");
  });

  /* Der Update-Dialog holt die Beschreibung einmal beim Oeffnen. Sie gehoert
     nicht in den Status, der alle zwei Sekunden laeuft - 600 Zeichen bei
     jedem Durchlauf waeren reine Verschwendung. */
  server.on("/api/update/info", HTTP_GET, []() {
    if (needAuth()) return;
    String o = "{";
    o += "\"state\":"    + String((int)updateStatus());
    o += ",\"have\":\""  + String(FW_VERSION_STR) + "\"";
    o += ",\"latest\":\"" + jsonEscape(String(updateLatestVersion())) + "\"";
    o += ",\"date\":\""   + jsonEscape(String(updateDate())) + "\"";
    o += ",\"size\":"     + String(updateSize());
    o += ",\"repo\":\""   + jsonEscape(String(gCfg.updateRepo[0] ? gCfg.updateRepo : "leotrax3d/birdbox")) + "\"";
    o += ",\"notes\":\""  + jsonEscape(String(updateNotes())) + "\"";
    o += ",\"msg\":\""    + jsonEscape(String(updateMessage())) + "\"";
    o += "}";
    server.send(200, "application/json", o);
  });

  server.on("/api/update/install", HTTP_POST, []() {
    if (needAuth()) return;
    if (updateLocked()) return;
    if (updateStatus() != UPD_AVAILABLE) { sendText(409, "No newer version ready"); return; }
    updateRequestInstall();
    sendText(200, "ok");
  });

  server.on("/api/radar/calib", HTTP_POST, []() {
    if (needAuth()) return;
    if (updateLocked()) return;
    if (!gCfg.radarUart) { sendText(409, "UART is off"); return; }
    uint8_t secs = clamp8(paramL("seconds", 10), 5, 60);
    if (!radarCalibBegin(secs)) { sendText(504, gCalibMsg); return; }
    sendText(200, "ok");
  });

  server.on("/api/radar/eng", HTTP_POST, []() {
    if (needAuth()) return;
    if (updateLocked()) return;
    if (!gCfg.radarUart) { sendText(409, "UART is off"); return; }
    bool ok = gRadar.setEngineeringMode(paramB("on", false));
    sendText(ok ? 200 : 504, ok ? "ok" : "Sensor antwortet nicht");
  });

  server.on("/api/radar/restart", HTTP_POST, []() {
    if (needAuth()) return;
    if (updateLocked()) return;
    bool ok = gRadar.requestRestart();
    sendText(ok ? 200 : 504, ok ? "ok" : "Sensor antwortet nicht");
  });

  server.on("/api/radar/factory", HTTP_POST, []() {
    if (needAuth()) return;
    if (updateLocked()) return;
    bool ok = gRadar.requestFactoryReset();
    if (ok) { gRadar.requestRestart(); logEvent("Sensor reset to factory defaults"); }
    sendText(ok ? 200 : 504, ok ? "ok" : "Sensor antwortet nicht");
  });

  // ---------- WLAN ----------
  server.on("/api/wifi/scan", HTTP_GET, []() {
    if (needAuth()) return;
    if (paramB("start", false)) {
      netScanStart();
      sendJson(200, "{\"state\":\"running\",\"nets\":[]}");
      return;
    }
    sendJson(200, netScanResultJson());
  });

  server.on("/api/wifi/connect", HTTP_POST, []() {
    if (needAuth()) return;
    if (updateLocked()) return;
    String ssid = param("ssid"), pass = param("pass");
    if (!ssid.length()) { sendText(400, "ssid fehlt"); return; }

    bool ok = netTryConnect(ssid, pass, 18000);
    if (ok) {
      copyStr(gCfg.wifiSsid, sizeof(gCfg.wifiSsid), ssid);
      copyStr(gCfg.wifiPass, sizeof(gCfg.wifiPass), pass);
      settingsSave();
    }
    String o = "{\"ok\":" + String(ok ? "true" : "false") +
               ",\"ip\":\"" + netIpString() + "\"" +
               ",\"host\":\"" + jsonEscape(String(gCfg.hostname)) + "\"}";
    sendJson(200, o);
  });

  server.on("/api/wifi/ap", HTTP_POST, []() {
    if (needAuth()) return;
    if (updateLocked()) return;
    netForceAp();
    sendText(200, "ok");
  });

  // ---------- Log & Statistik ----------
  server.on("/api/log", HTTP_GET, []() {
    if (needAuth()) return;
    sendJson(200, logAsJson());
  });

  server.on("/api/log/clear", HTTP_POST, []() {
    if (needAuth()) return;
    if (updateLocked()) return;
    logClear();
    sendText(200, "ok");
  });

  server.on("/api/stats/reset", HTTP_POST, []() {
    if (needAuth()) return;
    if (updateLocked()) return;
    statsReset();
    sendText(200, "ok");
  });

  // ---------- System ----------
  server.on("/api/reboot", HTTP_POST, []() {
    if (needAuth()) return;
    if (updateLocked()) return;
    sendText(200, "ok");
    gRebootRequest = true;
    gRebootAt      = millis() + 600;
  });

  server.on("/api/factory", HTTP_POST, []() {
    if (needAuth()) return;
    if (updateLocked()) return;
    sendText(200, "ok");
    gFactoryRequest = true;
    gRebootRequest  = true;
    gRebootAt       = millis() + 600;
  });

  server.on("/api/update", HTTP_POST,
    []() {
      if (otaOk) {
        sendText(200, "ok");
        gRebootRequest = true;
        gRebootAt      = millis() + 1200;
      } else {
        sendText(500, otaError.length() ? otaError : "Update fehlgeschlagen");
      }
    },
    handleOtaData);

  // ---------- Captive Portal ----------
  // Alles Unbekannte im Hotspot-Modus auf die Startseite umlenken, damit sich
  // das Einrichtungsfenster beim Verbinden von selbst oeffnet.
  server.onNotFound([]() {
    if (netApActive()) {
      String ap = netApIpString();
      if (server.hostHeader() != ap) {
        server.sendHeader("Location", "http://" + ap + "/", true);
        server.sendHeader("Cache-Control", "no-store");
        server.send(302, "text/plain", "");
        return;
      }
      serveIndex();
      return;
    }
    sendText(404, "Nicht gefunden");
  });

  server.begin();
  logEvent("Web server running on port 80");
}

/* Nur die HTTP-Bearbeitung, ohne Neustart-Logik. Wird waehrend eines
   Firmware-Downloads aufgerufen, damit die Statusabfrage weiterlaeuft. */
void webPump() {
  server.handleClient();
}

void webLoop() {
  webPump();

  if (gRebootRequest && millis() >= gRebootAt) {
    if (gFactoryRequest) settingsFactoryReset();
    statsSaveIfDirty(true);
    delay(120);
    ESP.restart();
  }
}
