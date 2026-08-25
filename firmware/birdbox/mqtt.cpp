#include "mqtt.h"
#include "config.h"
#include "player.h"
#include "netmgr.h"
#include "ld2410_driver.h"
#include "dht_sensor.h"

#include <WiFi.h>


extern volatile bool gPresenceNow;
extern volatile bool gOccupiedNow;

static WiFiClient     client;
static bool           gConnected    = false;
static unsigned long  gLastAttempt  = 0;
static unsigned long  gLastPing     = 0;
static unsigned long  gLastState    = 0;
static uint16_t       gPacketId     = 1;
static char           gStatus[48]   = "off";

// Letzter veroeffentlichter Zustand, damit nur bei Aenderung gesendet wird.
static bool     gLastPresence = false;
static bool     gLastMotion   = false;
static bool     gLastEnabled  = false;
static uint8_t  gLastVolume   = 255;
static String   gLastPlaying  = "\x01";

static const unsigned long RECONNECT_MS = 10000;
static const unsigned long KEEPALIVE_S  = 60;
static const unsigned long STATE_MS     = 5000;

// ==========================================================================
// Paket-Bausteine
// ==========================================================================

// MQTT kodiert die Restlaenge als variable Ganzzahl mit 7 Nutzbits je Byte.
static void writeRemainingLength(uint8_t *buf, int &n, uint32_t len) {
  do {
    uint8_t b = len % 128;
    len /= 128;
    if (len > 0) b |= 0x80;
    buf[n++] = b;
  } while (len > 0);
}

static void writeString(uint8_t *buf, int &n, const char *s) {
  uint16_t l = strlen(s);
  buf[n++] = (uint8_t)(l >> 8);
  buf[n++] = (uint8_t)(l & 0xFF);
  memcpy(buf + n, s, l);
  n += l;
}

// Eigener Name im Duett - identifiziert die Box gegenueber der anderen.
static String selfId() {
  return String(gCfg.hostname[0] ? gCfg.hostname : "birdbox");
}

// Faellige Antwort auf den Ruf der anderen Box.
static unsigned long gDuetDue  = 0;
static String        gDuetFrom = "";
static String        gDuetSub  = "";   // aktuell abonniertes Duett-Topic

static String baseTopic() {
  return gCfg.mqttTopic[0] ? String(gCfg.mqttTopic) : String("birdbox");
}

static bool publish(const String &topic, const String &payload, bool retain) {
  if (!gConnected) return false;

  uint32_t rem = 2 + topic.length() + payload.length();
  uint8_t  head[8];
  int      hn = 0;

  head[hn++] = 0x30 | (retain ? 0x01 : 0x00);     // PUBLISH, QoS 0
  writeRemainingLength(head, hn, rem);

  uint8_t tl[2] = { (uint8_t)(topic.length() >> 8), (uint8_t)(topic.length() & 0xFF) };

  if (client.write(head, hn) != (size_t)hn) return false;
  client.write(tl, 2);
  client.write((const uint8_t *)topic.c_str(), topic.length());
  if (payload.length()) client.write((const uint8_t *)payload.c_str(), payload.length());
  return true;
}

static bool subscribe(const String &topic) {
  if (!gConnected) return false;

  uint32_t rem = 2 + 2 + topic.length() + 1;
  uint8_t  pkt[160];
  int      n = 0;

  if (rem > sizeof(pkt) - 8) return false;

  pkt[n++] = 0x82;                                 // SUBSCRIBE, QoS 1 Header
  writeRemainingLength(pkt, n, rem);
  pkt[n++] = (uint8_t)(gPacketId >> 8);
  pkt[n++] = (uint8_t)(gPacketId & 0xFF);
  gPacketId++;
  writeString(pkt, n, topic.c_str());
  pkt[n++] = 0x00;                                 // gewuenschte QoS

  return client.write(pkt, n) == (size_t)n;
}

// ==========================================================================
// Verbinden
// ==========================================================================

static bool readPacket(uint8_t &type, uint8_t *payload, uint16_t cap, uint16_t &len,
                       uint32_t timeoutMs);

static bool doConnect() {
  const String base   = baseTopic();
  const String willT  = base + "/status";
  const String clientId = String(gCfg.hostname[0] ? gCfg.hostname : "birdbox") +
                          "-" + String((uint32_t)ESP.getEfuseMac(), HEX);

  if (!client.connect(gCfg.mqttHost, gCfg.mqttPort, 4000)) {
    snprintf(gStatus, sizeof(gStatus), "broker unreachable");
    return false;
  }
  client.setNoDelay(true);

  bool hasUser = gCfg.mqttUser[0] != 0;
  bool hasPass = gCfg.mqttPass[0] != 0;

  uint8_t flags = 0x02;                            // Clean Session
  flags |= 0x04 | 0x20;                            // Will + Will Retain, QoS 0
  if (hasUser) flags |= 0x80;
  if (hasPass) flags |= 0x40;

  uint32_t rem = 10;                               // variabler Header
  rem += 2 + clientId.length();
  rem += 2 + willT.length();
  rem += 2 + 7;                                    // "offline"
  if (hasUser) rem += 2 + strlen(gCfg.mqttUser);
  if (hasPass) rem += 2 + strlen(gCfg.mqttPass);

  uint8_t pkt[320];
  int     n = 0;
  if (rem > sizeof(pkt) - 8) { client.stop(); snprintf(gStatus, sizeof(gStatus), "credentials too long"); return false; }

  pkt[n++] = 0x10;                                 // CONNECT
  writeRemainingLength(pkt, n, rem);
  writeString(pkt, n, "MQTT");
  pkt[n++] = 0x04;                                 // Protokollversion 3.1.1
  pkt[n++] = flags;
  pkt[n++] = (uint8_t)(KEEPALIVE_S >> 8);
  pkt[n++] = (uint8_t)(KEEPALIVE_S & 0xFF);

  writeString(pkt, n, clientId.c_str());
  writeString(pkt, n, willT.c_str());
  writeString(pkt, n, "offline");
  if (hasUser) writeString(pkt, n, gCfg.mqttUser);
  if (hasPass) writeString(pkt, n, gCfg.mqttPass);

  client.write(pkt, n);

  // CONNACK abwarten
  uint8_t  type = 0, buf[8];
  uint16_t len  = 0;
  if (!readPacket(type, buf, sizeof(buf), len, 4000) || type != 0x20 || len < 2) {
    client.stop();
    snprintf(gStatus, sizeof(gStatus), "no answer from broker");
    return false;
  }

  if (buf[1] != 0x00) {
    const char *why;
    switch (buf[1]) {
      case 1:  why = "protocol version rejected"; break;
      case 2:  why = "client ID rejected";        break;
      case 3:  why = "broker unavailable";    break;
      case 4:  why = "wrong user or password"; break;
      case 5:  why = "not authorised";          break;
      default: why = "rejected";                  break;
    }
    client.stop();
    snprintf(gStatus, sizeof(gStatus), "%s", why);
    return false;
  }

  gConnected = true;
  gLastPing  = millis();
  snprintf(gStatus, sizeof(gStatus), "connected");
  return true;
}

// ==========================================================================
// Home-Assistant-Autodiscovery
// ==========================================================================

// Welche Entitaeten angemeldet gehoeren, haengt an ein paar Schaltern und
// daran, ob der Klimasensor gerade antwortet. Aendert sich davon etwas, muss
// die Anmeldung wiederholt werden - sonst fehlt ein nachtraeglich
// angeschlossener Sensor in Home Assistant bis zum naechsten Neustart.
static uint8_t discoverySignature() {
  // Die Set-Liste gehoert dazu: kommt ein Ordner auf die Karte, muss die
  // Auswahlliste in Home Assistant neu angemeldet werden.
  return (uint8_t)((gCfg.dhtEnabled     ? 1 : 0) |
                   (gCfg.mqttDetail     ? 2 : 0) |
                   (gCfg.mqttTriggers   ? 4 : 0) |
                   (gCfg.mqttDiscovery  ? 8 : 0) |
                   ((uint8_t)(setsCount() & 15) << 4));
}
static uint8_t gDiscoverySig = 0;

static void publishDiscovery() {
  gDiscoverySig = discoverySignature();
  if (!gCfg.mqttDiscovery) return;

  const String base = baseTopic();
  const String uid  = String(gCfg.hostname[0] ? gCfg.hostname : "birdbox");
  const String dev  = String("\"device\":{\"identifiers\":[\"") + uid + "\"],"
                      "\"name\":\"Birdbox\",\"manufacturer\":\"leotrax3d\","
                      "\"model\":\"ESP32 + LD2410C\"}";
  const String avail = String("\"availability_topic\":\"") + base + "/status\","
                       "\"payload_available\":\"online\",\"payload_not_available\":\"offline\"";

  String t, p;
  // Zwei getrennte Signale: "jemand ist da" und "etwas bewegt sich". Das
  // erste haelt den Ambient-Modus, das zweite loest die Wiedergabe aus.
  t = "homeassistant/binary_sensor/" + uid + "_presence/config";
  p = String("{\"name\":\"Presence\",\"unique_id\":\"") + uid + "_presence\","
      "\"device_class\":\"occupancy\","
      "\"state_topic\":\"" + base + "/state\","
      "\"value_template\":\"{{ value_json.presence }}\","
      + avail + "," + dev + "}";
  publish(t, p, true);

  t = "homeassistant/binary_sensor/" + uid + "_motion/config";
  p = String("{\"name\":\"Motion\",\"unique_id\":\"") + uid + "_motion\","
      "\"device_class\":\"motion\","
      "\"state_topic\":\"" + base + "/state\","
      "\"value_template\":\"{{ value_json.motion }}\","
      + avail + "," + dev + "}";
  publish(t, p, true);

  // Master-Schalter
  t = "homeassistant/switch/" + uid + "_enabled/config";
  p = String("{\"name\":\"Active\",\"unique_id\":\"") + uid + "_enabled\","
      "\"state_topic\":\"" + base + "/state\","
      "\"value_template\":\"{{ value_json.enabled }}\","
      "\"command_topic\":\"" + base + "/cmd\","
      "\"payload_on\":\"on\",\"payload_off\":\"off\","
      "\"state_on\":\"on\",\"state_off\":\"off\","
      + avail + "," + dev + "}";
  publish(t, p, true);

  // Distanz
  t = "homeassistant/sensor/" + uid + "_distance/config";
  p = String("{\"name\":\"Distance\",\"unique_id\":\"") + uid + "_distance\","
      "\"device_class\":\"distance\",\"unit_of_measurement\":\"cm\","
      "\"state_topic\":\"" + base + "/state\","
      "\"value_template\":\"{{ value_json.distance }}\","
      + avail + "," + dev + "}";
  publish(t, p, true);

  // Zuletzt gespielt
  t = "homeassistant/sensor/" + uid + "_playing/config";
  p = String("{\"name\":\"Now playing\",\"unique_id\":\"") + uid + "_playing\","
      "\"state_topic\":\"" + base + "/state\","
      "\"value_template\":\"{{ value_json.playing }}\","
      + avail + "," + dev + "}";
  publish(t, p, true);

  // Knoepfe zum Ausloesen. Damit laesst sich ein Vogelruf aus jeder
  // Automation heraus abspielen, nicht nur ueber Anwesenheit.
  auto knopf = [&](const char *id, const char *name, const char *nutzlast,
                   const char *extra) {
    String tt = String("homeassistant/button/") + uid + "_" + id + "/config";
    String pp = String("{\"name\":\"") + name + "\",\"unique_id\":\"" + uid + "_" + id + "\","
                + extra +
                "\"command_topic\":\"" + base + "/cmd\","
                "\"payload_press\":\"" + nutzlast + "\","
                + avail + "," + dev + "}";
    publish(tt, pp, true);
  };
  knopf("play", "Play now", "play", "");
  knopf("stopnow", "Stop", "stop", "");

  // Sound-Set als Auswahlliste. Die Wurzel der Karte heisst hier "Root",
  // weil eine leere Zeichenkette in Home Assistant nicht auswaehlbar waere.
  {
    String opts = "\"Root\"";
    for (int i = 0; i < setsCount(); i++) {
      String n = setAt(i);
      if (!n.length()) continue;
      opts += ",\"" + jsonEscape(n) + "\"";
    }
    t = "homeassistant/select/" + uid + "_set/config";
    p = String("{\"name\":\"Sound set\",\"unique_id\":\"") + uid + "_set\","
        "\"options\":[" + opts + "],"
        "\"state_topic\":\"" + base + "/state\","
        "\"value_template\":\"{{ value_json.set }}\","
        "\"command_topic\":\"" + base + "/cmd\","
        "\"command_template\":\"set {{ value }}\","
        + avail + "," + dev + "}";
    publish(t, p, true);
  }

  // ---- Ab hier alles, was aus einem Sensorwert eine Entitaet macht. Die
  // Bausteine sind bei allen gleich, deshalb eine gemeinsame Hilfe. ----
  auto entity = [&](const char *domain, const char *id, const char *name,
                    const char *feld, const String &extra) {
    String tt = String("homeassistant/") + domain + "/" + uid + "_" + id + "/config";
    String pp = String("{\"name\":\"") + name + "\",\"unique_id\":\"" + uid + "_" + id + "\","
                + extra +
                "\"state_topic\":\"" + base + "/state\","
                "\"value_template\":\"{{ value_json." + feld + " }}\","
                + avail + "," + dev + "}";
    publish(tt, pp, true);
  };

  // Klimasensor: anmelden, sobald er eingeschaltet ist. Frueher hing das am
  // ersten gueltigen Messwert - war der beim Verbinden noch nicht da, fehlte
  // die Entitaet in Home Assistant bis zum naechsten Neustart.
  if (gCfg.dhtEnabled) {
    entity("sensor", "temperature", "Temperature", "temperature",
           "\"device_class\":\"temperature\",\"unit_of_measurement\":\"\\u00b0C\","
           "\"suggested_display_precision\":1,");
    entity("sensor", "humidity", "Humidity", "humidity",
           "\"device_class\":\"humidity\",\"unit_of_measurement\":\"%\","
           "\"suggested_display_precision\":0,");
  }

  if (gCfg.mqttDetail) {
    // Bewegung und Ruhe getrennt - damit laesst sich in Automationen
    // unterscheiden, ob jemand durchgeht oder sitzen bleibt.
    entity("binary_sensor", "moving", "Movement", "moving",
           "\"device_class\":\"motion\",");
    entity("binary_sensor", "still", "Still present", "still",
           "\"device_class\":\"occupancy\",");

    entity("sensor", "movdist", "Moving distance", "movDist",
           "\"device_class\":\"distance\",\"unit_of_measurement\":\"cm\",");
    entity("sensor", "stilldist", "Still distance", "stillDist",
           "\"device_class\":\"distance\",\"unit_of_measurement\":\"cm\",");
    entity("sensor", "movenergy", "Moving signal", "movEnergy",
           "\"unit_of_measurement\":\"%\",\"entity_category\":\"diagnostic\",");
    entity("sensor", "stillenergy", "Still signal", "stillEnergy",
           "\"unit_of_measurement\":\"%\",\"entity_category\":\"diagnostic\",");

    entity("sensor", "triggers", "Triggers", "triggers",
           "\"state_class\":\"total_increasing\",\"entity_category\":\"diagnostic\",");
    entity("sensor", "plays", "Played", "plays",
           "\"state_class\":\"total_increasing\",\"entity_category\":\"diagnostic\",");
    entity("sensor", "rssi", "WiFi signal", "rssi",
           "\"device_class\":\"signal_strength\",\"unit_of_measurement\":\"dBm\","
           "\"entity_category\":\"diagnostic\",");
    entity("sensor", "setname", "Sound set", "set", "");

    // Lautstaerke als Regler, nicht nur als Anzeige.
    t = "homeassistant/number/" + uid + "_volume/config";
    p = String("{\"name\":\"Volume\",\"unique_id\":\"") + uid + "_volume\","
        "\"min\":1,\"max\":21,\"step\":1,\"mode\":\"slider\","
        "\"state_topic\":\"" + base + "/state\","
        "\"value_template\":\"{{ value_json.volume }}\","
        "\"command_topic\":\"" + base + "/cmd\","
        "\"command_template\":\"volume {{ value }}\","
        + avail + "," + dev + "}";
    publish(t, p, true);
  }

  if (gCfg.mqttTriggers) {
    // Geraete-Ausloeser: erscheinen in Home Assistant direkt im Menue
    // "Wenn ... passiert", ohne dass man ein Topic abtippen muss.
    auto trigger = [&](const char *typ, const char *subtyp, const char *nutzlast) {
      String tt = String("homeassistant/device_automation/") + uid + "_" + nutzlast + "/config";
      String pp = String("{\"automation_type\":\"trigger\",\"type\":\"") + typ + "\","
                  "\"subtype\":\"" + subtyp + "\","
                  "\"topic\":\"" + base + "/event\","
                  "\"payload\":\"" + nutzlast + "\"," + dev + "}";
      publish(tt, pp, true);
    };
    trigger("motion",        "Radar",      "presence_on");
    trigger("no_motion",     "Radar",      "presence_off");
    trigger("action",        "Playback",   "play_start");
    trigger("action",        "Playback",   "play_end");
    trigger("action",        "Duet",       "duet_reply");
  }
}

// Ereignis fuer die Geraete-Ausloeser. Nicht retained - ein Ereignis von
// vorhin darf beim Neustart von Home Assistant nicht noch einmal feuern.
void mqttPublishEvent(const char *name) {
  if (!gConnected || !gCfg.mqttTriggers) return;
  publish(baseTopic() + "/event", String(name), false);
}

// ==========================================================================
// Kommandos
// ==========================================================================

static void handleCommand(const String &cmd) {
  String c = cmd;
  c.trim();
  c.toLowerCase();

  if (c == "play")  { playerRequestRandom(gCfg.volume); logEvent("MQTT: play"); return; }
  if (c == "stop")  { playerRequestStop();              logEvent("MQTT: stop");     return; }

  if (c == "on" || c == "off") {
    gCfg.enabled = (c == "on");
    settingsSave();
    logEvent("MQTT: box %s", gCfg.enabled ? "enabled" : "disabled");
    mqttPublishState(true);
    return;
  }

  if (c.startsWith("volume")) {
    int v = c.substring(6).toInt();
    if (v >= 1 && v <= 21) {
      gCfg.volume = v;
      settingsSave();
      logEvent("MQTT: volume %d", v);
      mqttPublishState(true);
    }
    return;
  }

  if (c.startsWith("set ")) {
    String name = cmd.substring(4);
    name.trim();
    // "Root" ist der Anzeigename fuer das Wurzelverzeichnis der Karte. Als
    // Ordner gibt es ihn nicht, deshalb hier auf leer zuruecksetzen.
    if (name.equalsIgnoreCase("Root")) name = "";
    if (!name.length() || setExists(name)) {
      strlcpy(gCfg.soundSet, name.c_str(), sizeof(gCfg.soundSet));
      settingsSave();
      soundsScan();
      logEvent("MQTT: set switched to /%s", gCfg.soundSet);
      mqttPublishState(true);
    }
    return;
  }

  logEvent("MQTT: unknown command '%s'", cmd.c_str());
}

// ==========================================================================
// Empfangen
// ==========================================================================

static bool readPacket(uint8_t &type, uint8_t *payload, uint16_t cap, uint16_t &len,
                       uint32_t timeoutMs) {
  uint32_t t0 = millis();
  while (client.available() < 1) {
    if (millis() - t0 > timeoutMs) return false;
    if (!client.connected()) return false;
    delay(2);
  }

  int b = client.read();
  if (b < 0) return false;
  type = (uint8_t)b;

  // Restlaenge dekodieren
  uint32_t mult = 1, rem = 0;
  for (int i = 0; i < 4; i++) {
    while (!client.available()) {
      if (millis() - t0 > timeoutMs) return false;
      if (!client.connected()) return false;
      delay(2);
    }
    int d = client.read();
    if (d < 0) return false;
    rem += (uint32_t)(d & 0x7F) * mult;
    if (!(d & 0x80)) break;
    mult *= 128;
  }

  len = 0;
  while (len < rem) {
    if (millis() - t0 > timeoutMs) return false;
    if (!client.connected()) return false;
    if (!client.available()) { delay(2); continue; }

    int d = client.read();
    if (d < 0) return false;
    if (len < cap) payload[len] = (uint8_t)d;      // Ueberlauf verwerfen
    len++;
  }

  if (len > cap) len = cap;
  return true;
}

static void handleIncoming() {
  while (client.available()) {
    uint8_t  type = 0;
    uint8_t  buf[288];
    uint16_t len = 0;

    if (!readPacket(type, buf, sizeof(buf), len, 800)) return;

    uint8_t kind = type & 0xF0;

    if (kind == 0x30) {                            // PUBLISH
      if (len < 2) continue;
      uint16_t tl = ((uint16_t)buf[0] << 8) | buf[1];
      if (2 + tl > len) continue;

      String topic((const char *)(buf + 2), tl);
      String payload((const char *)(buf + 2 + tl), len - 2 - tl);

      if (topic.endsWith("/cmd")) { handleCommand(payload); continue; }

      // Duett: der Ruf der anderen Box. Die eigene Meldung kommt ueber den
      // Broker zurueck und muss ignoriert werden, sonst schaukeln sich zwei
      // Boxen endlos hoch.
      if (gCfg.duetEnabled && gCfg.duetTopic[0] && topic == String(gCfg.duetTopic)) {
        if (payload != selfId()) {
          gDuetFrom = payload;
          gDuetDue  = millis() + gCfg.duetDelayMs;
          if (!gDuetDue) gDuetDue = 1;           // millis()-Ueberlauf abfangen
        }
      }
    }
    // SUBACK (0x90) und PINGRESP (0xD0) brauchen keine Behandlung.
  }
}

// ==========================================================================
// Oeffentliche Schnittstelle
// ==========================================================================

void mqttBegin() {
  gConnected   = false;
  gLastAttempt = 0;
  snprintf(gStatus, sizeof(gStatus), gCfg.mqttEnabled ? "not connected" : "off");
}

void mqttStop() {
  gDuetSub = "";
  gDuetDue = 0;
  if (gConnected) {
    publish(baseTopic() + "/status", "offline", true);
    client.stop();
  }
  gConnected = false;
  snprintf(gStatus, sizeof(gStatus), "off");
}

bool        mqttConnected()  { return gConnected; }
const char *mqttStatusText() { return gStatus; }

void mqttPublishState(bool force) {
  if (!gConnected) return;

  bool    motion   = gPresenceNow;      // Ausloeser: nur Bewegung
  bool    presence = gOccupiedNow;      // Anwesenheit: bewegt oder still
  bool    enabled  = gCfg.enabled;
  uint8_t vol      = playerVolume();
  String  playing  = playerCurrent();

  if (!force && presence == gLastPresence && motion == gLastMotion && enabled == gLastEnabled &&
      vol == gLastVolume && playing == gLastPlaying) return;

  gLastPresence = presence;
  gLastMotion   = motion;
  gLastEnabled  = enabled;
  gLastVolume   = vol;
  gLastPlaying  = playing;
  gLastState    = millis();

  uint16_t dist = 0;
  if (gCfg.radarUart && gRadar.isConnected()) {
    dist = gRadar.movingDetected() ? gRadar.movingDistance() : gRadar.stationaryDistance();
  }

  String name = playing;
  int slash = name.lastIndexOf('/');
  if (slash >= 0) name = name.substring(slash + 1);
  if (!name.length()) name = "nothing";

  String p = "{";
  p += "\"presence\":\"" + String(presence ? "ON" : "OFF") + "\"";
  p += ",\"motion\":\""  + String(motion   ? "ON" : "OFF") + "\"";
  p += ",\"enabled\":\""  + String(enabled ? "on" : "off") + "\"";
  p += ",\"volume\":"     + String(vol);
  p += ",\"distance\":"   + String(dist);
  p += ",\"playing\":\""  + jsonEscape(name) + "\"";
  p += ",\"set\":\""      + jsonEscape(String(gCfg.soundSet[0] ? gCfg.soundSet : "Root")) + "\"";

  // Nur senden, wenn wirklich ein Messwert vorliegt. Fehlt das Feld, zeigt
  // Home Assistant "unbekannt", statt eine 0 als echte Messung zu speichern.
  if (gCfg.dhtEnabled && gDht.valid()) {
    p += ",\"temperature\":" + String(dhtTempCorrected(), 1);
    p += ",\"humidity\":"    + String(gDht.humidity(), 0);
  }

  if (gCfg.mqttDetail) {
    bool uart = gCfg.radarUart && gRadar.isConnected();
    p += ",\"moving\":\"" + String((uart && gRadar.movingDetected()) ? "ON" : "OFF") + "\"";
    p += ",\"still\":\""  + String((uart && gRadar.stationaryDetected()) ? "ON" : "OFF") + "\"";
    p += ",\"movDist\":"     + String(uart ? gRadar.movingDistance() : 0);
    p += ",\"stillDist\":"   + String(uart ? gRadar.stationaryDistance() : 0);
    p += ",\"movEnergy\":"   + String(uart ? gRadar.movingEnergy() : 0);
    p += ",\"stillEnergy\":" + String(uart ? gRadar.stationaryEnergy() : 0);
    p += ",\"triggers\":"    + String(gStats.triggers);
    p += ",\"plays\":"       + String(gStats.plays);
    p += ",\"rssi\":"        + String(netRssi());
  }
  p += "}";

  publish(baseTopic() + "/state", p, true);
}

void mqttLoop() {
  if (!gCfg.mqttEnabled || !gCfg.mqttHost[0]) {
    if (gConnected) mqttStop();
    return;
  }
  if (!netStaConnected()) {
    if (gConnected) { client.stop(); gConnected = false;
                      snprintf(gStatus, sizeof(gStatus), "no WiFi"); }
    return;
  }

  if (gConnected && !client.connected()) {
    gConnected = false;
    snprintf(gStatus, sizeof(gStatus), "connection lost");
    logEvent("MQTT: connection lost");
  }

  if (!gConnected) {
    if (millis() - gLastAttempt < RECONNECT_MS) return;
    gLastAttempt = millis();

    if (doConnect()) {
      logEvent("MQTT connected to %s:%u", gCfg.mqttHost, gCfg.mqttPort);
      publish(baseTopic() + "/status", "online", true);
      subscribe(baseTopic() + "/cmd");
      gDuetSub = (gCfg.duetEnabled && gCfg.duetTopic[0]) ? String(gCfg.duetTopic) : String();
      if (gDuetSub.length()) subscribe(gDuetSub);
      publishDiscovery();
      mqttPublishState(true);
    } else {
      logEvent("MQTT: %s", gStatus);
    }
    return;
  }

  handleIncoming();

  if (discoverySignature() != gDiscoverySig) {
    publishDiscovery();
    logEvent("MQTT: entities re-announced");
  }

  // Duett-Topic nachziehen, wenn es im Dashboard geaendert wurde. Ohne das
  // wuerde der Schalter erst nach dem naechsten Verbindungsaufbau wirken.
  {
    String want = (gCfg.duetEnabled && gCfg.duetTopic[0]) ? String(gCfg.duetTopic) : String();
    if (want != gDuetSub) {
      if (want.length()) subscribe(want);
      gDuetSub = want;
    }
  }

  // Zustand bei Aenderung, spaetestens alle paar Sekunden
  mqttPublishState(millis() - gLastState > STATE_MS);

  // Keepalive
  if (millis() - gLastPing > (KEEPALIVE_S * 1000UL) / 2) {
    gLastPing = millis();
    uint8_t ping[2] = { 0xC0, 0x00 };
    client.write(ping, 2);
  }
}

// ==========================================================================
// Duett zwischen zwei Boxen
// ==========================================================================
//
// Die ausloesende Box meldet ihren Ruf auf dem gemeinsamen Topic, die andere
// antwortet nach der eingestellten Wartezeit mit einem eigenen Sound. Nur die
// erste Box meldet - eine Antwort loest keine neue Antwort aus.

void mqttPublishDuet() {
  if (!gConnected || !gCfg.duetEnabled || !gCfg.duetTopic[0]) return;
  publish(String(gCfg.duetTopic), selfId(), false);
}

bool mqttDuetDue(String &from) {
  if (!gDuetDue) return false;
  if ((long)(millis() - gDuetDue) < 0) return false;
  gDuetDue = 0;
  from = gDuetFrom;
  return true;
}
