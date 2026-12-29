#pragma once

#include <cstdint>

// Pure timing/score state, independent of networking, screen and speaker.
// A round is scored exactly once; timing starts only after rendering the target.
class QuickTouchGame {
 public:
  static constexpr uint8_t kRounds = 8;
  enum class Phase : uint8_t { Idle, Ready, Target, Feedback, Complete };
  void begin(uint32_t now) {
    phase = Phase::Ready; round = score = 0; target = trap = 255;
    deadline = now + 650U;
  }
  void reset() { phase = Phase::Idle; round = score = 0; target = trap = 255; deadline = 0; }
  bool active() const { return phase == Phase::Ready || phase == Phase::Target || phase == Phase::Feedback; }
  bool due(uint32_t now) const { return static_cast<int32_t>(now - deadline) >= 0; }
  bool nextRound(uint32_t randomTarget, uint32_t randomTrap) {
    if (phase != Phase::Ready && phase != Phase::Feedback) return false;
    if (round >= kRounds) { phase = Phase::Complete; return false; }
    ++round;
    const uint8_t previous = target;
    target = randomTarget % 6U;
    if (target == previous) target = (target + 1U + (randomTrap % 5U)) % 6U;
    trap = (target + 1U + randomTrap % 5U) % 6U;
    phase = Phase::Target;
    return true;
  }
  void armTarget(uint32_t now) {
    // 1.65 s to start, down to 1.02 s on the final round.
    deadline = now + 1650U - static_cast<uint32_t>(round - 1U) * 90U;
  }
  bool resolve(bool hit, uint32_t now) {
    if (phase != Phase::Target) return false;
    if (hit && !due(now)) ++score;
    phase = Phase::Feedback;
    return true;
  }
  void armFeedback(uint32_t now) { deadline = now + 650U; }
  Phase phase = Phase::Idle;
  uint8_t round = 0, score = 0, target = 255, trap = 255;
  uint32_t deadline = 0;
};
