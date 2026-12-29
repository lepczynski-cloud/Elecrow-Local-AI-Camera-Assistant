#pragma once

#include <Arduino.h>
#include "owned_buffer.h"

// Fixed-size cache of generated game speech. Uses only the existing storage
// partition; no NVS, firmware, camera captures or credentials are written here.
class GameVoiceCache {
 public:
  static constexpr uint8_t kCount = 10;
  static constexpr size_t kMaxClip = 256U * 1024U;
  void select(bool playful, uint64_t key);
  bool persistent() const;
  bool has(uint8_t slot);
  uint8_t count();
  bool load(uint8_t slot, OwnedBuffer& out);
  bool store(uint8_t slot, OwnedBuffer&& wav, String& error);
  void discard(uint8_t slot);
  static const char* line(bool playful, uint8_t slot);
  static uint64_t fingerprint(uint64_t seed, const String& value);
 private:
  bool mount();
  String path(uint8_t slot) const;
  bool readHeader(uint8_t slot, size_t& bytes, uint32_t& digest);
  bool mountAttempted_ = false, mounted_ = false, playful_ = false, selected_ = false;
  uint64_t key_ = 0;
  // RAM fallback only if the existing storage partition is unavailable.
  OwnedBuffer ram_[kCount];
};
