#pragma once

#include <Arduino.h>
#include "config/DeviceSettings.h"

// Deterministic local clock and optional public current-weather lookup.
// This code never forwards model prompts, image/audio data or credentials.
namespace local_facts {
void configureClock(const DeviceSettings& settings);
bool acceptHttpDate(const String& date);
bool clockValid();
String timeReply(const DeviceSettings& settings, bool playful);
String weatherReply(const DeviceSettings& settings, bool playful);
}  // namespace local_facts
