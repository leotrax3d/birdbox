/*
 * player.h - Soundverwaltung, Wiedergabe mit weichem Fade, SD-Zugriffsschutz.
 *
 * Der SD-Zugriff wird zwischen der loop()-Task (Audio-Streaming) und der
 * Webserver-Task (Upload/Loeschen) per Handshake serialisiert: der Webserver
 * meldet Bedarf an, die loop() stoppt die Wiedergabe und gibt frei.
 */
#pragma once

#include <Arduino.h>
#include "config.h"

struct SoundEntry {
  String   path;       // z. B. "/bird1.mp3"
  uint32_t size;
  bool     enabled;
  uint32_t plays;
};

// ---------------- Sound-Sets (Unterordner auf der SD) ----------------
void         setsScan();
int          setsCount();
const String &setAt(int i);
String       activeSetPath();        // "/" oder "/name"
String       seasonFolder();         // Ordnername passend zur Jahreszeit
bool         setExists(const String &name);
bool         setsApplyAuto();        // true = Set wurde gewechselt

// ---------------- Soundliste ----------------
void         soundsScan();
int          soundsCount();
SoundEntry  &soundAt(int i);
int          soundIndexByPath(const String &path);
void         soundsSetEnabled(const String &path, bool enabled);
void         soundsSaveEnabledList();
int          soundsEnabledCount();

// ---------------- Wiedergabe ----------------
void         playerBegin();
void         playerLoop();
// Direkt aus loop() aufrufen.
bool         playerPlay(const String &path, int targetVolume);
bool         playerPlayRandom(int targetVolume);

// Ambient-Modus: laeuft in Dauerschleife weiter, bis playerStop() kommt.
// Ohne gesetzte Datei wird bei jedem Durchlauf neu gewuerfelt.
bool         playerPlayAmbient(int targetVolume);
bool         playerIsAmbient();
void         playerStop(bool fade = true);
void         playerSetTargetVolume(int v);

// Aus der Webserver-Task aufrufen: der Auftrag wird in playerLoop() ausgefuehrt,
// damit nie zwei Tasks gleichzeitig auf die Audio-Bibliothek zugreifen.
void         playerRequestPlay(const String &path, int targetVolume);
void         playerRequestRandom(int targetVolume);
void         playerRequestStop();

// Prueftton fuer den Einrichtungsassistenten - funktioniert auch ohne
// Dateien auf der SD-Karte.
void         playerRequestTone(uint16_t freqHz, uint16_t durationMs, int targetVolume);
bool         playerIsBusy();          // spielt oder faded
const String &playerCurrent();
uint8_t      playerVolume();

// ---------------- SD-Zugriffsschutz ----------------
bool         sdAcquire(uint32_t timeoutMs = 4000);   // aus Webserver-Task
void         sdRelease();
bool         sdIsRequested();
void         sdServeFromLoop();                      // aus loop() aufrufen

// ---------------- Hilfsfunktionen ----------------
String       jsonEscape(const String &s);

// ---------------- Ereignis-Log ----------------
void         logEvent(const char *fmt, ...);
String       logAsJson();
void         logClear();

// Ist die I2S-Ausgabe beim Start hochgekommen?
bool         playerAudioOk();
uint32_t     playerBytesWritten();   // Bytes, die wirklich ins I2S gingen

// ---------------- Pin-Test ----------------
// Legt BCLK, LRC und DIN nacheinander fest auf 3,3 V und 0 V, je 5 s, damit
// sich die Leitungen mit einem Multimeter eindeutig pruefen lassen.
bool         playerPinTestStart();
void         playerPinTestStop();
bool         playerPinTestActive();
const char  *playerPinTestMsg();
uint8_t      playerPinTestStep();
