#include "hardware/BoardTouch.h"

#include <Preferences.h>

#include "board_pins.h"

namespace board_touch {
namespace {
constexpr uint8_t kCstAddress = 0x15;
constexpr uint8_t kFtAddress = 0x38;
constexpr uint8_t kGtAddresses[] = {0x5D, 0x14};
constexpr int kFactoryResetPin = -1;
constexpr int kFactoryInterruptPin = -1;
constexpr uint16_t kNativeWidth = 240;
constexpr uint16_t kNativeHeight = 284;
constexpr uint32_t kReleaseDebounceMs = 35;
// Keep the verified portrait X orientation from the supplied firmware and
// correct only the panel geometry. The former +10 px Y offset moved taps from
// the top edge of Volume into Brightness and from the gap between the light
// controls into White LED. A 240 x 284 surface needs no additional Y offset.
constexpr bool kRotateDisplaySpace180 = true;

State gState;
uint16_t gDisplayWidth = board::LCD_WIDTH;
uint16_t gDisplayHeight = board::LCD_HEIGHT;
uint8_t gRotation = 0;
uint8_t gTransform = 0xFF;
bool gStarted = false;
uint32_t gLastPressedMs = 0;
Preferences gPreferences;

bool ping(uint8_t addr) {
  Wire.beginTransmission(addr);
  return Wire.endTransmission(true) == 0;
}

bool readRegs(uint8_t addr, uint16_t reg, uint8_t* data, size_t len, bool sixteenBitReg = false) {
  if (!data || len == 0) return false;
  Wire.beginTransmission(addr);
  if (sixteenBitReg) Wire.write(static_cast<uint8_t>(reg >> 8));
  Wire.write(static_cast<uint8_t>(reg & 0xFF));
  if (Wire.endTransmission(false) != 0) return false;
  const size_t got = Wire.requestFrom(static_cast<int>(addr), static_cast<int>(len), static_cast<int>(true));
  if (got != len) { while (Wire.available()) Wire.read(); return false; }
  for (size_t i = 0; i < len; ++i) data[i] = static_cast<uint8_t>(Wire.read());
  return true;
}

bool writeReg(uint8_t addr, uint8_t reg, uint8_t value) {
  Wire.beginTransmission(addr);
  Wire.write(reg);
  Wire.write(value);
  return Wire.endTransmission(true) == 0;
}

void resetControllerIfKnown() {
  if (kFactoryResetPin < 0) return;
  pinMode(kFactoryResetPin, OUTPUT);
  digitalWrite(kFactoryResetPin, LOW);
  delay(8);
  digitalWrite(kFactoryResetPin, HIGH);
  delay(55);
  if (kFactoryInterruptPin >= 0) pinMode(kFactoryInterruptPin, INPUT_PULLUP);
}

uint8_t defaultTransform() {
  // Transform 4 preserves the known-good portrait X direction. The final
  // display-space rotation then maps X directly and inverts Y across the full
  // 284-pixel panel, without the obsolete vertical offset.
  if (gDisplayWidth <= gDisplayHeight) return 4;
  return 1;
}

void mapPoint(uint16_t rawX, uint16_t rawY, uint16_t& x, uint16_t& y) {
  uint32_t mx = rawX;
  uint32_t my = rawY;
  switch (gTransform & 7U) {
    case 0: mx = rawX; my = rawY; break;
    case 1: mx = rawY; my = kNativeWidth - 1U - min<uint16_t>(rawX, kNativeWidth - 1U); break;
    case 2: mx = kNativeWidth - 1U - min<uint16_t>(rawX, kNativeWidth - 1U); my = kNativeHeight - 1U - min<uint16_t>(rawY, kNativeHeight - 1U); break;
    case 3: mx = kNativeHeight - 1U - min<uint16_t>(rawY, kNativeHeight - 1U); my = rawX; break;
    case 4: mx = kNativeWidth - 1U - min<uint16_t>(rawX, kNativeWidth - 1U); my = rawY; break;
    case 5: mx = rawY; my = rawX; break;
    case 6: mx = rawX; my = kNativeHeight - 1U - min<uint16_t>(rawY, kNativeHeight - 1U); break;
    case 7: mx = kNativeHeight - 1U - min<uint16_t>(rawY, kNativeHeight - 1U); my = kNativeWidth - 1U - min<uint16_t>(rawX, kNativeWidth - 1U); break;
  }
  mx = min<uint32_t>(mx, gDisplayWidth ? gDisplayWidth - 1U : 0U);
  my = min<uint32_t>(my, gDisplayHeight ? gDisplayHeight - 1U : 0U);
  if (kRotateDisplaySpace180) {
    mx = gDisplayWidth ? gDisplayWidth - 1U - mx : 0U;
    my = gDisplayHeight ? gDisplayHeight - 1U - my : 0U;
  }
  x = static_cast<uint16_t>(mx);
  y = static_cast<uint16_t>(my);
}

bool readCstOrFt(State& s) {
  uint8_t data[5] = {0};
  if (!readRegs(gState.address, 0x02, data, sizeof(data), false)) return false;
  const uint8_t points = data[0] & 0x0F;
  if (points == 0 || points > 5) return false;
  s.rawX = static_cast<uint16_t>(((data[1] & 0x0F) << 8) | data[2]);
  s.rawY = static_cast<uint16_t>(((data[3] & 0x0F) << 8) | data[4]);
  mapPoint(s.rawX, s.rawY, s.x, s.y);
  s.pressed = true;
  return true;
}

bool readGt911(State& s) {
  uint8_t status = 0;
  if (!readRegs(gState.address, 0x814E, &status, 1, true)) return false;
  const uint8_t points = status & 0x0F;
  if ((status & 0x80) == 0 || points == 0 || points > 5) return false;
  uint8_t data[8] = {0};
  if (!readRegs(gState.address, 0x8150, data, sizeof(data), true)) return false;
  s.rawX = static_cast<uint16_t>(data[1] | (data[2] << 8));
  s.rawY = static_cast<uint16_t>(data[3] | (data[4] << 8));
  mapPoint(s.rawX, s.rawY, s.x, s.y);
  s.pressed = true;
  uint8_t clear = 0;
  Wire.beginTransmission(gState.address);
  Wire.write(0x81); Wire.write(0x4E); Wire.write(clear);
  Wire.endTransmission(true);
  return true;
}
}  // namespace

bool begin(uint16_t displayWidth, uint16_t displayHeight, uint8_t displayRotation) {
  gDisplayWidth = displayWidth ? displayWidth : board::LCD_WIDTH;
  gDisplayHeight = displayHeight ? displayHeight : board::LCD_HEIGHT;
  gRotation = displayRotation;
  resetControllerIfKnown();
  delay(10);

  gState = State{};
  if (ping(kCstAddress)) {
    gState.controller = Controller::CST816;
    gState.address = kCstAddress;
    // Keep the controller awake. Unsupported writes are harmless and ignored.
    writeReg(kCstAddress, 0xFE, 0x01);
  } else if (ping(kFtAddress)) {
    gState.controller = Controller::FT5x06;
    gState.address = kFtAddress;
  } else {
    for (uint8_t addr : kGtAddresses) {
      if (ping(addr)) { gState.controller = Controller::GT911; gState.address = addr; break; }
    }
  }

  uint8_t saved = 0xFF;
  if (gPreferences.begin("local-ai-touch", true)) {
    // A new key prevents reuse of both the obsolete 280 px / +10 px mapping
    // and the temporary v0.6 transform. Upgraded devices receive the corrected
    // portrait default automatically.
    saved = gPreferences.getUChar("transform5", 0xFF);
    gPreferences.end();
  }
  gTransform = saved <= 7 ? saved : defaultTransform();
  gStarted = true;
  Serial.printf("[touch] probe result: %s at 0x%02X, transform=%u, display=%ux%u, rotation=%u\n",
                controllerName(), gState.address, gTransform, gDisplayWidth, gDisplayHeight, gRotation);
  return available();
}

bool read(State& state) {
  if (!gStarted) begin(gDisplayWidth, gDisplayHeight, gRotation);
  State next = gState;
  next.pressed = false;
  bool ok = false;
  switch (gState.controller) {
    case Controller::CST816:
    case Controller::FT5x06: ok = readCstOrFt(next); break;
    case Controller::GT911: ok = readGt911(next); break;
    default: break;
  }
  if (ok) {
    gLastPressedMs = millis();
    gState.rawX = next.rawX; gState.rawY = next.rawY;
    gState.x = next.x; gState.y = next.y; gState.pressed = true;
    state = gState;
    return true;
  }
  if (millis() - gLastPressedMs < kReleaseDebounceMs) {
    gState.pressed = true;
    state = gState;
    return true;
  }
  gState.pressed = false;
  state = gState;
  return false;
}

bool read(uint16_t& x, uint16_t& y) {
  State s;
  if (!read(s)) return false;
  x = s.x; y = s.y;
  return true;
}

bool available() { return gState.controller != Controller::None; }
Controller controller() { return gState.controller; }
uint8_t address() { return gState.address; }
const char* controllerName() {
  switch (gState.controller) {
    case Controller::CST816: return "CST816";
    case Controller::FT5x06: return "FT5x06";
    case Controller::GT911: return "GT911";
    default: return "not found";
  }
}
void setTransform(uint8_t value) {
  if (value > 7) return;
  gTransform = value;
  if (gPreferences.begin("local-ai-touch", false)) { gPreferences.putUChar("transform5", value); gPreferences.end(); }
}
uint8_t transform() { return gTransform; }
void printDiagnostics(Stream& out) {
  out.printf("[touch] controller=%s address=0x%02X raw=(%u,%u) mapped=(%u,%u) pressed=%s transform=%u\n",
             controllerName(), gState.address, gState.rawX, gState.rawY, gState.x, gState.y,
             gState.pressed ? "yes" : "no", gTransform);
}

}  // namespace board_touch
