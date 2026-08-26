#include "ota_update.h"
#include "config.h"
#include "player.h"
#include "netmgr.h"
#include "web_api.h"

#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <Update.h>
#include <Preferences.h>
#include <esp_ota_ops.h>

// ==========================================================================
// Zustand
// ==========================================================================

static UpdateState  gState   = UPD_IDLE;
static char         gMsg[96] = "";
static char         gLatest[16] = "";
static char         gAssetUrl[220] = "";
static char         gNotes[600] = "";
static char         gDate[11]   = "";
static uint32_t     gSize       = 0;
static uint8_t      gProgress = 0;

// Weiter unten definiert, wird aber schon beim Installieren gebraucht.
static void probeArm();

static bool          gWantCheck   = false;
static bool          gWantInstall = false;
static unsigned long gLastCheck   = 0;

UpdateState updateStatus()        { return gState; }
const char *updateMessage()       { return gMsg; }
const char *updateLatestVersion() { return gLatest; }
uint8_t     updateProgress()      { return gProgress; }
const char *updateNotes()         { return gNotes; }
const char *updateDate()          { return gDate; }
uint32_t    updateSize()          { return gSize; }

void updateRequestCheck()   { gWantCheck = true; }
void updateRequestInstall() { gWantInstall = true; }

static void setState(UpdateState s, const char *msg) {
  gState = s;
  strlcpy(gMsg, msg, sizeof(gMsg));
}

// ==========================================================================
// Versionsvergleich
// ==========================================================================

int versionCompare(const char *a, const char *b) {
  // Ein fuehrendes "v" ist bei GitHub-Tags ueblich und stoert hier nur.
  if (*a == 'v' || *a == 'V') a++;
  if (*b == 'v' || *b == 'V') b++;

  for (int teil = 0; teil < 4; teil++) {
    long na = strtol(a, (char **)&a, 10);
    long nb = strtol(b, (char **)&b, 10);
    if (na != nb) return (na < nb) ? -1 : 1;
    if (*a == '.') a++; else if (!*a && !*b) break;
    if (*b == '.') b++;
  }
  return 0;
}

// ==========================================================================
// Hilfen zum Auslesen der Antwort
// ==========================================================================

// Holt den Wert eines JSON-Feldes. Reicht fuer die Handvoll Felder, die hier
// gebraucht werden - eine JSON-Bibliothek waere fuer zwei Strings zu viel.
static String jsonField(const String &src, const char *key, int from = 0) {
  String needle = String("\"") + key + "\":\"";
  int i = src.indexOf(needle, from);
  if (i < 0) return String();
  i += needle.length();
  int e = src.indexOf('"', i);
  if (e < 0) return String();
  return src.substring(i, e);
}

// Zahl aus einem JSON-Feld, also ohne Anfuehrungszeichen.
static uint32_t jsonNumber(const String &src, const char *key, int from = 0) {
  String needle = String("\"") + key + "\":";
  int i = src.indexOf(needle, from);
  if (i < 0) return 0;
  i += needle.length();
  uint32_t v = 0;
  while (i < (int)src.length() && src[i] >= (char)48 && src[i] <= (char)57) {
    v = v * 10 + (uint32_t)(src[i] - 48);
    i++;
  }
  return v;
}

// Der Release-Text ist der einzige Wert, in dem Escape-Sequenzen wirklich
// vorkommen - Zeilenumbrueche, Anfuehrungszeichen, Backslashes. jsonField
// wuerde beim ersten escapten Anfuehrungszeichen abbrechen, deshalb hier ein
// eigener Durchlauf. Alles ueber die Puffergroesse hinaus faellt weg.
static void jsonTextInto(const String &src, const char *key, char *dst, size_t cap) {
  dst[0] = 0;
  String needle = String("\"") + key + "\":\"";
  int i = src.indexOf(needle);
  if (i < 0) return;
  i += needle.length();

  size_t n = 0;
  while (i < (int)src.length() && n + 1 < cap) {
    char c = src[i++];
    if (c == (char)34) break;                    // schliessendes Anfuehrungszeichen
    if (c != (char)92) { dst[n++] = c; continue; }
    if (i >= (int)src.length()) break;
    char e = src[i++];
    switch (e) {
      case 110: dst[n++] = 10;  break;   // n  -> Zeilenumbruch
      case 114:                 break;   // r  -> verwerfen
      case 116: dst[n++] = 32;  break;   // t  -> Leerzeichen
      case 117: i += 4; dst[n++] = 63; break;   // uXXXX -> Fragezeichen
      default:  dst[n++] = e;   break;   // Anfuehrungszeichen, Backslash, Schraegstrich
    }
  }
  dst[n] = 0;

  // Am Ende sauber abschneiden, damit kein halbes Wort stehenbleibt.
  if (n + 1 >= cap) {
    while (n > 0 && dst[n - 1] != (char)32 && dst[n - 1] != (char)10) n--;
    strlcpy(dst + n, "...", cap - n);
  }
}

static WiFiClientSecure &tlsClient() {
  static WiFiClientSecure c;
  static bool init = false;
  if (!init) {
    // Ohne Zertifikatspruefung - siehe Anmerkung in ota_update.h.
    c.setInsecure();
    c.setTimeout(12);
    init = true;
  }
  return c;
}

static String repoSlug() {
  return gCfg.updateRepo[0] ? String(gCfg.updateRepo) : String("leotrax3d/birdbox");
}

// ==========================================================================
// Nachsehen
// ==========================================================================

static void doCheck() {
  if (!netStaConnected()) { setState(UPD_FAILED, "No WiFi"); return; }

  setState(UPD_CHECKING, "Asking GitHub");
  gLatest[0] = gAssetUrl[0] = gNotes[0] = gDate[0] = 0;
  gSize = 0;

  HTTPClient http;
  String url = "https://api.github.com/repos/" + repoSlug() + "/releases/latest";
  if (!http.begin(tlsClient(), url)) { setState(UPD_FAILED, "Bad URL"); return; }

  http.setUserAgent("birdbox");
  http.addHeader("Accept", "application/vnd.github+json");
  http.setTimeout(12000);
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);

  int code = http.GET();
  if (code != 200) {
    snprintf(gMsg, sizeof(gMsg),
             code == 404 ? "No release found in %s"
                         : "GitHub answered with %d",
             code == 404 ? (int)0 : code);
    if (code == 404) snprintf(gMsg, sizeof(gMsg), "No release found in %s", repoSlug().c_str());
    gState = UPD_FAILED;
    http.end();
    return;
  }

  String body = http.getString();
  http.end();

  String tag = jsonField(body, "tag_name");
  if (!tag.length()) { setState(UPD_FAILED, "Answer without a version"); return; }
  strlcpy(gLatest, tag.c_str(), sizeof(gLatest));

  // Die passende Datei heraussuchen. Ein Release enthaelt auch Bootloader
  // und Partitionstabelle - die duerfen nicht in die OTA-Partition. Deshalb
  // hat "-app.bin" Vorrang, irgendeine .bin ist nur die Rueckfallebene.
  int pos = 0, chosenAt = -1;
  while (true) {
    int a = body.indexOf("\"browser_download_url\":\"", pos);
    if (a < 0) break;
    String u = jsonField(body, "browser_download_url", pos);
    pos = a + 24;
    if (!u.endsWith(".bin")) continue;
    bool istApp = u.endsWith("-app.bin");
    if (istApp || !gAssetUrl[0]) {
      strlcpy(gAssetUrl, u.c_str(), sizeof(gAssetUrl));
      chosenAt = a;
      if (istApp) break;
    }
  }

  // Die Groesse steht im selben Anhang-Objekt, immer vor der Adresse.
  if (chosenAt > 0) {
    int s = body.lastIndexOf("\"size\":", chosenAt);
    if (s >= 0) gSize = jsonNumber(body, "size", s);
  }

  // Datum und Release-Text fuer den Dialog.
  String pub = jsonField(body, "published_at");
  strlcpy(gDate, pub.c_str(), sizeof(gDate));        // nur "JJJJ-MM-TT"
  jsonTextInto(body, "body", gNotes, sizeof(gNotes));


  if (!gAssetUrl[0]) {
    snprintf(gMsg, sizeof(gMsg), "Release %s has no .bin file", gLatest);
    gState = UPD_FAILED;
    return;
  }

  if (versionCompare(FW_VERSION_STR, gLatest) >= 0) {
    snprintf(gMsg, sizeof(gMsg), "Version %s is the latest", FW_VERSION_STR);
    gState = UPD_CURRENT;
    logEvent("Update: already current (%s)", FW_VERSION_STR);
    return;
  }

  snprintf(gMsg, sizeof(gMsg), "Version %s available, %s installed",
           gLatest, FW_VERSION_STR);
  gState = UPD_AVAILABLE;
  logEvent("Update available: %s", gLatest);
}

// ==========================================================================
// Herunterladen und schreiben
// ==========================================================================

static void doInstall() {
  if (!gAssetUrl[0]) { setState(UPD_FAILED, "Nothing to install"); return; }
  if (!netStaConnected()) { setState(UPD_FAILED, "No WiFi"); return; }

  // Waehrend des Schreibens nichts abspielen: die SD-Karte und der
  // Flash-Schreibvorgang wuerden sich sonst gegenseitig ausbremsen.
  playerStop(false);

  setState(UPD_DOWNLOADING, "Downloading");
  gProgress = 0;
  logEvent("Downloading update %s", gLatest);

  HTTPClient http;
  if (!http.begin(tlsClient(), String(gAssetUrl))) {
    setState(UPD_FAILED, "Bad download URL");
    return;
  }
  http.setUserAgent("birdbox");
  http.setTimeout(20000);
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);

  int code = http.GET();
  if (code != 200) {
    snprintf(gMsg, sizeof(gMsg), "Download failed (HTTP %d)", code);
    gState = UPD_FAILED;
    http.end();
    return;
  }

  int total = http.getSize();
  if (total <= 0) { setState(UPD_FAILED, "File without a length"); http.end(); return; }

  if (!Update.begin((size_t)total)) {
    snprintf(gMsg, sizeof(gMsg), "No room in the OTA partition (%d bytes)", total);
    gState = UPD_FAILED;
    http.end();
    return;
  }

  WiFiClient *stream = http.getStreamPtr();
  uint8_t buf[1024];
  int geschrieben = 0;
  unsigned long letzterPump = 0;

  while (http.connected() && geschrieben < total) {
    size_t da = stream->available();
    if (!da) {
      if (millis() - letzterPump > 50) { letzterPump = millis(); webPump(); }
      delay(2);
      continue;
    }

    int n = stream->readBytes(buf, da > sizeof(buf) ? sizeof(buf) : da);
    if (n <= 0) break;
    if (Update.write(buf, n) != (size_t)n) {
      setState(UPD_FAILED, "Flash write error");
      Update.abort();
      http.end();
      return;
    }
    geschrieben += n;
    gProgress = (uint8_t)((long)geschrieben * 100 / total);

    /* Der Download blockiert loop() fuer etwa fuenfzehn Sekunden, und der
       Webserver laeuft in derselben Task. Ohne diesen Aufruf bekaeme das
       Dashboard in der ganzen Zeit keine Antwort - der Fortschrittsbalken
       stuende auf null, bis die Box neu startet. Alle 50 ms reicht, bei
       jedem Kilobyte waere es reine Verschwendung. */
    if (millis() - letzterPump > 50) { letzterPump = millis(); webPump(); }
  }
  http.end();

  if (geschrieben != total) {
    snprintf(gMsg, sizeof(gMsg), "Stopped at %d of %d bytes", geschrieben, total);
    gState = UPD_FAILED;
    Update.abort();
    return;
  }

  // Update.end() prueft, ob das Abbild ueberhaupt ein gueltiges ESP32-Image
  // ist. Erst danach wird die neue Partition als Startpartition markiert.
  if (!Update.end(true)) {
    snprintf(gMsg, sizeof(gMsg), "Image rejected (error %d)", Update.getError());
    gState = UPD_FAILED;
    return;
  }

  snprintf(gMsg, sizeof(gMsg), "Version %s installed, restarting", gLatest);
  gState = UPD_DONE;
  gProgress = 100;
  logEvent("Update to %s finished, restarting", gLatest);
  probeArm();                 // die neue Firmware muss sich erst bewaehren
  delay(600);
  ESP.restart();
}

// ==========================================================================
// Ablauf
// ==========================================================================


// ==========================================================================
// Rueckfall nach einem Selbstupdate
// ==========================================================================
//
// Der Arduino-Bootloader bringt keine automatische Rueckrollfunktion mit -
// dafuer muesste er selbst neu uebersetzt werden. Also wird sie hier von
// Hand nachgebaut: vor dem Neustart wird eine Marke gesetzt, nach dem Start
// bekommt die neue Firmware zwei Minuten Zeit, sich mit dem WLAN zu
// verbinden. Schafft sie das, faellt die Marke weg. Schafft sie es nicht,
// wird die alte Partition wieder als Startpartition eingetragen und die Box
// startet erneut - dann wieder mit der Firmware, die nachweislich lief.
//
// Absichtlich am WLAN festgemacht: eine Firmware, die nicht ins Netz kommt,
// ist nicht mehr erreichbar, also auch nicht mehr zu reparieren. Genau davor
// soll das schuetzen.

static const uint32_t PROBE_MS = 120000;

static Preferences   gOta;
static bool          gProbing   = false;
static unsigned long gProbeFrom = 0;

static void probeArm() {
  gOta.begin("birdbox-ota", false);
  gOta.putBool("probe", true);
  gOta.end();
}

static void probeClear() {
  gOta.begin("birdbox-ota", false);
  gOta.remove("probe");
  gOta.end();
  gProbing = false;
}

static void probeStart() {
  gOta.begin("birdbox-ota", true);
  bool pending = gOta.getBool("probe", false);
  gOta.end();
  if (!pending) return;

  // Ohne hinterlegtes WLAN kann die neue Firmware gar nicht beweisen, dass
  // sie laeuft. Dann waere ein Rueckfall falsch, also Marke einfach loeschen.
  if (!gCfg.wifiSsid[0]) { probeClear(); return; }

  gProbing   = true;
  gProbeFrom = millis();
  logEvent("Update on probation, needs WiFi within %lu s",
           (unsigned long)(PROBE_MS / 1000));
}

static void probeLoop() {
  if (!gProbing) return;

  if (netStaConnected()) {
    probeClear();
    logEvent("Update verified, keeping %s", FW_VERSION_STR);
    return;
  }
  if (millis() - gProbeFrom < PROBE_MS) return;

  // Die andere App-Partition ist die, aus der gerade nicht gestartet wurde -
  // also die vorherige Firmware.
  const esp_partition_t *zurueck = esp_ota_get_next_update_partition(NULL);
  probeClear();                       // vor dem Neustart, sonst Endlosschleife
  if (!zurueck || esp_ota_set_boot_partition(zurueck) != ESP_OK) {
    logEvent("Rollback not possible, staying on %s", FW_VERSION_STR);
    return;
  }
  logEvent("No WiFi after update, rolling back");
  delay(400);
  ESP.restart();

}
void updateBegin() {
  gState = UPD_IDLE;
  gLastCheck = 0;
  strlcpy(gMsg, "not checked yet", sizeof(gMsg));
  probeStart();
}

void updateLoop() {
  probeLoop();

  if (gWantInstall) {
    gWantInstall = false;
    doInstall();
    return;
  }

  if (gWantCheck) {
    gWantCheck = false;
    gLastCheck = millis();
    doCheck();
    // Selbst gefunden und ausdruecklich erlaubt: gleich einspielen.
    if (gState == UPD_AVAILABLE && gCfg.autoUpdateInstall) gWantInstall = true;
    return;
  }

  if (!gCfg.autoUpdateCheck || !netStaConnected()) return;

  unsigned long iv = (unsigned long)gCfg.updateCheckHours * 3600000UL;
  if (iv < 3600000UL) iv = 3600000UL;          // hoechstens einmal pro Stunde

  // Beim ersten Mal ein paar Minuten warten - direkt nach dem Start ist die
  // Uhrzeit oft noch nicht gesetzt und das WLAN gerade erst oben.
  unsigned long faellig = gLastCheck ? (gLastCheck + iv) : (5UL * 60UL * 1000UL);
  if (millis() >= faellig && !playerIsBusy()) gWantCheck = true;
}
