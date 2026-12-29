#include "Display.h"

#define LGFX_USE_V1
#include <LovyanGFX.hpp>

#include <algorithm>
#include <cmath>

#include "app_config.h"
#include "board_pins.h"
#include "hardware/BoardTouch.h"

namespace {
class ElecrowDisplay : public lgfx::LGFX_Device {
 public:
  ElecrowDisplay() {
    auto busConfig = bus_.config();
    busConfig.spi_host = SPI3_HOST;
    busConfig.spi_mode = 0;
    busConfig.freq_write = 60000000;
    busConfig.freq_read = 16000000;
    busConfig.spi_3wire = true;
    busConfig.use_lock = true;
    busConfig.dma_channel = SPI_DMA_CH_AUTO;
    busConfig.pin_sclk = board::LCD_SCK;
    busConfig.pin_mosi = board::LCD_MOSI;
    busConfig.pin_miso = -1;
    busConfig.pin_dc = board::LCD_DC;
    bus_.config(busConfig);
    panel_.setBus(&bus_);

    auto panelConfig = panel_.config();
    panelConfig.pin_cs = board::LCD_CS;
    panelConfig.pin_rst = -1;
    panelConfig.pin_busy = -1;
    panelConfig.memory_width = board::LCD_WIDTH;
    panelConfig.memory_height = board::LCD_HEIGHT;
    panelConfig.panel_width = board::LCD_WIDTH;
    panelConfig.panel_height = board::LCD_HEIGHT;
    panelConfig.offset_x = 0;
    panelConfig.offset_y = 0;
    panelConfig.offset_rotation = 0;
    panelConfig.dummy_read_pixel = 16;
    panelConfig.dummy_read_bits = 1;
    panelConfig.readable = true;
    panelConfig.invert = true;
    panelConfig.rgb_order = false;
    panelConfig.dlen_16bit = false;
    panelConfig.bus_shared = true;
    panel_.config(panelConfig);
    setPanel(&panel_);
  }

 private:
  lgfx::Panel_ST7789 panel_;
  lgfx::Bus_SPI bus_;
};

ElecrowDisplay gfx;

constexpr uint16_t rgb565(const uint8_t r, const uint8_t g, const uint8_t b) {
  return static_cast<uint16_t>(((r & 0xF8U) << 8U) |
                               ((g & 0xFCU) << 3U) | (b >> 3U));
}

constexpr uint16_t kBgTop = rgb565(4, 9, 21);
constexpr uint16_t kBgBottom = rgb565(9, 19, 36);
constexpr uint16_t kSurface = rgb565(15, 29, 50);
constexpr uint16_t kSurface2 = rgb565(22, 41, 67);
constexpr uint16_t kBorder = rgb565(48, 72, 99);
constexpr uint16_t kAccent = rgb565(56, 199, 255);
constexpr uint16_t kAccent2 = rgb565(145, 102, 255);
constexpr uint16_t kGreen = rgb565(55, 220, 139);
constexpr uint16_t kAmber = rgb565(255, 180, 68);
constexpr uint16_t kRed = rgb565(255, 83, 107);
constexpr uint16_t kBlue = rgb565(55, 112, 255);
constexpr uint16_t kPurple = rgb565(156, 78, 255);
constexpr uint16_t kCyan = rgb565(35, 211, 235);
constexpr uint16_t kText = rgb565(241, 247, 255);
constexpr uint16_t kMuted = rgb565(143, 165, 191);
constexpr uint16_t kBlack = 0;
constexpr uint16_t kPreviewBg = rgb565(2, 6, 12);

constexpr int kPreviewX = 8;
constexpr int kPreviewY = 45;
constexpr int kPreviewW = 224;
constexpr int kPreviewH = 126;
constexpr int kNavigationY = 244;
constexpr int kNavigationH = 36;

constexpr uint8_t ICON_CAMERA = 1;
constexpr uint8_t ICON_MIC = 2;
constexpr uint8_t ICON_CONTROLS = 3;
constexpr uint8_t ICON_SETTINGS = 4;
constexpr uint8_t ICON_WIFI = 5;
constexpr uint8_t ICON_AI = 6;
constexpr uint8_t ICON_PLAY = 7;
constexpr uint8_t ICON_PAUSE = 8;
constexpr uint8_t ICON_BRIGHTNESS = 9;
constexpr uint8_t ICON_VOLUME = 10;
constexpr uint8_t ICON_LIGHT = 11;
constexpr uint8_t ICON_RGB = 12;
constexpr uint8_t ICON_REFRESH = 13;
constexpr uint8_t ICON_PORTAL = 14;
constexpr uint8_t ICON_BACK = 15;
constexpr uint8_t ICON_CHECK = 16;
constexpr uint8_t ICON_ERROR = 17;
constexpr uint8_t ICON_SLEEP = 18;
constexpr uint8_t ICON_MODEL = 19;
constexpr uint8_t ICON_LANGUAGE = 20;
constexpr uint8_t ICON_NEXT = 21;
constexpr uint8_t ICON_STOP = 22;

bool inside(const uint16_t x, const uint16_t y, const int left, const int top,
            const int width, const int height) {
  return x >= left && x < left + width && y >= top && y < top + height;
}

uint16_t blend565(const uint16_t a, const uint16_t b, const uint8_t amount) {
  const uint8_t ar = static_cast<uint8_t>(((a >> 11U) & 0x1FU) << 3U);
  const uint8_t ag = static_cast<uint8_t>(((a >> 5U) & 0x3FU) << 2U);
  const uint8_t ab = static_cast<uint8_t>((a & 0x1FU) << 3U);
  const uint8_t br = static_cast<uint8_t>(((b >> 11U) & 0x1FU) << 3U);
  const uint8_t bg = static_cast<uint8_t>(((b >> 5U) & 0x3FU) << 2U);
  const uint8_t bb = static_cast<uint8_t>((b & 0x1FU) << 3U);
  const uint16_t inverse = static_cast<uint16_t>(255U - amount);
  return rgb565(static_cast<uint8_t>((ar * inverse + br * amount) / 255U),
                static_cast<uint8_t>((ag * inverse + bg * amount) / 255U),
                static_cast<uint8_t>((ab * inverse + bb * amount) / 255U));
}

String percentLabel(const uint8_t value) { return String(value) + "%"; }
}  // namespace

const char* Display::rgbName(const uint8_t preset) {
  switch (preset % 7U) {
    case 0: return "Off";
    case 1: return "Cyan";
    case 2: return "Purple";
    case 3: return "Blue";
    case 4: return "Green";
    case 5: return "Amber";
    default: return "Red";
  }
}

bool Display::begin() {
  Serial.println("[display] initializing ST7789");
  gfx.init();
  gfx.setRotation(0);
  gfx.setColorDepth(16);
  gfx.setTextWrap(false);
  gfx.setSwapBytes(false);
  gfx.setFont(&fonts::Font0);
  gfx.fillScreen(kBlack);

  // Use the full 240 x 284 CST816S geometry. BoardTouch keeps the known-good
  // X direction and resets obsolete transforms that included the +10 px Y shift.
  touchAvailable_ = board_touch::begin(board::LCD_WIDTH, board::LCD_HEIGHT, 0);
  board_touch::printDiagnostics(Serial);
  ready_ = true;
  drawBackground();
  Serial.printf("[display] ready, touch=%s\n",
                touchAvailable_ ? "ready" : "not detected");
  return true;
}

void Display::drawBackground() {
  if (!ready_) return;
  gfx.startWrite();
  for (int y = 0; y < board::LCD_HEIGHT; ++y) {
    const uint8_t amount = static_cast<uint8_t>(
        (y * 255) / std::max(1, board::LCD_HEIGHT - 1));
    gfx.drawFastHLine(0, y, board::LCD_WIDTH,
                      blend565(kBgTop, kBgBottom, amount));
  }
  gfx.endWrite();
}

void Display::playBootAnimation() {
  if (!ready_) return;
  screen_ = UiScreen::Boot;
  for (uint8_t frame = 0; frame < 28; ++frame) {
    drawBackground();
    const int cx = board::LCD_WIDTH / 2;
    const int cy = 104;
    for (uint8_t ring = 0; ring < 3; ++ring) {
      const int radius = 18 + ring * 12 + (frame % 6);
      gfx.drawCircle(cx, cy, radius,
                     blend565(kAccent, kAccent2,
                              static_cast<uint8_t>(40 + ring * 65)));
    }
    const float angle = static_cast<float>(frame) * 0.42F;
    gfx.fillCircle(cx + static_cast<int>(42.0F * cosf(angle)),
                   cy + static_cast<int>(42.0F * sinf(angle)), 4, kText);
    drawIcon(ICON_AI, cx, cy, kAccent, 3);

    gfx.setFont(&fonts::Font2);
    gfx.setTextColor(kText, kBgBottom);
    gfx.setCursor(40, 166);
    gfx.print("LOCAL VISION");
    gfx.setFont(&fonts::Font0);
    gfx.setTextColor(kMuted, kBgBottom);
    gfx.setCursor(55, 194);
    gfx.print("Private AI assistant");
    gfx.fillRoundRect(35, 221, 170, 7, 3, kSurface2);
    gfx.fillRoundRect(35, 221, (170 * (frame + 1)) / 28, 7, 3, kAccent);
    delay(24);
  }
}

void Display::showStartup(const String& message, const UiServiceState& services,
                          const uint8_t progressPercent) {
  screen_ = UiScreen::Boot;
  services_ = services;
  drawBackground();
  drawHeader("LOCAL VISION", "Starting private services");
  drawServiceStrip(services, 53);
  gfx.fillRoundRect(18, 125, 204, 11, 5, kSurface2);
  gfx.fillRoundRect(18, 125,
                    std::min<int>(204, (204 * progressPercent) / 100), 11, 5,
                    kAccent);
  drawWrapped(message, 20, 153, 200, 66, kText, 1, kBgBottom);
  gfx.setTextColor(kMuted, kBgBottom);
  gfx.setCursor(20, 230);
  gfx.printf("%u%%", progressPercent);
}

void Display::showHome(const UiServiceState& services, const String& deviceName) {
  screen_ = UiScreen::Home;
  services_ = services;
  drawBackground();
  drawHeader("LOCAL VISION", displaySafe(deviceName).substring(0, 30));
  drawServiceStrip(services, 50);

  drawButton(10, 84, 220, 34, "Setup AP", ICON_PORTAL, true, false,
             "Off by default | 5 minute window");
  drawButton(8, 124, 108, 70, "Camera", ICON_CAMERA, true, false);
  drawButton(124, 124, 108, 70, "Voice", ICON_MIC, services.stt, false);
  drawButton(8, 200, 108, 70, "Controls", ICON_CONTROLS, true, false);
  drawButton(124, 200, 108, 70, "Settings", ICON_SETTINGS, true, false);
}

void Display::showCamera(const bool previewActive,
                         const UiServiceState& services, const String& hint) {
  screen_ = UiScreen::Camera;
  previewActive_ = previewActive;
  services_ = services;
  drawBackground();
  drawHeader("CAMERA", previewActive ? "Live local preview" : "Preview paused",
             true);
  drawCard(kPreviewX, kPreviewY, kPreviewW, kPreviewH, kPreviewBg, kBorder);
  if (!previewActive) {
    drawIcon(ICON_CAMERA, 120, 98, kMuted, 3);
    gfx.setTextColor(kMuted, kPreviewBg);
    gfx.setCursor(83, 136);
    gfx.print("Preview paused");
  }
  if (hint.length() > 0) {
    gfx.fillRect(12, 151, 216, 13, kPreviewBg);
    gfx.setTextColor(kText, kPreviewBg);
    gfx.setCursor(14, 153);
    gfx.print(displaySafe(hint).substring(0, 35));
  }
  drawButton(8, 178, 108, 58, "Analyze", ICON_AI, services.vision, false);
  drawButton(124, 178, 108, 58, previewActive ? "Pause" : "Live",
             previewActive ? ICON_PAUSE : ICON_PLAY, true, previewActive);
  drawMainNavigation(UiScreen::Camera);
}

void Display::showVoice(const UiServiceState& services, const bool includeCamera,
                        const bool conversationActive, const String& hint,
                        const bool spokenReplies) {
  screen_ = UiScreen::Voice;
  services_ = services;
  includeCamera_ = includeCamera;
  conversationActive_ = conversationActive;
  drawBackground();
  drawHeader("VIVI | VOICE",
             !services.server ? "Check the local API connection"
             : !services.stt ? "STT model missing"
             : !services.ai ? "Chat model missing"
             : services.chatCheck ? "Chat: check last request"
             : !spokenReplies ? "Spoken replies disabled"
             : !services.tts || services.ttsCheck ? "TTS: check model or voice"
                             : "Voice models listed",
             true);
  drawServiceStrip(services, 51);

  drawButton(10, 85, 220, 62,
             conversationActive ? "Stop conversation" : "Start conversation",
             conversationActive ? ICON_STOP : ICON_MIC, services.stt,
             conversationActive, "Tap to start or stop");
  drawButton(10, 152, 220, 39,
             includeCamera ? "Camera included" : "Voice only", ICON_CAMERA,
             true, includeCamera);
  drawButton(10, 196, 126, 39,
             spokenReplies ? "Speech ON" : "Speech OFF",
             ICON_VOLUME, true, spokenReplies);
  drawButton(144, 196, 86, 39, "Play", ICON_PLAY, true, false);
  if (hint.length() > 0) {
    gfx.fillRect(10, 235, 220, 8, kBgBottom);
    gfx.setTextColor(kMuted, kBgBottom);
    gfx.setCursor(12, 235);
    gfx.print(displaySafe(hint).substring(0, 36));
  }
  drawMainNavigation(UiScreen::Voice);
}

void Display::showControlsSound(const UiControlState& controls,
                                const UiServiceState& services) {
  screen_ = UiScreen::ControlsSound;
  controls_ = controls;
  services_ = services;
  drawBackground();
  drawHeader("CONTROLS", "Sound and screen", true);
  drawButton(10, 52, 220, 70, "Screen brightness", ICON_BRIGHTNESS, true,
             false, percentLabel(controls.brightness));
  drawButton(10, 130, 220, 70, "Speaker volume", ICON_VOLUME, true, false,
             percentLabel(controls.volume));
  drawButton(10, 208, 220, 31, "Light controls", ICON_NEXT, true, false);
  drawMainNavigation(UiScreen::ControlsSound);
}

void Display::showControlsLights(const UiControlState& controls,
                                 const UiServiceState& services) {
  screen_ = UiScreen::ControlsLights;
  controls_ = controls;
  services_ = services;
  drawBackground();
  drawHeader("CONTROLS", "Board lights", true);
  drawButton(10, 52, 220, 70, "White camera light", ICON_LIGHT, true,
             controls.whiteLed, controls.whiteLed ? "On" : "Off");
  drawButton(10, 130, 220, 70, "RGB status light", ICON_RGB, true,
             controls.rgbPreset != 0, rgbName(controls.rgbPreset));
  drawButton(10, 208, 220, 31, "Sound controls", ICON_BACK, true, false);
  drawMainNavigation(UiScreen::ControlsSound);
}

void Display::showBrightness(const UiControlState& controls) {
  screen_ = UiScreen::Brightness;
  controls_ = controls;
  drawBackground();
  drawHeader("BRIGHTNESS", "Use the two large controls", true);

  drawCard(10, 52, 220, 96, kSurface, kAccent, 18);
  drawIcon(ICON_BRIGHTNESS, 54, 100, kAccent, 3);
  gfx.setFont(&fonts::Font4);
  gfx.setTextColor(kText, kSurface);
  const String value = percentLabel(controls.brightness);
  gfx.setCursor(88, 79);
  gfx.print(value);
  gfx.setFont(&fonts::Font0);
  gfx.setTextColor(kMuted, kSurface);
  gfx.setCursor(89, 122);
  gfx.print("10% steps");

  drawPresetButton(10, 160, 104, 110, "- 10%", false, kAccent);
  drawPresetButton(126, 160, 104, 110, "+ 10%", false, kAccent);
}

void Display::showVolume(const UiControlState& controls) {
  screen_ = UiScreen::Volume;
  controls_ = controls;
  drawBackground();
  drawHeader("VOLUME", "Use the two large controls", true);

  drawCard(10, 52, 220, 96, kSurface, kAccent2, 18);
  drawIcon(ICON_VOLUME, 54, 100, kAccent2, 3);
  gfx.setFont(&fonts::Font4);
  gfx.setTextColor(kText, kSurface);
  const String value = percentLabel(controls.volume);
  gfx.setCursor(88, 79);
  gfx.print(value);
  gfx.setFont(&fonts::Font0);
  gfx.setTextColor(kMuted, kSurface);
  gfx.setCursor(89, 122);
  gfx.print("10% steps");

  drawPresetButton(10, 160, 104, 110, "- 10%", false, kAccent2);
  drawPresetButton(126, 160, 104, 110, "+ 10%", false, kAccent2);
}

void Display::showWhiteLed(const UiControlState& controls) {
  screen_ = UiScreen::WhiteLed;
  controls_ = controls;
  drawBackground();
  drawHeader("WHITE LIGHT", "Tap the large card to toggle", true);

  const bool enabled = controls.whiteLed;
  const uint16_t accent = enabled ? kAmber : kMuted;
  const uint16_t fill = enabled ? blend565(kSurface2, kAmber, 55) : kSurface;
  drawCard(10, 58, 220, 202, fill, accent, 22);
  drawIcon(ICON_LIGHT, 120, 113, accent, 5);
  gfx.setFont(&fonts::Font4);
  gfx.setTextColor(kText, fill);
  const String state = enabled ? "ON" : "OFF";
  gfx.setCursor(enabled ? 91 : 82, 163);
  gfx.print(state);
  gfx.setFont(&fonts::Font2);
  gfx.setTextColor(accent, fill);
  const String instruction = enabled ? "TAP TO TURN OFF" : "TAP TO TURN ON";
  gfx.setCursor(enabled ? 42 : 48, 211);
  gfx.print(instruction);
  gfx.setFont(&fonts::Font0);
}

void Display::showRgb(const UiControlState& controls) {
  screen_ = UiScreen::Rgb;
  controls_ = controls;
  drawBackground();
  drawHeader("RGB LIGHT", "Two large controls: power and color", true);

  const uint8_t colorPreset = controls.rgbPreset > 0
                                  ? controls.rgbPreset
                                  : controls.rgbLastPreset;
  uint16_t color = kCyan;
  switch (colorPreset) {
    case 2: color = kPurple; break;
    case 3: color = kBlue; break;
    case 4: color = kGreen; break;
    case 5: color = kAmber; break;
    case 6: color = kRed; break;
    default: color = kCyan; break;
  }

  const bool enabled = controls.rgbPreset > 0;
  const uint16_t powerFill = enabled ? blend565(kSurface2, color, 58) : kSurface;
  drawCard(8, 52, 224, 101, powerFill, enabled ? color : kBorder, 20);
  drawIcon(ICON_RGB, 58, 102, enabled ? color : kMuted, 4);
  gfx.setFont(&fonts::Font2);
  gfx.setTextColor(kText, powerFill);
  gfx.setCursor(101, 72);
  gfx.print(enabled ? "RGB ON" : "RGB OFF");
  gfx.setFont(&fonts::Font0);
  gfx.setTextColor(enabled ? kGreen : kMuted, powerFill);
  gfx.setCursor(101, 103);
  gfx.print(enabled ? "Tap to turn off" : "Tap to turn on");
  gfx.setCursor(101, 122);
  gfx.print(displaySafe(rgbName(colorPreset)));

  const uint16_t colorFill = blend565(kSurface2, color, enabled ? 42 : 24);
  drawCard(8, 164, 224, 112, colorFill, color, 20);
  gfx.fillCircle(55, 220, 31, color);
  gfx.drawCircle(55, 220, 34, kText);
  gfx.setFont(&fonts::Font2);
  gfx.setTextColor(kText, colorFill);
  gfx.setCursor(101, 188);
  gfx.print("CHANGE COLOR");
  gfx.setFont(&fonts::Font0);
  gfx.setTextColor(kMuted, colorFill);
  gfx.setCursor(101, 219);
  gfx.print("Tap for next color");
  gfx.setTextColor(color, colorFill);
  gfx.setCursor(101, 239);
  gfx.print(displaySafe(rgbName(colorPreset)));
}

void Display::showSettings(const UiAssistantState& assistant,
                           const UiServiceState& services) {
  screen_ = UiScreen::Settings;
  assistant_ = assistant;
  services_ = services;
  drawBackground();
  drawHeader("SETTINGS", "Assistant and private network", true);
  drawButton(10, 56, 220, 79, "Assistant", ICON_AI, true, false,
             assistant.language + " | " + assistant.model);
  drawButton(10, 145, 220, 79, "Network + health", ICON_WIFI, true, false,
             services.ai ? "Local AI ready" : "Check local AI");
  drawMainNavigation(UiScreen::Settings);
}

void Display::showAssistantSettings(const UiAssistantState& assistant) {
  screen_ = UiScreen::AssistantSettings;
  assistant_ = assistant;
  drawBackground();
  drawHeader("ASSISTANT", "Tap a model to cycle", true);
  drawButton(10, 48, 220, 48, "Language", ICON_LANGUAGE, true, false,
             assistant.language);
  drawModelButton(10, 100, 220, 56, "Chat model", ICON_MODEL, assistant.model);
  drawButton(10, 160, 220, 48, assistant.directBackend ? "Models & setup" : "Setup AP",
             ICON_NEXT, true, false, assistant.directBackend ? "Chat / vision favorites" : "Gateway settings");
  drawButton(10, 212, 220, 48, "Voice & behavior", ICON_NEXT, true,
             false, "Voice profile and listening");
  drawWrapped(assistant.modelNotice, 12, 265, 216, 18, kMuted, 1, kBgBottom);
}

void Display::showModelSettings(const UiAssistantState& assistant) {
  screen_ = UiScreen::ModelSettings;
  assistant_ = assistant;
  drawBackground();
  drawHeader("MODELS", "Tap to select next saved ID", true);
  drawModelButton(10, 48, 220, 52, "Chat model", ICON_MODEL, assistant.model);
  drawModelButton(10, 104, 220, 52, "Vision model", ICON_CAMERA, assistant.visionModel);
  drawButton(10, 160, 220, 42, "Refresh installed list", ICON_WIFI);
  drawButton(10, 206, 220, 42, "Edit favorites (Setup AP)", ICON_NEXT);
  drawWrapped(assistant.modelNotice, 12, 253, 216, 27, kMuted, 1, kBgBottom);
}

void Display::showBehaviorSettings(const UiAssistantState& assistant) {
  screen_ = UiScreen::BehaviorSettings;
  assistant_ = assistant;
  drawBackground();
  drawHeader("BEHAVIOR", "Tap a large row to change it", true);
  drawButton(10, 49, 220, 52, "Voice & profile", ICON_VOLUME, true, false,
             assistant.language == "Polish" ? "Polish / neutral" : assistant.playfulPersonality ? "Playful / feminine" : "Neutral");
  drawButton(10, 107, 220, 48,
             assistant.continuousConversation ? "Continuous: ON" : "Continuous: OFF",
             ICON_MIC, true, assistant.continuousConversation);
  drawButton(10, 161, 220, 48,
             assistant.visionAutoApply ? "Vision auto-apply: ON" : "Vision auto-apply: OFF",
             ICON_CAMERA, true, assistant.visionAutoApply);
  const String standby = assistant.standbyMinutes == 0
                             ? String("Off")
                             : String(assistant.standbyMinutes) + " min";
  drawButton(10, 215, 220, 48, "Standby: " + standby, ICON_SLEEP, true, false);
}

void Display::showSpeechSettings(const UiAssistantState& assistant) {
  screen_ = UiScreen::SpeechSettings;
  assistant_ = assistant;
  drawBackground();
  drawHeader("VOICE PROFILE", "Speech and speaker tests", true);
  drawButton(10, 48, 220, 32,
             assistant.spokenReplies ? "Spoken replies: ON" : "Spoken replies: OFF",
             ICON_VOLUME, true, assistant.spokenReplies);
  drawButton(10, 84, 220, 42, assistant.language == "Polish" ? "Polish: Neutral" : assistant.playfulPersonality ? "Profile: Playful" : "Profile: Neutral",
             ICON_AI, assistant.language != "Polish", assistant.playfulPersonality, assistant.activeVoice);
  drawButton(10, 130, 220, 32, assistant.eventRemarks ? "Auto remarks: ON" : "Auto remarks: OFF",
             ICON_AI, true, assistant.eventRemarks);
  drawButton(10, 166, 220, 32, "Test speaker (tone)", ICON_VOLUME);
  drawButton(10, 202, 220, 32, "Test selected voice", ICON_MIC);
  drawCard(10, 238, 220, 38, kSurface, kBorder, 8);
  drawWrapped(assistant.speechNotice, 16, 242, 208, 30, kText, 1, kSurface);
}

void Display::showNetworkSettings(const String& localIp, const String& gateway,
                                  const UiServiceState& services) {
  screen_ = UiScreen::NetworkSettings;
  services_ = services;
  drawBackground();
  drawHeader("NETWORK", "Local API and model status", true);
  drawCard(10, 50, 220, 143, kSurface, kBorder);
  gfx.setFont(&fonts::Font0);
  gfx.setTextSize(1);
  gfx.setTextColor(kText, kSurface);
  gfx.setCursor(17, 58);
  gfx.print("Camera: " + displaySafe(localIp));
  gfx.setCursor(17, 72);
  gfx.print(displaySafe(gateway).substring(0, 34));
  auto status = [&](const char* label, bool ready, int x, int y, bool check = false) {
    gfx.setTextColor(check ? kAmber : (ready ? kGreen : kMuted), kSurface);
    gfx.setCursor(x, y);
    gfx.print(String(label) + (check ? " CHECK" : (ready ? " OK" : " --")));
  };
  status("WiFi", services.wifi, 17, 90);
  status("API", services.server, 125, 90);
  status("Chat", services.ai, 17, 104, services.server && (!services.ai || services.chatCheck));
  status("Vision", services.vision, 125, 104, services.server && (!services.vision || services.visionCheck));
  status("STT", services.stt, 17, 118);
  status("TTS", services.tts, 125, 118, services.server && (!services.tts || services.ttsCheck));
  drawWrapped(services.diagnostic.length() ? services.diagnostic : String("Tap Check services"),
              17, 136, 205, 50, kText, 1, kSurface);
  drawButton(10, 200, 220, 35, "Check services", ICON_REFRESH, true, false);
  drawButton(10, 242, 220, 35, "Wi-Fi setup", ICON_PORTAL, true, false);
}

void Display::showCaptureConfirmation(const UiServiceState& services,
                                      const bool forVoice,
                                      const bool autoApply,
                                      const uint8_t secondsRemaining,
                                      const String& hint) {
  screen_ = UiScreen::CaptureConfirm;
  services_ = services;
  captureForVoice_ = forVoice;
  captureAutoApply_ = autoApply;
  previewActive_ = false;
  drawBackground();
  drawHeader("CONFIRM IMAGE",
             forVoice ? "This frame will answer your voice question"
                      : "Only this confirmed frame is sent",
             true);
  drawCard(kPreviewX, kPreviewY, kPreviewW, kPreviewH, kPreviewBg, kAccent);
  if (hint.length() > 0) {
    gfx.fillRect(12, 173, 216, 14, kPreviewBg);
    gfx.setTextColor(kText, kPreviewBg);
    gfx.setCursor(14, 175);
    gfx.print(displaySafe(hint).substring(0, 35));
  }
  updateCaptureCountdown(secondsRemaining, autoApply);
  drawButton(8, 224, 108, 53, "Retake", ICON_REFRESH, true, false);
  drawButton(124, 224, 108, 53, "Analyze", ICON_CHECK, services.vision, true);
}

void Display::updateCaptureCountdown(const uint8_t secondsRemaining,
                                     const bool autoApply) {
  if (screen_ != UiScreen::CaptureConfirm) return;
  gfx.fillRect(8, 193, 224, 27, kBgBottom);
  gfx.setTextColor(autoApply ? kAccent : kMuted, kBgBottom);
  gfx.setCursor(10, 195);
  if (autoApply) {
    gfx.printf("Auto analyze in %u s", static_cast<unsigned>(secondsRemaining));
    gfx.fillRoundRect(10, 211, 220, 5, 2, kSurface2);
    const uint8_t clamped = std::min<uint8_t>(3, secondsRemaining);
    gfx.fillRoundRect(10, 211, (220 * clamped) / 3, 5, 2, kAccent);
  } else {
    gfx.print("Tap Analyze when the frame is correct");
  }
}

void Display::showPortal(const String& ssid, const String& password,
                         const bool defaultAdminPassword) {
  screen_ = UiScreen::Portal;
  drawBackground();
  drawHeader("SETUP AP", "Swipe up to close | 5 minute limit");
  drawCard(10, 48, 220, 224, kSurface, kAccent);

  gfx.setTextColor(kMuted, kSurface);
  gfx.setCursor(22, 61);
  gfx.print("WI-FI NETWORK");
  gfx.setTextColor(kText, kSurface);
  gfx.setCursor(22, 77);
  gfx.print(displaySafe(ssid).substring(0, 31));

  gfx.setTextColor(kMuted, kSurface);
  gfx.setCursor(22, 103);
  gfx.print("WI-FI PASSWORD");
  gfx.setTextColor(kText, kSurface);
  gfx.setCursor(22, 119);
  gfx.print(displaySafe(password).substring(0, 31));

  gfx.setTextColor(kMuted, kSurface);
  gfx.setCursor(22, 145);
  gfx.print("WEB LOGIN");
  gfx.setTextColor(kText, kSurface);
  gfx.setCursor(22, 161);
  gfx.print(defaultAdminPassword ? "admin / admin" : "username: admin");
  gfx.setTextColor(kMuted, kSurface);
  gfx.setCursor(22, 179);
  gfx.print(defaultAdminPassword ? "Default login may stay unchanged"
                                 : "Use your saved password");

  gfx.setTextColor(kMuted, kSurface);
  gfx.setCursor(22, 205);
  gfx.print("OPEN IN A BROWSER");
  gfx.setTextColor(kAccent, kSurface);
  gfx.setFont(&fonts::Font2);
  gfx.setCursor(22, 222);
  gfx.print("192.168.4.1");
  gfx.setFont(&fonts::Font0);
  gfx.setTextColor(kMuted, kSurface);
  gfx.setCursor(22, 252);
  gfx.print("Swipe up to close AP now");
}

void Display::showListening(const String& language, const bool includeCamera,
                            const String& hint) {
  screen_ = UiScreen::Listening;
  includeCamera_ = includeCamera;
  listeningLevel_ = 0;
  listeningSpeech_ = false;
  drawBackground();
  drawHeader("LISTENING", language + (includeCamera ? " + camera" : ""), true);
  drawCard(38, 57, 164, 122, kSurface, kAccent);
  drawIcon(ICON_MIC, 120, 101, kAccent, 4);
  gfx.setTextColor(kText, kSurface);
  gfx.setCursor(76, 145);
  gfx.print(displaySafe(hint).substring(0, 22));
  gfx.fillRoundRect(25, 188, 190, 15, 7, kSurface2);
  drawButton(10, 214, 220, 62, "Stop listening", ICON_STOP, true, false,
             "You can also press BOOT");
}

void Display::updateListeningLevel(const uint8_t levelPercent,
                                   const bool speechDetected) {
  if (screen_ == UiScreen::Conversation && conversationListening_) {
    // No answer redraw or animated level bar; a small status indicator only.
    if (speechDetected != listeningSpeech_) {
      listeningSpeech_ = speechDetected;
      setConversationStatus(speechDetected ? "Recording | Mic on"
                                           : "Listening | Mic on",
                            true, true);
    }
    return;
  }
  if (screen_ != UiScreen::Listening) return;
  listeningLevel_ = levelPercent;
  listeningSpeech_ = speechDetected;
  gfx.fillRoundRect(25, 188, 190, 15, 7, kSurface2);
  const int width = (186 * std::min<uint8_t>(100, levelPercent)) / 100;
  if (width > 0) {
    gfx.fillRoundRect(27, 190, width, 11, 5,
                      speechDetected ? kGreen : kAccent);
  }
  gfx.fillRect(45, 164, 150, 11, kSurface);
  gfx.setTextColor(speechDetected ? kGreen : kMuted, kSurface);
  gfx.setCursor(speechDetected ? 72 : 61, 165);
  gfx.print(speechDetected ? "Speech detected" : "Waiting for speech");
}

void Display::showBusy(const String& title, const String& message,
                       const uint8_t progress) {
  screen_ = UiScreen::Busy;
  drawBackground();
  drawHeader(title, "Working locally");
  drawCard(20, 65, 200, 155, kSurface, kAccent2);
  drawIcon(ICON_AI, 120, 109, kAccent, 3);
  drawWrapped(message, 35, 148, 170, 55, kText, 1, kSurface);
  if (progress > 0) {
    gfx.fillRoundRect(35, 207, 170, 6, 3, kSurface2);
    gfx.fillRoundRect(35, 207, (170 * std::min<uint8_t>(100, progress)) / 100,
                      6, 3, kAccent);
  }
}

void Display::showConversation(const String& transcript, const String& answer,
                               const String& repeatLabel,
                               const String& footer) {
  screen_ = UiScreen::Conversation;
  conversationActive_ = false;
  conversationListening_ = false;
  conversationSpeaking_ = false;
  conversationRepeatLabel_ = repeatLabel;
  drawBackground();
  drawHeader("VIVI", footer, true);
  int answerY = 50;
  int answerHeight = 165;
  if (transcript.length() > 0) {
    drawCard(8, 48, 224, 49, kSurface, kBorder, 11);
    gfx.setTextColor(kMuted, kSurface);
    gfx.setCursor(15, 54);
    gfx.print("YOU");
    drawWrapped(transcript, 15, 69, 210, 22, kText, 1, kSurface);
    answerY = 104;
    answerHeight = 115;
  }
  drawCard(8, answerY, 224, answerHeight, kSurface, kAccent2, 11);
  drawWrapped(answer, 15, answerY + 9, 210, answerHeight - 16, kText, 1,
              kSurface);
  drawButton(8, 226, 108, 51, "Back", ICON_BACK, true, false);
  drawButton(124, 226, 108, 51, repeatLabel, ICON_MIC, true, true);
}

void Display::setConversationStatus(const String& status, const bool sessionActive,
                                    const bool listening) {
  if (screen_ != UiScreen::Conversation) return;
  // Only the compact subtitle and right action button change between turns.
  gfx.fillRect(48, 25, 187, 16, kBgTop);
  gfx.setFont(&fonts::Font0);
  gfx.setTextSize(1);
  gfx.setTextColor(listening ? kGreen : kMuted, kBgTop);
  gfx.setCursor(49, 28);
  gfx.print(displaySafe(status).substring(0, 30));
  const bool speaking = sessionActive && (status.startsWith("Speaking") ||
      status.startsWith("Preparing speech") || status.startsWith("Preparing greeting") ||
      status.startsWith("Your turn"));
  if (sessionActive != conversationActive_ || speaking != conversationSpeaking_) {
    drawButton(124, 226, 108, 51,
               sessionActive ? (speaking ? "Interrupt" : "Stop") : conversationRepeatLabel_,
               sessionActive ? ICON_STOP : ICON_MIC, true, sessionActive);
  }
  conversationActive_ = sessionActive;
  conversationSpeaking_ = speaking;
  if (listening && !conversationListening_) listeningSpeech_ = false;
  conversationListening_ = listening;
}

void Display::showCompanionChoice(const String& title, const String& question) {
  screen_ = UiScreen::CompanionChoice;
  drawBackground();
  drawHeader(title, "Mic off | Tap Yes or No", true);
  drawCard(10, 55, 220, 155, kSurface, kAccent2, 14);
  drawIcon(ICON_AI, 120, 78, kAccent, 2);
  drawWrapped(question, 21, 107, 198, 93, kText, 1, kSurface);
  gfx.setTextSize(1);
  drawButton(10, 224, 105, 50, "No", ICON_BACK, true, false);
  drawButton(125, 224, 105, 50, "Yes", ICON_CHECK, true, true);
}

void Display::showGameMenu(uint8_t cachedClips, uint8_t totalClips, bool canPrepare, const String& notice) {
  screen_ = UiScreen::GameMenu;
  gameInputEnabled_ = false;
  drawBackground();
  drawHeader("QUICK TOUCH", "8 rounds | No microphone", true);
  drawCard(10, 54, 220, 107, kSurface, kAccent2, 12);
  drawIcon(ICON_CHECK, 32, 73, kGreen, 1);
  drawIcon(ICON_ERROR, 208, 73, kRed, 1);
  drawWrapped("Tap green before it disappears. Never touch red!", 18, 93, 204, 34, kText, 1, kSurface);
  String status = notice;
  if (!status.length()) {
    status = String(cachedClips) + "/" + String(totalClips) +
        (cachedClips == totalClips ? " voices ready on device" : " voices | Start prepares missing clips");
  }
  drawWrapped(status, 18, 126, 204, 30, kMuted, 1, kSurface);
  drawButton(10, 168, 220, 48, "Start game", ICON_PLAY, true, true);
  drawButton(10, 224, 220, 50, "Prepare voices", ICON_VOLUME, canPrepare, false,
             "One-time setup | No game beeps");
}

void Display::showGameRound(uint8_t round, uint8_t total, uint8_t score,
                            uint8_t target, uint8_t trap) {
  screen_ = UiScreen::ReflexGame;
  gameTargetSlot_ = target;
  gameTrapSlot_ = trap;
  gameInputEnabled_ = true;
  drawBackground();
  drawHeader("QUICK TOUCH", "Round " + String(round) + "/" + String(total) + " | Hits " + String(score), true);
  for (uint8_t slot = 0; slot < 6; ++slot) {
    const int x = 10 + 76 * (slot % 3);
    const int y = 60 + 76 * (slot / 3);
    const bool green = slot == target;
    const bool red = slot == trap;
    const uint16_t color = green ? kGreen : red ? kRed : kBorder;
    const uint16_t fill = green || red ? blend565(kSurface, color, 75) : kSurface;
    drawCard(x, y, 65, 65, fill, color, 13);
    if (green || red) {
      drawIcon(green ? ICON_CHECK : ICON_ERROR, x + 32, y + 32, color, 2);
    } else {
      gfx.fillCircle(x + 32, y + 32, 4, kMuted);
    }
  }
  drawCard(10, 221, 220, 50, kSurface, kBorder, 11);
  drawWrapped("Touch GREEN. Leave RED alone!", 18, 234, 204, 27, kText, 1, kSurface);
  gameTargetDrawnAt_ = millis();
}

void Display::showGameFeedback(const String& text, uint8_t round, uint8_t total,
                               uint8_t score, bool hit) {
  screen_ = UiScreen::ReflexGame;
  gameInputEnabled_ = false;
  drawBackground();
  drawHeader("QUICK TOUCH", "Round " + String(round) + "/" + String(total) + " | Hits " + String(score), true);
  drawCard(10, 57, 220, 158, kSurface, hit ? kGreen : kAmber, 14);
  drawIcon(hit ? ICON_CHECK : ICON_ERROR, 120, 92, hit ? kGreen : kAmber, 3);
  drawWrapped(text, 21, 126, 198, 76, kText, 2, kSurface);
  gfx.setTextSize(1);
  drawWrapped("Get ready for the next target...", 15, 235, 210, 26, kMuted, 1, kBgBottom);
}

void Display::showGameSummary(uint8_t score, uint8_t total, const String& text) {
  screen_ = UiScreen::GameSummary;
  gameInputEnabled_ = false;
  drawBackground();
  drawHeader("QUICK TOUCH", "Game complete | Mic off", true);
  drawCard(10, 55, 220, 155, kSurface, kAccent, 14);
  gfx.setFont(&fonts::Font2);
  gfx.setTextSize(2);
  String label = String(score) + " / " + String(total);
  gfx.setTextColor(kGreen, kSurface);
  gfx.setCursor((240 - gfx.textWidth(label)) / 2, 76);
  gfx.print(label);
  gfx.setTextSize(1);
  drawWrapped(text, 21, 126, 198, 70, kText, 1, kSurface);
  drawButton(10, 224, 104, 50, "Rest", ICON_BACK, true, false);
  drawButton(124, 224, 106, 50, "Again", ICON_PLAY, true, true);
}

void Display::showStandby() {
  screen_ = UiScreen::Standby;
  gfx.fillScreen(kBlack);
  drawIcon(ICON_SLEEP, 120, 115, kMuted, 4);
  gfx.setTextColor(kMuted, kBlack);
  gfx.setCursor(76, 164);
  gfx.print("Standby mode");
  gfx.setCursor(45, 184);
  gfx.print("Touch screen or press BOOT");
}

void Display::showError(const String& message) {
  screen_ = UiScreen::Error;
  drawBackground();
  drawHeader("CHECK REQUIRED", "The device stayed online", true);
  drawCard(12, 58, 216, 155, kSurface, kRed);
  drawIcon(ICON_ERROR, 120, 89, kRed, 3);
  drawWrapped(message, 25, 124, 190, 73, kText, 1, kSurface);
  drawButton(10, 224, 220, 52, "Return home", ICON_BACK, true, false);
}

bool Display::drawCameraFrame(const uint8_t* pixels,
                              const uint16_t sourceWidth,
                              const uint16_t sourceHeight) {
  if (!ready_ ||
      (screen_ != UiScreen::Camera && screen_ != UiScreen::CaptureConfirm) ||
      pixels == nullptr || sourceWidth == 0 || sourceHeight == 0) {
    return false;
  }

  constexpr int innerX = kPreviewX + 3;
  constexpr int innerY = kPreviewY + 3;
  constexpr int innerW = kPreviewW - 6;
  constexpr int innerH = kPreviewH - 6;
  static uint16_t line[innerW];

  gfx.startWrite();
  // esp32-camera provides big-endian RGB565 bytes. LovyanGFX expects the
  // logical uint16_t pixels below to be byte-swapped for pushImage only.
  gfx.setSwapBytes(true);
  for (int dy = 0; dy < innerH; ++dy) {
    const uint32_t sy = (static_cast<uint32_t>(dy) * sourceHeight) / innerH;
    for (int dx = 0; dx < innerW; ++dx) {
      const uint32_t sx = (static_cast<uint32_t>(dx) * sourceWidth) / innerW;
      const size_t offset = (sy * sourceWidth + sx) * 2U;
      line[dx] = static_cast<uint16_t>(
          (static_cast<uint16_t>(pixels[offset]) << 8U) | pixels[offset + 1U]);
    }
    gfx.pushImage(innerX, innerY + dy, innerW, 1, line);
  }
  gfx.setSwapBytes(false);
  gfx.endWrite();
  return true;
}

void Display::drawHeader(const String& title, const String& subtitle,
                         const bool showBack) {
  if (showBack) {
    drawCard(5, 4, 38, 35, kSurface, kBorder, 11);
    drawIcon(ICON_BACK, 24, 21, kAccent, 1);
  }
  gfx.setFont(&fonts::Font0);
  gfx.setTextSize(1);
  String version = String(app_config::FIRMWARE_VERSION);
  const int suffix = version.indexOf('+');
  if (suffix >= 0) version = version.substring(0, suffix);
  version = "v" + version;
  const int versionX = board::LCD_WIDTH - 8 - gfx.textWidth(version);
  gfx.setTextColor(kAccent, kBgTop);
  gfx.setCursor(versionX, 7);
  gfx.print(version);
  gfx.setFont(&fonts::Font2);
  gfx.setTextColor(kText, kBgTop);
  const int titleX = showBack ? 49 : 9;
  String safeTitle = displaySafe(title);
  while (safeTitle.length() && gfx.textWidth(safeTitle) > versionX - titleX - 5) {
    safeTitle.remove(safeTitle.length() - 1);
  }
  gfx.setCursor(titleX, 5);
  gfx.print(safeTitle);
  gfx.setFont(&fonts::Font0);
  if (subtitle.length() > 0) {
    gfx.setTextColor(kMuted, kBgTop);
    gfx.setCursor(showBack ? 49 : 10, 28);
    gfx.print(displaySafe(subtitle).substring(0, showBack ? 30 : (screen_ == UiScreen::Home ? 32 : 36)));
  }
  gfx.drawFastHLine(7, 42, 226, kBorder);
}

void Display::drawServiceStrip(const UiServiceState& services, const int y) {
  struct ServiceItem {
    const char* label;
    bool ready;
    uint8_t icon;
  };
  const ServiceItem items[] = {{"Wi-Fi", services.wifi, ICON_WIFI},
                               {"AI", services.ai && !services.chatCheck, ICON_AI},
                               {"Voice", services.stt, ICON_MIC}};
  for (int i = 0; i < 3; ++i) {
    const int x = 9 + i * 75;
    const bool check = i == 1 && services.server && (!services.ai || services.chatCheck);
    const uint16_t color = check ? kAmber : (items[i].ready ? kGreen : kMuted);
    drawCard(x, y, 69, 29, kSurface, (items[i].ready || check) ? color : kBorder, 9);
    drawIcon(items[i].icon, x + 14, y + 14, color, 1);
    gfx.setTextColor(kText, kSurface);
    gfx.setCursor(x + 27, y + 10);
    gfx.print(items[i].label);
  }
}

void Display::drawMainNavigation(const UiScreen selected) {
  struct NavigationItem {
    uint8_t icon;
    UiScreen screen;
  };
  const NavigationItem items[] = {
      {ICON_CAMERA, UiScreen::Camera},
      {ICON_MIC, UiScreen::Voice},
      {ICON_CONTROLS, UiScreen::ControlsSound},
      {ICON_SETTINGS, UiScreen::Settings},
  };

  gfx.fillRect(0, kNavigationY, board::LCD_WIDTH, kNavigationH, kBgTop);
  gfx.drawFastHLine(0, kNavigationY, board::LCD_WIDTH, kBorder);
  for (int i = 0; i < 4; ++i) {
    const int left = i * 60;
    const bool active = items[i].screen == selected;
    if (active) {
      gfx.fillRoundRect(left + 7, kNavigationY + 4, 46, 28, 12,
                        blend565(kSurface2, kAccent, 58));
      gfx.drawRoundRect(left + 7, kNavigationY + 4, 46, 28, 12, kAccent);
    }
    drawIcon(items[i].icon, left + 30, kNavigationY + 18,
             active ? kText : kMuted, 1);
  }
}

void Display::drawCard(const int x, const int y, const int w, const int h,
                       const uint16_t fill, const uint16_t border,
                       const uint8_t radius) {
  gfx.fillRoundRect(x + 2, y + 3, w, h, radius,
                    blend565(kBlack, kBgBottom, 72));
  gfx.fillRoundRect(x, y, w, h, radius, fill);
  gfx.drawRoundRect(x, y, w, h, radius, border);
}

void Display::drawButton(const int x, const int y, const int w, const int h,
                         const String& label, const uint8_t icon,
                         const bool active, const bool selected,
                         const String& secondary) {
  const uint16_t fill = selected ? blend565(kSurface2, kAccent2, 70) : kSurface;
  const uint16_t border = !active ? kBorder : (selected ? kAccent : kBorder);
  drawCard(x, y, w, h, fill, border, h >= 60 ? 16 : 12);

  const bool compactTile = w <= 120 && h >= 70;
  if (compactTile) {
    // Home uses four large hit boxes. A centered 32-40 px vector icon is much
    // easier to identify than the old narrow icon-and-text row.
    drawIcon(icon, x + w / 2, y + 29, active ? kAccent : kMuted, 2);
    gfx.setFont(&fonts::Font2);
    gfx.setTextColor(active ? kText : kMuted, fill);
    const String safeLabel = displaySafe(label);
    gfx.setCursor(x + std::max<int32_t>(4, (w - gfx.textWidth(safeLabel)) / 2), y + 52);
    gfx.print(safeLabel.substring(0, 14));
    gfx.setFont(&fonts::Font0);
    return;
  }

  const uint8_t iconScale = h >= 70 ? 2 : 1;
  const int iconX = x + (h >= 70 ? 36 : 24);
  drawIcon(icon, iconX, y + h / 2, active ? kAccent : kMuted, iconScale);
  if (h >= 70) {
    gfx.setFont(&fonts::Font2);
  } else {
    gfx.setFont(&fonts::Font0);
  }
  gfx.setTextColor(active ? kText : kMuted, fill);
  gfx.setCursor(x + (h >= 70 ? 70 : 44),
                y + (secondary.length() ? h / 2 - 14 : h / 2 - 7));
  gfx.print(displaySafe(label).substring(0, h >= 70 ? 18 : 24));
  gfx.setFont(&fonts::Font0);
  if (secondary.length() > 0) {
    gfx.setTextColor(selected ? kText : kMuted, fill);
    gfx.setCursor(x + (h >= 70 ? 70 : 44), y + h / 2 + 10);
    gfx.print(displaySafe(secondary).substring(0, h >= 70 ? 23 : 29));
  }
}

void Display::drawModelButton(const int x, const int y, const int w,
                              const int h, const String& label,
                              const uint8_t icon, const String& model) {
  drawCard(x, y, w, h, kSurface, kBorder, 12);
  drawIcon(icon, x + 24, y + h / 2, kAccent, 1);
  gfx.setFont(&fonts::Font0);
  gfx.setTextSize(1);
  gfx.setTextColor(kText, kSurface);
  const int left = x + 44;
  const int width = w - 52;
  gfx.setCursor(left, y + 6);
  gfx.print(label);
  const String safe = displaySafe(model);
  gfx.setTextColor(kMuted, kSurface);
  const int lineHeight = gfx.fontHeight() + 2;
  size_t start = 0;
  // Model IDs are often long strings without spaces. Wrap by measured width.
  for (int line = 0; line < 3 && start < safe.length(); ++line) {
    size_t end = start;
    while (end < safe.length() && gfx.textWidth(safe.substring(start, end + 1)) <= width) ++end;
    if (end == start) break;
    String shown = safe.substring(start, end);
    if (line == 2 && end < safe.length()) {
      while (shown.length() && gfx.textWidth(shown + "...") > width) {
        shown.remove(shown.length() - 1);
      }
      shown += "...";
    }
    gfx.setCursor(left, y + 6 + (line + 1) * lineHeight);
    gfx.print(shown);
    start = end;
  }
}

void Display::drawPresetButton(const int x, const int y, const int w,
                               const int h, const String& label,
                               const bool selected,
                               const uint16_t accentColor) {
  const uint16_t fill = selected ? blend565(kSurface2, accentColor, 75) : kSurface;
  drawCard(x, y, w, h, fill, selected ? accentColor : kBorder,
           h >= 70 ? 17 : 13);
  if (h >= 55) {
    gfx.setFont(&fonts::Font2);
  } else {
    gfx.setFont(&fonts::Font0);
  }
  gfx.setTextColor(selected ? kText : kMuted, fill);
  const String safe = displaySafe(label);
  const int tx = x + std::max<int32_t>(4, (w - gfx.textWidth(safe)) / 2);
  const int ty = y + (h - gfx.fontHeight()) / 2;
  gfx.setCursor(tx, ty);
  gfx.print(safe);
  if (selected) {
    gfx.fillCircle(x + w - 15, y + 14, 6, accentColor);
    drawIcon(ICON_CHECK, x + w - 15, y + 14, kBlack, 1);
  }
  gfx.setFont(&fonts::Font0);
}

void Display::drawIcon(const uint8_t icon, const int centerX,
                       const int centerY, const uint16_t color,
                       const uint8_t scale) {
  const int s = std::max<int>(1, scale);
  switch (icon) {
    case ICON_CAMERA:
      gfx.drawRoundRect(centerX - 10 * s, centerY - 7 * s, 20 * s, 14 * s,
                        3 * s, color);
      gfx.fillRect(centerX - 5 * s, centerY - 10 * s, 10 * s, 4 * s, color);
      gfx.drawCircle(centerX, centerY, 4 * s, color);
      break;
    case ICON_MIC:
      gfx.drawRoundRect(centerX - 4 * s, centerY - 9 * s, 8 * s, 14 * s,
                        4 * s, color);
      gfx.drawArc(centerX, centerY, 9 * s, 7 * s, 0, 180, color);
      gfx.drawFastVLine(centerX, centerY + 7 * s, 5 * s, color);
      gfx.drawFastHLine(centerX - 5 * s, centerY + 12 * s, 10 * s, color);
      break;
    case ICON_CONTROLS:
      for (int i = -1; i <= 1; ++i) {
        const int yy = centerY + i * 7 * s;
        gfx.drawFastHLine(centerX - 10 * s, yy, 20 * s, color);
        gfx.fillCircle(centerX + (i == 0 ? -4 : 4) * s, yy, 3 * s, color);
      }
      break;
    case ICON_SETTINGS:
      gfx.drawCircle(centerX, centerY, 9 * s, color);
      gfx.drawCircle(centerX, centerY, 3 * s, color);
      for (int i = 0; i < 4; ++i) {
        const float a = i * 1.570796F;
        gfx.drawLine(centerX + static_cast<int>(9 * s * cosf(a)),
                     centerY + static_cast<int>(9 * s * sinf(a)),
                     centerX + static_cast<int>(12 * s * cosf(a)),
                     centerY + static_cast<int>(12 * s * sinf(a)), color);
      }
      break;
    case ICON_WIFI:
      gfx.drawArc(centerX, centerY + 4 * s, 10 * s, 8 * s, 205, 335, color);
      gfx.drawArc(centerX, centerY + 4 * s, 6 * s, 4 * s, 205, 335, color);
      gfx.fillCircle(centerX, centerY + 5 * s, 2 * s, color);
      break;
    case ICON_AI:
      gfx.drawCircle(centerX, centerY, 9 * s, color);
      gfx.fillCircle(centerX, centerY, 3 * s, color);
      gfx.drawFastHLine(centerX - 12 * s, centerY, 5 * s, color);
      gfx.drawFastHLine(centerX + 7 * s, centerY, 5 * s, color);
      gfx.drawFastVLine(centerX, centerY - 12 * s, 5 * s, color);
      gfx.drawFastVLine(centerX, centerY + 7 * s, 5 * s, color);
      break;
    case ICON_PLAY:
      gfx.fillTriangle(centerX - 5 * s, centerY - 8 * s,
                       centerX - 5 * s, centerY + 8 * s,
                       centerX + 8 * s, centerY, color);
      break;
    case ICON_PAUSE:
      gfx.fillRect(centerX - 7 * s, centerY - 8 * s, 5 * s, 16 * s, color);
      gfx.fillRect(centerX + 2 * s, centerY - 8 * s, 5 * s, 16 * s, color);
      break;
    case ICON_BRIGHTNESS:
      gfx.fillCircle(centerX, centerY, 5 * s, color);
      for (int i = 0; i < 8; ++i) {
        const float a = i * 0.785398F;
        gfx.drawLine(centerX + static_cast<int>(8 * s * cosf(a)),
                     centerY + static_cast<int>(8 * s * sinf(a)),
                     centerX + static_cast<int>(12 * s * cosf(a)),
                     centerY + static_cast<int>(12 * s * sinf(a)), color);
      }
      break;
    case ICON_VOLUME:
      gfx.fillTriangle(centerX - 10 * s, centerY - 4 * s,
                       centerX - 4 * s, centerY - 4 * s,
                       centerX - 4 * s, centerY + 4 * s, color);
      gfx.fillTriangle(centerX - 10 * s, centerY + 4 * s,
                       centerX - 4 * s, centerY + 4 * s,
                       centerX + 2 * s, centerY + 10 * s, color);
      gfx.drawArc(centerX + 1 * s, centerY, 10 * s, 8 * s, 290, 70, color);
      break;
    case ICON_LIGHT:
      gfx.drawCircle(centerX, centerY - 3 * s, 7 * s, color);
      gfx.fillRect(centerX - 4 * s, centerY + 5 * s, 8 * s, 4 * s, color);
      gfx.drawFastHLine(centerX - 3 * s, centerY + 11 * s, 6 * s, color);
      break;
    case ICON_RGB:
      gfx.drawCircle(centerX, centerY, 10 * s, color);
      gfx.fillCircle(centerX - 4 * s, centerY - 3 * s, 3 * s, kRed);
      gfx.fillCircle(centerX + 4 * s, centerY - 3 * s, 3 * s, kGreen);
      gfx.fillCircle(centerX, centerY + 4 * s, 3 * s, kBlue);
      break;
    case ICON_REFRESH:
      gfx.drawArc(centerX, centerY, 10 * s, 8 * s, 30, 315, color);
      gfx.fillTriangle(centerX + 5 * s, centerY - 9 * s,
                       centerX + 12 * s, centerY - 7 * s,
                       centerX + 7 * s, centerY - 2 * s, color);
      break;
    case ICON_PORTAL:
      gfx.drawRoundRect(centerX - 10 * s, centerY - 7 * s, 20 * s, 14 * s,
                        2 * s, color);
      gfx.drawFastHLine(centerX - 6 * s, centerY + 10 * s, 12 * s, color);
      break;
    case ICON_BACK:
      gfx.drawLine(centerX + 7 * s, centerY - 8 * s,
                   centerX - 3 * s, centerY, color);
      gfx.drawLine(centerX - 3 * s, centerY,
                   centerX + 7 * s, centerY + 8 * s, color);
      break;
    case ICON_NEXT:
      gfx.drawLine(centerX - 7 * s, centerY - 8 * s,
                   centerX + 3 * s, centerY, color);
      gfx.drawLine(centerX + 3 * s, centerY,
                   centerX - 7 * s, centerY + 8 * s, color);
      break;
    case ICON_CHECK:
      gfx.drawLine(centerX - 6 * s, centerY,
                   centerX - 1 * s, centerY + 5 * s, color);
      gfx.drawLine(centerX - 1 * s, centerY + 5 * s,
                   centerX + 7 * s, centerY - 6 * s, color);
      break;
    case ICON_ERROR:
      gfx.drawCircle(centerX, centerY, 10 * s, color);
      gfx.drawFastVLine(centerX, centerY - 6 * s, 8 * s, color);
      gfx.fillCircle(centerX, centerY + 6 * s, 1 * s, color);
      break;
    case ICON_SLEEP:
      gfx.drawArc(centerX, centerY, 11 * s, 9 * s, 55, 305, color);
      gfx.fillTriangle(centerX + 1 * s, centerY - 11 * s,
                       centerX + 10 * s, centerY - 4 * s,
                       centerX + 1 * s, centerY + 8 * s, kBlack);
      break;
    case ICON_MODEL:
      gfx.drawRoundRect(centerX - 10 * s, centerY - 8 * s, 20 * s, 16 * s,
                        3 * s, color);
      gfx.fillCircle(centerX - 4 * s, centerY, 2 * s, color);
      gfx.fillCircle(centerX + 4 * s, centerY, 2 * s, color);
      break;
    case ICON_LANGUAGE:
      gfx.drawCircle(centerX, centerY, 10 * s, color);
      gfx.drawFastHLine(centerX - 9 * s, centerY, 18 * s, color);
      gfx.drawArc(centerX, centerY, 10 * s, 5 * s, 0, 360, color);
      gfx.drawFastVLine(centerX, centerY - 9 * s, 18 * s, color);
      break;
    case ICON_STOP:
      gfx.fillRoundRect(centerX - 8 * s, centerY - 8 * s, 16 * s, 16 * s,
                        3 * s, color);
      break;
    default:
      gfx.fillCircle(centerX, centerY, 3 * s, color);
      break;
  }
}

void Display::drawWrapped(const String& text, const int x, const int y,
                          const int maxWidth, const int maxHeight,
                          const uint16_t color, const uint8_t textSize,
                          const uint16_t background) {
  const String safe = displaySafe(text);
  gfx.setFont(&fonts::Font0);
  gfx.setTextColor(color, background);
  gfx.setTextSize(textSize);
  const int lineHeight = gfx.fontHeight() + 3;
  int cursorY = y;
  String line;
  String word;
  auto flushLine = [&]() -> bool {
    if (cursorY + lineHeight > y + maxHeight) return false;
    gfx.setCursor(x, cursorY);
    gfx.print(line);
    line = "";
    cursorY += lineHeight;
    return true;
  };
  for (size_t i = 0; i <= safe.length(); ++i) {
    const char c = i < safe.length() ? safe[i] : ' ';
    if (c != ' ' && c != '\n' && c != '\r') {
      word += c;
      continue;
    }
    if (word.length() > 0) {
      const String candidate = line.length() == 0 ? word : line + " " + word;
      if (gfx.textWidth(candidate) > maxWidth && line.length() > 0) {
        if (!flushLine()) return;
        line = word;
      } else {
        line = candidate;
      }
      word = "";
    }
    if (c == '\n' && !flushLine()) return;
  }
  if (line.length() > 0) flushLine();
}

bool Display::readTouch(uint16_t& x, uint16_t& y) {
  if (!touchAvailable_) return false;
  return board_touch::read(x, y);
}

bool Display::readNewTouch(uint16_t& x, uint16_t& y) {
  const uint32_t now = millis();
  uint16_t currentX = 0;
  uint16_t currentY = 0;
  const bool down = readTouch(currentX, currentY);

  if (down) {
    if (!touchTracking_) {
      touchTracking_ = true;
      touchStartX_ = currentX;
      touchStartY_ = currentY;
      touchStartedAt_ = now;
    }
    touchLastX_ = currentX;
    touchLastY_ = currentY;
    return false;
  }

  if (!touchTracking_) return false;
  touchTracking_ = false;
  if (now - lastActionAt_ < 80U) return false;

  const int deltaX = static_cast<int>(touchLastX_) - static_cast<int>(touchStartX_);
  const int deltaY = static_cast<int>(touchLastY_) - static_cast<int>(touchStartY_);
  const int absoluteX = abs(deltaX);
  const int absoluteY = abs(deltaY);
  const uint32_t duration = now - touchStartedAt_;

  gestureAction_ = UiAction::None;
  if (deltaY <= -48 && absoluteY > absoluteX + 12) {
    gestureAction_ = UiAction::BackHome;
  } else if (absoluteX >= 48 && absoluteX > absoluteY + 10) {
    gestureAction_ = deltaX < 0 ? UiAction::NavigateNext
                                : UiAction::NavigatePrevious;
  } else if (absoluteX <= 36 && absoluteY <= 36 && duration <= 1800U) {
    x = touchLastX_;
    y = touchLastY_;
  } else {
    return false;
  }

  lastActionAt_ = now;
  return true;
}

UiAction Display::pollAction() {
  uint16_t x = 0;
  uint16_t y = 0;
  if (!readNewTouch(x, y)) return UiAction::None;
  const UiAction action = gestureAction_ != UiAction::None
                              ? gestureAction_
                              : actionForPoint(x, y);
  gestureAction_ = UiAction::None;
  Serial.printf("[ui] release=%u,%u action=%u screen=%u\n", x, y,
                static_cast<unsigned>(action),
                static_cast<unsigned>(screen_));
  return action;
}

bool Display::consumeAnyTouch(UiAction* action) {
  uint16_t x = 0;
  uint16_t y = 0;
  if (!readNewTouch(x, y)) return false;
  if (action) *action = gestureAction_ != UiAction::None ? gestureAction_ : actionForPoint(x, y);
  gestureAction_ = UiAction::None;
  Serial.printf("[ui] interrupt release=%u,%u screen=%u\n", x, y,
                static_cast<unsigned>(screen_));
  return true;
}

void Display::tick() {
  if (!ready_) return;
  const uint32_t now = millis();
  if (now - lastAnimationAt_ < 80U) return;
  lastAnimationAt_ = now;
  ++animationFrame_;

  if (screen_ == UiScreen::Home) {
    const int cx = 219;
    const int cy = 30;
    gfx.fillCircle(cx, cy, 7, kBgTop);
    const uint8_t radius = static_cast<uint8_t>(3U + (animationFrame_ % 12U) / 3U);
    gfx.drawCircle(cx, cy, radius, services_.ai ? kAccent : kMuted);
    gfx.fillCircle(cx, cy, 2, services_.ai ? kAccent : kMuted);
  } else if (screen_ == UiScreen::Busy) {
    const int cx = 120;
    const int cy = 109;
    gfx.fillCircle(cx, cy, 34, kSurface);
    gfx.drawCircle(cx, cy, 31, kBorder);
    const float angle = static_cast<float>(animationFrame_) * 0.34F;
    gfx.fillCircle(cx + static_cast<int>(28.0F * cosf(angle)),
                   cy + static_cast<int>(28.0F * sinf(angle)), 4, kAccent);
    drawIcon(ICON_AI, cx, cy, kAccent2, 2);
  } else if (screen_ == UiScreen::Listening) {
    const int radius = 34 + (listeningSpeech_ ? animationFrame_ % 6 : 0);
    gfx.drawCircle(120, 101, radius,
                   listeningSpeech_ ? kGreen : blend565(kAccent, kSurface, 90));
  }
}

UiAction Display::actionForPoint(const uint16_t x, const uint16_t y) const {
  if (screen_ == UiScreen::Standby) return UiAction::Wake;
  if (screen_ == UiScreen::Boot || screen_ == UiScreen::Busy) return UiAction::None;

  const bool primaryScreen =
      screen_ == UiScreen::Camera || screen_ == UiScreen::Voice ||
      screen_ == UiScreen::ControlsSound || screen_ == UiScreen::ControlsLights ||
      screen_ == UiScreen::Settings;
  if (primaryScreen && y >= kNavigationY) {
    if (x < 60) return UiAction::OpenCamera;
    if (x < 120) return UiAction::OpenVoice;
    if (x < 180) return UiAction::OpenControls;
    return UiAction::OpenSettings;
  }

  if (inside(x, y, 0, 0, 48, 45)) {
    if (screen_ == UiScreen::Home) return UiAction::None;
    return UiAction::Back;
  }

  switch (screen_) {
    case UiScreen::Home:
      if (inside(x, y, 10, 84, 220, 34)) return UiAction::OpenPortal;
      if (inside(x, y, 8, 124, 108, 70)) return UiAction::OpenCamera;
      if (inside(x, y, 124, 124, 108, 70)) return UiAction::OpenVoice;
      if (inside(x, y, 8, 200, 108, 70)) return UiAction::OpenControls;
      if (inside(x, y, 124, 200, 108, 70)) return UiAction::OpenSettings;
      break;
    case UiScreen::Camera:
      if (inside(x, y, 8, 178, 108, 58)) return UiAction::AskView;
      if (inside(x, y, 124, 178, 108, 58)) return UiAction::TogglePreview;
      break;
    case UiScreen::Voice:
      if (inside(x, y, 10, 85, 220, 62)) {
        return conversationActive_ ? UiAction::StopConversation
                                   : UiAction::StartConversation;
      }
      if (inside(x, y, 10, 152, 220, 39)) return UiAction::ToggleVoiceCamera;
      if (inside(x, y, 10, 196, 126, 39)) return UiAction::ToggleSpokenReplies;
      if (inside(x, y, 144, 196, 86, 39)) return UiAction::OpenGame;
      break;
    case UiScreen::ControlsSound:
      if (inside(x, y, 10, 52, 220, 70)) return UiAction::OpenBrightness;
      if (inside(x, y, 10, 130, 220, 70)) return UiAction::OpenVolume;
      if (inside(x, y, 10, 208, 220, 31)) return UiAction::ShowLightControls;
      break;
    case UiScreen::ControlsLights:
      if (inside(x, y, 10, 52, 220, 70)) return UiAction::OpenWhiteLed;
      if (inside(x, y, 10, 130, 220, 70)) return UiAction::OpenRgb;
      if (inside(x, y, 10, 208, 220, 31)) return UiAction::ShowSoundControls;
      break;
    case UiScreen::Brightness:
      if (inside(x, y, 10, 160, 104, 110)) return UiAction::BrightnessDown;
      if (inside(x, y, 126, 160, 104, 110)) return UiAction::BrightnessUp;
      break;
    case UiScreen::Volume:
      if (inside(x, y, 10, 160, 104, 110)) return UiAction::VolumeDown;
      if (inside(x, y, 126, 160, 104, 110)) return UiAction::VolumeUp;
      break;
    case UiScreen::WhiteLed:
      if (inside(x, y, 10, 58, 220, 202)) return UiAction::ToggleWhiteLed;
      break;
    case UiScreen::Rgb:
      if (inside(x, y, 8, 52, 224, 101)) return UiAction::ToggleRgb;
      if (inside(x, y, 8, 164, 224, 112)) return UiAction::CycleRgbColor;
      break;
    case UiScreen::Settings:
      if (inside(x, y, 10, 56, 220, 79)) return UiAction::OpenAssistantSettings;
      if (inside(x, y, 10, 145, 220, 79)) return UiAction::OpenNetworkSettings;
      break;
    case UiScreen::AssistantSettings:
      if (inside(x, y, 10, 48, 220, 48)) return UiAction::ToggleLanguage;
      if (inside(x, y, 10, 100, 220, 56)) return UiAction::NextModel;
      if (inside(x, y, 10, 160, 220, 48)) return UiAction::OpenModelSettings;
      if (inside(x, y, 10, 212, 220, 48)) return UiAction::OpenBehaviorSettings;
      break;
    case UiScreen::ModelSettings:
      if (inside(x, y, 10, 48, 220, 52)) return UiAction::NextModel;
      if (inside(x, y, 10, 104, 220, 52)) return UiAction::NextVisionModel;
      if (inside(x, y, 10, 160, 220, 42)) return UiAction::RefreshModelList;
      if (inside(x, y, 10, 206, 220, 42)) return UiAction::OpenPortal;
      break;
    case UiScreen::BehaviorSettings:
      if (inside(x, y, 10, 49, 220, 52)) return UiAction::OpenSpeechSettings;
      if (inside(x, y, 10, 107, 220, 48)) return UiAction::ToggleContinuous;
      if (inside(x, y, 10, 161, 220, 48)) return UiAction::ToggleVisionAutoApply;
      if (inside(x, y, 10, 215, 220, 48)) return UiAction::CycleStandby;
      break;
    case UiScreen::SpeechSettings:
      if (inside(x, y, 10, 48, 220, 32)) return UiAction::ToggleSpokenReplies;
      if (inside(x, y, 10, 84, 220, 42)) return UiAction::TogglePersonality;
      if (inside(x, y, 10, 130, 220, 32)) return UiAction::ToggleEventRemarks;
      if (inside(x, y, 10, 166, 220, 32)) return UiAction::TestSpeaker;
      if (inside(x, y, 10, 202, 220, 32)) return UiAction::TestSpeech;
      break;
    case UiScreen::NetworkSettings:
      if (inside(x, y, 10, 200, 220, 35)) return UiAction::RefreshHealth;
      if (inside(x, y, 10, 242, 220, 35)) return UiAction::OpenPortal;
      break;
    case UiScreen::Portal:
      break;
    case UiScreen::CaptureConfirm:
      if (inside(x, y, 8, 224, 108, 53)) return UiAction::RetakeFrame;
      if (inside(x, y, 124, 224, 108, 53)) return UiAction::ConfirmAnalyze;
      break;
    case UiScreen::Listening:
      if (inside(x, y, 10, 214, 220, 62)) return UiAction::StopConversation;
      break;
    case UiScreen::Conversation:
      if (inside(x, y, 8, 221, 108, 63)) return UiAction::BackHome;
      if (inside(x, y, 124, 221, 108, 63)) return conversationActive_ ? UiAction::StopConversation : UiAction::AskAgain;
      break;
    case UiScreen::CompanionChoice:
      if (inside(x, y, 10, 224, 105, 50)) return UiAction::ChoiceNo;
      if (inside(x, y, 125, 224, 105, 50)) return UiAction::ChoiceYes;
      break;
    case UiScreen::GameMenu:
      if (inside(x, y, 10, 168, 220, 48)) return UiAction::StartGame;
      if (inside(x, y, 10, 224, 220, 50)) return UiAction::PrepareGameVoices;
      break;
    case UiScreen::ReflexGame:
      if (gameInputEnabled_ && static_cast<int32_t>(touchStartedAt_ - gameTargetDrawnAt_) >= 0) {
        for (uint8_t slot = 0; slot < 6; ++slot) {
          if (inside(x, y, 10 + 76 * (slot % 3), 60 + 76 * (slot / 3), 65, 65)) {
            return slot == gameTargetSlot_ ? UiAction::GameHit
                : slot == gameTrapSlot_ ? UiAction::GameTrap : UiAction::GameMiss;
          }
        }
      }
      break;
    case UiScreen::GameSummary:
      if (inside(x, y, 10, 224, 104, 50)) return UiAction::ExitGame;
      if (inside(x, y, 124, 224, 106, 50)) return UiAction::ReplayGame;
      break;
    case UiScreen::Error:
      if (inside(x, y, 10, 224, 220, 52)) return UiAction::BackHome;
      break;
    default:
      break;
  }
  return UiAction::None;
}

String Display::displaySafe(const String& input) {
  String output;
  output.reserve(input.length());
  for (size_t i = 0; i < input.length();) {
    const uint8_t c = static_cast<uint8_t>(input[i]);
    if (c < 0x80U) {
      output += static_cast<char>(c);
      ++i;
      continue;
    }

    // Font0 is ASCII-only. Transliterate common Polish UTF-8 letters so Polish
    // mode remains readable instead of displaying question marks.
    if (i + 1 < input.length()) {
      const uint8_t d = static_cast<uint8_t>(input[i + 1]);
      char replacement = 0;
      if (c == 0xC4U) {
        switch (d) {
          case 0x85: case 0x84: replacement = 'a'; break;  // a ogonek
          case 0x87: case 0x86: replacement = 'c'; break;
          case 0x99: case 0x98: replacement = 'e'; break;
          default: break;
        }
      } else if (c == 0xC5U) {
        switch (d) {
          case 0x82: case 0x81: replacement = 'l'; break;
          case 0x84: case 0x83: replacement = 'n'; break;
          case 0x9B: case 0x9A: replacement = 's'; break;
          case 0xBA: case 0xB9: replacement = 'z'; break;
          case 0xBC: case 0xBB: replacement = 'z'; break;
          default: break;
        }
      } else if (c == 0xC3U && (d == 0xB3U || d == 0x93U)) {
        replacement = 'o';
      }
      if (replacement != 0) {
        output += replacement;
        i += 2;
        continue;
      }
    }

    output += '?';
    ++i;
    while (i < input.length() &&
           (static_cast<uint8_t>(input[i]) & 0xC0U) == 0x80U) {
      ++i;
    }
  }
  return output;
}
