#pragma once

#include <Arduino.h>

struct UiServiceState {
  bool wifi = false;
  bool server = false;
  bool ai = false;
  bool vision = false;
  bool stt = false;
  bool tts = false;
  bool chatCheck = false;
  bool visionCheck = false;
  bool ttsCheck = false;
  String diagnostic;
};

struct UiControlState {
  uint8_t brightness = 70;
  uint8_t volume = 70;
  bool whiteLed = false;
  uint8_t rgbPreset = 0;      // 0 means off, 1..6 select a color.
  uint8_t rgbLastPreset = 1;  // Last non-zero color, used by the large on/off toggle.
};

struct UiAssistantState {
  String model;
  String visionModel;
  String activeVoice;
  String modelNotice;
  String speechNotice;
  String language;
  bool directBackend = true;
  bool spokenReplies = true;
  bool playfulPersonality = true;
  bool eventRemarks = true;
  bool continuousConversation = true;
  bool visionAutoApply = true;
  uint8_t standbyMinutes = 2;
};

enum class UiScreen : uint8_t {
  Boot,
  Home,
  Camera,
  Voice,
  ControlsSound,
  ControlsLights,
  Brightness,
  Volume,
  WhiteLed,
  Rgb,
  Settings,
  AssistantSettings,
  BehaviorSettings,
  ModelSettings,
  SpeechSettings,
  NetworkSettings,
  Portal,
  CaptureConfirm,
  Listening,
  Busy,
  Conversation,
  Standby,
  Error,
  CompanionChoice,
  GameMenu,
  ReflexGame,
  GameSummary,
};

enum class UiAction : uint8_t {
  None,
  Wake,
  Back,
  BackHome,
  NavigateNext,
  NavigatePrevious,
  OpenCamera,
  OpenVoice,
  OpenControls,
  OpenSettings,
  AskView,
  TogglePreview,
  ConfirmAnalyze,
  RetakeFrame,
  StartConversation,
  StopConversation,
  ToggleVoiceCamera,
  ShowSoundControls,
  ShowLightControls,
  OpenBrightness,
  OpenVolume,
  OpenWhiteLed,
  OpenRgb,
  BrightnessDown,
  BrightnessUp,
  VolumeDown,
  VolumeUp,
  ToggleWhiteLed,
  CycleRgbColor,
  ToggleRgb,
  OpenAssistantSettings,
  OpenBehaviorSettings,
  OpenModelSettings,
  OpenSpeechSettings,
  NextVisionModel,
  RefreshModelList,
  TestSpeaker,
  TestSpeech,
  OpenNetworkSettings,
  ToggleLanguage,
  NextModel,
  ToggleContinuous,
  ToggleSpokenReplies,
  TogglePersonality,
  ToggleEventRemarks,
  ToggleVisionAutoApply,
  CycleStandby,
  RefreshHealth,
  OpenPortal,
  AskAgain,
  ChoiceYes,
  ChoiceNo,
  OpenGame,
  PrepareGameVoices,
  StartGame,
  GameHit,
  GameTrap,
  GameMiss,
  ReplayGame,
  ExitGame,
};

class Display {
 public:
  bool begin();
  bool touchAvailable() const { return touchAvailable_; }

  void playBootAnimation();
  void showStartup(const String& message, const UiServiceState& services,
                   uint8_t progressPercent);
  void showHome(const UiServiceState& services, const String& deviceName);
  void showCamera(bool previewActive, const UiServiceState& services,
                  const String& hint = "");
  void showVoice(const UiServiceState& services, bool includeCamera,
                 bool conversationActive, const String& hint = "",
                 bool spokenReplies = true);
  void showControlsSound(const UiControlState& controls,
                         const UiServiceState& services);
  void showControlsLights(const UiControlState& controls,
                          const UiServiceState& services);
  void showBrightness(const UiControlState& controls);
  void showVolume(const UiControlState& controls);
  void showWhiteLed(const UiControlState& controls);
  void showRgb(const UiControlState& controls);
  void showSettings(const UiAssistantState& assistant,
                    const UiServiceState& services);
  void showAssistantSettings(const UiAssistantState& assistant);
  void showBehaviorSettings(const UiAssistantState& assistant);
  void showModelSettings(const UiAssistantState& assistant);
  void showSpeechSettings(const UiAssistantState& assistant);
  void showNetworkSettings(const String& localIp, const String& gateway,
                           const UiServiceState& services);
  void showCaptureConfirmation(const UiServiceState& services, bool forVoice,
                               bool autoApply, uint8_t secondsRemaining,
                               const String& hint = "");
  void updateCaptureCountdown(uint8_t secondsRemaining, bool autoApply);
  void showPortal(const String& ssid, const String& password,
                  bool defaultAdminPassword);
  void showListening(const String& language, bool includeCamera,
                     const String& hint = "Listening for your voice...");
  void updateListeningLevel(uint8_t levelPercent, bool speechDetected);
  void showBusy(const String& title, const String& message,
                uint8_t progress = 0);
  void showConversation(const String& transcript, const String& answer,
                        const String& repeatLabel = "Ask again",
                        const String& footer = "Tap the screen to stop speech");
  // Update only the small status line and action button, never the answer card.
  void setConversationStatus(const String& status, bool sessionActive,
                             bool listening = false);
  void showCompanionChoice(const String& title, const String& question);
  void showGameMenu(uint8_t cachedClips, uint8_t totalClips, bool canPrepare, const String& notice = "");
  void showGameRound(uint8_t round, uint8_t total, uint8_t score, uint8_t target, uint8_t trap);
  void showGameFeedback(const String& text, uint8_t round, uint8_t total, uint8_t score, bool hit);
  void showGameSummary(uint8_t score, uint8_t total, const String& text);
  void showStandby();
  void showError(const String& message);

  // Draws a scaled RGB565 camera frame into the preview card. Camera frame
  // bytes are interpreted as big-endian, matching esp32-camera RGB565 output.
  bool drawCameraFrame(const uint8_t* pixels, uint16_t sourceWidth,
                       uint16_t sourceHeight);

  UiAction pollAction();
  bool consumeAnyTouch(UiAction* action = nullptr);
  void tick();
  UiScreen screen() const { return screen_; }

 private:
  void drawBackground();
  void drawHeader(const String& title, const String& subtitle = "",
                  bool showBack = false);
  void drawServiceStrip(const UiServiceState& services, int y);
  void drawMainNavigation(UiScreen selected);
  void drawCard(int x, int y, int w, int h, uint16_t fill, uint16_t border,
                uint8_t radius = 14);
  void drawButton(int x, int y, int w, int h, const String& label,
                  uint8_t icon, bool active = true, bool selected = false,
                  const String& secondary = "");
  void drawModelButton(int x, int y, int w, int h, const String& label,
                       uint8_t icon, const String& model);
  void drawPresetButton(int x, int y, int w, int h, const String& label,
                        bool selected, uint16_t accentColor);
  void drawIcon(uint8_t icon, int centerX, int centerY, uint16_t color,
                uint8_t scale = 1);
  void drawWrapped(const String& text, int x, int y, int maxWidth,
                   int maxHeight, uint16_t color, uint8_t textSize = 1,
                   uint16_t background = 0);
  bool readTouch(uint16_t& x, uint16_t& y);
  bool readNewTouch(uint16_t& x, uint16_t& y);
  UiAction actionForPoint(uint16_t x, uint16_t y) const;
  static String displaySafe(const String& input);
  static const char* rgbName(uint8_t preset);

  UiScreen screen_ = UiScreen::Boot;
  UiServiceState services_{};
  UiControlState controls_{};
  UiAssistantState assistant_{};
  bool previewActive_ = false;
  bool includeCamera_ = false;
  bool captureForVoice_ = false;
  bool captureAutoApply_ = false;
  bool conversationActive_ = false;
  bool conversationListening_ = false;
  bool conversationSpeaking_ = false;
  uint8_t gameTargetSlot_ = 255;
  uint8_t gameTrapSlot_ = 255;
  bool gameInputEnabled_ = false;
  uint32_t gameTargetDrawnAt_ = 0;
  String conversationRepeatLabel_;
  bool ready_ = false;
  bool touchAvailable_ = false;
  bool touchTracking_ = false;
  uint16_t touchStartX_ = 0;
  uint16_t touchStartY_ = 0;
  uint16_t touchLastX_ = 0;
  uint16_t touchLastY_ = 0;
  uint32_t touchStartedAt_ = 0;
  uint32_t lastActionAt_ = 0;
  UiAction gestureAction_ = UiAction::None;
  uint32_t lastAnimationAt_ = 0;
  uint8_t animationFrame_ = 0;
  uint8_t listeningLevel_ = 0;
  bool listeningSpeech_ = false;
};
