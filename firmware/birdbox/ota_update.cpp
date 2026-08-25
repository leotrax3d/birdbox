#include "ota_update.h"
#include "config.h"
#include "player.h"
#include "netmgr.h"

#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <Update.h>

// ==========================================================================
// Zustand
// ==========================================================================

static UpdateState  gState   = UPD_IDLE;
static char         gMsg[96] = "";
static char         gLatest[16] = "";
static char         gAssetUrl[220] = "";
static uint8_t      gProgress = 0;

static bool          gWantCheck   = false;
static bool          gWantInstall = false;
static unsigned long gLastCheck   = 0;

UpdateState updateStatus()        { return gState; }
const char *updateMessage()       { return gMsg; }
const char *updateLatestVersion() { return gLatest; }
uint8_t     updateProgress()      { return gProgress; }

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
  if (!netStaConnected()) { setState(UPD_FAILED, "Kein WLAN"); return; }

  setState(UPD_CHECKING, "Frage bei GitHub nach");
  gLatest[0] = gAssetUrl[0] = 0;

  HTTPClient http;
  String url = "https://api.github.com/repos/" + repoSlug() + "/releases/latest";
  if (!http.begin(tlsClient(), url)) { setState(UPD_FAILED, "Adresse unbrauchbar"); return; }

  http.setUserAgent("birdbox");
  http.addHeader("Accept", "application/vnd.github+json");
  http.setTimeout(12000);
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);

  int code = http.GET();
  if (code != 200) {
    snprintf(gMsg, sizeof(gMsg),
             code == 404 ? "Kein Release im Repo %s gefunden"
                         : "GitHub antwortet mit %d",
             code == 404 ? (int)0 : code);
    if (code == 404) snprintf(gMsg, sizeof(gMsg), "Kein Release in %s gefunden", repoSlug().c_str());
    gState = UPD_FAILED;
    http.end();
    return;
  }

  String body = http.getString();
  http.end();

  String tag = jsonField(body, "tag_name");
  if (!tag.length()) { setState(UPD_FAILED, "Antwort ohne Versionsangabe"); return; }
  strlcpy(gLatest, tag.c_str(), sizeof(gLatest));

  // Die passende Datei heraussuchen: der Anhang, dessen Name auf .bin endet.
  int pos = 0;
  while (true) {
    int a = body.indexOf("\"browser_download_url\":\"", pos);
    if (a < 0) break;
    String u = jsonField(body, "browser_download_url", pos);
    pos = a + 24;
    if (u.endsWith(".bin")) { strlcpy(gAssetUrl, u.c_str(), sizeof(gAssetUrl)); break; }
  }

  if (!gAssetUrl[0]) {
    snprintf(gMsg, sizeof(gMsg), "Release %s enthaelt keine .bin-Datei", gLatest);
    gState = UPD_FAILED;
    return;
  }

  if (versionCompare(FW_VERSION_STR, gLatest) >= 0) {
    snprintf(gMsg, sizeof(gMsg), "Version %s ist die neueste", FW_VERSION_STR);
    gState = UPD_CURRENT;
    logEvent("Update: already current (%s)", FW_VERSION_STR);
    return;
  }

  snprintf(gMsg, sizeof(gMsg), "Version %s ist verfuegbar (installiert: %s)",
           gLatest, FW_VERSION_STR);
  gState = UPD_AVAILABLE;
  logEvent("Update available: %s", gLatest);
}

// ==========================================================================
// Herunterladen und schreiben
// ==========================================================================

static void doInstall() {
  if (!gAssetUrl[0]) { setState(UPD_FAILED, "Nichts zum Installieren"); return; }
  if (!netStaConnected()) { setState(UPD_FAILED, "Kein WLAN"); return; }

  // Waehrend des Schreibens nichts abspielen: die SD-Karte und der
  // Flash-Schreibvorgang wuerden sich sonst gegenseitig ausbremsen.
  playerStop(false);

  setState(UPD_DOWNLOADING, "Laedt herunter");
  gProgress = 0;
  logEvent("Downloading update %s", gLatest);

  HTTPClient http;
  if (!http.begin(tlsClient(), String(gAssetUrl))) {
    setState(UPD_FAILED, "Download-Adresse unbrauchbar");
    return;
  }
  http.setUserAgent("birdbox");
  http.setTimeout(20000);
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);

  int code = http.GET();
  if (code != 200) {
    snprintf(gMsg, sizeof(gMsg), "Download fehlgeschlagen (HTTP %d)", code);
    gState = UPD_FAILED;
    http.end();
    return;
  }

  int total = http.getSize();
  if (total <= 0) { setState(UPD_FAILED, "Datei ohne Laengenangabe"); http.end(); return; }

  if (!Update.begin((size_t)total)) {
    snprintf(gMsg, sizeof(gMsg), "Kein Platz in der OTA-Partition (%d Bytes)", total);
    gState = UPD_FAILED;
    http.end();
    return;
  }

  WiFiClient *stream = http.getStreamPtr();
  uint8_t buf[1024];
  int geschrieben = 0;

  while (http.connected() && geschrieben < total) {
    size_t da = stream->available();
    if (!da) { delay(2); continue; }

    int n = stream->readBytes(buf, da > sizeof(buf) ? sizeof(buf) : da);
    if (n <= 0) break;
    if (Update.write(buf, n) != (size_t)n) {
      setState(UPD_FAILED, "Schreibfehler im Flash");
      Update.abort();
      http.end();
      return;
    }
    geschrieben += n;
    gProgress = (uint8_t)((long)geschrieben * 100 / total);
  }
  http.end();

  if (geschrieben != total) {
    snprintf(gMsg, sizeof(gMsg), "Abbruch bei %d von %d Bytes", geschrieben, total);
    gState = UPD_FAILED;
    Update.abort();
    return;
  }

  // Update.end() prueft, ob das Abbild ueberhaupt ein gueltiges ESP32-Image
  // ist. Erst danach wird die neue Partition als Startpartition markiert.
  if (!Update.end(true)) {
    snprintf(gMsg, sizeof(gMsg), "Abbild unbrauchbar (Fehler %d)", Update.getError());
    gState = UPD_FAILED;
    return;
  }

  snprintf(gMsg, sizeof(gMsg), "Version %s installiert - Neustart", gLatest);
  gState = UPD_DONE;
  gProgress = 100;
  logEvent("Update to %s finished, restarting", gLatest);
  delay(600);
  ESP.restart();
}

// ==========================================================================
// Ablauf
// ==========================================================================

void updateBegin() {
  gState = UPD_IDLE;
  gLastCheck = 0;
  strlcpy(gMsg, "noch nicht geprueft", sizeof(gMsg));
}

void updateLoop() {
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
