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

// Detects requests that should automatically capture a camera frame. This is
// evaluated after local STT and before the LLM is called.
bool isVisionIntent(const String& transcript);

// Detects an explicit request to stop an active continuous conversation.
bool isStopConversationIntent(const String& transcript);
