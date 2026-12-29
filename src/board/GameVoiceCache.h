#pragma once

#include <Arduino.h>
#include "owned_buffer.h"

// Independent, shuffled reply pools. Keep history across games in RAM and
// between profiles separately. Each group consumes all its variants before
// repeating, including when a new game starts or another outcome intervenes.
enum class GameVoiceCue : uint8_t { Hit, Miss, Trap, Intro, Low, Medium, High };
struct GameVoiceRange { uint8_t start, count; };

class GameVoiceRotation {
 public:
  static constexpr uint8_t kCount = 28;
  static constexpr GameVoiceRange range(GameVoiceCue cue) {
    switch (cue) {
      case GameVoiceCue::Hit:    return {0, 8};
      case GameVoiceCue::Miss:   return {8, 6};
      case GameVoiceCue::Trap:   return {14, 6};
      case GameVoiceCue::Intro:  return {20, 2};
      case GameVoiceCue::Low:    return {22, 2};
      case GameVoiceCue::Medium: return {24, 2};
      case GameVoiceCue::High:   return {26, 2};
    }
    return {0, 8};
  }
  uint8_t next(bool playful, GameVoiceCue cue, uint32_t random) {
    const uint8_t group = static_cast<uint8_t>(cue);
    if (group >= 7) return 0;
    const auto r = range(cue);
    auto& pool = pools_[playful ? 1 : 0][group];
    const uint16_t all = static_cast<uint16_t>((1U << r.count) - 1U);
    if (!pool.remaining) pool.remaining = all;
    uint16_t eligible = pool.remaining;
    if (pool.previous) {
      const uint16_t alternatives = eligible & ~(1U << (pool.previous - 1U));
      if (alternatives) eligible = alternatives;
    }
    uint8_t count = 0;
    for (uint8_t i = 0; i < r.count; ++i) if (eligible & (1U << i)) ++count;
    uint8_t rank = static_cast<uint8_t>(random % count);
    for (uint8_t i = 0; i < r.count; ++i) {
      if (!(eligible & (1U << i))) continue;
      if (rank == 0) {
        pool.remaining &= ~(1U << i);
        pool.previous = i + 1U;
        return r.start + i;
      }
      --rank;
    }
    return r.start;
  }
 private:
  struct Pool { uint16_t remaining = 0; uint8_t previous = 0; };
  Pool pools_[2][7]{};
};

// Fixed-size cache of generated game speech. Uses only the existing storage
// partition; no NVS, firmware, camera captures or credentials are written here.
class GameVoiceCache {
 public:
  static constexpr uint8_t kCount = GameVoiceRotation::kCount;
  // 20 very short reactions and 8 longer intro/summary clips. Both English
  // profiles together fit within a 5.75 MiB payload budget on the existing
  // 0x7F0000-byte SPIFFS partition, leaving room for filesystem overhead.
  static constexpr size_t maxClipForSlot(uint8_t slot) {
    return slot < 20 ? 96U * 1024U : 128U * 1024U;
  }
  static constexpr size_t kProfileBudget = (20U * 96U + 8U * 128U) * 1024U;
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
