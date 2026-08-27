/*
 * config.h - Pinbelegung, Konstanten und die persistente Settings-Struktur.
 *
 * Die Pins entsprechen 1:1 der Bauanleitung (Abschnitt 5).
 */
#pragma once

#include <Arduino.h>

// ---------- Pins: I2S / MAX98357A ----------
#define I2S_DOUT      22
#define I2S_BCLK      26
#define I2S_LRC       25

// ---------- Pins: microSD (SPI) ----------
#define SD_CS          5
#define SPI_MOSI      23
#define SPI_MISO      19
#define SPI_SCK       18

// ---------- Pins: LD2410C ----------
#define RADAR_OUT     27      // Praesenz-Signal, 3,3 V
#define RADAR_RX      16      // ESP32 empfaengt <- Sensor TX
#define RADAR_TX      17      // ESP32 sendet    -> Sensor RX

// ---------- Pins: Klimasensor DHT11 / DHT22 ----------
// Ein-Draht-Datenleitung. GPIO 4 ist frei, beim Booten unkritisch und liegt
// auf dem DevKit gut erreichbar neben GND.
#define DHT_PIN        4

// ---------- Onboard-LED ----------
#define STATUS_LED     2

// ---------- Taster fuer Werksreset ----------
// BOOT-Taste des DevKit. Beim Start >3 s gedrueckt = Einstellungen loeschen.
#define RESET_BUTTON   0

// ---------- Grenzen ----------
#define MAX_SOUNDS          64      // maximal verwaltete Dateien je Set
#define MAX_SETS            12      // Unterordner auf der SD-Karte
#define SCHEDULE_SLOTS       4      // Zeitfenster im Tagesplan
#define LD2410_GATES         9      // Gate 0..8
#define LOG_LINES           40      // Ringpuffer fuer das Ereignis-Log
// Firmware-Version. Wird beim Auto-Update mit dem GitHub-Release verglichen.
#define FW_VERSION_STR   "1.5.10"

#define SETTINGS_MAGIC   0x5A57424Bu  // "ZWBK"
#define SETTINGS_VERSION     7

// ---------- Persistente Einstellungen ----------
// Wird als ein einziger Blob in NVS abgelegt. Feste Feldgroessen, damit
// sizeof() stabil bleibt; Versionswechsel setzt auf Defaults zurueck.
struct Settings {
  uint32_t magic;
  uint16_t version;

  // --- Netzwerk ---
  char     wifiSsid[33];
  char     wifiPass[65];
  char     apSsid[33];
  char     apPass[65];        // leer = offener Hotspot
  char     hostname[25];      // ergibt http://<hostname>.local

  // --- Wiedergabe ---
  uint8_t  volume;            // 0..21, Grundlautstaerke
  uint16_t fadeInMs;
  uint16_t fadeOutMs;
  uint32_t cooldownMs;        // Sperrzeit nach dem Abspielen
  bool     shuffleNoRepeat;   // gleiche Datei nicht zweimal hintereinander
  bool     enabled;           // Master-Schalter

  // --- Sound-Sets ---
  char     soundSet[25];      // Unterordner ohne Schraegstriche, leer = Wurzel
  bool     autoSeason;        // Set automatisch nach Jahreszeit waehlen

  // --- Ausloesung ---
  bool     triggerOnMoving;
  bool     triggerOnStationary;
  uint8_t  minEnergy;         // Mindest-Energie, sonst ignorieren (0..100)
  bool     useUartTrigger;    // true = UART-Daten, false = OUT-Pin

  // --- Distanzabhaengige Lautstaerke ---
  bool     distanceVolume;
  uint16_t distNearCm;        // <= nah  -> minVolume
  uint16_t distFarCm;         // >= fern -> volle Lautstaerke
  uint8_t  minVolume;

  // --- Sensor (LD2410C) ---
  bool     radarUart;         // UART ueberhaupt benutzen
  uint8_t  maxMovingGate;     // 2..8
  uint8_t  maxStillGate;      // 2..8
  uint8_t  holdSeconds;       // Inaktiv-Dauer
  uint8_t  moveSens[LD2410_GATES];
  uint8_t  stillSens[LD2410_GATES];

  // --- Tagesplan ---
  // Bis zu vier Fenster. Es gilt jeweils das Fenster, dessen Startzeit zuletzt
  // erreicht wurde (wie bei einer Heizungssteuerung). Lautstaerke 0 = stumm.
  bool     scheduleEnabled;
  bool     slotUsed[SCHEDULE_SLOTS];
  uint16_t slotStart[SCHEDULE_SLOTS];   // Minuten seit Mitternacht
  uint8_t  slotVolume[SCHEDULE_SLOTS];  // 0..21

  char     tz[40];            // POSIX-TZ-String
  char     ntpServer[40];

  // --- MQTT / Home Assistant ---
  bool     mqttEnabled;
  char     mqttHost[40];
  uint16_t mqttPort;
  char     mqttUser[25];
  char     mqttPass[33];
  char     mqttTopic[25];     // Basis-Topic, z. B. "birdbox"
  bool     mqttDiscovery;     // Home-Assistant-Autodiscovery senden

  // --- Sonstiges ---
  bool     ledEnabled;
  bool     setupDone;         // Einrichtungsassistent schon durchlaufen?
  char     webUser[25];       // leer = kein Login
  char     webPass[33];

  uint8_t  reserved[16];

  // --- Ab Version 5 angehaengt ------------------------------------------
  // Neue Felder kommen ans Ende. Dann ist ein aelterer NVS-Blob ein exaktes
  // Prefix der neuen Struktur und settingsLoad() kann ihn uebernehmen,
  // statt alles - inklusive WLAN-Zugang - auf Defaults zurueckzusetzen.

  // --- Ambient-Modus ---
  bool     ambientMode;        // Dauerklang statt einzelnem Ruf
  char     ambientFile[41];    // feste Datei; leer = jede Runde neu wuerfeln
  uint8_t  ambientVolume;      // 0 = Grundlautstaerke uebernehmen

  // --- Duett zwischen zwei Boxen ---
  bool     duetEnabled;        // auf die andere Box antworten
  uint16_t duetDelayMs;        // Wartezeit vor der Antwort
  char     duetTopic[33];      // gemeinsames Topic beider Boxen

  uint8_t  reserved2[16];

  // --- Ab Version 6 angehaengt ---
  // Hoechstdauer einer Wiedergabe in Sekunden, 0 = Datei zu Ende spielen.
  // Im Ambient-Modus gilt sie fuer den ganzen Durchlauf, nicht je Datei.
  uint16_t maxPlaySec;

  // --- Auto-Update ueber GitHub Releases ---
  bool     autoUpdateCheck;    // von sich aus nachsehen
  bool     autoUpdateInstall;  // gefundene Version auch einspielen
  uint8_t  updateCheckHours;   // Abstand zwischen zwei Abfragen
  char     updateRepo[41];     // "benutzer/repo"

  // --- Ab Version 7 angehaengt ---
  // Klimasensor (DHT11 / DHT22). Die Bauform erkennt der Treiber selbst.
  bool     dhtEnabled;
  uint8_t  dhtIntervalSec;      // Leseabstand, mindestens 3
  int8_t   dhtTempOffset;      // Korrektur in Zehntelgrad, falls die Box heizt

  // Was zusaetzlich per MQTT nach aussen geht
  bool     mqttDetail;         // Distanzen, Energien, Gates als Entitaeten
  bool     mqttTriggers;       // Ereignisse als HA-Ausloeser anmelden
};

// --- Statistik (eigener NVS-Blob, wird seltener geschrieben) ---
struct Stats {
  uint32_t magic;
  uint32_t triggers;          // Anzahl erkannter Praesenzen
  uint32_t plays;             // Anzahl abgespielter Sounds
  uint32_t suppressedQuiet;   // wegen Tagesplan unterdrueckt
  uint32_t suppressedCooldown;
  uint32_t boots;
  uint32_t playSeconds;
};

void   settingsLoad();
void   settingsSave();
void   settingsDefaults(Settings &s);
void   settingsFactoryReset();

// Ein einzelnes Feld setzen. Wird sowohl von der Web-API als auch beim
// Zurueckspielen einer Sicherung benutzt, damit die Pruefungen nur einmal
// beschrieben sind. Gibt false zurueck, wenn der Schluessel unbekannt ist.
bool   configApplyKV(const String &key, const String &val);

// Sicherung: Konfiguration als "schluessel=wert"-Zeilen und zurueck.
String settingsExport();
int    settingsImport(const String &text);   // Anzahl uebernommener Zeilen

void   statsLoad();
void   statsSaveIfDirty(bool force = false);
void   statsMarkDirty();
void   statsReset();

extern Settings gCfg;
extern Stats    gStats;
