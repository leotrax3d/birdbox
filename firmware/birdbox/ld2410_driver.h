/*
 * ld2410_driver.h - Schlanker Treiber fuer den HLK-LD2410 / LD2410C.
 *
 * Deckt ab, was das Dashboard braucht:
 *   - laufendes Auslesen von Ziel-Distanz und -Energie (nicht blockierend)
 *   - Engineering-Modus mit Energie pro Gate (Live-Balken im Browser)
 *   - Lesen und Schreiben der Sensorkonfiguration (Gates, Sensitivity, Hold)
 *
 * Protokoll (little endian):
 *   Datenframe:   F4 F3 F2 F1 | len(2) | payload | F8 F7 F6 F5
 *   Kommandoframe FD FC FB FA | len(2) | cmd(2) | value | 04 03 02 01
 */
#pragma once

#include <Arduino.h>
#include "config.h"

class LD2410 {
public:
  // Zielzustand laut Sensor
  enum TargetState : uint8_t {
    NO_TARGET         = 0x00,
    MOVING            = 0x01,
    STATIONARY        = 0x02,
    MOVING_STATIONARY = 0x03,
  };

  bool begin(HardwareSerial &serial, uint32_t baud, int rxPin, int txPin);

  // Muss regelmaessig aus loop() aufgerufen werden.
  void poll();

  // --- Zustand ---
  bool     isConnected() const { return _connected; }
  uint32_t lastFrameAge() const { return millis() - _lastFrame; }

  uint8_t  targetState()      const { return _state; }
  bool     presenceDetected() const { return _state != NO_TARGET; }
  bool     movingDetected()   const { return _state & MOVING; }
  bool     stationaryDetected() const { return _state & STATIONARY; }

  uint16_t movingDistance()     const { return _movDist; }
  uint8_t  movingEnergy()       const { return _movEnergy; }
  uint16_t stationaryDistance() const { return _stillDist; }
  uint8_t  stationaryEnergy()   const { return _stillEnergy; }
  uint16_t detectionDistance()  const { return _detDist; }

  // --- Engineering-Modus ---
  bool engineeringActive() const { return _engineering; }
  bool setEngineeringMode(bool on);
  uint8_t gateMovingEnergy(uint8_t g)     const { return g < LD2410_GATES ? _gateMov[g]   : 0; }
  uint8_t gateStationaryEnergy(uint8_t g) const { return g < LD2410_GATES ? _gateStill[g] : 0; }
  uint8_t lightSensor() const { return _light; }

  // --- Konfiguration ---
  bool readConfiguration();          // fuellt cfg* Felder
  bool setMaxValues(uint8_t maxMovingGate, uint8_t maxStillGate, uint16_t holdSeconds);
  bool setGateSensitivity(uint8_t gate, uint8_t movingSens, uint8_t stillSens);
  // --- Auto-Kalibrierung (Sensor-Firmware ab V2.04) ---
  // Der Sensor misst den leeren Raum aus und setzt danach alle Gate-Schwellen
  // selbst. Waehrend der Messung darf niemand im Erfassungsbereich sein.
  bool startAutoThreshold(uint8_t scanSeconds = 10,
                          uint16_t triggerFactor = 2, uint16_t retentionFactor = 1);
  // -1 = keine Antwort, 0 = nicht gestartet, 1 = laeuft, 2 = fertig
  int  autoThresholdStatus();

  bool requestRestart();
  bool requestFactoryReset();
  bool readFirmwareVersion();

  // Zuletzt gelesene Sensorkonfiguration
  uint8_t  cfgMaxGate      = 8;
  uint8_t  cfgMaxMovingGate = 8;
  uint8_t  cfgMaxStillGate  = 8;
  uint16_t cfgHoldSeconds   = 5;
  uint8_t  cfgMoveSens[LD2410_GATES]  = {0};
  uint8_t  cfgStillSens[LD2410_GATES] = {0};
  char     firmware[24] = "?";

  // Auto-Kalibrierung gibt es erst ab Sensor-Firmware V2.04. Die Version
  // steht nach readFirmwareVersion() als "V2.44.0000001A" in firmware.
  bool     supportsAutoThreshold() const {
    if (firmware[0] != (char)86) return false;          // kein "V" - nie gelesen
    int major = atoi(firmware + 1);
    const char *dot = strchr(firmware + 1, (int)46);
    int minor = dot ? atoi(dot + 1) : 0;
    return major > 2 || (major == 2 && minor >= 4);
  }

private:
  HardwareSerial *_ser = nullptr;
  SemaphoreHandle_t _mtx = nullptr;

  // Parser
  uint8_t  _win[4]   = {0};      // gleitendes Fenster zur Header-Erkennung
  uint8_t  _buf[64];
  uint16_t _len      = 0;
  uint16_t _got      = 0;
  uint8_t  _phase    = 0;        // 0=Header suchen 1=Laenge 2=Payload 3=Tail
  bool     _isAck    = false;
  uint8_t  _tailGot  = 0;

  // Zustand
  volatile bool     _connected   = false;
  volatile uint32_t _lastFrame   = 0;
  volatile uint8_t  _state       = 0;
  volatile uint16_t _movDist     = 0;
  volatile uint8_t  _movEnergy   = 0;
  volatile uint16_t _stillDist   = 0;
  volatile uint8_t  _stillEnergy = 0;
  volatile uint16_t _detDist     = 0;
  volatile bool     _engineering = false;
  uint8_t  _gateMov[LD2410_GATES]   = {0};
  uint8_t  _gateStill[LD2410_GATES] = {0};
  uint8_t  _light = 0;

  // ACK-Ablage
  uint8_t  _ackBuf[48];
  uint16_t _ackLen  = 0;
  uint16_t _ackCmd  = 0;
  volatile bool _ackReady = false;

  void feed(uint8_t b);
  void handleDataFrame();
  void handleAckFrame();

  bool sendCommand(uint16_t cmd, const uint8_t *value, uint16_t valueLen,
                   uint32_t timeoutMs = 400);
  bool waitAck(uint16_t cmd, uint32_t timeoutMs);
  bool enterConfig();
  bool leaveConfig();

  void lock()   { if (_mtx) xSemaphoreTakeRecursive(_mtx, portMAX_DELAY); }
  void unlock() { if (_mtx) xSemaphoreGiveRecursive(_mtx); }
};

extern LD2410 gRadar;
