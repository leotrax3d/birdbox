#include "dht_sensor.h"
#include "config.h"
#include "player.h"

DhtSensor gDht;

static portMUX_TYPE dhtMux = portMUX_INITIALIZER_UNLOCKED;

void DhtSensor::begin(int pin) {
  _pin = pin;
  if (_pin < 0) return;
  pinMode(_pin, INPUT_PULLUP);
  _lastTry = 0;
  _valid   = false;
  _kind    = UNKNOWN;
  _err     = "not read yet";
}

const char *DhtSensor::kindName() const {
  switch (_kind) {
    case DHT11: return "DHT11";
    case DHT22: return "DHT22";
    default:    return "unknown";
  }
}

// Wartet, bis der Pin den gewuenschten Pegel hat. Liefert die vergangene
// Zeit in Mikrosekunden oder 0 bei Zeitueberschreitung.
static inline uint32_t waitLevel(int pin, int level, uint32_t maxUs) {
  uint32_t t0 = micros();
  while (digitalRead(pin) != level) {
    if (micros() - t0 > maxUs) return 0;
  }
  uint32_t d = micros() - t0;
  return d ? d : 1;
}

bool DhtSensor::readRaw(uint8_t out[5]) {
  // Startsignal: Leitung 20 ms auf Low ziehen. Der DHT11 verlangt 18 ms,
  // der DHT22 kommt mit 1 ms aus - 20 ms passt fuer beide.
  pinMode(_pin, OUTPUT);
  digitalWrite(_pin, LOW);
  delay(20);
  pinMode(_pin, INPUT_PULLUP);
  delayMicroseconds(40);

  uint32_t dur[80];

  // Der zeitkritische Teil: 40 Bit kommen als Pulse von 26-70 us. Nur dieser
  // Block laeuft ohne Unterbrechung, insgesamt rund 5 ms.
  portENTER_CRITICAL(&dhtMux);
  bool ok = true;
  if (!waitLevel(_pin, LOW,  120)) ok = false;    // Sensor zieht Low
  if (ok && !waitLevel(_pin, HIGH, 120)) ok = false;
  if (ok && !waitLevel(_pin, LOW,  120)) ok = false;

  if (ok) {
    for (int i = 0; i < 80; i += 2) {
      dur[i]     = waitLevel(_pin, HIGH, 120);    // 50 us Pause
      dur[i + 1] = waitLevel(_pin, LOW,  160);    // 26 us = 0, 70 us = 1
      if (!dur[i] || !dur[i + 1]) { ok = false; break; }
    }
  }
  portEXIT_CRITICAL(&dhtMux);

  if (!ok) { _err = "no answer from the sensor"; return false; }

  memset(out, 0, 5);
  for (int i = 0; i < 40; i++) {
    // Die Laenge der High-Phase entscheidet: laenger als die vorangehende
    // Low-Phase bedeutet Eins. Das ist unempfindlicher als ein fester
    // Schwellwert und funktioniert bei beiden Bauformen.
    out[i / 8] <<= 1;
    if (dur[2 * i + 1] > dur[2 * i]) out[i / 8] |= 1;
  }

  uint8_t sum = out[0] + out[1] + out[2] + out[3];
  if (sum != out[4]) { _err = "checksum mismatch"; return false; }
  return true;
}

bool DhtSensor::decode(const uint8_t b[5]) {
  // Deutung als DHT22: Zehntelwerte in zwei 16-Bit-Zahlen.
  float h22 = ((uint16_t)b[0] << 8 | b[1]) * 0.1f;
  float t22 = (((uint16_t)(b[2] & 0x7F) << 8) | b[3]) * 0.1f;
  if (b[2] & 0x80) t22 = -t22;

  // Deutung als DHT11: ganze Zahl plus Nachkommastelle im Folgebyte.
  float h11 = b[0] + b[1] * 0.1f;
  float t11 = (b[2] & 0x7F) + (b[3] & 0x0F) * 0.1f;
  if (b[2] & 0x80) t11 = -t11;

  bool plaus22 = (h22 >= 0 && h22 <= 100 && t22 >= -45 && t22 <= 85);
  bool plaus11 = (h11 >= 0 && h11 <= 100 && t11 >= -25 && t11 <= 65);

  // Der DHT11 laesst die Nachkommabytes fast immer auf Null. Steht dort
  // etwas, ist es sicher ein DHT22 - das ist das verlaesslichere Merkmal
  // als die Plausibilitaet allein.
  bool hatNachkomma = (b[1] != 0 || (b[3] & 0x0F) != 0);

  if (plaus22 && (hatNachkomma || !plaus11)) {
    _kind = DHT22; _hum = h22; _temp = t22;
  } else if (plaus11) {
    _kind = DHT11; _hum = h11; _temp = t11;
  } else if (plaus22) {
    _kind = DHT22; _hum = h22; _temp = t22;
  } else {
    _err = "values out of range";
    return false;
  }
  return true;
}

bool DhtSensor::read() {
  if (_pin < 0) { _err = "pin not set"; return false; }
  if (_lastTry && millis() - _lastTry < MIN_INTERVAL_MS) return _valid;
  _lastTry = millis();

  uint8_t b[5];
  // Zwei Versuche: der erste Lesevorgang nach dem Einschalten scheitert oft,
  // und ein verpasster Puls durch die WLAN-Task ist kein echter Fehler.
  for (int versuch = 0; versuch < 2; versuch++) {
    if (readRaw(b) && decode(b)) {
      _valid  = true;
      _lastOk = millis();
      _err    = "";
      return true;
    }
    delay(30);
  }

  _fails++;
  // Ein einzelner Fehlversuch verwirft die letzten Werte nicht - erst wenn
  // eine Minute lang gar nichts mehr kommt, gilt der Sensor als weg.
  if (_lastOk && millis() - _lastOk > 60000UL) _valid = false;
  if (!_lastOk) _valid = false;
  return false;
}

void dhtLoop() {
  if (!gCfg.dhtEnabled) return;

  /* Der Schalter im Dashboard laesst sich jederzeit umlegen, begin() lief
     aber nur beim Start. Wer den Sensor nachtraeglich einschaltete, bekam
     nie einen Messwert - der Pin war schlicht nie gesetzt. Also hier
     nachholen, sobald der Schalter an ist. */
  if (!gDht.ready()) {
    gDht.begin(DHT_PIN);
    logEvent("Climate sensor switched on, GPIO %d", DHT_PIN);
  }

  static uint32_t last = 0;
  uint32_t iv = (uint32_t)gCfg.dhtIntervalSec * 1000UL;
  if (iv < 3000) iv = 3000;
  if (last && millis() - last < iv) return;

  bool warVerbunden = gDht.valid();
  last = millis();
  gDht.read();

  if (gDht.valid() && !warVerbunden)
    logEvent("%s detected: %.1f C, %.0f%% humidity",
             gDht.kindName(), gDht.temperature(), gDht.humidity());
  else if (!gDht.valid() && warVerbunden)
    logEvent("Climate sensor stopped answering (%s)", gDht.lastError());
}

float dhtTempCorrected() {
  return gDht.temperature() + gCfg.dhtTempOffset * 0.1f;
}
