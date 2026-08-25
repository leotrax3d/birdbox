/*
 * settings.cpp - Laden/Speichern der Konfiguration und Statistik in NVS,
 *                plus Sicherung als Textdatei.
 */
#include "config.h"
#include <Preferences.h>

Settings gCfg;
Stats    gStats;

static Preferences  prefs;
static bool         statsDirty     = false;
static unsigned long statsLastSave = 0;

// Statistik hoechstens alle 5 Minuten schreiben - schont den Flash.
static const unsigned long STATS_SAVE_INTERVAL = 5UL * 60UL * 1000UL;

void settingsDefaults(Settings &s) {
  memset(&s, 0, sizeof(s));
  s.magic   = SETTINGS_MAGIC;
  s.version = SETTINGS_VERSION;

  s.wifiSsid[0] = 0;
  s.wifiPass[0] = 0;
  strlcpy(s.apSsid,   "Birdbox",  sizeof(s.apSsid));
  strlcpy(s.apPass,   "birdbox123",    sizeof(s.apPass));
  strlcpy(s.hostname, "birdbox",  sizeof(s.hostname));

  s.volume          = 14;
  s.fadeInMs        = 1200;
  s.fadeOutMs       = 800;
  s.cooldownMs      = 30000;
  s.shuffleNoRepeat = true;
  s.enabled         = true;

  s.soundSet[0] = 0;               // Wurzelverzeichnis
  s.autoSeason  = false;

  s.triggerOnMoving     = true;
  s.triggerOnStationary = false;
  s.minEnergy           = 0;
  s.useUartTrigger      = false;   // OUT-Pin ist der robustere Default

  s.distanceVolume = false;
  s.distNearCm     = 60;
  s.distFarCm      = 225;
  s.minVolume      = 6;

  s.radarUart     = true;
  s.maxMovingGate = 3;             // ca. 2,25 m
  s.maxStillGate  = 2;             // ca. 1,50 m
  s.holdSeconds   = 2;
  for (int i = 0; i < LD2410_GATES; i++) {
    s.moveSens[i]  = 40;
    s.stillSens[i] = 40;
  }

  // Tagesplan: morgens gedaempft, tagsueber voll, abends leiser, nachts aus.
  s.scheduleEnabled = false;
  s.slotUsed[0]   = true; s.slotStart[0] =  7 * 60; s.slotVolume[0] = 10;
  s.slotUsed[1]   = true; s.slotStart[1] =  9 * 60; s.slotVolume[1] = 14;
  s.slotUsed[2]   = true; s.slotStart[2] = 20 * 60; s.slotVolume[2] =  8;
  s.slotUsed[3]   = true; s.slotStart[3] = 22 * 60; s.slotVolume[3] =  0;

  strlcpy(s.tz,        "CET-1CEST,M3.5.0,M10.5.0/3", sizeof(s.tz));
  strlcpy(s.ntpServer, "pool.ntp.org",               sizeof(s.ntpServer));

  s.mqttEnabled   = false;
  s.mqttHost[0]   = 0;
  s.mqttPort      = 1883;
  s.mqttUser[0]   = 0;
  s.mqttPass[0]   = 0;
  strlcpy(s.mqttTopic, "birdbox", sizeof(s.mqttTopic));
  s.mqttDiscovery = true;

  s.ambientMode    = false;
  s.ambientFile[0] = 0;            // leer = jede Runde eine andere Datei
  s.ambientVolume  = 0;            // 0 = Grundlautstaerke uebernehmen

  s.duetEnabled = false;
  s.duetDelayMs = 2000;
  s.autoUpdateCheck   = true;
  s.autoUpdateInstall = false;   // bewusst aus, siehe ota_update.h
  s.updateCheckHours  = 24;
  strlcpy(s.updateRepo, "leotrax3d/birdbox", sizeof(s.updateRepo));

  s.maxPlaySec  = 0;               // 0 = Datei komplett spielen

  s.dhtEnabled     = false;
  s.dhtIntervalSec = 30;
  s.dhtTempOffset  = 0;

  s.mqttDetail   = true;
  s.mqttTriggers = true;
  strlcpy(s.duetTopic, "birdbox/duet", sizeof(s.duetTopic));

  s.ledEnabled = true;
  s.setupDone  = false;
  s.webUser[0] = 0;
  s.webPass[0] = 0;
}

void settingsLoad() {
  Settings tmp;
  settingsDefaults(tmp);                 // Basis: alles auf Standardwerten

  prefs.begin("birdbox", true);
  size_t n = prefs.getBytesLength("cfg");
  bool   ok = false;
  bool   migrated = false;

  if (n == sizeof(Settings)) {
    prefs.getBytes("cfg", &tmp, sizeof(tmp));
    ok = (tmp.magic == SETTINGS_MAGIC && tmp.version == SETTINGS_VERSION);
  } else if (n > 0 && n < sizeof(Settings)) {
    // Aeltere Version: neue Felder haengen hinten dran, der gespeicherte
    // Blob ist also ein Prefix. Uebernehmen statt alles wegzuwerfen - sonst
    // waere nach jedem Update das WLAN weg und die Box wieder im Hotspot.
    prefs.getBytes("cfg", &tmp, n);
    if (tmp.magic == SETTINGS_MAGIC && tmp.version < SETTINGS_VERSION) {
      // Alles hinter dem Prefix steht noch auf den Defaults von oben.
      tmp.version = SETTINGS_VERSION;
      ok = migrated = true;
    }
  }
  prefs.end();

  if (ok) {
    gCfg = tmp;
    if (migrated) {
      Serial.println(F("[cfg] Einstellungen aus aelterer Version uebernommen"));
      settingsSave();
    } else {
      Serial.println(F("[cfg] Einstellungen geladen"));
    }
  } else {
    settingsDefaults(gCfg);
    Serial.println(F("[cfg] Keine gueltigen Einstellungen - Defaults aktiv"));
    settingsSave();
  }
}

void settingsSave() {
  gCfg.magic   = SETTINGS_MAGIC;
  gCfg.version = SETTINGS_VERSION;
  prefs.begin("birdbox", false);
  prefs.putBytes("cfg", &gCfg, sizeof(gCfg));
  prefs.end();
}

void settingsFactoryReset() {
  prefs.begin("birdbox", false);
  prefs.clear();
  prefs.end();
  settingsDefaults(gCfg);
  memset(&gStats, 0, sizeof(gStats));
  gStats.magic = SETTINGS_MAGIC;
}

// ==========================================================================
// Einzelne Felder setzen
// ==========================================================================

static void copyStr(char *dst, size_t cap, const String &v) {
  strlcpy(dst, v.c_str(), cap);
}
static uint8_t clampU8(long v, long lo, long hi) {
  if (v < lo) v = lo;
  if (v > hi) v = hi;
  return (uint8_t)v;
}
static uint16_t clampU16(long v, long lo, long hi) {
  if (v < lo) v = lo;
  if (v > hi) v = hi;
  return (uint16_t)v;
}
static bool toBool(const String &v) {
  return (v == "1" || v == "true" || v == "on" || v == "yes");
}

// Ordner- und Topic-Namen: keine Schraegstriche, keine Sonderzeichen.
static void copyPlainName(char *dst, size_t cap, const String &v) {
  String out;
  for (size_t i = 0; i < v.length() && out.length() < cap - 1; i++) {
    char c = v[i];
    if (isalnum((int)c) || c == '-' || c == '_') out += c;
  }
  strlcpy(dst, out.c_str(), cap);
}

// MQTT-Topics duerfen Schraegstriche enthalten, sonst dieselbe Regel.
static void copyTopic(char *dst, size_t cap, const String &v) {
  String out;
  for (size_t i = 0; i < v.length() && out.length() < cap - 1; i++) {
    char c = v[i];
    if (isalnum((int)c) || c == '-' || c == '_' || c == '/') out += c;
  }
  strlcpy(dst, out.c_str(), cap);
}

// Dateipfad auf der SD-Karte. Kein Aufstieg ins uebergeordnete Verzeichnis.
static void copyPath(char *dst, size_t cap, const String &v) {
  if (v.indexOf("..") >= 0) { dst[0] = 0; return; }
  String out;
  for (size_t i = 0; i < v.length() && out.length() < cap - 1; i++) {
    char c = v[i];
    if ((uint8_t)c >= 32 && c != '"' && c != '\\') out += c;
  }
  out.trim();
  strlcpy(dst, out.c_str(), cap);
}

bool configApplyKV(const String &k, const String &v) {
  long  n = v.toInt();

  // --- Wiedergabe ---
  if (k == "volume")          { gCfg.volume     = clampU8(n, 1, 21);          return true; }
  if (k == "fadeInMs")        { gCfg.fadeInMs   = clampU16(n, 0, 10000);      return true; }
  if (k == "fadeOutMs")       { gCfg.fadeOutMs  = clampU16(n, 0, 10000);      return true; }
  if (k == "cooldownMs")      { gCfg.cooldownMs = (uint32_t)constrain(n, 0, 3600000); return true; }
  if (k == "shuffleNoRepeat") { gCfg.shuffleNoRepeat = toBool(v);             return true; }
  if (k == "enabled")         { gCfg.enabled    = toBool(v);                  return true; }

  // --- Sets ---
  if (k == "soundSet")   { copyPlainName(gCfg.soundSet, sizeof(gCfg.soundSet), v); return true; }
  if (k == "autoSeason") { gCfg.autoSeason = toBool(v);                       return true; }

  // --- Ausloesung ---
  if (k == "triggerOnMoving")     { gCfg.triggerOnMoving     = toBool(v);     return true; }
  if (k == "triggerOnStationary") { gCfg.triggerOnStationary = toBool(v);     return true; }
  if (k == "minEnergy")           { gCfg.minEnergy      = clampU8(n, 0, 100); return true; }
  if (k == "useUartTrigger")      { gCfg.useUartTrigger = toBool(v);          return true; }

  // --- Distanz ---
  if (k == "distanceVolume") { gCfg.distanceVolume = toBool(v);              return true; }
  if (k == "distNearCm")     { gCfg.distNearCm = clampU16(n, 0, 600);        return true; }
  if (k == "distFarCm")      { gCfg.distFarCm  = clampU16(n, 0, 600);        return true; }
  if (k == "minVolume")      { gCfg.minVolume  = clampU8(n, 1, 21);          return true; }

  // --- Sensor ---
  if (k == "radarUart")     { gCfg.radarUart     = toBool(v);                return true; }
  if (k == "maxMovingGate") { gCfg.maxMovingGate = clampU8(n, 2, 8);         return true; }
  if (k == "maxStillGate")  { gCfg.maxStillGate  = clampU8(n, 2, 8);         return true; }
  if (k == "holdSeconds")   { gCfg.holdSeconds   = clampU8(n, 0, 255);       return true; }

  if (k.startsWith("moveSens") || k.startsWith("stillSens")) {
    bool moving = k.startsWith("moveSens");
    int  g = k.substring(moving ? 8 : 9).toInt();
    if (g >= 0 && g < LD2410_GATES) {
      if (moving) gCfg.moveSens[g]  = clampU8(n, 0, 100);
      else        gCfg.stillSens[g] = clampU8(n, 0, 100);
      return true;
    }
    return false;
  }

  // --- Tagesplan ---
  if (k == "scheduleEnabled") { gCfg.scheduleEnabled = toBool(v);            return true; }
  if (k.startsWith("slotUsed") || k.startsWith("slotStart") || k.startsWith("slotVolume")) {
    int idx;
    if (k.startsWith("slotVolume"))     idx = k.substring(10).toInt();
    else if (k.startsWith("slotStart")) idx = k.substring(9).toInt();
    else                                idx = k.substring(8).toInt();
    if (idx < 0 || idx >= SCHEDULE_SLOTS) return false;

    if (k.startsWith("slotVolume"))     gCfg.slotVolume[idx] = clampU8(n, 0, 21);
    else if (k.startsWith("slotStart")) gCfg.slotStart[idx]  = clampU16(n, 0, 1439);
    else                                gCfg.slotUsed[idx]   = toBool(v);
    return true;
  }

  if (k == "tz")        { copyStr(gCfg.tz,        sizeof(gCfg.tz), v);        return true; }
  if (k == "ntpServer") { copyStr(gCfg.ntpServer, sizeof(gCfg.ntpServer), v); return true; }

  // --- MQTT ---
  if (k == "mqttEnabled")   { gCfg.mqttEnabled = toBool(v);                   return true; }
  if (k == "mqttHost")      { copyStr(gCfg.mqttHost, sizeof(gCfg.mqttHost), v); return true; }
  if (k == "mqttPort")      { gCfg.mqttPort = clampU16(n, 1, 65535);          return true; }
  if (k == "mqttUser")      { copyStr(gCfg.mqttUser, sizeof(gCfg.mqttUser), v); return true; }
  if (k == "mqttPass")      { copyStr(gCfg.mqttPass, sizeof(gCfg.mqttPass), v); return true; }
  if (k == "mqttTopic")     { copyPlainName(gCfg.mqttTopic, sizeof(gCfg.mqttTopic), v); return true; }
  if (k == "mqttDiscovery") { gCfg.mqttDiscovery = toBool(v);                 return true; }

  // --- Netzwerk & Sonstiges ---
  if (k == "hostname") { copyPlainName(gCfg.hostname, sizeof(gCfg.hostname), v); return true; }
  if (k == "apSsid")   { copyStr(gCfg.apSsid,  sizeof(gCfg.apSsid), v);       return true; }
  if (k == "apPass")   { copyStr(gCfg.apPass,  sizeof(gCfg.apPass), v);       return true; }
  if (k == "webUser")  { copyStr(gCfg.webUser, sizeof(gCfg.webUser), v);      return true; }
  if (k == "webPass")  { copyStr(gCfg.webPass, sizeof(gCfg.webPass), v);      return true; }
  // --- Ambient-Modus ---
  if (k == "ambientMode")   { gCfg.ambientMode   = toBool(v);                 return true; }
  if (k == "ambientFile")   { copyPath(gCfg.ambientFile, sizeof(gCfg.ambientFile), v); return true; }
  if (k == "ambientVolume") { gCfg.ambientVolume = clampU8(n, 0, 21);          return true; }

  // --- Duett ---
  if (k == "duetEnabled")   { gCfg.duetEnabled   = toBool(v);                  return true; }
  if (k == "duetDelayMs")   { gCfg.duetDelayMs   = clampU16(n, 0, 30000);      return true; }
  if (k == "dhtEnabled")     { gCfg.dhtEnabled     = toBool(v);                 return true; }
  if (k == "dhtIntervalSec") { gCfg.dhtIntervalSec = clampU8(n, 3, 255);          return true; }
  if (k == "dhtTempOffset")  { gCfg.dhtTempOffset  = (int8_t)constrain(n, -100, 100); return true; }
  if (k == "mqttDetail")     { gCfg.mqttDetail     = toBool(v);                 return true; }
  if (k == "mqttTriggers")   { gCfg.mqttTriggers   = toBool(v);                 return true; }
  if (k == "autoUpdateCheck")   { gCfg.autoUpdateCheck   = toBool(v);          return true; }
  if (k == "autoUpdateInstall") { gCfg.autoUpdateInstall = toBool(v);          return true; }
  if (k == "updateCheckHours")  { gCfg.updateCheckHours  = clampU8(n, 1, 240);  return true; }
  if (k == "updateRepo")        { copyTopic(gCfg.updateRepo, sizeof(gCfg.updateRepo), v); return true; }
  if (k == "maxPlaySec")    { gCfg.maxPlaySec    = clampU16(n, 0, 3600);      return true; }
  if (k == "duetTopic")     { copyTopic(gCfg.duetTopic, sizeof(gCfg.duetTopic), v); return true; }

  if (k == "ledEnabled") { gCfg.ledEnabled = toBool(v);                       return true; }
  if (k == "setupDone")  { gCfg.setupDone  = toBool(v);                       return true; }

  // WLAN-Zugangsdaten bewusst nur ueber /api/wifi/connect, damit nie eine
  // ungepruefte SSID gespeichert wird und die Box sich aussperrt.
  return false;
}

// ==========================================================================
// Sicherung als Textdatei
// ==========================================================================

String settingsExport() {
  String o;
  o.reserve(1400);
  o += "# Birdbox - Einstellungen\n";
  o += "# Zum Zurueckspielen unveraendert im Dashboard hochladen.\n";
  o += "# WLAN-Zugangsdaten sind absichtlich nicht enthalten.\n\n";

  auto kv = [&](const char *k, const String &v) { o += k; o += "="; o += v; o += "\n"; };

  kv("volume",          String(gCfg.volume));
  kv("fadeInMs",        String(gCfg.fadeInMs));
  kv("fadeOutMs",       String(gCfg.fadeOutMs));
  kv("cooldownMs",      String(gCfg.cooldownMs));
  kv("shuffleNoRepeat", String(gCfg.shuffleNoRepeat ? 1 : 0));
  kv("enabled",         String(gCfg.enabled ? 1 : 0));
  o += "\n";

  kv("soundSet",   String(gCfg.soundSet));
  kv("autoSeason", String(gCfg.autoSeason ? 1 : 0));
  o += "\n";

  kv("triggerOnMoving",     String(gCfg.triggerOnMoving ? 1 : 0));
  kv("triggerOnStationary", String(gCfg.triggerOnStationary ? 1 : 0));
  kv("minEnergy",           String(gCfg.minEnergy));
  kv("useUartTrigger",      String(gCfg.useUartTrigger ? 1 : 0));
  o += "\n";

  kv("distanceVolume", String(gCfg.distanceVolume ? 1 : 0));
  kv("distNearCm",     String(gCfg.distNearCm));
  kv("distFarCm",      String(gCfg.distFarCm));
  kv("minVolume",      String(gCfg.minVolume));
  o += "\n";

  kv("radarUart",     String(gCfg.radarUart ? 1 : 0));
  kv("maxMovingGate", String(gCfg.maxMovingGate));
  kv("maxStillGate",  String(gCfg.maxStillGate));
  kv("holdSeconds",   String(gCfg.holdSeconds));
  for (int g = 0; g < LD2410_GATES; g++) kv((String("moveSens")  + g).c_str(), String(gCfg.moveSens[g]));
  for (int g = 0; g < LD2410_GATES; g++) kv((String("stillSens") + g).c_str(), String(gCfg.stillSens[g]));
  o += "\n";

  kv("scheduleEnabled", String(gCfg.scheduleEnabled ? 1 : 0));
  for (int i = 0; i < SCHEDULE_SLOTS; i++) {
    kv((String("slotUsed")   + i).c_str(), String(gCfg.slotUsed[i] ? 1 : 0));
    kv((String("slotStart")  + i).c_str(), String(gCfg.slotStart[i]));
    kv((String("slotVolume") + i).c_str(), String(gCfg.slotVolume[i]));
  }
  kv("tz",        String(gCfg.tz));
  kv("ntpServer", String(gCfg.ntpServer));
  o += "\n";

  kv("mqttEnabled",   String(gCfg.mqttEnabled ? 1 : 0));
  kv("mqttHost",      String(gCfg.mqttHost));
  kv("mqttPort",      String(gCfg.mqttPort));
  kv("mqttUser",      String(gCfg.mqttUser));
  kv("mqttTopic",     String(gCfg.mqttTopic));
  kv("mqttDiscovery", String(gCfg.mqttDiscovery ? 1 : 0));
  o += "# mqttPass wird aus Sicherheitsgruenden nicht exportiert\n\n";

  kv("hostname",   String(gCfg.hostname));
  kv("apSsid",     String(gCfg.apSsid));
  kv("ambientMode",   String(gCfg.ambientMode ? 1 : 0));
  kv("ambientFile",   String(gCfg.ambientFile));
  kv("ambientVolume", String(gCfg.ambientVolume));
  kv("duetEnabled",   String(gCfg.duetEnabled ? 1 : 0));
  kv("duetDelayMs",   String(gCfg.duetDelayMs));
  kv("dhtEnabled",     String(gCfg.dhtEnabled ? 1 : 0));
  kv("dhtIntervalSec", String(gCfg.dhtIntervalSec));
  kv("dhtTempOffset",  String(gCfg.dhtTempOffset));
  kv("mqttDetail",     String(gCfg.mqttDetail ? 1 : 0));
  kv("mqttTriggers",   String(gCfg.mqttTriggers ? 1 : 0));
  kv("autoUpdateCheck",   String(gCfg.autoUpdateCheck ? 1 : 0));
  kv("autoUpdateInstall", String(gCfg.autoUpdateInstall ? 1 : 0));
  kv("updateCheckHours",  String(gCfg.updateCheckHours));
  kv("updateRepo",        String(gCfg.updateRepo));
  kv("maxPlaySec",    String(gCfg.maxPlaySec));
  kv("duetTopic",     String(gCfg.duetTopic));

  kv("ledEnabled", String(gCfg.ledEnabled ? 1 : 0));

  return o;
}

int settingsImport(const String &text) {
  int applied = 0;
  int pos = 0;

  while (pos < (int)text.length()) {
    int nl = text.indexOf('\n', pos);
    if (nl < 0) nl = text.length();
    String line = text.substring(pos, nl);
    pos = nl + 1;

    line.trim();
    if (!line.length() || line.startsWith("#")) continue;

    int eq = line.indexOf('=');
    if (eq <= 0) continue;

    String k = line.substring(0, eq);   k.trim();
    String v = line.substring(eq + 1);  v.trim();
    if (configApplyKV(k, v)) applied++;
  }

  if (applied) settingsSave();
  return applied;
}

// ==========================================================================
// Statistik
// ==========================================================================

void statsLoad() {
  Stats tmp;
  prefs.begin("birdbox", true);
  size_t n = prefs.getBytesLength("stats");
  bool ok = false;
  if (n == sizeof(Stats)) {
    prefs.getBytes("stats", &tmp, sizeof(tmp));
    ok = (tmp.magic == SETTINGS_MAGIC);
  }
  prefs.end();

  if (ok) gStats = tmp;
  else {
    memset(&gStats, 0, sizeof(gStats));
    gStats.magic = SETTINGS_MAGIC;
  }
  gStats.boots++;
  statsDirty = true;
  statsSaveIfDirty(true);
}

void statsMarkDirty() { statsDirty = true; }

void statsSaveIfDirty(bool force) {
  if (!statsDirty) return;
  if (!force && millis() - statsLastSave < STATS_SAVE_INTERVAL) return;

  prefs.begin("birdbox", false);
  prefs.putBytes("stats", &gStats, sizeof(gStats));
  prefs.end();
  statsDirty    = false;
  statsLastSave = millis();
}

void statsReset() {
  uint32_t boots = gStats.boots;
  memset(&gStats, 0, sizeof(gStats));
  gStats.magic = SETTINGS_MAGIC;
  gStats.boots = boots;
  statsDirty = true;
  statsSaveIfDirty(true);
}
