#include "Audio.h"

#include <algorithm>
#include <cstdlib>
#include <cmath>
#include <cstring>

#include <esp_heap_caps.h>

#include "app_config.h"
#include "board_pins.h"

namespace {
constexpr size_t kWavHeaderBytes = 44;
constexpr uint32_t kChunkMs = 20;
constexpr size_t kChunkSamples =
    (app_config::AUDIO_SAMPLE_RATE * kChunkMs) / 1000U;
constexpr size_t kChunkBytes = kChunkSamples * sizeof(int16_t);
constexpr uint8_t kBaselineChunks = 18;
constexpr size_t kPreRollBytes =
    (app_config::AUDIO_SAMPLE_RATE * sizeof(int16_t) *
     app_config::VOICE_PREROLL_MS) /
    1000U;

uint16_t readLe16(const uint8_t* data) {
  return static_cast<uint16_t>(data[0]) |
         (static_cast<uint16_t>(data[1]) << 8U);
}

uint32_t readLe32(const uint8_t* data) {
  return static_cast<uint32_t>(data[0]) |
         (static_cast<uint32_t>(data[1]) << 8U) |
         (static_cast<uint32_t>(data[2]) << 16U) |
         (static_cast<uint32_t>(data[3]) << 24U);
}

void writeLe16(uint8_t* output, const uint16_t value) {
  output[0] = static_cast<uint8_t>(value & 0xFFU);
  output[1] = static_cast<uint8_t>((value >> 8U) & 0xFFU);
}

void writeLe32(uint8_t* output, const uint32_t value) {
  output[0] = static_cast<uint8_t>(value & 0xFFU);
  output[1] = static_cast<uint8_t>((value >> 8U) & 0xFFU);
  output[2] = static_cast<uint8_t>((value >> 16U) & 0xFFU);
  output[3] = static_cast<uint8_t>((value >> 24U) & 0xFFU);
}

void writePcm16WavHeader(uint8_t* output, const uint32_t pcmBytes,
                         const uint32_t sampleRate = app_config::AUDIO_SAMPLE_RATE) {
  std::memcpy(output, "RIFF", 4);
  writeLe32(output + 4, 36U + pcmBytes);
  std::memcpy(output + 8, "WAVEfmt ", 8);
  writeLe32(output + 16, 16);
  writeLe16(output + 20, 1);
  writeLe16(output + 22, 1);
  writeLe32(output + 24, sampleRate);
  writeLe32(output + 28, sampleRate * 2U);
  writeLe16(output + 32, 2);
  writeLe16(output + 34, 16);
  std::memcpy(output + 36, "data", 4);
  writeLe32(output + 40, pcmBytes);
}

struct WavPcmInfo {
  size_t dataOffset = 0;
  size_t dataSize = 0;
  uint16_t channels = 0;
  uint32_t sampleRate = 0;
  uint16_t blockAlign = 0;
  uint16_t bits = 0;
  uint16_t format = 0;
};

// Parse bounded, already downloaded WAV files. LocalAI backends may emit
// PCM16, PCM24, PCM32, IEEE float32 or WAVE_FORMAT_EXTENSIBLE.
bool isSafePcmWav(const uint8_t* wav, const size_t size,
                  WavPcmInfo* info = nullptr) {
  if (!wav || size < kWavHeaderBytes || std::memcmp(wav, "RIFF", 4) ||
      std::memcmp(wav + 8, "WAVE", 4)) return false;
  WavPcmInfo parsed;
  bool formatSeen = false;
  size_t offset = 12;
  while (offset + 8 <= size) {
    const uint32_t declared = readLe32(wav + offset + 4);
    const size_t dataOffset = offset + 8;
    const bool isData = std::memcmp(wav + offset, "data", 4) == 0;
    // Some streaming WAV writers use an unknown-length data sentinel.
    const size_t chunkSize = isData && declared == UINT32_MAX
        ? size - dataOffset : static_cast<size_t>(declared);
    if (chunkSize > size - dataOffset) return false;
    if (std::memcmp(wav + offset, "fmt ", 4) == 0) {
      if (chunkSize < 16 || formatSeen) return false;
      const uint8_t* fmt = wav + dataOffset;
      parsed.format = readLe16(fmt);
      parsed.channels = readLe16(fmt + 2);
      parsed.sampleRate = readLe32(fmt + 4);
      const uint32_t byteRate = readLe32(fmt + 8);
      parsed.blockAlign = readLe16(fmt + 12);
      parsed.bits = readLe16(fmt + 14);
      if (parsed.format == 0xFFFE) {
        static constexpr uint8_t guidTail[] = {0,0,0,0,0x10,0,0x80,0,0,0xAA,0,0x38,0x9B,0x71};
        if (chunkSize < 40 || readLe16(fmt + 16) < 22 ||
            readLe16(fmt + 18) != parsed.bits ||
            std::memcmp(fmt + 26, guidTail, sizeof(guidTail))) return false;
        parsed.format = readLe16(fmt + 24);
      }
      if ((parsed.channels != 1 && parsed.channels != 2) ||
          parsed.sampleRate < 8000 || parsed.sampleRate > 48000 ||
          !((parsed.format == 1 && (parsed.bits == 16 || parsed.bits == 24 || parsed.bits == 32)) ||
            (parsed.format == 3 && parsed.bits == 32)) ||
          parsed.blockAlign != parsed.channels * (parsed.bits / 8U) ||
          byteRate != parsed.sampleRate * parsed.blockAlign) return false;
      formatSeen = true;
    } else if (isData) {
      if (!formatSeen || chunkSize == 0 || chunkSize % parsed.blockAlign) return false;
      parsed.dataOffset = dataOffset;
      parsed.dataSize = chunkSize;
      if (info) *info = parsed;
      return true;
    }
    const size_t paddedSize = chunkSize + (chunkSize & 1U);
    if (paddedSize > size - dataOffset) return false;
    offset = dataOffset + paddedSize;
  }
  return false;
}

int16_t sampleAsPcm16(const uint8_t* sample, const WavPcmInfo& pcm) {
  if (pcm.format == 3) {
    const uint32_t raw = readLe32(sample);
    float value;
    std::memcpy(&value, &raw, sizeof(value));
    if (!std::isfinite(value)) return 0;
    value = std::max(-1.0F, std::min(1.0F, value));
    return static_cast<int16_t>(value * (value < 0 ? 32768.0F : 32767.0F));
  }
  // PCM integer samples are signed little endian; the most significant
  // 16 bits give a safe down-conversion from 24/32-bit PCM.
  return static_cast<int16_t>(readLe16(sample + pcm.bits / 8U - 2U));
}

struct ChunkLevel {
  uint32_t meanAbs = 0;
  uint16_t peak = 0;
};

ChunkLevel analyzeChunk(const uint8_t* bytes, const size_t size) {
  ChunkLevel level;
  if (bytes == nullptr || size < 2) return level;
  const size_t samples = size / 2U;
  uint64_t sum = 0;
  uint32_t peak = 0;
  for (size_t i = 0; i < samples; ++i) {
    const size_t offset = i * 2U;
    const int16_t sample = static_cast<int16_t>(
        static_cast<uint16_t>(bytes[offset]) |
        (static_cast<uint16_t>(bytes[offset + 1]) << 8U));
    const uint32_t absolute = sample < 0
                                  ? static_cast<uint32_t>(-static_cast<int32_t>(sample))
                                  : static_cast<uint32_t>(sample);
    sum += absolute;
    peak = std::max(peak, absolute);
  }
  level.meanAbs = static_cast<uint32_t>(sum / samples);
  level.peak = static_cast<uint16_t>(std::min<uint32_t>(32767U, peak));
  return level;
}

AudioCaptureStats analyzePcm16(const uint8_t* wav, const size_t size,
                               const uint32_t speechMs) {
  AudioCaptureStats stats;
  WavPcmInfo pcm;
  if (!isSafePcmWav(wav, size, &pcm) || pcm.bits != 16 || pcm.format != 1) return stats;

  const uint8_t* data = wav + pcm.dataOffset;
  const size_t sampleCount = pcm.dataSize / 2U;
  if (sampleCount == 0) return stats;

  int16_t minimum = 32767;
  int16_t maximum = -32768;
  uint32_t peak = 0;
  uint64_t sumAbs = 0;
  for (size_t index = 0; index < sampleCount; ++index) {
    const size_t offset = index * 2U;
    const int16_t sample = static_cast<int16_t>(
        static_cast<uint16_t>(data[offset]) |
        (static_cast<uint16_t>(data[offset + 1]) << 8U));
    minimum = std::min(minimum, sample);
    maximum = std::max(maximum, sample);
    const uint32_t absolute = sample < 0
                                  ? static_cast<uint32_t>(-static_cast<int32_t>(sample))
                                  : static_cast<uint32_t>(sample);
    peak = std::max(peak, absolute);
    sumAbs += absolute;
  }

  stats.samples = static_cast<uint32_t>(sampleCount);
  stats.peak = static_cast<uint16_t>(std::min<uint32_t>(32767U, peak));
  stats.meanAbs = static_cast<uint32_t>(sumAbs / sampleCount);
  stats.minSample = minimum;
  stats.maxSample = maximum;
  stats.speechMs = speechMs;
  return stats;
}

bool callbackCancelled(AudioCancelCallback callback, void* context) {
  return callback != nullptr && callback(context);
}
}  // namespace

bool Audio::prepareMicrophone(String& error) {
  cancelMicrophone();
  power_.setSpeakerMuted(true);

  microphone_.setPinsPdmRx(board::MICROPHONE_CLK, board::MICROPHONE_DATA);
  if (!microphone_.begin(I2S_MODE_PDM_RX, app_config::AUDIO_SAMPLE_RATE,
                         I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_MONO)) {
    error = "Cannot start the PDM microphone.";
    return false;
  }

  microphonePrepared_ = true;
  delay(app_config::MICROPHONE_WARMUP_MS);

  // Measure the idle room/microphone level before the UI says "Speak now".
  // captureUtterance() then starts detecting speech immediately and does not
  // discard the first word as a noise-calibration sample.
  uint8_t calibrationChunk[kChunkBytes];
  uint64_t meanSum = 0;
  uint64_t peakSum = 0;
  uint8_t measured = 0;
  for (uint8_t i = 0; i < kBaselineChunks; ++i) {
    const size_t bytesRead = microphone_.readBytes(
        reinterpret_cast<char*>(calibrationChunk), sizeof(calibrationChunk));
    const size_t alignedBytes = bytesRead & ~static_cast<size_t>(1U);
    if (alignedBytes < 2) {
      delay(2);
      continue;
    }
    const ChunkLevel level = analyzeChunk(calibrationChunk, alignedBytes);
    meanSum += level.meanAbs;
    peakSum += level.peak;
    ++measured;
  }
  if (measured > 0) {
    baselineMean_ = std::max<uint32_t>(8U, static_cast<uint32_t>(meanSum / measured));
    baselinePeak_ = std::max<uint32_t>(80U, static_cast<uint32_t>(peakSum / measured));
  } else {
    baselineMean_ = 16;
    baselinePeak_ = 180;
  }

  Serial.printf(
      "[audio] PDM microphone ready after %u ms warm-up, baseline mean=%u peak=%u\n",
      static_cast<unsigned>(app_config::MICROPHONE_WARMUP_MS),
      static_cast<unsigned>(baselineMean_),
      static_cast<unsigned>(baselinePeak_));
  return true;
}

void Audio::cancelMicrophone() {
  if (!microphonePrepared_) return;
  microphone_.end();
  microphonePrepared_ = false;
}

AudioCaptureResult Audio::captureUtterance(
    OwnedBuffer& wav, String& error, AudioCancelCallback cancelCallback,
    AudioLevelCallback levelCallback, void* callbackContext, bool strictVoiceActivity) {
  wav.reset();
  error = "";
  lastCaptureStats_ = AudioCaptureStats{};
  if (!microphonePrepared_ && !prepareMicrophone(error)) {
    return AudioCaptureResult::Error;
  }

  uint8_t* output = static_cast<uint8_t*>(heap_caps_malloc(
      app_config::MAX_WAV_UPLOAD_BYTES, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  if (output == nullptr) {
    output = static_cast<uint8_t*>(std::malloc(app_config::MAX_WAV_UPLOAD_BYTES));
  }
  uint8_t* preRoll = static_cast<uint8_t*>(std::malloc(kPreRollBytes));
  if (output == nullptr || preRoll == nullptr) {
    std::free(output);
    std::free(preRoll);
    cancelMicrophone();
    error = "Not enough memory for voice activity recording.";
    return AudioCaptureResult::Error;
  }

  uint8_t chunk[kChunkBytes];
  size_t outputBytes = 0;
  size_t preRollBytes = 0;
  size_t preRollWrite = 0;
  uint32_t noiseMean = baselineMean_;
  uint32_t noisePeak = baselinePeak_;
  const uint32_t startedAt = millis();
  uint32_t lastAudioAt = startedAt;
  uint32_t speechStartedAt = 0;
  uint32_t lastSpeechAt = 0;
  uint32_t voicedSamples = 0;
  bool speechDetected = false;
  AudioCaptureResult result = AudioCaptureResult::NoSpeech;

  while (true) {
    if (callbackCancelled(cancelCallback, callbackContext)) {
      result = AudioCaptureResult::Cancelled;
      error = "Listening was stopped.";
      break;
    }

    const size_t bytesRead = microphone_.readBytes(
        reinterpret_cast<char*>(chunk), sizeof(chunk));
    if (bytesRead < 2) {
      if (millis() - lastAudioAt >= 2000U) {
        error = "The microphone stopped delivering audio samples.";
        result = AudioCaptureResult::Error;
        break;
      }
      delay(2);
      continue;
    }
    lastAudioAt = millis();
    const size_t alignedBytes = bytesRead & ~static_cast<size_t>(1U);
    const ChunkLevel level = analyzeChunk(chunk, alignedBytes);
    const uint32_t now = millis();

    if (!speechDetected) {
      // Keep the most recent samples in a ring buffer. The data is copied into
      // the final WAV when speech starts, preserving the first consonant.
      size_t sourceOffset = 0;
      while (sourceOffset < alignedBytes) {
        const size_t writable = std::min(
            alignedBytes - sourceOffset, kPreRollBytes - preRollWrite);
        std::memcpy(preRoll + preRollWrite, chunk + sourceOffset, writable);
        preRollWrite = (preRollWrite + writable) % kPreRollBytes;
        preRollBytes = std::min(kPreRollBytes, preRollBytes + writable);
        sourceOffset += writable;
      }

      // Slowly adapt only while the current chunk still resembles the idle
      // baseline. A sudden voice onset must not raise its own threshold.
      const uint32_t provisionalMean = std::max<uint32_t>(90U, noiseMean * 2U + 65U);
      const uint32_t provisionalPeak = std::max<uint32_t>(520U, noisePeak * 2U + 160U);
      if (level.meanAbs < provisionalMean && level.peak < provisionalPeak) {
        noiseMean = (noiseMean * 31U + level.meanAbs) / 32U;
        noisePeak = (noisePeak * 31U + level.peak) / 32U;
      }
    }

    const uint32_t meanThreshold = std::max<uint32_t>(90U, noiseMean * 2U + 65U);
    const uint32_t peakThreshold = std::max<uint32_t>(520U, noisePeak * 2U + 160U);
    const bool loud = level.meanAbs >= meanThreshold || level.peak >= peakThreshold;
    const uint32_t visualBase = std::max<uint32_t>(meanThreshold, 1U);
    const uint8_t visualLevel = static_cast<uint8_t>(std::min<uint32_t>(
        100U, (level.meanAbs * 65U) / visualBase + (loud ? 35U : 0U)));
    if (levelCallback != nullptr) {
      levelCallback(callbackContext, visualLevel, speechDetected || loud);
    }

    if (!speechDetected && loud) {
      speechDetected = true;
      speechStartedAt = now;
      lastSpeechAt = now;

      if (preRollBytes > 0) {
        const size_t oldest = preRollBytes == kPreRollBytes ? preRollWrite : 0;
        const size_t firstPart = std::min(preRollBytes, kPreRollBytes - oldest);
        std::memcpy(output + kWavHeaderBytes, preRoll + oldest, firstPart);
        outputBytes = firstPart;
        if (preRollBytes > firstPart) {
          std::memcpy(output + kWavHeaderBytes + outputBytes, preRoll,
                      preRollBytes - firstPart);
          outputBytes += preRollBytes - firstPart;
        }
      }
      Serial.printf(
          "[audio] speech start mean=%u peak=%u thresholds=%u/%u noise=%u/%u\n",
          static_cast<unsigned>(level.meanAbs),
          static_cast<unsigned>(level.peak),
          static_cast<unsigned>(meanThreshold),
          static_cast<unsigned>(peakThreshold),
          static_cast<unsigned>(noiseMean),
          static_cast<unsigned>(noisePeak));
    }

    if (speechDetected) {
      if (strictVoiceActivity && level.meanAbs >= meanThreshold) voicedSamples += alignedBytes / 2U;
      if (outputBytes + alignedBytes + kWavHeaderBytes >
          app_config::MAX_WAV_UPLOAD_BYTES) {
        error = "The spoken question reached the safe recording limit.";
        result = AudioCaptureResult::Error;
        break;
      }
      std::memcpy(output + kWavHeaderBytes + outputBytes, chunk, alignedBytes);
      outputBytes += alignedBytes;
      if (loud) lastSpeechAt = now;

      const uint32_t speechElapsed = now - speechStartedAt;
      const bool endedBySilence =
          speechElapsed >= app_config::VOICE_MIN_SPEECH_MS &&
          now - lastSpeechAt >= app_config::VOICE_END_SILENCE_MS;
      if (endedBySilence ||
          speechElapsed >= app_config::VOICE_MAX_UTTERANCE_MS) {
        result = AudioCaptureResult::Success;
        break;
      }
    } else if (now - startedAt >= app_config::VOICE_WAIT_FOR_SPEECH_MS) {
      error = "No speech was detected before the listening timeout.";
      result = AudioCaptureResult::NoSpeech;
      break;
    }
  }

  const uint32_t speechMs = speechStartedAt == 0 ? 0 : millis() - speechStartedAt;
  cancelMicrophone();
  std::free(preRoll);

  if (result != AudioCaptureResult::Success || outputBytes < 3200U) {
    std::free(output);
    if (result == AudioCaptureResult::Success) {
      error = "The detected speech was too short.";
      result = AudioCaptureResult::NoSpeech;
    }
    return result;
  }

  if (strictVoiceActivity && voicedSamples < app_config::AUDIO_SAMPLE_RATE * 160U / 1000U) {
    std::free(output);
    error = "No sustained speech detected.";
    Serial.println("[audio] Polish follow-up rejected: insufficient voiced samples");
    return AudioCaptureResult::NoSpeech;
  }
  writePcm16WavHeader(output, static_cast<uint32_t>(outputBytes));
  const size_t wavSize = kWavHeaderBytes + outputBytes;
  lastCaptureStats_ = analyzePcm16(output, wavSize, speechMs);
  if (!lastCaptureStats_.likelySpeech()) {
    std::free(output);
    error = "The recording was too quiet to recognize reliably.";
    return AudioCaptureResult::NoSpeech;
  }

  wav.reset(output, wavSize);
  Serial.printf(
      "[audio] utterance WAV: %u bytes speech=%u ms samples=%u peak=%u mean=%u\n",
      static_cast<unsigned>(wavSize),
      static_cast<unsigned>(lastCaptureStats_.speechMs),
      static_cast<unsigned>(lastCaptureStats_.samples),
      static_cast<unsigned>(lastCaptureStats_.peak),
      static_cast<unsigned>(lastCaptureStats_.meanAbs));
  return AudioCaptureResult::Success;
}

bool Audio::recordWav(OwnedBuffer& wav, String& error) {
  const AudioCaptureResult result =
      captureUtterance(wav, error, nullptr, nullptr, nullptr);
  return result == AudioCaptureResult::Success;
}

bool Audio::playWavInterruptible(uint8_t* wav, const size_t size, String& error,
                                 AudioCancelCallback cancelCallback,
                                 void* callbackContext, bool& interrupted) {
  interrupted = false;
  error = "";
  cancelMicrophone();
  WavPcmInfo pcm;
  if (size > app_config::MAX_WAV_DOWNLOAD_BYTES || !isSafePcmWav(wav, size, &pcm)) {
    error = "Unsupported or incomplete WAV (need PCM16/24/32 or float32).";
    return false;
  }
  if (volumePercent_ == 0) { error = "Speaker volume is zero."; return false; }
  I2SClass speaker;
  speaker.setPins(board::SPEAKER_BCLK, board::SPEAKER_LRCLK, board::SPEAKER_DATA);
  // Always supply both I2S slots, including mono WAVs. This avoids a silent
  // channel if the amplifier is strapped to the other slot.
  if (!speaker.begin(I2S_MODE_STD, pcm.sampleRate,
                     I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO)) {
    error = "Cannot start the I2S speaker.";
    return false;
  }
  Serial.printf("[audio] WAV rate=%u ch=%u bits=%u format=%u bytes=%u volume=%u%%\n",
                static_cast<unsigned>(pcm.sampleRate), static_cast<unsigned>(pcm.channels),
                static_cast<unsigned>(pcm.bits), static_cast<unsigned>(pcm.format),
                static_cast<unsigned>(pcm.dataSize), static_cast<unsigned>(volumePercent_));
  power_.setSpeakerMuted(false);
  delay(35);
  int16_t stereo[512];
  const size_t frames = pcm.dataSize / pcm.blockAlign;
  size_t sent = 0;
  uint32_t peak = 0;
  while (sent < frames) {
    if (callbackCancelled(cancelCallback, callbackContext)) {
      interrupted = true;
      break;
    }
    const size_t count = std::min<size_t>(256, frames - sent);
    for (size_t i = 0; i < count; ++i) {
      const uint8_t* frame = wav + pcm.dataOffset + (sent + i) * pcm.blockAlign;
      const int32_t left = sampleAsPcm16(frame, pcm);
      const int32_t right = pcm.channels == 1 ? left : sampleAsPcm16(frame + pcm.bits / 8U, pcm);
      stereo[i * 2] = static_cast<int16_t>(left * volumePercent_ / 100);
      stereo[i * 2 + 1] = static_cast<int16_t>(right * volumePercent_ / 100);
      peak = std::max(peak, static_cast<uint32_t>(std::max(std::abs(left), std::abs(right))));
    }
    const size_t bytes = count * 2U * sizeof(int16_t);
    if (speaker.write(reinterpret_cast<uint8_t*>(stereo), bytes) != bytes) {
      error = "The I2S speaker could not write a complete audio block.";
      break;
    }
    sent += count;
  }
  // A blocking write queues DMA rather than necessarily finishing playback.
  // Feed silence so the final samples drain before disabling the amplifier.
  if (!interrupted && !error.length()) {
    std::memset(stereo, 0, sizeof(stereo));
    size_t tail = pcm.sampleRate / 5U;
    while (tail) {
      const size_t n = std::min<size_t>(256, tail);
      if (speaker.write(reinterpret_cast<uint8_t*>(stereo), n * 4U) != n * 4U) {
        error = "I2S drain failed.";
        break;
      }
      tail -= n;
    }
    delay(50);
  }
  const int playbackError = speaker.lastError();
  power_.setSpeakerMuted(true);
  speaker.end();
  Serial.printf("[audio] output frames=%u/%u peak=%u interrupted=%d I2S=%d\n",
                static_cast<unsigned>(sent), static_cast<unsigned>(frames),
                static_cast<unsigned>(peak), interrupted, playbackError);
  if (error.length()) return false;
  if (!interrupted && (playbackError != 0 || sent != frames)) {
    error = "WAV playback failed with code " + String(playbackError) + ".";
    return false;
  }
  if (!interrupted && peak == 0) { error = "WAV contains only silence."; return false; }
  return true;
}

bool Audio::playTestTone(String& error) {
  // A quiet, short test tone needs no network and exercises the same output path.
  constexpr size_t frames = app_config::AUDIO_SAMPLE_RATE / 2U;
  OwnedBuffer wav;
  auto* bytes = static_cast<uint8_t*>(heap_caps_malloc(
      kWavHeaderBytes + frames * 2U, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  if (!bytes) bytes = static_cast<uint8_t*>(std::malloc(kWavHeaderBytes + frames * 2U));
  if (!bytes) { error = "Not enough memory for speaker test."; return false; }
  wav.reset(bytes, kWavHeaderBytes + frames * 2U);
  writePcm16WavHeader(bytes, frames * 2U);
  for (size_t i = 0; i < frames; ++i) {
    const float fade = std::min(1.0F, std::min(i / 320.0F, (frames - 1U - i) / 320.0F));
    const int16_t sample = static_cast<int16_t>(9000.0F * fade * sinf(6.2831853F * 660.0F * i / app_config::AUDIO_SAMPLE_RATE));
    writeLe16(bytes + kWavHeaderBytes + i * 2U, static_cast<uint16_t>(sample));
  }
  return playWav(wav.data(), wav.size(), error);
}

bool Audio::validWav(const uint8_t* wav, size_t size) {
  return size <= app_config::MAX_WAV_DOWNLOAD_BYTES && isSafePcmWav(wav, size);
}

bool Audio::fitCachedSpeech(OwnedBuffer& wav, size_t maximum, String& error) {
  WavPcmInfo pcm;
  if (!isSafePcmWav(wav.data(), wav.size(), &pcm) || maximum <= kWavHeaderBytes) {
    error = "Invalid game speech WAV."; return false;
  }
  if (wav.size() <= maximum) return true;
  // Stereo/float/high-rate backends can produce a large WAV even for a short
  // phrase. Preserve time and pitch, using mono PCM16 at up to 24 kHz. Only
  // the game cache is compacted; normal conversational audio is unchanged.
  const size_t frames = pcm.dataSize / pcm.blockAlign;
  uint32_t rate = std::min<uint32_t>(pcm.sampleRate, 24000U);
  size_t count = static_cast<size_t>(static_cast<uint64_t>(frames) * rate / pcm.sampleRate);
  if (count > (maximum-kWavHeaderBytes)/2U && rate > 16000U) {
    rate = 16000U;
    count = static_cast<size_t>(static_cast<uint64_t>(frames) * rate / pcm.sampleRate);
  }
  if (!count || count > (maximum-kWavHeaderBytes)/2U) {
    error = "Game voice clip is too long; try a faster voice."; return false;
  }
  const size_t bytes = kWavHeaderBytes + count*2U;
  auto* output = static_cast<uint8_t*>(heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  if (!output) { error = "Not enough PSRAM to compact game speech."; return false; }
  writePcm16WavHeader(output, static_cast<uint32_t>(count*2U), rate);
  const auto mono = [&](size_t frame) -> int32_t {
    const uint8_t* p = wav.data() + pcm.dataOffset + frame * pcm.blockAlign;
    const int32_t left=sampleAsPcm16(p,pcm);
    return pcm.channels==1 ? left : (left+sampleAsPcm16(p+pcm.bits/8U,pcm))/2;
  };
  for (size_t i=0;i<count;++i) {
    const uint64_t position=static_cast<uint64_t>(i)*pcm.sampleRate;
    const size_t first=static_cast<size_t>(position/rate);
    const size_t next=std::min(first+1U,frames-1U);
    const int32_t frac=static_cast<int32_t>(position%rate);
    const int32_t value=(mono(first)*static_cast<int32_t>(rate-frac)+mono(next)*frac)/static_cast<int32_t>(rate);
    writeLe16(output+kWavHeaderBytes+i*2U, static_cast<uint16_t>(static_cast<int16_t>(value)));
  }
  wav.reset(output,bytes);
  return true;
}

bool Audio::playWav(uint8_t* wav, const size_t size, String& error) {
  bool interrupted = false;
  return playWavInterruptible(wav, size, error, nullptr, nullptr, interrupted);
}
