/*
 * wav_player.h - Schlanker WAV-Abspieler direkt auf I2S.
 *
 * Ersetzt ESP32-audioI2S. Ein MP3-Decoder braucht rund 700 kB Flash, weil die
 * Bibliothek MP3, AAC, FLAC, OPUS, Vorbis und M4A mitbringt - damit passt der
 * Sketch nicht mehr in eine Partition mit OTA-Reserve. WAV ist unkomprimiert,
 * es muss also nur gelesen, skaliert und in den I2S-Puffer geschoben werden.
 *
 * Unterstuetzt:
 *   - PCM 16 Bit und PCM 8 Bit (unsigned), mono und stereo
 *   - beliebige Samplerate (8000 - 48000 Hz sinnvoll)
 *
 * Ausgegeben wird immer 16 Bit stereo: der MAX98357A mischt bei offenem
 * SD-Pin beide Kanaele, so klingt eine Mono-Datei auf jeder Modulvariante
 * gleich laut.
 */
#pragma once

#include <Arduino.h>
#include <FS.h>
#include <ESP_I2S.h>

class WavPlayer {
public:
  bool begin(int bclkPin, int lrcPin, int doutPin);

  // I2S wieder abschalten und die Pins freigeben. Der Pin-Test braucht
  // sie als normale Ausgaenge.
  void end();

  // Datei oeffnen und Wiedergabe starten. false = Header unbrauchbar.
  bool open(fs::FS &fs, const char *path);

  // Sinuston erzeugen - fuer den Einrichtungsassistenten, damit sich Audio
  // auch ohne Dateien auf der SD-Karte pruefen laesst.
  bool playTone(uint16_t freqHz, uint16_t durationMs);

  void stop();

  // Muss regelmaessig aus loop() aufgerufen werden, schiebt Daten nach I2S.
  void loop();

  bool isRunning() const { return _running; }

  // Lautstaerke 0..21 wie in der Bauanleitung; 0 = stumm.
  void    setVolume(uint8_t v);
  uint8_t volume() const { return _volume; }

  uint32_t sampleRate() const { return _rate; }
  uint32_t bytesWritten() const { return _written; }
  uint32_t lastWrite()   const { return _lastWrite; }
  uint8_t  channels()   const { return _channels; }
  uint8_t  bitsPerSample() const { return _bits; }
  uint32_t positionMs() const;
  uint32_t durationMs() const;

  const char *lastError() const { return _err; }

private:
  static const size_t RAW_CHUNK = 512;      // Bytes je SD-Lesevorgang
  static const size_t OUT_BYTES = 2048;     // Platz fuer den ungueltigsten Fall

  I2SClass _i2s;
  File     _file;

  bool     _ready    = false;
  bool     _running  = false;
  const char *_err   = "";

  // Format der laufenden Datei
  uint32_t _rate     = 22050;
  uint8_t  _channels = 1;
  uint8_t  _bits     = 16;
  uint32_t _dataLeft = 0;      // noch zu lesende Bytes im data-Chunk
  uint32_t _dataSize = 0;

  // Ausgabepuffer (16 Bit stereo, verschachtelt)
  uint8_t  _out[OUT_BYTES];

  // Zaehlt, was tatsaechlich im DMA gelandet ist. Der einzige Beweis von
  // aussen, dass wirklich Samples den Chip verlassen - der Zustand des
  // Players allein sagt darueber nichts.
  uint32_t _written  = 0;
  uint32_t _lastWrite = 0;
  size_t   _outLen = 0;        // gefuellte Bytes
  size_t   _outPos = 0;        // davon schon an I2S uebergeben

  int32_t  _gainQ15 = 0;       // Lautstaerke als Festkommafaktor
  uint8_t  _volume  = 0;

  // Tongenerator
  bool     _tone      = false;
  uint32_t _toneLeft  = 0;     // noch zu erzeugende Frames
  uint32_t _toneTotal = 0;
  float    _phase     = 0.0f;
  float    _phaseInc  = 0.0f;

  bool parseHeader();
  bool fillBuffer();           // false = Datei zu Ende
  bool fillFromTone();
  void finish();
};
