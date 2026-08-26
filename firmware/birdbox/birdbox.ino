/*
 * Birdbox - ESP32 + MAX98357A + microSD + LD2410C
 * ====================================================
 *
 * Bewegungsgesteuerte Vogelstimmen-Box mit vollstaendigem Web-Dashboard.
 *
 * Erster Start:
 *   1. Die Box oeffnet den Hotspot "Birdbox" (Passwort: birdbox123).
 *   2. Handy/Laptop verbinden - das Einrichtungsfenster oeffnet sich von selbst.
 *      Falls nicht: http://192.168.4.1 aufrufen.
 *   3. Unter "WLAN" das Heimnetz eintragen. Danach ist die Box unter ihrer
 *      neuen IP bzw. http://birdbox.local erreichbar.
 *
 * Werksreset: BOOT-Taste beim Einschalten laenger als 3 Sekunden halten.
 *
 * Benoetigte Bibliotheken und Board-Einstellungen: siehe ../../docs/firmware.md
 */

#include <Arduino.h>
#include <SPI.h>
#include <SD.h>
#include <FS.h>
#include <esp_system.h>

#include "config.h"
#include "player.h"
#include "netmgr.h"
#include "web_api.h"
#include "ld2410_driver.h"
#include "mqtt.h"
#include "dht_sensor.h"
#include "ota_update.h"

// ---------------- Laufzeitzustand (auch vom Webserver gelesen) ----------------
unsigned long  gLastPlayEnd     = 0;      // Ende der letzten Wiedergabe
volatile bool  gPresenceNow     = false;
volatile bool  gOccupiedNow    = false;    // bewegt ODER still, traegt Ambient
uint16_t       gLastTriggerDist = 0;

static bool          gSdOk           = false;
static bool          gWasBusy        = false;
static bool          gPrevPresence   = false;
static unsigned long gLastVolUpdate  = 0;
static unsigned long gLastLedToggle  = 0;
static unsigned long gLastSeasonCheck = 0;
static bool          gLedState       = false;

// ==========================================================================
// Hilfsfunktionen
// ==========================================================================

// Grundlautstaerke: aus dem Tagesplan, sonst der eingestellte Wert.
// 0 bedeutet stumm - dann wird gar nicht erst abgespielt.
static int baseVolume() {
  int planned = scheduledVolume();
  return (planned < 0) ? gCfg.volume : planned;
}

// Lautstaerke abhaengig von der Distanz: nah = leise, fern = volle Lautstaerke.
static int volumeForDistance(uint16_t cm) {
  int full = baseVolume();
  if (!gCfg.distanceVolume || cm == 0 || full <= 0) return full;

  uint16_t nearCm = gCfg.distNearCm;
  uint16_t farCm  = gCfg.distFarCm;
  if (farCm <= nearCm) return full;                 // unsinnig konfiguriert

  int lo = gCfg.minVolume, hi = full;
  if (lo > hi) lo = hi;                             // Mindestwert nie ueber dem Maximum

  if (cm <= nearCm) return lo;
  if (cm >= farCm)  return hi;
  return lo + (int)((long)(hi - lo) * (cm - nearCm) / (farCm - nearCm));
}

// Aktuelle Distanz, so gut sie verfuegbar ist.
static uint16_t currentDistance() {
  if (!gCfg.radarUart || !gRadar.isConnected()) return 0;
  if (gRadar.movingDetected() && gRadar.movingDistance())     return gRadar.movingDistance();
  if (gRadar.stationaryDetected() && gRadar.stationaryDistance()) return gRadar.stationaryDistance();
  return gRadar.detectionDistance();
}

// Ausloeser: nur Bewegung. Ein einzelner Vogelruf soll starten, wenn sich
// etwas ruehrt, nicht weil jemand seit einer Minute im Raum sitzt.
static bool readPresence() {
  bool useUart = gCfg.useUartTrigger && gCfg.radarUart && gRadar.isConnected();

  if (useUart) {
    bool mv = gRadar.movingDetected()     && gRadar.movingEnergy()     >= gCfg.minEnergy;
    bool st = gRadar.stationaryDetected() && gRadar.stationaryEnergy() >= gCfg.minEnergy;
    return (gCfg.triggerOnMoving && mv) || (gCfg.triggerOnStationary && st);
  }
  return digitalRead(RADAR_OUT) == HIGH;
}

// Anwesenheit: bewegt ODER still. Traegt den Ambient-Modus, damit der Klang
// nicht abreisst, sobald sich jemand nicht mehr bewegt. Die Trigger-Schalter
// gelten hier absichtlich nicht - "jemand ist im Raum" ist keine Frage der
// Ausloeseart.
static bool readOccupancy() {
  if (!gCfg.useUartTrigger || !gCfg.radarUart || !gRadar.isConnected())
    return digitalRead(RADAR_OUT) == HIGH;
  return (gRadar.movingDetected()     && gRadar.movingEnergy()     >= gCfg.minEnergy) ||
         (gRadar.stationaryDetected() && gRadar.stationaryEnergy() >= gCfg.minEnergy);
}

// ==========================================================================
// Auto-Kalibrierung des Sensors
// ==========================================================================
//
// Der LD2410 misst den leeren Raum aus und setzt danach die Schwellwerte je
// Gate selbst. Das dauert einige Sekunden, waehrend derer niemand im
// Erfassungsbereich sein darf. Der Ablauf laeuft hier in loop(), damit der
// Webserver nicht blockiert - die Oberflaeche pollt nur den Zustand.

uint8_t gCalibState   = 0;      // 0 = aus, 1 = laeuft, 2 = fertig, 3 = Fehler
char    gCalibMsg[96] = "";
uint8_t gCalibLeft    = 0;      // verbleibende Sekunden, grob

static unsigned long gCalibPoll  = 0;
static unsigned long gCalibStart = 0;
static uint8_t       gCalibSecs  = 10;

bool radarCalibBegin(uint8_t seconds) {
  if (gCalibState == 1) return true;                 // laeuft schon
  if (!gCfg.radarUart || !gRadar.isConnected()) {
    gCalibState = 3;
    strlcpy(gCalibMsg, "Sensor not responding", sizeof(gCalibMsg));
    return false;
  }
  if (seconds < 5)  seconds = 5;
  if (seconds > 60) seconds = 60;

  if (!gRadar.startAutoThreshold(seconds)) {
    // Der Sensor hat das Kommando nicht bestaetigt. Haeufigster Grund ist eine
    // Firmware vor V2.04, die es noch nicht kennt - aber nicht der einzige.
    // Statt zu raten wird die gelesene Version mitgeliefert.
    gCalibState = 3;
    if (!gRadar.readFirmwareVersion())
      strlcpy(gRadar.firmware, "unknown", sizeof(gRadar.firmware));
    snprintf(gCalibMsg, sizeof(gCalibMsg),
             "Sensor rejected the command. Firmware %s, needs V2.04 or newer.",
             gRadar.firmware);
    logEvent("Auto-calibration not possible: %s", gCalibMsg);
    return false;
  }

  gCalibSecs  = seconds;
  gCalibLeft  = seconds;
  gCalibStart = millis();
  gCalibPoll  = millis();
  gCalibState = 1;
  strlcpy(gCalibMsg, "Measuring. Leave the area.", sizeof(gCalibMsg));
  logEvent("Auto-calibration started (%u s)", (unsigned)seconds);
  return true;
}

static void radarCalibLoop() {
  if (gCalibState != 1) return;

  unsigned long el = (millis() - gCalibStart) / 1000UL;
  gCalibLeft = (el >= gCalibSecs) ? 0 : (uint8_t)(gCalibSecs - el);

  // Erst nach Ablauf der Messzeit fragen, vorher ist die Antwort ohnehin
  // immer "laeuft" und jede Abfrage stoert den Sensor.
  if (el < gCalibSecs) return;
  if (millis() - gCalibPoll < 1500) return;
  gCalibPoll = millis();

  int st = gRadar.autoThresholdStatus();

  if (st == 2) {
    // Fertig - die neuen Schwellen aus dem Sensor holen und uebernehmen,
    // damit die Regler im Dashboard zeigen, was wirklich eingestellt ist.
    if (gRadar.readConfiguration()) {
      gCfg.maxMovingGate = gRadar.cfgMaxMovingGate;
      gCfg.maxStillGate  = gRadar.cfgMaxStillGate;
      gCfg.holdSeconds   = (uint8_t)min<uint16_t>(gRadar.cfgHoldSeconds, 255);
      for (int i = 0; i < LD2410_GATES; i++) {
        gCfg.moveSens[i]  = gRadar.cfgMoveSens[i];
        gCfg.stillSens[i] = gRadar.cfgStillSens[i];
      }
      settingsSave();
      gCalibState = 2;
      strlcpy(gCalibMsg, "Done. The new values are in the sliders.",
              sizeof(gCalibMsg));
      logEvent("Auto-calibration finished");
    } else {
      gCalibState = 3;
      strlcpy(gCalibMsg, "Measurement done, values could not be read back",
              sizeof(gCalibMsg));
      logEvent("Auto-calibration: values not readable");
    }
    return;
  }

  if (st < 0 || millis() - gCalibStart > (unsigned long)(gCalibSecs + 30) * 1000UL) {
    gCalibState = 3;
    strlcpy(gCalibMsg, "Sensor did not finish the measurement",
            sizeof(gCalibMsg));
    logEvent("Auto-calibration aborted");
  }
}

static void updateLed() {
  if (!gCfg.ledEnabled) { digitalWrite(STATUS_LED, LOW); return; }

  if (playerIsBusy()) {                        // schnelles Blinken beim Abspielen
    if (millis() - gLastLedToggle > 180) {
      gLastLedToggle = millis();
      gLedState = !gLedState;
      digitalWrite(STATUS_LED, gLedState);
    }
  } else if (gOccupiedNow) {                   // dauerhaft an bei Praesenz
    digitalWrite(STATUS_LED, HIGH);
    gLedState = true;
  } else if (netApActive() && !netStaConnected()) {
    if (millis() - gLastLedToggle > 900) {     // langsames Blinken im Hotspot
      gLastLedToggle = millis();
      gLedState = !gLedState;
      digitalWrite(STATUS_LED, gLedState);
    }
  } else {
    digitalWrite(STATUS_LED, LOW);
    gLedState = false;
  }
}

// BOOT-Taste beim Start laenger als 3 s gedrueckt = alles zuruecksetzen.
static void checkFactoryButton() {
  pinMode(RESET_BUTTON, INPUT_PULLUP);
  if (digitalRead(RESET_BUTTON) != LOW) return;

  Serial.println(F("[reset] button detected, hold 3 s for factory reset"));
  unsigned long t0 = millis();
  while (digitalRead(RESET_BUTTON) == LOW) {
    if (millis() - t0 > 3000) {
      Serial.println(F("[reset] factory reset, all settings cleared"));
      for (int i = 0; i < 6; i++) {            // sichtbare Rueckmeldung
        digitalWrite(STATUS_LED, HIGH); delay(90);
        digitalWrite(STATUS_LED, LOW);  delay(90);
      }
      settingsFactoryReset();
      delay(300);
      ESP.restart();
    }
    delay(20);
  }
}

// ==========================================================================
// setup
// ==========================================================================


// ==========================================================================
// SD-Karte einbinden
// ==========================================================================
//
// SD.begin() liefert nur ja oder nein, und das hilft beim Suchen nicht
// weiter. Deshalb hier zwei Ergaenzungen:
//
// 1. Mehrere Taktfrequenzen, absteigend bis ein Megahertz. Steckbruecken auf
//    einem Steckbrett vertragen die vier Megahertz der Voreinstellung
//    haeufig nicht. Tiefer als ein Megahertz waere aber nur scheinbar ein
//    Erfolg: 22 kHz Stereo sind 88 kByte je Sekunde, brutto liefert ein
//    Megahertz rund 125 - darunter stottert die Wiedergabe.
//
// 2. Ein roher CMD0 ueber SPI, wenn alles scheitert. Antwortet die Karte
//    darauf, sind Verkabelung und Spannung in Ordnung und das Problem liegt
//    im Dateisystem. Antwortet sie nicht, ist es die Verkabelung. Genau
//    diese Unterscheidung spart die halbe Fehlersuche.

char gSdMsg[96] = "not tried yet";

// GO_IDLE_STATE. Rueckgabe 0x01 heisst: Karte da und im Leerlauf.
// 0xFF heisst: keine Antwort.
static uint8_t sdProbeCmd0() {
  pinMode(SD_CS, OUTPUT);
  SPI.beginTransaction(SPISettings(400000, MSBFIRST, SPI_MODE0));

  // Mindestens 74 Takte bei hohem CS, damit die Karte aufwacht.
  digitalWrite(SD_CS, HIGH);
  for (int i = 0; i < 10; i++) SPI.transfer(0xFF);

  digitalWrite(SD_CS, LOW);
  static const uint8_t cmd0[6] = {0x40, 0, 0, 0, 0, 0x95};
  for (int i = 0; i < 6; i++) SPI.transfer(cmd0[i]);

  uint8_t r = 0xFF;
  for (int i = 0; i < 16 && r == 0xFF; i++) r = SPI.transfer(0xFF);

  digitalWrite(SD_CS, HIGH);
  SPI.transfer(0xFF);
  SPI.endTransaction();
  return r;
}

bool sdMount() {
  SD.end();
  SPI.begin(SPI_SCK, SPI_MISO, SPI_MOSI);

  // Nicht beliebig langsam: 22 kHz Stereo sind 88 kByte je Sekunde, und ein
  // MHz SPI liefert brutto nur rund 125. Ein Megahertz ist damit die unterste
  // Stufe, bei der die Wiedergabe noch sicher durchlaeuft.
  static const uint32_t takte[] = {4000000, 2000000, 1000000};
  for (int i = 0; i < 3; i++) {
    if (SD.begin(SD_CS, SPI, takte[i])) {
      gSdOk = true;
      snprintf(gSdMsg, sizeof(gSdMsg), "Card mounted, %lu MB, SPI %lu kHz",
               (unsigned long)(SD.cardSize() >> 20),
               (unsigned long)(takte[i] / 1000));
      logEvent("SD card mounted at %lu kHz", (unsigned long)(takte[i] / 1000));
      if (i > 0)
        logEvent("Warning: SD only works below 4 MHz. Shorten the wires, "
                 "high sample rates may stutter");
      soundsScan();
      if (soundsCount() == 0) logEvent("Warning: no audio files on the SD card");
      return true;
    }
  }

  gSdOk = false;
  uint8_t r = sdProbeCmd0();
  if (r == 0x01 || r == 0x00)
    strlcpy(gSdMsg, "Card answers but has no readable filesystem. Format it as FAT32.",
            sizeof(gSdMsg));
  else
    strlcpy(gSdMsg, "Card does not answer. Check CS on GPIO 5, GND, 3V3 and the plugs.",
            sizeof(gSdMsg));
  logEvent("ERROR: %s", gSdMsg);
  return false;
}
void setup() {
  Serial.begin(115200);
  delay(300);
  Serial.println(F("\n\n=== birdbox starting ==="));

  pinMode(STATUS_LED, OUTPUT);
  digitalWrite(STATUS_LED, LOW);
  pinMode(RADAR_OUT, INPUT);

  checkFactoryButton();

  settingsLoad();
  statsLoad();

  randomSeed(esp_random());

  // ---------- SD-Karte ----------
  sdMount();


  // ---------- Audio ----------
  playerBegin();

  // ---------- Radar ----------
  if (gCfg.radarUart) {
    // Werkseinstellung ist 256000 Baud, manche Module kommen mit 115200.
    if (!gRadar.begin(Serial2, 256000, RADAR_RX, RADAR_TX)) {
      logEvent("LD2410C silent at 256000 baud, trying 115200");
      gRadar.begin(Serial2, 115200, RADAR_RX, RADAR_TX);
    }
    if (gRadar.isConnected()) {
      gRadar.readFirmwareVersion();
      logEvent("LD2410C connected (%s)", gRadar.firmware);
    } else {
      logEvent("LD2410C not answering, using the OUT pin only");
    }
  } else {
    logEvent("UART disabled, using the OUT pin only");
  }

  // ---------- Klimasensor ----------
  if (gCfg.dhtEnabled) {
    gDht.begin(DHT_PIN);
    delay(1200);                 // der erste Lesevorgang braucht Vorlauf
    if (gDht.read())
      logEvent("%s on GPIO %d: %.1f C, %.0f%% humidity",
               gDht.kindName(), DHT_PIN, gDht.temperature(), gDht.humidity());
    else
      logEvent("Climate sensor on GPIO %d not answering (%s)", DHT_PIN, gDht.lastError());
  }

  // ---------- Netzwerk & Weboberflaeche ----------
  netBegin();
  webBegin();
  mqttBegin();
  updateBegin();

  logEvent("Ready. Dashboard: http://%s", netIpString().c_str());
  Serial.printf("Dashboard: http://%s or http://%s.local\n",
                netIpString().c_str(), gCfg.hostname);
}

// ==========================================================================
// loop
// ==========================================================================

void loop() {
  // 1) Wartet der Webserver auf die SD-Karte? Dann Wiedergabe abtreten.
  sdServeFromLoop();

  // 2) Sensor einlesen (nicht blockierend)
  if (gCfg.radarUart) gRadar.poll();

  // 3) Audio bedienen - hat Vorrang, damit der Ton nicht stottert
  playerLoop();

  // 4) Netzwerk, Webserver und MQTT
  netLoop();
  webLoop();
  mqttLoop();
  updateLoop();

  // 4c) Klimasensor nachlesen
  dhtLoop();

  // 4b) Einmal pro Stunde pruefen, ob ein anderes Jahreszeit-Set faellig ist
  if (millis() - gLastSeasonCheck > 3600000UL) {
    gLastSeasonCheck = millis();
    setsApplyAuto();
  }

  // 5) Ende der Wiedergabe erkennen und Sperrzeit starten
  bool busy = playerIsBusy();
  if (gWasBusy && !busy) {
    gLastPlayEnd = millis();
    mqttPublishEvent("play_end");
    logEvent("Cooldown running (%lu s)", (unsigned long)(gCfg.cooldownMs / 1000));
  }
  gWasBusy = busy;

  // 6) Praesenz auswerten
  bool presence = readPresence();
  bool occupied = readOccupancy();
  if (presence != gPrevPresence) mqttPublishEvent(presence ? "presence_on" : "presence_off");
  if (presence && !gPrevPresence) {
    gStats.triggers++;
    statsMarkDirty();
    gLastTriggerDist = currentDistance();
  }
  gPrevPresence = presence;
  gPresenceNow  = presence;
  gOccupiedNow  = occupied;

  // 6b) Auto-Kalibrierung weiterfuehren, falls angefordert
  radarCalibLoop();

  // 7) Ausloesen
  if (gCfg.ambientMode) {
    // Ambient-Modus: ein durchgehender Klangteppich, solange jemand da ist.
    // Keine Sperrzeit - die waere hier sinnlos, es soll ja nicht neu
    // ausgeloest, sondern nur gehalten werden.
    bool erlaubt = gCfg.enabled && !isQuietTime() && baseVolume() > 0;

    // Ohne Hoechstdauer endet der Klang nur, wenn niemand mehr da ist - dann
    // braucht es keine Sperrzeit. Mit Hoechstdauer schon, sonst startet er
    // sofort neu, solange die Person noch im Raum steht.
    bool sperre = gCfg.maxPlaySec > 0 && gLastPlayEnd &&
                  millis() - gLastPlayEnd < gCfg.cooldownMs;

    if (occupied && erlaubt && !sperre && !busy && !sdIsRequested() &&
        soundsEnabledCount() > 0) {
      uint16_t d = currentDistance();
      gLastTriggerDist = d;
      int v = gCfg.ambientVolume ? gCfg.ambientVolume : volumeForDistance(d);
      if (playerPlayAmbient(v)) { mqttPublishEvent("play_start"); mqttPublishDuet(); }
    } else if (playerIsAmbient() && (!occupied || !erlaubt)) {
      playerStop(true);                       // blendet aus, statt abzubrechen
    }
  } else if (presence && !busy && !sdIsRequested()) {
    if (!gCfg.enabled) {
      // Master-Schalter aus - nichts tun.
    } else if (isQuietTime()) {
      static unsigned long lastQuietLog = 0;
      if (millis() - lastQuietLog > 60000) {
        lastQuietLog = millis();
        gStats.suppressedQuiet++;
        statsMarkDirty();
        logEvent("Presence detected, but quiet hours active");
      }
    } else if (gLastPlayEnd && millis() - gLastPlayEnd < gCfg.cooldownMs) {
      static unsigned long lastCoolLog = 0;
      if (millis() - lastCoolLog > 30000) {
        lastCoolLog = millis();
        gStats.suppressedCooldown++;
        statsMarkDirty();
      }
    } else if (soundsEnabledCount() > 0 && baseVolume() > 0) {
      uint16_t d = currentDistance();
      gLastTriggerDist = d;
      // Nur der eigene, durch Praesenz ausgeloeste Ruf wird gemeldet. Eine
      // Antwort meldet nichts, sonst rufen sich zwei Boxen endlos zu.
      if (playerPlayRandom(volumeForDistance(d))) { mqttPublishEvent("play_start"); mqttPublishDuet(); }
    }
  }

  // 7b) Duett: auf den Ruf der anderen Box antworten
  String duetFrom;
  if (mqttDuetDue(duetFrom)) {
    if (gCfg.enabled && !gCfg.ambientMode && !isQuietTime() &&
        !playerIsBusy() && !sdIsRequested() &&
        soundsEnabledCount() > 0 && baseVolume() > 0) {
      if (playerPlayRandom(baseVolume())) {
        mqttPublishEvent("duet_reply");
        logEvent("Duet: replying to %s", duetFrom.c_str());
      }
    }
  }

  // 8) Lautstaerke waehrend der Wiedergabe nachfuehren
  bool festeAmbientLautstaerke = gCfg.ambientMode && gCfg.ambientVolume > 0;
  if (busy && gCfg.distanceVolume && !festeAmbientLautstaerke &&
      millis() - gLastVolUpdate > 500) {
    gLastVolUpdate = millis();
    uint16_t d = currentDistance();
    if (d) playerSetTargetVolume(volumeForDistance(d));
  }

  // 9) LED und Statistik
  updateLed();
  statsSaveIfDirty();

  // 10) Alle 30 s eine Zeile auf die serielle Schnittstelle. Kostet nichts und
  //     zeigt bei Problemen sofort, ob die Box noch lebt, ob der Speicher
  //     wegbroeckelt und ob das WLAN noch steht.
  static unsigned long lastHealth = 0;
  if (millis() - lastHealth > 30000) {
    lastHealth = millis();
    Serial.printf("[health] up=%lus heap=%u min=%u wifi=%s ip=%s rssi=%d ap=%d\n",
                  millis() / 1000UL,
                  (unsigned)ESP.getFreeHeap(),
                  (unsigned)ESP.getMinFreeHeap(),
                  netStaConnected() ? "ok" : "weg",
                  netIpString().c_str(),
                  netRssi(),
                  netApActive() ? 1 : 0);
  }
}
