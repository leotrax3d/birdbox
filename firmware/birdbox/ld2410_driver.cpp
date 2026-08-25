#include "ld2410_driver.h"

LD2410 gRadar;

static const uint8_t DATA_HDR[4]  = {0xF4, 0xF3, 0xF2, 0xF1};
static const uint8_t DATA_TAIL[4] = {0xF8, 0xF7, 0xF6, 0xF5};
static const uint8_t CMD_HDR[4]   = {0xFD, 0xFC, 0xFB, 0xFA};
static const uint8_t CMD_TAIL[4]  = {0x04, 0x03, 0x02, 0x01};

bool LD2410::begin(HardwareSerial &serial, uint32_t baud, int rxPin, int txPin) {
  _ser = &serial;
  if (!_mtx) _mtx = xSemaphoreCreateRecursiveMutex();
  _ser->begin(baud, SERIAL_8N1, rxPin, txPin);
  _ser->setRxBufferSize(1024);
  delay(100);

  // Kurz warten, ob ueberhaupt Frames hereinkommen.
  uint32_t t0 = millis();
  while (millis() - t0 < 1200) {
    poll();
    if (_connected) break;
    delay(5);
  }
  return _connected;
}

// ------------------------------------------------------------------ Parser

void LD2410::poll() {
  if (!_ser) return;
  lock();
  int guard = 0;
  while (_ser->available() && guard++ < 512) feed((uint8_t)_ser->read());
  if (_connected && millis() - _lastFrame > 3000) _connected = false;
  unlock();
}

void LD2410::feed(uint8_t b) {
  switch (_phase) {
    case 0:  // Header suchen
      _win[0] = _win[1]; _win[1] = _win[2]; _win[2] = _win[3]; _win[3] = b;
      if (memcmp(_win, DATA_HDR, 4) == 0)     { _phase = 1; _isAck = false; _got = 0; }
      else if (memcmp(_win, CMD_HDR, 4) == 0) { _phase = 1; _isAck = true;  _got = 0; }
      break;

    case 1:  // Laenge (2 Byte, little endian)
      _buf[_got++] = b;
      if (_got == 2) {
        _len = (uint16_t)_buf[0] | ((uint16_t)_buf[1] << 8);
        _got = 0;
        if (_len == 0 || _len > sizeof(_buf)) { _phase = 0; memset(_win, 0, 4); }
        else _phase = 2;
      }
      break;

    case 2:  // Nutzdaten
      _buf[_got++] = b;
      if (_got >= _len) { _phase = 3; _tailGot = 0; }
      break;

    case 3: {  // Tail pruefen
      const uint8_t *tail = _isAck ? CMD_TAIL : DATA_TAIL;
      if (b == tail[_tailGot]) {
        if (++_tailGot == 4) {
          if (_isAck) handleAckFrame(); else handleDataFrame();
          _phase = 0; memset(_win, 0, 4);
        }
      } else {
        _phase = 0; memset(_win, 0, 4);
      }
      break;
    }
  }
}

void LD2410::handleDataFrame() {
  // Nutzdaten: type(1) head(0xAA) state(1) movDist(2) movEnergy(1)
  //            stillDist(2) stillEnergy(1) detDist(2) [engineering...] 0x55 check
  if (_len < 13) return;
  uint8_t type = _buf[0];
  if (_buf[1] != 0xAA) return;

  _state       = _buf[2];
  _movDist     = (uint16_t)_buf[3] | ((uint16_t)_buf[4] << 8);
  _movEnergy   = _buf[5];
  _stillDist   = (uint16_t)_buf[6] | ((uint16_t)_buf[7] << 8);
  _stillEnergy = _buf[8];
  _detDist     = (uint16_t)_buf[9] | ((uint16_t)_buf[10] << 8);

  if (type == 0x01) {                 // Engineering-Frame
    _engineering = true;
    // ab Offset 11: maxMovingGate, maxStillGate, movEnergy[0..8], stillEnergy[0..8]
    if (_len >= 11 + 2 + 9 + 9) {
      for (int i = 0; i < LD2410_GATES; i++) _gateMov[i]   = _buf[13 + i];
      for (int i = 0; i < LD2410_GATES; i++) _gateStill[i] = _buf[22 + i];
      if (_len >= 32) _light = _buf[31];
    }
  } else {
    _engineering = false;
  }

  _connected = true;
  _lastFrame = millis();
}

void LD2410::handleAckFrame() {
  if (_len < 2) return;
  _ackCmd = (uint16_t)_buf[0] | ((uint16_t)_buf[1] << 8);
  _ackLen = min<uint16_t>(_len, sizeof(_ackBuf));
  memcpy(_ackBuf, _buf, _ackLen);
  _ackReady  = true;
  _connected = true;
  _lastFrame = millis();
}

// -------------------------------------------------------------- Kommandos

bool LD2410::waitAck(uint16_t cmd, uint32_t timeoutMs) {
  uint32_t t0 = millis();
  while (millis() - t0 < timeoutMs) {
    while (_ser->available()) feed((uint8_t)_ser->read());
    // Der Sensor antwortet mit dem gesendeten Kommando | 0x0100
    if (_ackReady && _ackCmd == (uint16_t)(cmd | 0x0100)) {
      _ackReady = false;
      // Statuswort direkt hinter dem Kommando: 0x0000 = OK
      if (_ackLen >= 4) return (_ackBuf[2] == 0x00 && _ackBuf[3] == 0x00);
      return true;
    }
    delay(1);
  }
  return false;
}

bool LD2410::sendCommand(uint16_t cmd, const uint8_t *value, uint16_t valueLen,
                         uint32_t timeoutMs) {
  if (!_ser) return false;
  lock();

  _ackReady = false;
  uint16_t len = 2 + valueLen;
  _ser->write(CMD_HDR, 4);
  _ser->write((uint8_t)(len & 0xFF));
  _ser->write((uint8_t)(len >> 8));
  _ser->write((uint8_t)(cmd & 0xFF));
  _ser->write((uint8_t)(cmd >> 8));
  if (valueLen) _ser->write(value, valueLen);
  _ser->write(CMD_TAIL, 4);
  _ser->flush();

  bool ok = waitAck(cmd, timeoutMs);
  unlock();
  return ok;
}

bool LD2410::enterConfig() {
  const uint8_t v[2] = {0x01, 0x00};
  return sendCommand(0x00FF, v, 2);
}

bool LD2410::leaveConfig() {
  return sendCommand(0x00FE, nullptr, 0);
}

bool LD2410::readConfiguration() {
  lock();
  bool ok = false;
  if (enterConfig()) {
    if (sendCommand(0x0061, nullptr, 0, 600) && _ackLen >= 28) {
      // ackBuf: cmd(2) status(2) head(0xAA) maxGate maxMov maxStill
      //         moveSens[9] stillSens[9] hold(2)
      const uint8_t *p = _ackBuf + 4;
      if (p[0] == 0xAA) {
        cfgMaxGate       = p[1];
        cfgMaxMovingGate = p[2];
        cfgMaxStillGate  = p[3];
        for (int i = 0; i < LD2410_GATES; i++) cfgMoveSens[i]  = p[4 + i];
        for (int i = 0; i < LD2410_GATES; i++) cfgStillSens[i] = p[13 + i];
        cfgHoldSeconds = (uint16_t)p[22] | ((uint16_t)p[23] << 8);
        ok = true;
      }
    }
    leaveConfig();
  }
  unlock();
  return ok;
}

bool LD2410::setMaxValues(uint8_t maxMovingGate, uint8_t maxStillGate, uint16_t holdSeconds) {
  lock();
  bool ok = false;
  if (enterConfig()) {
    uint8_t v[18] = {0};
    v[0]  = 0x00; v[1]  = 0x00;      // Parameterwort: max. Bewegungs-Gate
    v[2]  = maxMovingGate;
    v[6]  = 0x01; v[7]  = 0x00;      // Parameterwort: max. Ruhe-Gate
    v[8]  = maxStillGate;
    v[12] = 0x02; v[13] = 0x00;      // Parameterwort: Inaktiv-Dauer
    v[14] = (uint8_t)(holdSeconds & 0xFF);
    v[15] = (uint8_t)(holdSeconds >> 8);
    ok = sendCommand(0x0060, v, sizeof(v), 600);
    leaveConfig();
  }
  unlock();
  return ok;
}

bool LD2410::setGateSensitivity(uint8_t gate, uint8_t movingSens, uint8_t stillSens) {
  lock();
  bool ok = false;
  if (enterConfig()) {
    uint8_t v[18] = {0};
    v[0]  = 0x00; v[1]  = 0x00;      // Parameterwort: Gate-Nummer
    v[2]  = gate;
    v[6]  = 0x01; v[7]  = 0x00;      // Parameterwort: Bewegungs-Empfindlichkeit
    v[8]  = movingSens;
    v[12] = 0x02; v[13] = 0x00;      // Parameterwort: Ruhe-Empfindlichkeit
    v[14] = stillSens;
    ok = sendCommand(0x0064, v, sizeof(v), 600);
    leaveConfig();
  }
  unlock();
  return ok;
}

bool LD2410::setEngineeringMode(bool on) {
  lock();
  bool ok = false;
  if (enterConfig()) {
    ok = sendCommand(on ? 0x0062 : 0x0063, nullptr, 0, 600);
    leaveConfig();
  }
  if (ok) _engineering = on;
  unlock();
  return ok;
}

// Kommando 0x000B startet die Hintergrundmessung. Der Sensor beobachtet den
// leeren Raum und leitet daraus die Schwellwerte je Gate ab. Die Parameter
// sind Sicherheitsfaktoren auf das gemessene Grundrauschen: Ausloesefaktor
// fuer Bewegung, Haltefaktor fuer Ruhe. Werksvorgabe ist 2 und 1.
bool LD2410::startAutoThreshold(uint8_t scanSeconds,
                                uint16_t triggerFactor, uint16_t retentionFactor) {
  if (scanSeconds < 1)   scanSeconds = 1;
  if (scanSeconds > 120) scanSeconds = 120;

  lock();
  bool ok = false;
  if (enterConfig()) {
    uint8_t v[6];
    v[0] = (uint8_t)(triggerFactor   & 0xFF); v[1] = (uint8_t)(triggerFactor   >> 8);
    v[2] = (uint8_t)(retentionFactor & 0xFF); v[3] = (uint8_t)(retentionFactor >> 8);
    v[4] = scanSeconds;                       v[5] = 0x00;
    ok = sendCommand(0x000B, v, sizeof(v), 600);
    leaveConfig();
  }
  unlock();
  return ok;
}

// Kommando 0x001B fragt den Fortschritt ab. Der Sensor bleibt waehrend der
// Messung ansprechbar, deshalb wird von aussen zyklisch gepollt.
int LD2410::autoThresholdStatus() {
  lock();
  int st = -1;
  if (enterConfig()) {
    if (sendCommand(0x001B, nullptr, 0, 600) && _ackLen >= 6) {
      // ackBuf: cmd(2) status(2) zustand(2)
      st = (int)_ackBuf[4];
    }
    leaveConfig();
  }
  unlock();
  return st;
}

bool LD2410::requestRestart() {
  lock();
  bool ok = false;
  if (enterConfig()) {
    ok = sendCommand(0x00A3, nullptr, 0, 600);
    // Nach dem Neustart meldet sich der Sensor von selbst wieder.
  }
  unlock();
  return ok;
}

bool LD2410::requestFactoryReset() {
  lock();
  bool ok = false;
  if (enterConfig()) {
    ok = sendCommand(0x00A2, nullptr, 0, 800);
    leaveConfig();
  }
  unlock();
  return ok;
}

bool LD2410::readFirmwareVersion() {
  lock();
  bool ok = false;
  if (enterConfig()) {
    if (sendCommand(0x00A0, nullptr, 0, 600) && _ackLen >= 12) {
      // ackBuf: cmd(2) status(2) typ(2) minor major build(4)
      uint8_t vMinor = _ackBuf[6];
      uint8_t vMajor = _ackBuf[7];
      uint32_t build = (uint32_t)_ackBuf[8]        | ((uint32_t)_ackBuf[9]  << 8) |
                       ((uint32_t)_ackBuf[10] << 16) | ((uint32_t)_ackBuf[11] << 24);
      snprintf(firmware, sizeof(firmware), "V%u.%02u.%08lX",
               (unsigned)vMajor, (unsigned)vMinor, (unsigned long)build);
      ok = true;
    }
    leaveConfig();
  }
  unlock();
  return ok;
}
