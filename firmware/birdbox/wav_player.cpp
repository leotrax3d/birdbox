#include "wav_player.h"
#include <math.h>

// ==========================================================================
// Start
// ==========================================================================

bool WavPlayer::begin(int bclkPin, int lrcPin, int doutPin) {
  _i2s.setPins((int8_t)bclkPin, (int8_t)lrcPin, (int8_t)doutPin, -1, -1);

  if (!_i2s.begin(I2S_MODE_STD, _rate, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO)) {
    _err   = "I2S liess sich nicht starten";
    _ready = false;
    return false;
  }

  // Kurzer Timeout: write() kehrt mit Teilergebnis zurueck, sobald der
  // DMA-Puffer voll ist. So blockiert die Wiedergabe nie die Hauptschleife.
  _i2s.setTimeout(15);

  _ready = true;
  setVolume(0);
  return true;
}

void WavPlayer::end() {
  stop();
  _i2s.end();
  _ready   = false;
  _written = _lastWrite = 0;
}

// ==========================================================================
// Lautstaerke
// ==========================================================================

void WavPlayer::setVolume(uint8_t v) {
  if (v > 21) v = 21;
  _volume = v;

  // Quadratische Kennlinie - linear geregelt klingt die untere Haelfte
  // des Reglers sonst wirkungslos.
  float g = (v == 0) ? 0.0f : powf((float)v / 21.0f, 2.0f);
  _gainQ15 = (int32_t)(g * 32768.0f);
}

// ==========================================================================
// WAV-Header lesen
// ==========================================================================

static uint16_t rd16(const uint8_t *p) { return (uint16_t)p[0] | ((uint16_t)p[1] << 8); }
static uint32_t rd32(const uint8_t *p) {
  return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

bool WavPlayer::parseHeader() {
  uint8_t hdr[12];
  if (_file.read(hdr, 12) != 12)              { _err = "Datei zu kurz"; return false; }
  if (memcmp(hdr, "RIFF", 4) || memcmp(hdr + 8, "WAVE", 4)) {
    _err = "Keine RIFF/WAVE-Datei";
    return false;
  }

  bool haveFmt = false;

  // Chunks durchgehen, bis der data-Chunk gefunden ist.
  while (_file.available() >= 8) {
    uint8_t ch[8];
    if (_file.read(ch, 8) != 8) break;
    uint32_t sz = rd32(ch + 4);

    if (!memcmp(ch, "fmt ", 4)) {
      uint8_t fmt[16];
      if (sz < 16 || _file.read(fmt, 16) != 16) { _err = "fmt-Chunk unvollstaendig"; return false; }

      uint16_t format = rd16(fmt);
      _channels       = (uint8_t)rd16(fmt + 2);
      _rate           = rd32(fmt + 4);
      _bits           = (uint8_t)rd16(fmt + 14);

      // 1 = PCM, 0xFFFE = WAVE_FORMAT_EXTENSIBLE (in der Praxis auch PCM)
      if (format != 1 && format != 0xFFFE) { _err = "Nur unkomprimiertes PCM"; return false; }
      if (_channels < 1 || _channels > 2)  { _err = "Nur mono oder stereo";    return false; }
      if (_bits != 16 && _bits != 8)       { _err = "Nur 8 oder 16 Bit";       return false; }
      if (_rate < 4000 || _rate > 96000)   { _err = "Samplerate ausserhalb 4-96 kHz"; return false; }

      if (sz > 16) _file.seek(_file.position() + (sz - 16));   // Restfelder ueberspringen
      haveFmt = true;

    } else if (!memcmp(ch, "data", 4)) {
      if (!haveFmt) { _err = "data-Chunk vor fmt-Chunk"; return false; }
      uint32_t avail = _file.size() - _file.position();
      _dataSize = (sz == 0 || sz > avail) ? avail : sz;   // defekte Groessenangabe abfangen
      _dataLeft = _dataSize;
      return _dataLeft > 0;

    } else {
      // Unbekannter Chunk (LIST, fact, ...) - ueberspringen, Chunks sind
      // auf gerade Byteanzahl aufgefuellt.
      uint32_t skip = sz + (sz & 1);
      _file.seek(_file.position() + skip);
    }
  }

  _err = "Kein data-Chunk gefunden";
  return false;
}

// ==========================================================================
// Oeffnen und Beenden
// ==========================================================================

bool WavPlayer::open(fs::FS &fs, const char *path) {
  stop();
  if (!_ready) { _err = "I2S nicht bereit"; return false; }

  _err   = "";
  _file  = fs.open(path, FILE_READ);
  if (!_file) { _err = "Datei nicht lesbar"; return false; }

  _tone = false;
  if (!parseHeader()) { _file.close(); return false; }

  // Ausgabe immer 16 Bit stereo - Samplerate an die Datei anpassen.
  if (!_i2s.configureTX(_rate, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO)) {
    _err = "Samplerate nicht einstellbar";
    _file.close();
    return false;
  }

  _outLen = _outPos = 0;
  _running = true;
  return true;
}

bool WavPlayer::playTone(uint16_t freqHz, uint16_t durationMs) {
  stop();
  if (!_ready) { _err = "I2S nicht bereit"; return false; }
  if (freqHz < 50) freqHz = 50;

  _rate     = 22050;
  _channels = 1;
  _bits     = 16;

  if (!_i2s.configureTX(_rate, I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO)) {
    _err = "Samplerate nicht einstellbar";
    return false;
  }

  _toneTotal = (uint32_t)_rate * durationMs / 1000;
  _toneLeft  = _toneTotal;
  _phase     = 0.0f;
  _phaseInc  = 2.0f * (float)PI * (float)freqHz / (float)_rate;

  // Damit positionMs()/durationMs() auch beim Ton stimmen.
  _dataSize = _toneTotal * 2;
  _dataLeft = _dataSize;

  _tone    = true;
  _outLen  = _outPos = 0;
  _running = true;
  _err     = "";
  return true;
}

void WavPlayer::stop() {
  if (_file) _file.close();
  _running = false;
  _tone    = false;
  _outLen = _outPos = 0;
  _dataLeft = 0;
}

void WavPlayer::finish() {
  if (_file) _file.close();
  _running = false;
  _tone    = false;
  _outLen = _outPos = 0;
}

// ==========================================================================
// Nachschub aus der Datei holen und ins Ausgabeformat wandeln
// ==========================================================================

// Sinuston erzeugen, mit kurzer Ein- und Ausblende gegen das Knacken.
bool WavPlayer::fillFromTone() {
  if (_toneLeft == 0) return false;

  const uint32_t RAMP = _rate / 100;               // 10 ms
  size_t   frames = min<uint32_t>(_toneLeft, OUT_BYTES / 4);
  int16_t *out    = (int16_t *)_out;

  for (size_t i = 0; i < frames; i++) {
    uint32_t done = _toneTotal - _toneLeft + i;
    uint32_t left = _toneLeft - i;

    float env = 1.0f;
    if (RAMP > 0) {
      if (done < RAMP) env = (float)done / (float)RAMP;
      if (left < RAMP) env = min(env, (float)left / (float)RAMP);
    }

    int32_t s = (int32_t)(sinf(_phase) * 12000.0f * env);
    _phase += _phaseInc;
    if (_phase > 2.0f * (float)PI) _phase -= 2.0f * (float)PI;

    s = (s * _gainQ15) >> 15;
    out[i * 2]     = (int16_t)s;
    out[i * 2 + 1] = (int16_t)s;
  }

  _toneLeft -= frames;
  _dataLeft  = _toneLeft * 2;
  _outLen    = frames * 4;
  _outPos    = 0;
  return true;
}

bool WavPlayer::fillBuffer() {
  if (_tone) return fillFromTone();
  if (_dataLeft == 0) return false;

  uint8_t raw[RAW_CHUNK];
  size_t  want = RAW_CHUNK;

  // Immer an Sample-Grenzen lesen, sonst geraet der Stereoversatz durcheinander.
  size_t frameBytes = (size_t)_channels * (_bits / 8);
  want -= (want % frameBytes);
  if ((uint32_t)want > _dataLeft) want = _dataLeft - (_dataLeft % frameBytes);
  if (want == 0) return false;

  int got = _file.read(raw, want);
  if (got <= 0) return false;
  got -= (got % (int)frameBytes);
  if (got == 0) return false;
  _dataLeft -= got;

  int16_t *out    = (int16_t *)_out;
  size_t   frames = (size_t)got / frameBytes;

  for (size_t i = 0; i < frames; i++) {
    int32_t l, r;

    if (_bits == 16) {
      const int16_t *s = (const int16_t *)(raw + i * frameBytes);
      l = s[0];
      r = (_channels == 2) ? s[1] : s[0];
    } else {                                   // 8 Bit ist unsigned, Mittelwert 128
      const uint8_t *s = raw + i * frameBytes;
      l = ((int32_t)s[0] - 128) << 8;
      r = (_channels == 2) ? (((int32_t)s[1] - 128) << 8) : l;
    }

    l = (l * _gainQ15) >> 15;
    r = (r * _gainQ15) >> 15;

    out[i * 2]     = (int16_t)l;
    out[i * 2 + 1] = (int16_t)r;
  }

  _outLen = frames * 4;                        // 2 Kanaele * 2 Byte
  _outPos = 0;
  return true;
}

// ==========================================================================
// Hauptschleife
// ==========================================================================

void WavPlayer::loop() {
  if (!_running) return;

  // Mehrere Bloecke je Durchlauf, aber begrenzt - sonst kommt der Webserver
  // nicht mehr zum Zug.
  for (int iter = 0; iter < 8; iter++) {
    if (_outPos >= _outLen) {
      if (!fillBuffer()) { finish(); return; }  // Datei zu Ende
    }

    size_t todo    = _outLen - _outPos;
    size_t written = _i2s.write((const uint8_t *)(_out + _outPos), todo);
    _written   += written;
    _lastWrite  = (uint32_t)written;
    _outPos += written;

    if (written < todo) break;                 // DMA-Puffer voll, spaeter weiter
  }
}

// ==========================================================================
// Positionsangaben
// ==========================================================================

uint32_t WavPlayer::durationMs() const {
  uint32_t bytesPerSec = _rate * _channels * (_bits / 8);
  if (!bytesPerSec) return 0;
  return (uint32_t)((uint64_t)_dataSize * 1000ULL / bytesPerSec);
}

uint32_t WavPlayer::positionMs() const {
  uint32_t bytesPerSec = _rate * _channels * (_bits / 8);
  if (!bytesPerSec) return 0;
  uint32_t done = _dataSize - _dataLeft;
  return (uint32_t)((uint64_t)done * 1000ULL / bytesPerSec);
}
