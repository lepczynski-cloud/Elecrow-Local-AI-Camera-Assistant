#pragma once

#include <cstdint>

namespace board {

// Elecrow AI Camera Development Board SAD00006D, hardware V1.1 pin map.
inline constexpr int I2C_SCL = 15;
inline constexpr int I2C_SDA = 16;
inline constexpr uint8_t AW9523_ADDRESS = 0x5A;
inline constexpr uint8_t TOUCH_ADDRESS = 0x15;
inline constexpr int TOUCH_INT = 11;

inline constexpr int LCD_DC = 9;
inline constexpr int LCD_CS = 10;
inline constexpr int LCD_SCK = 14;
inline constexpr int LCD_MOSI = 13;
inline constexpr int LCD_WIDTH = 240;
inline constexpr int LCD_HEIGHT = 284;

inline constexpr int CAMERA_PWDN = -1;
inline constexpr int CAMERA_RESET = -1;
inline constexpr int CAMERA_XCLK = 39;
inline constexpr int CAMERA_SIOD = 41;
inline constexpr int CAMERA_SIOC = 40;
inline constexpr int CAMERA_D0 = 20;
inline constexpr int CAMERA_D1 = 18;
inline constexpr int CAMERA_D2 = 17;
inline constexpr int CAMERA_D3 = 19;
inline constexpr int CAMERA_D4 = 21;
inline constexpr int CAMERA_D5 = 47;
inline constexpr int CAMERA_D6 = 38;
inline constexpr int CAMERA_D7 = 46;
inline constexpr int CAMERA_VSYNC = 42;
inline constexpr int CAMERA_HREF = 45;
inline constexpr int CAMERA_PCLK = 48;

inline constexpr int MICROPHONE_CLK = 1;
inline constexpr int MICROPHONE_DATA = 2;
inline constexpr int SPEAKER_BCLK = 5;
inline constexpr int SPEAKER_LRCLK = 4;
inline constexpr int SPEAKER_DATA = 3;

inline constexpr int ACTION_BUTTON = 0;

// AW9523 expander channels.
inline constexpr int EXP_RGB_GREEN = 4;
inline constexpr int EXP_RGB_RED = 5;
inline constexpr int EXP_RGB_BLUE = 6;
inline constexpr int EXP_POWER = 8;
inline constexpr int EXP_SENSOR_LED = 9;
inline constexpr int EXP_LCD_BACKLIGHT = 11;
inline constexpr int EXP_SPEAKER_MUTE = 12;

}  // namespace board
