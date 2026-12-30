#pragma once

#include <Arduino.h>
#include <ESP_I2S.h>

#include "BoardPower.h"
#include "owned_buffer.h"

struct AudioCaptureStats {
  uint32_t samples = 0;
  uint16_t peak = 0;
  uint32_t meanAbs = 0;
  int16_t minSample = 0;
  int16_t maxSample = 0;
  uint32_t speechMs = 0;

  bool likelySpeech() const {
    return samples > 0 && speechMs >= 300U && !(peak < 180U && meanAbs < 12U);
  }
};

enum class AudioCaptureResult : uint8_t {
  Success,
  Cancelled,
  NoSpeech,
  Error,
};

using AudioCancelCallback = bool (*)(void* context);
using AudioLevelCallback = void (*)(void* context, uint8_t levelPercent,
                                    bool speechDetected);

class Audio {
 public:
  explicit Audio(BoardPower& power) : power_(power) {}

  bool prepareMicrophone(String& error);
  void cancelMicrophone();

  // Records one utterance with local start/end-of-speech detection. The method
  // keeps a short pre-roll so the first word is not lost and exits after the
  // configured silence interval, maximum duration, cancellation, or timeout.
  AudioCaptureResult captureUtterance(OwnedBuffer& wav, String& error,
                                      AudioCancelCallback cancelCallback,
                                      AudioLevelCallback levelCallback,
                                      void* callbackContext, bool strictVoiceActivity = false);

  // Retained for diagnostics and compatibility with older scripts. New voice
  // conversations use captureUtterance().
  bool recordWav(OwnedBuffer& wav, String& error);

  // Plays validated PCM16/24/32 or float32 WAV in small chunks. A touch/button callback can
  // interrupt speech immediately without resetting the device.
  bool playWavInterruptible(uint8_t* wav, size_t size, String& error,
                            AudioCancelCallback cancelCallback,
                            void* callbackContext, bool& interrupted);
  bool playWav(uint8_t* wav, size_t size, String& error);
  bool playTestTone(String& error);
  // Reuse the playback parser to validate cached speech before saving.
  static bool validWav(const uint8_t* wav, size_t size);
  // Compact only oversized cached clips; ordinary playback stays unchanged.
  static bool fitCachedSpeech(OwnedBuffer& wav, size_t maximum, String& error);

  void setVolume(uint8_t percent) { volumePercent_ = percent > 100 ? 100 : percent; }
  uint8_t volume() const { return volumePercent_; }
  const AudioCaptureStats& lastCaptureStats() const { return lastCaptureStats_; }

 private:
  BoardPower& power_;
  I2SClass microphone_;
  bool microphonePrepared_ = false;
  uint32_t baselineMean_ = 16;
  uint32_t baselinePeak_ = 180;
  uint8_t volumePercent_ = 70;
  AudioCaptureStats lastCaptureStats_{};
};
