#pragma once
#include <Arduino.h>
#include <Wire.h>

namespace board_touch {

enum class Controller : uint8_t { None = 0, CST816 = 1, FT5x06 = 2, GT911 = 3 };

struct State {
  Controller controller = Controller::None;
  uint8_t address = 0;
  uint16_t rawX = 0;
  uint16_t rawY = 0;
  uint16_t x = 0;
  uint16_t y = 0;
  bool pressed = false;
};

// Wire must already be configured for the board I2C bus (SDA 16, SCL 15).
// The driver probes the actual controller instead of assuming address 0x38.
bool begin(uint16_t displayWidth, uint16_t displayHeight, uint8_t displayRotation = 0);
bool read(uint16_t& x, uint16_t& y);
bool read(State& state);
bool available();
Controller controller();
uint8_t address();
const char* controllerName();
void setTransform(uint8_t transform);
uint8_t transform();
void printDiagnostics(Stream& out = Serial);

}  // namespace board_touch
