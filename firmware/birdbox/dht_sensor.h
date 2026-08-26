/*
 * dht_sensor.h - Treiber fuer DHT11 und DHT22 / AM2302 ohne Fremdbibliothek.
 *
 * Beide Sensoren sprechen dasselbe Ein-Draht-Protokoll und liefern 40 Bit:
 *   Byte 0/1 Feuchte, Byte 2/3 Temperatur, Byte 4 Pruefsumme.
 * Unterschiedlich ist nur die Deutung dieser Bytes - der DHT11 liefert ganze
 * Zahlen, der DHT22 Zehntel als 16-Bit-Wert. Welcher angeschlossen ist,
 * erkennt dieser Treiber selbst: er versucht zuerst die DHT22-Deutung und
 * faellt auf DHT11 zurueck, wenn dabei unmoegliche Werte herauskommen.
 *
 * Anschluss (Modul mit drei Pins, Beschriftung variiert):
 *   VCC / +   -> 3V3
 *   DATA / S  -> DHT_PIN
 *   GND / -   -> GND
 * Nackte Sensoren ohne Platine brauchen zusaetzlich 4,7-10 kOhm zwischen
 * DATA und 3V3. Module haben den Widerstand meist schon drauf.
 */
#pragma once

#include <Arduino.h>

class DhtSensor {
public:
  enum Kind : uint8_t { UNKNOWN = 0, DHT11 = 11, DHT22 = 22 };

  void begin(int pin);
  bool ready() const { return _pin >= 0; }

  // Liest hoechstens alle minIntervalMs neu ein; sonst kommt der letzte Wert.
  // Gibt true zurueck, wenn gueltige Werte vorliegen.
  bool read();

  bool    valid()       const { return _valid; }
  float   temperature() const { return _temp; }      // Grad Celsius
  float   humidity()    const { return _hum; }       // Prozent
  Kind    kind()        const { return _kind; }
  const char *kindName() const;
  const char *lastError() const { return _err; }
  uint32_t ageMs()      const { return _lastOk ? (millis() - _lastOk) : 0; }
  uint32_t failures()   const { return _fails; }

private:
  static const uint32_t MIN_INTERVAL_MS = 2500;   // Datenblatt: min. 2 s

  int      _pin    = -1;
  bool     _valid  = false;
  float    _temp   = 0;
  float    _hum    = 0;
  Kind     _kind   = UNKNOWN;
  uint32_t _lastTry = 0;
  uint32_t _lastOk  = 0;
  uint32_t _fails   = 0;
  const char *_err = "noch nicht gelesen";

  bool readRaw(uint8_t out[5]);
  bool decode(const uint8_t b[5]);
};

extern DhtSensor gDht;

// Aus loop() aufrufen: liest im eingestellten Intervall nach.
void dhtLoop();

// Temperatur inklusive der eingestellten Korrektur. Die Box heizt sich durch
// Netzteil und ESP32 leicht auf, deshalb misst der Sensor im Gehaeuse meist
// ein bis drei Grad zu viel.
float dhtTempCorrected();
