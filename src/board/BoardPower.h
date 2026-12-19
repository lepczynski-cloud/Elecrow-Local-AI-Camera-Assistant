#pragma once

#include <Adafruit_AW9523.h>
#include <cstdint>

class BoardPower {
 public:
  bool begin();
  bool available() const { return available_; }

  void setBacklight(uint8_t brightness);
  void setSpeakerMuted(bool muted);
  void setSensorLed(bool enabled);
  void setRgb(uint8_t red, uint8_t green, uint8_t blue);

 private:
  Adafruit_AW9523 expander_;
  bool available_ = false;
};
