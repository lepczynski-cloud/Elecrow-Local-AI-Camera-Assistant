#include "BoardPower.h"

#include <Arduino.h>
#include <Wire.h>

#include "board_pins.h"

namespace {
void recoverSharedI2cBus() {
  Wire.end();
  pinMode(board::I2C_SDA, INPUT_PULLUP);
  pinMode(board::I2C_SCL, OUTPUT_OPEN_DRAIN);
  digitalWrite(board::I2C_SCL, HIGH);
  delayMicroseconds(5);

  for (uint8_t pulse = 0; pulse < 9 && digitalRead(board::I2C_SDA) == LOW;
       ++pulse) {
    digitalWrite(board::I2C_SCL, LOW);
    delayMicroseconds(5);
    digitalWrite(board::I2C_SCL, HIGH);
    delayMicroseconds(5);
  }

  // Generate a STOP condition and release both lines. This is safe even when
  // the bus was already idle and helps after RESET occurred mid-transaction.
  pinMode(board::I2C_SDA, OUTPUT_OPEN_DRAIN);
  digitalWrite(board::I2C_SDA, LOW);
  delayMicroseconds(5);
  digitalWrite(board::I2C_SCL, HIGH);
  delayMicroseconds(5);
  digitalWrite(board::I2C_SDA, HIGH);
  delayMicroseconds(5);
  pinMode(board::I2C_SDA, INPUT_PULLUP);
  pinMode(board::I2C_SCL, INPUT_PULLUP);
  delay(3);
  Serial.printf("[board] shared I2C recovery complete, SDA=%d SCL=%d\n",
                digitalRead(board::I2C_SDA), digitalRead(board::I2C_SCL));
}
}  // namespace

bool BoardPower::begin() {
  // RESET can arrive while touch or AW9523 owns SDA. Recover the physical bus
  // before Adafruit_I2CDevice starts Wire. A bounded retry handles a peripheral
  // that needs a little more time after a warm reset without creating a boot
  // loop or repeatedly reinitializing the bus during normal operation.
  for (uint8_t attempt = 1; attempt <= 3 && !available_; ++attempt) {
    recoverSharedI2cBus();
    if (!Wire.setPins(board::I2C_SDA, board::I2C_SCL)) {
      Serial.println("[board] cannot assign shared I2C pins");
      return false;
    }
    available_ = expander_.begin(board::AW9523_ADDRESS, &Wire);
    Wire.setClock(100000);
    delay(25);
    if (!available_) {
      Serial.printf("[board] AW9523 attempt %u/3 failed at 0x5A\n", attempt);
      Wire.end();
      delay(30U * attempt);
    }
  }
  if (!available_) {
    Serial.println("[board] AW9523 not detected after bus recovery; backlight may remain off");
    return false;
  }

  expander_.pinMode(board::EXP_RGB_RED, AW9523_LED_MODE);
  expander_.pinMode(board::EXP_RGB_GREEN, AW9523_LED_MODE);
  expander_.pinMode(board::EXP_RGB_BLUE, AW9523_LED_MODE);
  expander_.pinMode(board::EXP_LCD_BACKLIGHT, AW9523_LED_MODE);

  expander_.pinMode(board::EXP_POWER, OUTPUT);
  expander_.pinMode(board::EXP_SENSOR_LED, OUTPUT);
  expander_.pinMode(board::EXP_SPEAKER_MUTE, OUTPUT);

  expander_.digitalWrite(board::EXP_POWER, HIGH);
  expander_.digitalWrite(board::EXP_SENSOR_LED, LOW);
  expander_.digitalWrite(board::EXP_SPEAKER_MUTE, HIGH);
  setRgb(0, 0, 0);
  setBacklight(0);
  delay(30);

  Serial.println("[board] AW9523 initialized");
  return true;
}

void BoardPower::setBacklight(const uint8_t brightness) {
  if (!available_) return;
  // The original board helper applies a small floor/scale for usable current.
  const uint8_t output = brightness == 0
                             ? 0
                             : static_cast<uint8_t>(55U +
                                                    (static_cast<uint16_t>(brightness) * 200U) /
                                                        255U);
  expander_.analogWrite(board::EXP_LCD_BACKLIGHT, output);
}

void BoardPower::setSpeakerMuted(const bool muted) {
  if (!available_) return;
  expander_.digitalWrite(board::EXP_SPEAKER_MUTE, muted ? HIGH : LOW);
}

void BoardPower::setSensorLed(const bool enabled) {
  if (!available_) {
    Serial.println("[board] white LED command ignored: AW9523 unavailable");
    return;
  }
  const uint8_t level = enabled ? HIGH : LOW;
  expander_.digitalWrite(board::EXP_SENSOR_LED, level);
  Serial.printf("[board] white LED=%s pin=%d level=%u\n",
                enabled ? "on" : "off", board::EXP_SENSOR_LED,
                static_cast<unsigned>(level));
}

void BoardPower::setRgb(const uint8_t red, const uint8_t green, const uint8_t blue) {
  if (!available_) {
    Serial.println("[board] RGB LED command ignored: AW9523 unavailable");
    return;
  }
  expander_.analogWrite(board::EXP_RGB_RED, red);
  expander_.analogWrite(board::EXP_RGB_GREEN, green);
  expander_.analogWrite(board::EXP_RGB_BLUE, blue);
  Serial.printf("[board] RGB LED r=%u g=%u b=%u\n",
                static_cast<unsigned>(red), static_cast<unsigned>(green),
                static_cast<unsigned>(blue));
}
