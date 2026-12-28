#include "Audio.h"

#include <algorithm>
#include <cstdlib>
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

void writePcm16WavHeader(uint8_t* output, const uint32_t pcmBytes) {
  std::memcpy(output, "RIFF", 4);
  writeLe32(output + 4, 36U + pcmBytes);
  std::memcpy(output + 8, "WAVEfmt ", 8);
  writeLe32(output + 16, 16);
  writeLe16(output + 20, 1);
  writeLe16(output + 22, 1);
  writeLe32(output + 24, app_config::AUDIO_SAMPLE_RATE);
  writeLe32(output + 28, app_config::AUDIO_SAMPLE_RATE * 2U);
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
};

bool isSafePcmWav(const uint8_t* wav, const size_t size,
                  WavPcmInfo* info = nullptr) {
  if (wav == nullptr || size < kWavHeaderBytes) return false;
  if (std::memcmp(wav, "RIFF", 4) != 0 ||
      std::memcmp(wav + 8, "WAVE", 4) != 0) {
    return false;
  }

  size_t offset = 12;
  uint16_t channels = 0;
  uint32_t sampleRate = 0;
  uint16_t blockAlign = 0;
  bool formatSeen = false;
  while (offset + 8 <= size) {
    const uint32_t chunkSize = readLe32(wav + offset + 4);
    const size_t dataOffset = offset + 8;
    if (chunkSize > size - dataOffset) return false;

    if (std::memcmp(wav + offset, "fmt ", 4) == 0) {
      if (chunkSize < 16 || readLe16(wav + dataOffset) != 1) return false;
      channels = readLe16(wav + dataOffset + 2);
      sampleRate = readLe32(wav + dataOffset + 4);
      const uint32_t byteRate = readLe32(wav + dataOffset + 8);
      blockAlign = readLe16(wav + dataOffset + 12);
      const uint16_t bitsPerSample = readLe16(wav + dataOffset + 14);
      if ((channels != 1 && channels != 2) || sampleRate < 8000 ||
          sampleRate > 48000 || bitsPerSample != 16 ||
          blockAlign != channels * 2U || byteRate != sampleRate * blockAlign) {
        return false;
      }
      formatSeen = true;
    } else if (std::memcmp(wav + offset, "data", 4) == 0) {
      if (!formatSeen || chunkSize == 0 || (chunkSize % blockAlign) != 0) {
        return false;
      }
      if (info != nullptr) {
        info->dataOffset = dataOffset;
        info->dataSize = chunkSize;
        info->channels = channels;
        info->sampleRate = sampleRate;
        info->blockAlign = blockAlign;
      }
      return true;
    }

    const size_t paddedSize = static_cast<size_t>(chunkSize) +
                              static_cast<size_t>(chunkSize & 1U);
    if (paddedSize > size - dataOffset) return false;
    offset = dataOffset + paddedSize;
  }
  return false;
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
  if (!isSafePcmWav(wav, size, &pcm)) return stats;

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
    AudioLevelCallback levelCallback, void* callbackContext) {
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
  WavPcmInfo pcm;
  if (size > app_config::MAX_WAV_DOWNLOAD_BYTES ||
      !isSafePcmWav(wav, size, &pcm)) {
    error = "The output WAV file is invalid.";
    return false;
  }

  if (volumePercent_ < 100) {
    for (size_t offset = pcm.dataOffset;
         offset + 1 < pcm.dataOffset + pcm.dataSize; offset += 2) {
      const int16_t sample = static_cast<int16_t>(
          static_cast<uint16_t>(wav[offset]) |
          (static_cast<uint16_t>(wav[offset + 1]) << 8U));
      const int32_t scaled =
          (static_cast<int32_t>(sample) * static_cast<int32_t>(volumePercent_)) /
          100;
      const int16_t output = static_cast<int16_t>(scaled);
      wav[offset] = static_cast<uint8_t>(output & 0xFF);
      wav[offset + 1] = static_cast<uint8_t>(
          (static_cast<uint16_t>(output) >> 8U) & 0xFFU);
    }
  }

  I2SClass speaker;
  speaker.setPins(board::SPEAKER_BCLK, board::SPEAKER_LRCLK,
                  board::SPEAKER_DATA);
  const auto slotMode =
      pcm.channels == 1 ? I2S_SLOT_MODE_MONO : I2S_SLOT_MODE_STEREO;
  if (!speaker.begin(I2S_MODE_STD, pcm.sampleRate,
                     I2S_DATA_BIT_WIDTH_16BIT, slotMode)) {
    error = "Cannot start the I2S speaker.";
    return false;
  }

  Serial.printf(
      "[audio] playing PCM WAV: rate=%u channels=%u bytes=%u volume=%u%%\n",
      static_cast<unsigned>(pcm.sampleRate),
      static_cast<unsigned>(pcm.channels),
      static_cast<unsigned>(pcm.dataSize),
      static_cast<unsigned>(volumePercent_));
  power_.setSpeakerMuted(false);
  delay(18);

  size_t offset = pcm.dataOffset;
  const size_t end = pcm.dataOffset + pcm.dataSize;
  while (offset < end) {
    if (callbackCancelled(cancelCallback, callbackContext)) {
      interrupted = true;
      Serial.println("[audio] playback interrupted by the user");
      break;
    }
    size_t chunk = std::min<size_t>(1024, end - offset);
    chunk -= chunk % pcm.blockAlign;
    if (chunk == 0) break;
    const size_t written = speaker.write(wav + offset, chunk);
    if (written == 0) {
      error = "The I2S speaker stopped accepting audio data.";
      break;
    }
    offset += written;
  }

  const int playbackError = speaker.lastError();
  delay(20);
  power_.setSpeakerMuted(true);
  speaker.end();
  if (error.length() > 0) return false;
  if (!interrupted && (playbackError != 0 || offset < end)) {
    error = "WAV playback failed with code " + String(playbackError) + ".";
    return false;
  }
  return true;
}

bool Audio::playWav(uint8_t* wav, const size_t size, String& error) {
  bool interrupted = false;
  return playWavInterruptible(wav, size, error, nullptr, nullptr, interrupted);
}
