#pragma once

#include <Arduino.h>

#include "config/DeviceSettings.h"

enum class DeviceCommandType : uint8_t {
  None,
  Brightness,
  Volume,
  WhiteLed,
  RgbPreset,
  Standby,
};

struct DeviceCommand {
  DeviceCommandType type = DeviceCommandType::None;
  int value = 0;
  bool approximate = false;
  uint8_t confidence = 0;
  String canonical;
  String acknowledgement;
};

// Deterministic allow-listed command parser. Fuzzy matching is limited to the
// same fixed device operations and never executes arbitrary AI output, URLs,
// scripts, shell commands, or model-provided actions.
bool parseDeviceCommand(const String& transcript, AssistantLanguage language,
                        DeviceCommand& command);

// Original short lines for explicit UI events. These only produce text;
// the caller controls speech, microphone state and rate limiting.
enum class PersonalityEvent : uint8_t {
  Boot, Greeting, Idle, CameraOpen, DarkLens, Saved, LightOn, LightOff,
  Profile, Model, Interrupt
};
String personalityLine(PersonalityEvent event, AssistantLanguage language,
                       bool playful, uint32_t variant);

// Boot-only history is persisted by the caller after successful playback.
// Initial value 0xFF000000 means an empty history; no other pool writes NVS.
String bootPersonalityLine(AssistantLanguage language, bool playful,
                           uint32_t variant, uint32_t& history);

// Exact short phrases only; no model inference, hardware side effects or vision.
bool quickAssistantReply(const String& transcript, AssistantLanguage language,
                         bool playful, uint32_t variant, String& answer);
// Detects requests that should automatically capture a camera frame. This is
// evaluated after local STT and before the LLM is called.
bool isVisionIntent(const String& transcript);

// Detects an explicit request to stop an active continuous conversation.
bool isStopConversationIntent(const String& transcript);

// Explicit requests for a longer spoken answer; normal turns remain brief.
bool wantsDetailedReply(const String& transcript);
// A short affirmative reply may accept a preceding offer to expand an answer.
bool acceptsDetailOffer(const String& transcript, const String& previousAnswer);
