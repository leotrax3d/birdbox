#include "netmgr.h"
#include "config.h"
#include "player.h"
#include <WiFi.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <time.h>

static DNSServer     dnsServer;
static bool          gApActive     = false;
static bool          gDnsRunning   = false;
static bool          gMdnsRunning  = false;
static bool          gTimeSynced   = false;
static unsigned long gStaOkSince   = 0;
static unsigned long gLastStaRetry = 0;
static unsigned long gStaLostSince = 0;

// Nach erfolgreicher Station-Verbindung bleibt der Hotspot noch so lange an,
// damit ein gerade verbundenes Handy die neue Adresse angezeigt bekommt.
static const unsigned long AP_GRACE_MS   = 120000;
static const unsigned long STA_RETRY_MS  = 60000;
static const unsigned long STA_LOST_GRACE = 20000;   // erst danach Hotspot oeffnen

// ==========================================================================

static void startMdns(bool force = false);

static void startAp() {
  if (gApActive) return;

  WiFi.mode(gCfg.wifiSsid[0] ? WIFI_AP_STA : WIFI_AP);
  WiFi.softAPConfig(IPAddress(192, 168, 4, 1),
                    IPAddress(192, 168, 4, 1),
                    IPAddress(255, 255, 255, 0));

  const char *pass = (strlen(gCfg.apPass) >= 8) ? gCfg.apPass : nullptr;
  WiFi.softAP(gCfg.apSsid, pass);
  delay(100);

  dnsServer.setErrorReplyCode(DNSReplyCode::NoError);
  dnsServer.start(53, "*", WiFi.softAPIP());     // Captive Portal
  gDnsRunning = true;
  gApActive   = true;

  logEvent("Hotspot aktiv: %s (%s)", gCfg.apSsid, WiFi.softAPIP().toString().c_str());
}

static void stopAp() {
  if (!gApActive) return;
  logEvent("Hotspot wird abgeschaltet, Box haengt im WLAN");

  dnsServer.stop();
  gDnsRunning = false;
  WiFi.softAPdisconnect(true);

  // Bewusst KEIN WiFi.mode(WIFI_STA) hier: der Moduswechsel konfiguriert die
  // Netzwerkschnittstellen neu und kann dabei die bestehende Station-
  // Verbindung und den lauschenden Webserver-Socket mitreissen.
  // softAPdisconnect() schaltet den Accesspoint bereits ab, das genuegt.

  gApActive = false;

  // Der Responder haengt jetzt an einer Schnittstelle weniger - neu aufsetzen,
  // sonst ist ".local" ab hier tot.
  startMdns(true);
}

// Der mDNS-Responder haengt an den Netzwerkschnittstellen, die beim Start
// vorhanden waren. Wird der Hotspot spaeter abgeschaltet oder wechselt die
// IP-Adresse, antwortet er stumm nicht mehr - der Name ".local" ist dann tot,
// obwohl die Box unter ihrer IP tadellos laeuft. Deshalb laesst er sich hier
// gezielt neu aufsetzen.
static void startMdns(bool force) {
  if (!gCfg.hostname[0]) return;

  if (gMdnsRunning) {
    if (!force) return;
    MDNS.end();
    gMdnsRunning = false;
  }

  if (MDNS.begin(gCfg.hostname)) {
    MDNS.addService("http", "tcp", 80);
    gMdnsRunning = true;
    logEvent("Erreichbar als http://%s.local", gCfg.hostname);
  } else {
    logEvent("mDNS liess sich nicht starten - bitte die IP-Adresse nutzen");
  }
}

static void syncTime() {
  if (!gCfg.ntpServer[0]) return;
  configTzTime(gCfg.tz, gCfg.ntpServer, "time.nist.gov");
  logEvent("Zeitabgleich gestartet (%s)", gCfg.ntpServer);
}

// ==========================================================================

void netBegin() {
  WiFi.persistent(false);
  WiFi.setSleep(false);                       // stabilere Antwortzeiten
  WiFi.setHostname(gCfg.hostname);

  if (gCfg.wifiSsid[0]) {
    WiFi.mode(WIFI_STA);
    WiFi.begin(gCfg.wifiSsid, gCfg.wifiPass);
    logEvent("Verbinde mit WLAN %s ...", gCfg.wifiSsid);

    unsigned long t0 = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - t0 < 15000) delay(200);

    if (WiFi.status() == WL_CONNECTED) {
      gStaOkSince = millis();
      logEvent("Verbunden, IP %s", WiFi.localIP().toString().c_str());
      startMdns();
      syncTime();
      return;
    }
    logEvent("WLAN-Verbindung fehlgeschlagen - Hotspot wird geoeffnet");
  } else {
    logEvent("Noch kein WLAN eingerichtet - Hotspot wird geoeffnet");
  }

  startAp();
  startMdns();
}

void netLoop() {
  if (gDnsRunning) dnsServer.processNextRequest();

  bool sta = (WiFi.status() == WL_CONNECTED);

  if (sta) {
    gStaLostSince = 0;
    if (!gStaOkSince) {
      gStaOkSince = millis();
      logEvent("WLAN verbunden, IP %s", WiFi.localIP().toString().c_str());
      startMdns(true);
      syncTime();
    }
    // Hotspot nach der Schonfrist schliessen.
    if (gApActive && millis() - gStaOkSince > AP_GRACE_MS &&
        WiFi.softAPgetStationNum() == 0) {
      stopAp();
    }
  } else {
    gStaOkSince = 0;
    if (!gStaLostSince) gStaLostSince = millis();

    // Nicht bei jedem Aussetzer sofort den Hotspot aufreissen. Ein kurzer
    // Abbruch ist normal; das Oeffnen des Accesspoints konfiguriert die
    // Schnittstellen neu und stoert genau die Wiederverbindung, auf die
    // gewartet wird. Erst nach einer Schonfrist umschalten.
    if (!gApActive && gCfg.wifiSsid[0] && millis() - gStaLostSince < STA_LOST_GRACE) {
      // noch abwarten
    } else if (!gApActive) {
      logEvent("WLAN seit %lu s weg - Hotspot wird geoeffnet",
               (millis() - gStaLostSince) / 1000UL);
      startAp();
    }

    // Im Hintergrund weiter versuchen, ohne den Hotspot zu stoeren.
    if (gCfg.wifiSsid[0] && millis() - gLastStaRetry > STA_RETRY_MS) {
      gLastStaRetry = millis();
      WiFi.begin(gCfg.wifiSsid, gCfg.wifiPass);
    }
  }

  if (!gTimeSynced && timeIsValid()) {
    gTimeSynced = true;
    logEvent("Uhrzeit synchronisiert: %s", timeString().c_str());
  }
}

// ==========================================================================

bool   netApActive()      { return gApActive; }
bool   netStaConnected()  { return WiFi.status() == WL_CONNECTED; }
String netApIpString()    { return WiFi.softAPIP().toString(); }
int    netRssi()          { return netStaConnected() ? WiFi.RSSI() : 0; }

String netIpString() {
  if (netStaConnected()) return WiFi.localIP().toString();
  if (gApActive)         return WiFi.softAPIP().toString();
  return "0.0.0.0";
}

String netStatusText() {
  if (netStaConnected() && gApActive) return "WLAN + Hotspot";
  if (netStaConnected())              return "Mit WLAN verbunden";
  if (gApActive)                      return "Hotspot-Modus";
  return "Nicht verbunden";
}

bool netTryConnect(const String &ssid, const String &pass, uint32_t timeoutMs) {
  logEvent("Teste Verbindung zu %s ...", ssid.c_str());

  // AP nicht abschalten - sonst verliert der Nutzer waehrend des Tests die Seite.
  WiFi.mode(gApActive ? WIFI_AP_STA : WIFI_STA);
  WiFi.disconnect(false, true);
  delay(150);
  WiFi.begin(ssid.c_str(), pass.c_str());

  unsigned long t0 = millis();
  while (millis() - t0 < timeoutMs) {
    wl_status_t st = WiFi.status();
    if (st == WL_CONNECTED) {
      gStaOkSince = millis();
      logEvent("Verbindung ok, IP %s", WiFi.localIP().toString().c_str());
      startMdns(true);
      syncTime();
      return true;
    }
    if (st == WL_CONNECT_FAILED || st == WL_NO_SSID_AVAIL) break;
    delay(150);
  }

  logEvent("Verbindung zu %s fehlgeschlagen", ssid.c_str());
  if (!gApActive) startAp();
  return false;
}

void netForceAp() {
  gStaOkSince = 0;
  startAp();
}

// ---------------------------------------------------------------- WLAN-Suche

void netScanStart() {
  if (WiFi.scanComplete() == WIFI_SCAN_RUNNING) return;
  WiFi.scanDelete();
  WiFi.scanNetworks(true, true);      // async, versteckte einschliessen
}

String netScanResultJson() {
  int n = WiFi.scanComplete();
  if (n == WIFI_SCAN_RUNNING) return "{\"state\":\"running\",\"nets\":[]}";
  if (n == WIFI_SCAN_FAILED)  return "{\"state\":\"idle\",\"nets\":[]}";

  String o = "{\"state\":\"done\",\"nets\":[";
  for (int i = 0; i < n && i < 30; i++) {
    if (i) o += ",";
    o += "{\"ssid\":\"" + jsonEscape(WiFi.SSID(i)) + "\"";
    o += ",\"rssi\":" + String(WiFi.RSSI(i));
    o += ",\"ch\":"   + String(WiFi.channel(i));
    o += ",\"open\":" + String(WiFi.encryptionType(i) == WIFI_AUTH_OPEN ? "true" : "false");
    o += "}";
  }
  o += "]}";
  return o;
}

// -------------------------------------------------------------------- Zeit

bool timeIsValid() {
  time_t now = time(nullptr);
  return now > 1700000000;            // grob: nach Nov 2023
}

String timeString() {
  struct tm ti;
  if (!getLocalTime(&ti, 5)) return "--:--:--";
  char b[16];
  strftime(b, sizeof(b), "%H:%M:%S", &ti);
  return String(b);
}

int minutesOfDay() {
  struct tm ti;
  if (!getLocalTime(&ti, 5)) return -1;
  return ti.tm_hour * 60 + ti.tm_min;
}

// Es gilt das Zeitfenster, dessen Startzeit zuletzt erreicht wurde - wie bei
// einer Heizungssteuerung. Liegt die aktuelle Zeit vor dem ersten Fenster des
// Tages, gilt das letzte Fenster von gestern.
int activeSlot() {
  if (!gCfg.scheduleEnabled) return -1;
  int m = minutesOfDay();
  if (m < 0) return -1;               // ohne gueltige Uhrzeit kein Plan

  int best = -1, bestStart = -1;
  int last = -1, lastStart = -1;

  for (int i = 0; i < SCHEDULE_SLOTS; i++) {
    if (!gCfg.slotUsed[i]) continue;
    int s = gCfg.slotStart[i];

    if (s <= m && s > bestStart) { best = i; bestStart = s; }
    if (s > lastStart)           { last = i; lastStart = s; }
  }

  return (best >= 0) ? best : last;   // vor dem ersten Fenster: gestriges gilt weiter
}

int scheduledVolume() {
  int i = activeSlot();
  if (i < 0) return -1;
  return gCfg.slotVolume[i];
}

bool isQuietTime() {
  return scheduledVolume() == 0;
}
