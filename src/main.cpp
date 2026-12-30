#include <Arduino.h>
#include <WiFi.h>
#include <esp_heap_caps.h>
#include <esp_system.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>

#include <algorithm>
#include <cstdlib>
#include <ctime>
#include <utility>

#include "app_config.h"
#include "board_pins.h"
#include "board/Audio.h"
#include "board/GameVoiceCache.h"
#include "board/BoardPower.h"
#include "board/Camera.h"
#include "board/Display.h"
#include "config/ConfigPortal.h"
#include "config/DeviceSettings.h"
#include "hardware/BoardTouch.h"
#include "hardware/BootGuard.h"
#include "net/LocalAiClient.h"
#include "net/LocalFacts.h"
#include "ui/DeviceCommand.h"
#include "ui/QuickTouchGame.h"
#include "ui/NumberCommands.h"

// Camera, TLS, JSON, audio and the touch UI are serialized in loopTask. The
// larger stack avoids the stack-corruption risk observed in early camera builds.
SET_LOOP_TASK_STACK_SIZE(32 * 1024);

namespace {
BoardPower boardPower;
Display display;
Camera camera;
Audio audio(boardPower);
DeviceSettingsStore settingsStore;
ConfigPortal configPortal(settingsStore);
LocalAiClient localAi;

UiServiceState services;
UiControlState controls;
String modelNotice = "Add favorites in Setup AP";
String speechNotice = "Test tone, then test voice.";
String lastChatError;
// One recent voice exchange in RAM only; no recordings or additional flash writes.
String previousConversationUser;
String previousConversationAnswer;
// Guard continuous conversation against speaker echo and a duplicated STT
// result. These values live only in RAM and never store recorded audio.
String lastSpokenForEchoGuard;
String lastHandledTranscriptKey;
String lastPolishSpoken;
uint32_t lastPolishSpeechEndedAt = 0;
bool polishManualListen = false;
uint32_t lastSpeechEndedAt = 0;
uint32_t lastHandledTranscriptAt = 0;
uint8_t suppressedEchoes = 0;
uint8_t turnsUntilInvitation = 3;
bool lastTurnWasInference = false;
// A touch-only confirmation has an explicit local intent, never arbitrary LLM output.
CompanionOffer pendingChoice = CompanionOffer::None;
bool choiceFromIdle = false;
bool choiceSpeaking = false;
UiAction deferredChoiceAction = UiAction::None;
uint32_t choiceExpiresAt = 0;
uint8_t idleNudges = 0;
constexpr uint32_t kChoiceTimeoutMs = 15000U;

QuickTouchGame reflexGame;
GameVoiceCache gameVoiceCache;
GameVoiceRotation gameVoiceRotation;
bool gameExitRequested = false;
bool gameReplayRequested = false;
// Last locally chosen/calculated integer, independent of LLM history.
number_commands::Memory numberMemory;

bool settingsReady = false;
bool clientReady = false;
bool gatewayReady = false;
bool busy = false;
bool previewEnabled = false;
bool includeCameraInVoice = false;
bool fatalStartupError = false;
bool firstPreviewFrameLogged = false;
bool voiceSessionActive = false;
bool voiceListenScheduled = false;
uint8_t unclearTranscripts = 0;
bool standbyActive = false;
bool buttonConsumedByBlockingOperation = false;
bool speechBackRequested = false;

uint32_t voiceListenAt = 0;
uint32_t lastGatewayAttempt = 0;
uint32_t lastPreviewAt = 0;
uint32_t lastRuntimeLogAt = 0;
uint32_t lastPreviewErrorAt = 0;
uint32_t lastInteractionAt = 0;
uint32_t captureConfirmStartedAt = 0;
uint8_t lastCaptureCountdown = 255;
// One pending automatic remark. No background microphone, network or audio task.
bool remarkPending = false;
PersonalityEvent pendingRemark = PersonalityEvent::Boot;
UiScreen remarkScreen = UiScreen::Home;
uint32_t remarkQueuedAt = 0;
uint32_t lastRemarkAt = 0;
bool remarkSpokenBefore = false;
uint8_t darkFrames = 0;
uint8_t brightFrames = 0;
bool darkRemarkIssued = false;

void resetLensState() {
  darkFrames = brightFrames = 0;
  darkRemarkIssued = false;
}

enum class ConversationKind : uint8_t { None, Vision, Voice };
enum class PendingCapturePurpose : uint8_t { None, Vision, Voice };

ConversationKind lastConversationKind = ConversationKind::None;
PendingCapturePurpose pendingCapturePurpose = PendingCapturePurpose::None;
OwnedBuffer pendingCameraFrame;
CameraFrameInfo pendingCameraInfo;
String pendingVoiceTranscript;

constexpr size_t kRawFrameHeaderBytes = 12;

const char* resetReasonName(const esp_reset_reason_t reason) {
  switch (reason) {
    case ESP_RST_POWERON: return "power-on";
    case ESP_RST_EXT: return "external reset";
    case ESP_RST_SW: return "software reset";
    case ESP_RST_PANIC: return "panic";
    case ESP_RST_INT_WDT: return "interrupt watchdog";
    case ESP_RST_TASK_WDT: return "task watchdog";
    case ESP_RST_WDT: return "watchdog";
    case ESP_RST_DEEPSLEEP: return "deep sleep wake";
    case ESP_RST_BROWNOUT: return "brownout";
    case ESP_RST_SDIO: return "SDIO reset";
    default: return "unknown";
  }
}

uint32_t loopStackFreeBytes() {
  return static_cast<uint32_t>(uxTaskGetStackHighWaterMark(nullptr)) *
         static_cast<uint32_t>(sizeof(StackType_t));
}

void logRuntime(const char* point) {
  Serial.printf(
      "[runtime] %s heap=%u largest=%u psram=%u loop_stack_free=%u\n",
      point, static_cast<unsigned>(ESP.getFreeHeap()),
      static_cast<unsigned>(
          heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)),
      static_cast<unsigned>(ESP.getFreePsram()),
      static_cast<unsigned>(loopStackFreeBytes()));
}

bool polishLanguage() {
  return settingsStore.current().assistantLanguage == AssistantLanguage::Polish;
}

String languageCode() {
  return String(assistantLanguageCode(settingsStore.current().assistantLanguage));
}

String eventText(PersonalityEvent event) {
  const DeviceSettings& settings = settingsStore.current();
  return personalityLine(event, settings.assistantLanguage, settings.playfulPersonality, esp_random());
}

String greetingText() { return eventText(PersonalityEvent::Greeting); }
String idleFarewell() { return eventText(PersonalityEvent::Idle); }

bool playfulEnglish() {
  return !polishLanguage() && settingsStore.current().playfulPersonality;
}

bool spokenRepliesEnabled() {
  return settingsStore.current().spokenReplies;
}

UiAssistantState assistantUiState() {
  const DeviceSettings& settings = settingsStore.current();
  UiAssistantState state;
  state.model = settings.activeChatModel();
  state.visionModel = settings.visionModel;
  state.activeVoice = !settings.usesLocalAi() ? String("Gateway voice")
      : polishLanguage() ? localAi.resolvedTtsModel(true)
      : settings.activeTtsModel().indexOf("voicedesign") >= 0 ? String("Designed voice")
      : settings.activeTtsVoice();
  state.eventRemarks = settings.eventRemarks;
  state.modelNotice = modelNotice;
  state.speechNotice = speechNotice;
  state.directBackend = settings.usesLocalAi();
  state.language = assistantLanguageName(settings.assistantLanguage);
  state.spokenReplies = settings.spokenReplies;
  state.playfulPersonality = playfulEnglish();
  state.continuousConversation = settings.continuousConversation;
  state.visionAutoApply = settings.visionAutoApply;
  state.standbyMinutes = settings.standbyMinutes;
  return state;
}

UiControlState controlsFromSettings() {
  const DeviceSettings& saved = settingsStore.current();
  UiControlState state;
  state.brightness = saved.brightness;
  state.volume = saved.volume;
  state.whiteLed = saved.whiteLed;
  state.rgbPreset = saved.rgbPreset;
  state.rgbLastPreset = saved.rgbLastPreset;
  return state;
}

void noteInteraction() { lastInteractionAt = millis(); }

void applyRgbPreset(const uint8_t preset) {
  switch (preset % 7U) {
    case 0: boardPower.setRgb(0, 0, 0); break;
    case 1: boardPower.setRgb(0, 150, 220); break;
    case 2: boardPower.setRgb(125, 35, 210); break;
    case 3: boardPower.setRgb(0, 55, 220); break;
    case 4: boardPower.setRgb(0, 190, 70); break;
    case 5: boardPower.setRgb(230, 90, 0); break;
    default: boardPower.setRgb(220, 15, 10); break;
  }
}

void applyControls() {
  const uint8_t backlight = static_cast<uint8_t>(
      (static_cast<uint16_t>(controls.brightness) * 255U) / 100U);
  boardPower.setBacklight(backlight);
  boardPower.setSensorLed(controls.whiteLed);
  applyRgbPreset(controls.rgbPreset);
  audio.setVolume(controls.volume);
  Serial.printf("[controls] brightness=%u volume=%u white=%s rgb=%u\n",
                static_cast<unsigned>(controls.brightness),
                static_cast<unsigned>(controls.volume),
                controls.whiteLed ? "on" : "off",
                static_cast<unsigned>(controls.rgbPreset));
}

bool saveControls() {
  String error;
  if (!settingsStore.saveControls(controls.brightness, controls.volume,
                                  controls.whiteLed, controls.rgbPreset, error)) {
    Serial.println("[settings] control save failed: " + error);
    return false;
  }
  return true;
}


void updateServiceStateFromRuntime() {
  services.wifi = WiFi.status() == WL_CONNECTED;
  if (!services.wifi) {
    gatewayReady = false;
    services.server = false;
    services.ai = false;
    services.vision = false;
    services.stt = false;
    services.tts = false;
    services.diagnostic = "Wi-Fi not connected";
  }
}

void clearPendingCapture() {
  pendingCameraFrame.reset();
  pendingCameraInfo = CameraFrameInfo{};
  pendingCapturePurpose = PendingCapturePurpose::None;
  pendingVoiceTranscript = "";
  captureConfirmStartedAt = 0;
  lastCaptureCountdown = 255;
}

bool isGameScreen() {
  const UiScreen screen = display.screen();
  return screen == UiScreen::GameMenu || screen == UiScreen::ReflexGame || screen == UiScreen::GameSummary;
}

void clearGameState() {
  reflexGame.reset();
  gameExitRequested = false;
  gameReplayRequested = false;
}

void clearConversationContext() {
  previousConversationUser = "";
  previousConversationAnswer = "";
  turnsUntilInvitation = static_cast<uint8_t>(3U + esp_random() % 3U);
  lastTurnWasInference = false;
}

void stopVoiceSession() {
  clearConversationContext();
  voiceSessionActive = false;
  voiceListenScheduled = false;
  voiceListenAt = 0;
  unclearTranscripts = 0;
  idleNudges = 0;
  pendingChoice = CompanionOffer::None;
  deferredChoiceAction = UiAction::None;
  choiceFromIdle = choiceSpeaking = false;
  choiceExpiresAt = 0;
  audio.cancelMicrophone();
}

void showHome() {
  updateServiceStateFromRuntime();
  stopVoiceSession();
  clearGameState();
  previewEnabled = false;
  clearPendingCapture();
  display.showHome(services, settingsStore.current().deviceName);
  noteInteraction();
}

void showRecoverableError(const String& message) {
  Serial.println("[error] " + message);
  previewEnabled = false;
  stopVoiceSession();
  clearPendingCapture();
  display.showError(message);
  busy = false;
  noteInteraction();
}

bool connectWifi(const bool showProgress);
bool refreshGateway(const bool showProgress);

void runConfigPortal(const String& reason) {
  busy = true;
  previewEnabled = false;
  stopVoiceSession();
  clearGameState();
  camera.end();
  boardPower.setSpeakerMuted(true);

  String error;
  if (!configPortal.begin(error)) {
    Serial.println("[setup] failed: " + error);
    busy = false;
    showRecoverableError(error);
    return;
  }

  display.showPortal(configPortal.apSsid(), configPortal.apPassword(),
                     settingsStore.current().adminPasswordIsDefault());
  Serial.printf("[setup] reason=%s\n", reason.c_str());
  Serial.printf("[setup] SSID=%s\n", configPortal.apSsid().c_str());
  Serial.println("[setup] URL=http://192.168.4.1");
  while (configPortal.handle()) {
    display.tick();
    const UiAction action = display.pollAction();
    if (!configPortal.restartPending() &&
        (action == UiAction::BackHome || action == UiAction::Back)) {
      Serial.println("[setup] setup AP closed from touchscreen");
      break;
    }
  }
  configPortal.end();

  busy = false;
  services = UiServiceState{};
  if (settingsStore.hasNetworkConfiguration()) {
    if (WiFi.status() != WL_CONNECTED) connectWifi(false);
    if (!clientReady) {
      if (localAi.begin(settingsStore.current(), error)) {
        clientReady = true;
      } else {
        Serial.println("[local-ai] configuration error after setup window: " + error);
      }
    }
    if (clientReady && WiFi.status() == WL_CONNECTED) refreshGateway(false);
  }
  applyControls();
  showHome();
}

bool connectWifi(const bool showProgress) {
  if (!settingsReady) return false;
  const DeviceSettings& settings = settingsStore.current();

  if (showProgress) {
    display.showStartup("Connecting to private Wi-Fi...", services, 52);
  }
  Serial.printf("[wifi] connecting to SSID=%s\n", settings.wifiSsid.c_str());

  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.setSleep(false);
  WiFi.begin(settings.wifiSsid.c_str(), settings.wifiPassword.c_str());

  const uint32_t startedAt = millis();
  while (WiFi.status() != WL_CONNECTED &&
         millis() - startedAt < app_config::WIFI_CONNECT_TIMEOUT_MS) {
    display.tick();
    delay(40);
  }

  services.wifi = WiFi.status() == WL_CONNECTED;
  if (!services.wifi) {
    Serial.printf("[wifi] connection failed, status=%d\n",
                  static_cast<int>(WiFi.status()));
    return false;
  }

  Serial.printf("[wifi] connected, IP=%s, RSSI=%d dBm\n",
                WiFi.localIP().toString().c_str(), WiFi.RSSI());
  local_facts::configureClock(settings);
  return true;
}

bool refreshGateway(const bool showProgress) {
  if (!clientReady || WiFi.status() != WL_CONNECTED) {
    gatewayReady = false;
    services = UiServiceState{};
    services.wifi = WiFi.status() == WL_CONNECTED;
    services.diagnostic = services.wifi ? "Open Setup AP to configure LocalAI"
                                        : "Wi-Fi not connected";
    return false;
  }

  if (showProgress) {
    display.showBusy("HEALTH", "Checking configured AI and voice services...");
  }

  String error;
  gatewayReady = localAi.healthCheck(error);
  const GatewayCapabilities& caps = localAi.capabilities();
  services.wifi = true;
  services.server = gatewayReady;
  services.ai = gatewayReady && caps.aiReady;
  services.vision = gatewayReady && caps.visionReady;
  services.stt = gatewayReady && caps.sttReady;
  services.tts = gatewayReady && caps.ttsReady;
  lastGatewayAttempt = millis();

  if (!gatewayReady) {
    services.diagnostic = error.length() ? error : String("Local API check failed");
    Serial.println("[local-ai] health check failed: " + services.diagnostic);
    return false;
  }

  services.diagnostic = "HTTP " + String(localAi.lastHttpStatus()) + ": API OK";
  if (!services.ai) services.diagnostic += " | " + caps.aiError;
  else if (services.chatCheck) services.diagnostic += " | Chat: " + lastChatError;
  if (!services.vision) services.diagnostic += " | Vision missing";
  else if (services.visionCheck) services.diagnostic += " | Vision check";
  if (!services.stt) services.diagnostic += " | STT missing";
  if (spokenRepliesEnabled()) {
    if (!services.tts) services.diagnostic += " | TTS missing: " + localAi.resolvedTtsModel(polishLanguage());
    else if (services.ttsCheck) services.diagnostic += " | " + speechNotice;
  }
  if (services.ai && services.vision && services.stt && services.tts &&
      !services.chatCheck && !services.visionCheck && !services.ttsCheck) {
    services.diagnostic += " | Models listed";
  }
  Serial.println("[local-ai] " + services.diagnostic);
  if (caps.aiError.length()) Serial.println("[chat] " + caps.aiError);
  if (caps.visionError.length()) Serial.println("[vision] " + caps.visionError);
  if (caps.voiceError.length()) Serial.println("[voice] " + caps.voiceError);
  return true;
}

bool ensureGatewayReady(const bool requireVoice = false,
                        const bool requireVision = false) {
  if (WiFi.status() != WL_CONNECTED && !connectWifi(false)) {
    updateServiceStateFromRuntime();
    showRecoverableError("Wi-Fi not connected. Open Setup AP to check the network.");
    return false;
  }
  const bool modelMissing = requireVoice ? !services.stt
                           : requireVision ? !services.vision : !services.ai;
  if (!clientReady || !gatewayReady || modelMissing ||
      millis() - lastGatewayAttempt >= app_config::SERVER_RETRY_INTERVAL_MS) {
    refreshGateway(false);
  }
  if (!gatewayReady) {
    showRecoverableError(services.diagnostic);
    return false;
  }
  // STT and on-device commands can run even if a chat model is missing.
  if (!requireVoice && (requireVision ? !services.vision : !services.ai)) {
    const GatewayCapabilities& caps = localAi.capabilities();
    const String detail = requireVision ? caps.visionError : caps.aiError;
    showRecoverableError(detail.length() ? detail : String("Selected model is not ready. Open Setup AP."));
    return false;
  }
  if (requireVoice && !services.stt) {
    showRecoverableError("STT model not ready: " + settingsStore.current().sttModel +
                         ". Check installed models in Setup AP.");
    return false;
  }
  return true;
}

bool ensureCameraReady(const bool showBusyScreen) {
  if (camera.ready()) return true;
  if (showBusyScreen) {
    display.showBusy("CAMERA", "Starting the local preview...");
  }
  logRuntime("before camera init");
  String error;
  if (!camera.begin(error)) {
    logRuntime("camera init failed");
    showRecoverableError(error);
    return false;
  }
  logRuntime("after camera init");
  return true;
}

bool userCancelCallback(void*) {
  display.tick();
  if (display.consumeAnyTouch()) return true;
  if (digitalRead(board::ACTION_BUTTON) == LOW) {
    buttonConsumedByBlockingOperation = true;
    return true;
  }
  return false;
}

// Speech interruptions have a different meaning from stopping recording.
// A Back touch remains navigation, not a request to open the microphone.
bool speechCancelCallback(void*) {
  display.tick();
  UiAction action = UiAction::None;
  if (display.consumeAnyTouch(&action)) {
    if (choiceSpeaking) {
      if (action == UiAction::ChoiceYes || action == UiAction::ChoiceNo ||
          action == UiAction::Back || action == UiAction::BackHome) {
        deferredChoiceAction = action;
        return true;
      }
      return false;
    }
    speechBackRequested = action == UiAction::Back || action == UiAction::BackHome;
    return true;
  }
  if (digitalRead(board::ACTION_BUTTON) == LOW) {
    buttonConsumedByBlockingOperation = true;
    if (choiceSpeaking) deferredChoiceAction = UiAction::Back;
    return true;
  }
  return false;
}

void audioLevelCallback(void*, const uint8_t levelPercent,
                        const bool speechDetected) {
  display.updateListeningLevel(levelPercent, speechDetected);
  display.tick();
}

bool playAudioId(const String& audioId, bool& interrupted) {
  interrupted = false;
  if (!spokenRepliesEnabled()) return true;
  if (!audioId.length()) {
    services.ttsCheck = true;
    speechNotice = "TTS returned no audio ID.";
    return false;
  }
  OwnedBuffer speech;
  String error;
  if (!localAi.downloadAudio(audioId, speech, error)) {
    Serial.println("[audio] download failed: " + error);
    services.ttsCheck = true;
    speechNotice = "Download: " + error;
    services.diagnostic = speechNotice;
    return false;
  }
  display.setConversationStatus(voiceSessionActive ? "Speaking | Tap to interrupt" : "Speaking | Tap to stop", voiceSessionActive);
  if (!audio.playWavInterruptible(speech.data(), speech.size(), error,
                                  speechCancelCallback, nullptr, interrupted)) {
    Serial.println("[audio] playback failed: " + error);
    services.ttsCheck = true;
    speechNotice = "Playback: " + error;
    services.diagnostic = speechNotice;
    return false;
  }
  services.ttsCheck = false;
  services.tts = true;
  speechNotice = interrupted ? "Playback stopped." : "Audio sent to speaker.";
  return true;
}

// Split only at valid UTF-8 boundaries. Prefer a sentence, then a word.
// This also bounds the memory required for each audio response.
size_t speechChunkEnd(const String& text, const size_t offset, const size_t limit) {
  size_t end = std::min<size_t>(text.length(), offset + limit);
  if (end == text.length()) return end;
  while (end > offset && (static_cast<uint8_t>(text[end]) & 0xC0U) == 0x80U) --end;
  size_t sentence = 0, space = 0;
  for (size_t i = offset; i < end; ++i) {
    const char c = text[i];
    if (c == ' ' || c == '\n' || c == '\t') space = i + 1U;
    if ((c == '.' || c == '!' || c == '?' || c == '\n') &&
        (i + 1U == text.length() || text[i+1U] == ' ' || text[i+1U] == '\n') &&
        i + 1U - offset >= 28U) sentence = i + 1U;
  }
  // Avoid making a tiny first chunk just because its sentence ends early.
  if (sentence >= offset + limit / 2U) return sentence;
  if (space > offset + limit / 3U) return space;
  return end;
}

String boundedContext(const String& text, const size_t limit) {
  if (text.length() <= limit) return text;
  // A hard UTF-8-safe bound; do not keep large model replies in RAM.
  size_t end = limit;
  while (end && (static_cast<uint8_t>(text[end]) & 0xC0U) == 0x80U) --end;
  return text.substring(0, end);
}

String speechGuardKey(const String& input) {
  String value = input;
  value.toLowerCase();
  value.replace("ą", "a"); value.replace("ć", "c"); value.replace("ę", "e");
  value.replace("ł", "l"); value.replace("ń", "n"); value.replace("ó", "o");
  value.replace("ś", "s"); value.replace("ź", "z"); value.replace("ż", "z");
  value.replace("'", ""); value.replace("’", "");
  value.replace(".", " "); value.replace(",", " "); value.replace("?", " ");
  value.replace("!", " "); value.replace(":", " "); value.replace(";", " ");
  value.replace("/", " "); value.replace("\\", " "); value.replace("-", " ");
  value.replace("(", " "); value.replace(")", " "); value.replace("[", " ");
  value.replace("]", " "); value.replace("\"", " ");
  while (value.indexOf("  ") >= 0) value.replace("  ", " ");
  value.trim();
  return value;
}

bool guardContainsWord(const String& text, const String& expected) {
  int start = 0;
  while (start < static_cast<int>(text.length())) {
    int end = text.indexOf(' ', start);
    if (end < 0) end = text.length();
    if (text.substring(start, end) == expected) return true;
    start = end + 1;
  }
  return false;
}

bool likelySpeakerEcho(const String& transcript, const String& spoken) {
  const String heard = speechGuardKey(transcript);
  const String said = speechGuardKey(spoken);
  if (!heard.length() || !said.length()) return false;
  if (heard == said) return true;

  uint8_t words = 0;
  for (size_t i = 0; i < heard.length();) {
    while (i < heard.length() && heard[i] == ' ') ++i;
    if (i >= heard.length()) break;
    ++words;
    const int next = heard.indexOf(' ', static_cast<int>(i));
    if (next < 0) break;
    i = static_cast<size_t>(next + 1);
  }

  // Do not block useful one-line follow-ups that may also appear in Vivi's
  // previous sentence. They are valid user turns, not speaker feedback.
  static const char* interactive[] = {
      "tell me more", "go on", "keep going", "continue", "yes please",
      "play again", "another joke", "say more", "more please",
      "powiedz wiecej", "mow dalej", "kontynuuj", "tak prosze", "jeszcze jeden zart"};
  for (const char* phrase : interactive) if (heard == phrase) return false;

  // A single common word such as "hello", "yes" or "more" must never be
  // discarded merely because Vivi used it. Only a narrow set of words which
  // are often returned by STT from the device's own local-tool replies is safe.
  if (words == 1U) {
    static const char* echoProne[] = {
        "time", "clock", "weather", "temperature", "poland", "game", "number", "vivi"};
    if (!guardContainsWord(said, heard)) return false;
    for (const char* word : echoProne) if (heard == word) return true;
    return false;
  }
  static const char* shortEchoPhrases[] = {
      "the time", "current time", "local time", "time now", "the weather",
      "current weather", "quick touch", "the game", "configured time"};
  for (const char* phrase : shortEchoPhrases) {
    if (heard != phrase) continue;
    if (said.indexOf(heard) >= 0) return true;
    if ((heard == "the time" && guardContainsWord(said, "time")) ||
        (heard == "the weather" && guardContainsWord(said, "weather")) ||
        (heard == "the game" && guardContainsWord(said, "game"))) return true;
  }

  if (words >= 3U && heard.length() >= 8U &&
      (said.indexOf(heard) >= 0 || heard.indexOf(said) >= 0)) return true;

  static const char* stopWords[] = {"a","an","the","and","or","to","of","in","on","is","it","my","your",
      "i","you","me","we","this","that","now","please","well","so","for","with","do","can","im","its"};
  auto isStop = [&](const String& word) {
    for (const char* stop : stopWords) if (word == stop) return true;
    return false;
  };
  uint8_t content = 0, matched = 0;
  int start = 0;
  while (start < static_cast<int>(heard.length()) && words <= 12U) {
    int end = heard.indexOf(' ', start);
    if (end < 0) end = heard.length();
    const String word = heard.substring(start, end);
    if (word.length() && !isStop(word)) {
      ++content;
      if (guardContainsWord(said, word)) ++matched;
    }
    start = end + 1;
  }
  // Requiring at least three content words avoids suppressing short natural
  // answers such as "hello Vivi" or "tell me more" while still catching a
  // transcribed fragment of the speaker's full time/weather response.
  return words <= 12U && content >= 3U && matched == content;
}

// Separate guard for Polish inflection, diacritics and common Whisper silence artifacts.
String polishGuardKey(String text) {
  text.replace("Ą", "ą"); text.replace("Ć", "ć"); text.replace("Ę", "ę");
  text.replace("Ł", "ł"); text.replace("Ń", "ń"); text.replace("Ó", "ó");
  text.replace("Ś", "ś"); text.replace("Ź", "ź"); text.replace("Ż", "ż");
  text.replace("\r", " "); text.replace("\n", " "); text.replace("\t", " ");
  text.replace("…", " "); text.replace("–", " "); text.replace("—", " ");
  text.replace("„", " "); text.replace("”", " ");
  return speechGuardKey(text);
}
bool polishSilenceArtifact(const String& heard) {
  return heard == "dziekuje za uwage" || heard == "dziekuje za ogladanie" ||
      heard == "dzieki za ogladanie" || heard == "do zobaczenia w nastepnym odcinku" ||
      heard == "napisy stworzone przez spolecznosc amara org" || heard == "napisy amara org";
}
bool polishEcho(const String& heard, const String& spoken) {
  if (!heard.length() || !spoken.length()) return false;
  if (heard == spoken) return true;
  // Short, deliberate answers and follow-ups may also occur in a prior reply.
  static const char* useful[] = {"tak", "nie", "prosze", "tak prosze", "nie dziekuje", "mow dalej",
      "powiedz wiecej", "kontynuuj", "jeszcze jeden zart", "jeszcze raz", "czesc", "hej", "dziekuje"};
  for (const char* phrase : useful) if (heard == phrase) return false;
  const String paddedHeard = " " + heard + " ";
  const String paddedSpoken = " " + spoken + " ";
  if (heard.indexOf(' ') >= 0 && (paddedSpoken.indexOf(paddedHeard) >= 0 ||
      (spoken.length() >= 12 && paddedHeard.indexOf(paddedSpoken) >= 0))) return true;
  static const char* stop[] = {"a","i","o","w","z","do","na","sie","to","jest","sa","co","czy","jak",
      "ten","ta","te","nie","ze","po","za","od","dla","ja","ty","mnie","ciebie","moj","twoj"};
  unsigned words=0, matched=0;
  for (int start=0; start < static_cast<int>(heard.length());) {
    int end = heard.indexOf(' ', start);
    if (end < 0) end = heard.length();
    const String word = heard.substring(start,end);
    bool common = word.length() < 3;
    for (const char* item : stop) if (word == item) common = true;
    if (!common) { ++words; if (guardContainsWord(spoken,word)) ++matched; }
    start = end+1;
  }
  return words >= 3 && matched >= 3 && matched * 5U >= words * 4U;
}

// Keep Polish speech plain and pronounceable without altering English or the displayed text.
String polishSpeechText(String speech) {
  speech.replace("**", ""); speech.replace("__", ""); speech.replace("`", "");
  speech.replace("\r", " "); speech.replace("\n", " "); speech.replace("\t", " ");
  while (speech.indexOf("  ") >= 0) speech.replace("  ", " ");
  speech.trim();
  return speech;
}

void rememberConversation(const String& question, const String& answer) {
  if (!voiceSessionActive || !question.length() || !answer.length()) return;
  previousConversationUser = boundedContext(question, app_config::CHAT_CONTEXT_QUESTION_BYTES);
  previousConversationAnswer = boundedContext(answer, app_config::CHAT_CONTEXT_ANSWER_BYTES);
}

bool speakText(const String& text, bool& interrupted, const uint16_t timeoutMs = 0) {
  interrupted = false;
  speechBackRequested = false;
  if (!spokenRepliesEnabled() || controls.volume == 0 || text.length() == 0) return true;
  if (!clientReady || WiFi.status() != WL_CONNECTED) {
    services.ttsCheck = true;
    speechNotice = "TTS: Wi-Fi/API not ready.";
    return false;
  }
  // Keep normal replies in one natural WAV, without the old forced short first
  // chunk. Exceptional longer replies use bounded chunks. Never truncate the
  // text or start the mic before playback ends (unless the user takes the turn).
  const bool plSpeech = polishLanguage();
  String cleanedPolish;
  if (plSpeech) cleanedPolish = polishSpeechText(text);
  const String& spokenText = plSpeech ? cleanedPolish : text;
  size_t offset = 0;
  size_t limit = app_config::TTS_CHUNK_BYTES;
  while (offset < spokenText.length()) {
    const size_t end = speechChunkEnd(spokenText, offset, limit);
    if (end <= offset) {
      services.ttsCheck = true;
      speechNotice = "TTS: invalid text boundary.";
      return false;
    }
    String speech = spokenText.substring(offset, end);
    speech.trim();
    if (!speech.length()) { offset = end; continue; }
    // Touch/BOOT interrupts even between chunks. The HTTP request itself is
    // synchronous; a touch made while waiting is handled before playback.
    if (speechCancelCallback(nullptr)) { interrupted = true; return true; }
    String audioId;
    String error;
    const uint32_t started = millis();
    display.setConversationStatus("Preparing speech...", voiceSessionActive);
    if (!localAi.synthesize(speech, languageCode(), false, audioId, error, timeoutMs)) {
      // Reduce the chunk only when the actual WAV is too big, not for HTTP,
      // model or timeout errors. Keep the smaller limit for the remaining text
      // to avoid repeating an expensive failed synthesis at each boundary.
      if (limit > app_config::TTS_MIN_CHUNK_BYTES &&
          speech.length() > app_config::TTS_MIN_CHUNK_BYTES &&
          error.indexOf("audio size limit") >= 0) {
        limit = std::max<size_t>(app_config::TTS_MIN_CHUNK_BYTES, speech.length() / 2U);
        Serial.println("[audio] WAV too large; reducing speech chunk limit");
        continue;
      }
      Serial.println("[audio] local TTS unavailable: " + error);
      services.ttsCheck = true;
      speechNotice = polishLanguage() ? String("PL TTS: ") + error : String("TTS: ") + error;
      services.diagnostic = speechNotice;
      return false;
    }
    Serial.printf("[latency] TTS chunk ready in %lu ms; text_bytes=%u\n",
                  static_cast<unsigned long>(millis() - started), static_cast<unsigned>(speech.length()));
    const bool playbackOk = playAudioId(audioId, interrupted);
    if (plSpeech) {
      lastPolishSpoken = boundedContext(spokenText, 2000U);
      lastPolishSpeechEndedAt = millis();
    }
    if (!playbackOk) return false;
    // Keep only text, never audio. This blocks the speaker or a stale STT
    // result from feeding the same answer back into continuous conversation.
    lastSpokenForEchoGuard = boundedContext(speech, app_config::CHAT_CONTEXT_ANSWER_BYTES);
    lastSpeechEndedAt = millis();
    if (interrupted) return true;
    offset = end;
  }
  return true;
}

// Automatic speech is optional, direct-LocalAI only, and never starts the mic.
// A tap or screen transition before the debounce expires cancels stale remarks.
bool queueRemark(const PersonalityEvent event) {
  const DeviceSettings& settings = settingsStore.current();
  if (!settingsReady || !settings.usesLocalAi() || !settings.eventRemarks ||
      !settings.spokenReplies || !controls.volume || !clientReady || !gatewayReady ||
      !services.tts || services.ttsCheck || WiFi.status() != WL_CONNECTED ||
      voiceSessionActive || standbyActive || busy ||
      (event != PersonalityEvent::Boot && !playfulEnglish())) return false;
  if (event == PersonalityEvent::DarkLens && remarkPending) return false;
  if (remarkSpokenBefore && millis() - lastRemarkAt < 8000U) return false;
  pendingRemark = event;
  remarkScreen = display.screen();
  remarkQueuedAt = millis();
  remarkPending = true;
  return true;
}

void processRemark() {
  if (!remarkPending || millis() - remarkQueuedAt < 450U) return;
  remarkPending = false;
  const DeviceSettings& settings = settingsStore.current();
  if (display.screen() != remarkScreen || busy || standbyActive || voiceSessionActive ||
      pendingCapturePurpose != PendingCapturePurpose::None || !settings.eventRemarks ||
      !settings.spokenReplies || !controls.volume || !gatewayReady || !services.tts ||
      services.ttsCheck || WiFi.status() != WL_CONNECTED ||
      (pendingRemark != PersonalityEvent::Boot && !playfulEnglish())) return;
  const bool boot = pendingRemark == PersonalityEvent::Boot;
  const bool playful = playfulEnglish();
  uint32_t bootHistory = boot ? settingsStore.loadBootReplyHistory(playful, settings.assistantLanguage) : 0U;
  const String line = boot
      ? bootPersonalityLine(settings.assistantLanguage, playful, esp_random(), bootHistory)
      : eventText(pendingRemark);
  if (!line.length()) return;
  busy = true;
  bool interrupted = false;
  Serial.println("[voice] automatic remark");
  // Shorter socket inactivity timeout for incidental comments; ordinary speech
  // retains the existing timeout. VoiceDesign may need longer on first load.
  const bool spoken = speakText(line, interrupted, boot ? 0 : 12000);
  if (boot && spoken && !settingsStore.saveBootReplyHistory(playful, settings.assistantLanguage, bootHistory)) {
    Serial.println("[voice] could not persist startup reply history");
  }
  busy = false;
  lastRemarkAt = millis();
  remarkSpokenBefore = true;
}

void syncSelectedTts() {
  if (!settingsStore.current().usesLocalAi()) return;
  services.tts = gatewayReady && localAi.hasModelList() &&
      localAi.isModelListed(localAi.resolvedTtsModel(polishLanguage()));
  services.ttsCheck = false;
  speechNotice = services.tts ? "Test the selected voice." : "Check TTS model in Setup AP.";
  if (polishLanguage()) speechNotice = services.tts
      ? String("PL: Test selected voice.")
      : String("PL TTS missing. Setup AP > Detect LocalAI.");
}

void scheduleNextVoiceListen(const uint32_t delayMs =
                                 app_config::CONTINUOUS_LISTEN_DELAY_MS) {
  if (!voiceSessionActive) return;
  voiceListenScheduled = true;
  uint32_t wait = delayMs;
  if (polishLanguage() && lastPolishSpeechEndedAt) {
    const uint32_t elapsed = millis() - lastPolishSpeechEndedAt;
    // Let amplifier/room decay finish before enabling the microphone again.
    if (elapsed < 2200U) wait = std::max<uint32_t>(wait, 2200U - elapsed);
  }
  voiceListenAt = millis() + wait;
  display.setConversationStatus("Next question soon", true);
}

// Implemented after the local/LLM response helpers below.
bool maybeOfferChoice();
void offerChoice(CompanionOffer offer, bool idle);
void openGame();
void startReflexGame();
void finishIdleVoiceSession();
void completeVoiceTurn(const bool interrupted, const bool speechOk) {
  // A tap/BOOT while talking is a request to take the conversational turn.
  // Wait briefly for BOOT release, then acknowledge before opening the mic.
  if (interrupted && speechBackRequested) {
    busy = false;
    showHome();
    return;
  }
  if (interrupted && voiceSessionActive) {
    const uint32_t started = millis();
    while (digitalRead(board::ACTION_BUTTON) == LOW && millis() - started < 1500U) delay(15);
    if (digitalRead(board::ACTION_BUTTON) == HIGH) {
      bool stopAgain = false;
      display.setConversationStatus("Your turn...", true);
      const bool ackOk = speakText(eventText(PersonalityEvent::Interrupt), stopAgain);
      if (stopAgain && speechBackRequested) {
        busy = false;
        showHome();
        return;
      }
      if (!stopAgain) {
        busy = false;
        noteInteraction();
        scheduleNextVoiceListen(150U);
        if (!ackOk) display.setConversationStatus("TTS check | Your turn", true);
        return;
      }
    }
  }
  busy = false;
  noteInteraction();
  if (voiceSessionActive && settingsStore.current().continuousConversation &&
      !interrupted && speechOk) {
    if (!maybeOfferChoice()) scheduleNextVoiceListen();
  } else {
    stopVoiceSession();
    display.setConversationStatus(interrupted ? "Mic off | Speech stopped"
                                      : !speechOk ? (polishLanguage() ? speechNotice : String("TTS failed | Ask again"))
                                                  : "Mic off | Ask again", false);
  }
}

void presentAssistantResponse(const AssistantResponse& response,
                              const ConversationKind kind) {
  Serial.printf("[assistant] request=%s model=%s answer_chars=%u transcript_chars=%u\n",
      response.requestId.c_str(), response.model.c_str(),
      static_cast<unsigned>(response.text.length()),
      static_cast<unsigned>(response.transcript.length()));
  lastConversationKind = kind;
  const bool isVoice = kind == ConversationKind::Voice;
  if (isVoice) {
    if (!polishLanguage() || !response.polishTranslationFailed)
      rememberConversation(response.transcript, response.text);
    else clearConversationContext();
    lastTurnWasInference = true;
  }
  // Never wait for TTS generation or playback before displaying the answer.
  const bool willSpeak = spokenRepliesEnabled() && controls.volume > 0;
  display.showConversation(response.transcript, response.text,
                           isVoice ? "Ask again" : "New view",
                           willSpeak ? "Preparing speech..." : "Local AI answer");
  display.setConversationStatus(willSpeak ? "Preparing speech..." : "Local AI answer",
                                isVoice && voiceSessionActive);
  bool interrupted = false;
  const bool speechOk = polishLanguage() && response.polishTranslationFailed
      ? speakText("Nie udało mi się przetłumaczyć odpowiedzi. Oryginał jest na ekranie.", interrupted)
      : speakText(response.text, interrupted);
  if (isVoice) {
    completeVoiceTurn(interrupted, speechOk);
  } else {
    busy = false;
    if (interrupted && speechBackRequested) { showHome(); return; }
    noteInteraction();
    display.setConversationStatus(interrupted ? "Speech stopped | Text ready" : !speechOk ? (polishLanguage() ? speechNotice : String("TTS failed | Text ready")) : "Local AI answer", false);
  }
}

void presentLocalVoiceResult(const String& transcript, const String& answer) {
  lastConversationKind = ConversationKind::Voice;
  lastTurnWasInference = false;
  rememberConversation(transcript, answer);
  const bool willSpeak = spokenRepliesEnabled() && controls.volume > 0;
  display.showConversation(transcript, answer, "Ask again", "On-device reply");
  display.setConversationStatus(willSpeak ? "Preparing speech..." : "On-device reply",
                                voiceSessionActive);
  bool interrupted = false;
  const bool speechOk = speakText(answer, interrupted);
  completeVoiceTurn(interrupted, speechOk);
}

void enterStandby() {
  remarkPending = false;
  resetLensState();
  Serial.println("[standby] entering low-activity display mode");
  stopVoiceSession();
  clearGameState();
  previewEnabled = false;
  clearPendingCapture();
  camera.end();
  display.showStandby();
  delay(260);
  boardPower.setBacklight(0);
  standbyActive = true;
  busy = false;
}

void wakeFromStandby() {
  if (!standbyActive) return;
  const uint8_t backlight = static_cast<uint8_t>(
      (static_cast<uint16_t>(controls.brightness) * 255U) / 100U);
  boardPower.setBacklight(backlight);
  standbyActive = false;
  delay(80);
  showHome();
  Serial.println("[standby] awake");
}

void applyVoiceDeviceCommand(const DeviceCommand& command,
                             bool& standbyRequested) {
  standbyRequested = false;
  switch (command.type) {
    case DeviceCommandType::Brightness:
      controls.brightness = static_cast<uint8_t>(command.value);
      break;
    case DeviceCommandType::Volume:
      controls.volume = static_cast<uint8_t>(command.value);
      break;
    case DeviceCommandType::WhiteLed:
      controls.whiteLed = command.value != 0;
      break;
    case DeviceCommandType::RgbPreset:
      controls.rgbPreset = static_cast<uint8_t>(command.value);
      if (controls.rgbPreset > 0) controls.rgbLastPreset = controls.rgbPreset;
      break;
    case DeviceCommandType::Standby:
      standbyRequested = true;
      return;
    case DeviceCommandType::None:
      return;
  }
  applyControls();
  saveControls();
}

void runAssistantQuery(const String& imageId, const String& transcript,
                       const ConversationKind kind) {
  busy = true;
  const bool hasImage = imageId.length() > 0;
  if (display.screen() == UiScreen::Conversation) {
    display.setConversationStatus("Thinking locally...", voiceSessionActive);
  } else {
    display.showBusy("LOCAL AI", hasImage ? "Analyzing the confirmed camera frame..."
                                         : "Answering your question locally...");
  }
  const bool voiceTextTurn = kind == ConversationKind::Voice && !hasImage;
  const bool detailed = voiceTextTurn && (wantsDetailedReply(transcript) ||
      (voiceSessionActive && acceptsDetailOffer(transcript, previousConversationAnswer)));
  String prompt = hasImage ? (transcript.length() > 0
                                  ? app_config::VOICE_WITH_VISION_PROMPT
                                  : app_config::VISION_PROMPT)
                           : detailed ? app_config::VOICE_DETAIL_PROMPT : app_config::VOICE_PROMPT;
  prompt += app_config::VIVI_IDENTITY_PROMPT;
  if (playfulEnglish()) prompt += app_config::PLAYFUL_PROMPT;
  if (voiceTextTurn) prompt += " Answer now. Do not offer future actions or invent confirmations.";
  if (polishLanguage()) {
    // Build Polish requests independently; don't make a small multilingual
    // model follow a long English instruction with a Polish suffix.
    prompt = String(app_config::POLISH_IDENTITY_PROMPT) +
        (hasImage ? app_config::POLISH_VISION_PROMPT : detailed ? app_config::POLISH_DETAIL_PROMPT
                                                             : app_config::POLISH_VOICE_PROMPT);
  }
  AssistantResponse response;
  String error;
  const uint32_t started = millis();
  // Always separate inference from TTS. This also applies to the compatibility
  // gateway, whose existing speech endpoint can synthesize after text arrives.
  if (!localAi.ask(imageId, transcript, prompt,
                   hasImage && localAi.usesLocalAi()
                       ? settingsStore.current().visionModel
                       : settingsStore.current().activeChatModel(), languageCode(),
                   false, response, error,
                   voiceTextTurn && voiceSessionActive ? previousConversationUser : String(),
                   voiceTextTurn && voiceSessionActive ? previousConversationAnswer : String())) {
    if (hasImage) services.visionCheck = true;
    else { services.chatCheck = true; lastChatError = error; }
    // Inference failure is not a failed health check of the whole API.
    // Wi-Fi loss is the only immediate reason to clear all service flags.
    updateServiceStateFromRuntime();
    services.diagnostic = (hasImage ? String("Vision: ") : String("Chat: ")) + error;
    if (polishLanguage()) services.diagnostic = (hasImage ? String("PL Vision [") + settingsStore.current().visionModel : String("PL Chat [") + settingsStore.current().activeChatModel()) + "]: " + error;
    Serial.println("[assistant] " + services.diagnostic);
    stopVoiceSession();
    busy = false;
    lastConversationKind = kind;
    display.showConversation(transcript,
                             polishLanguage() ? services.diagnostic : error,
                             kind == ConversationKind::Voice ? "Ask again" : "New view",
                             "Model check | Mic off");
    // In Polish mode, a working TTS can explain a failed inference without
    // pretending the chat succeeded. Never reopen the mic or read raw errors.
    if (polishLanguage() && gatewayReady && services.tts && spokenRepliesEnabled() && controls.volume > 0) {
      busy = true;
      bool interrupted = false;
      speakText("Nie udało mi się uzyskać odpowiedzi. Sprawdź komunikat na ekranie.", interrupted);
      busy = false;
      if (interrupted && speechBackRequested) { showHome(); return; }
      display.setConversationStatus("Model check | Mic off", false);
    }
    noteInteraction();
    return;
  }
  // A successful inference proves the requested modality worked, even if its
  // model was installed after the most recent discovery check.
  gatewayReady = true;
  services.server = true;
  services.wifi = WiFi.status() == WL_CONNECTED;
  if (hasImage) {
    services.vision = true;
    services.visionCheck = false;
  } else {
    services.ai = true;
    services.chatCheck = false;
    lastChatError = "";
  }
  services.diagnostic = hasImage ? "Vision inference OK" : "Chat inference OK";
  Serial.printf("[latency] assistant text ready in %lu ms\n",
                static_cast<unsigned long>(millis() - started));
  presentAssistantResponse(response, kind);
}

void captureForConfirmation(const PendingCapturePurpose purpose,
                            const String& voiceTranscript = "") {
  if (busy) return;
  busy = true;
  previewEnabled = false;
  clearPendingCapture();

  if (!ensureCameraReady(false)) {
    busy = false;
    return;
  }

  display.showBusy("CAMERA", "Capturing one frame for confirmation...");
  OwnedBuffer rawFrame;
  CameraFrameInfo info;
  String error;
  logRuntime("before still capture");
  if (!camera.captureRawFrame(rawFrame, info, error)) {
    showRecoverableError(error);
    return;
  }
  logRuntime("after still capture");

  pendingCameraFrame = std::move(rawFrame);
  pendingCameraInfo = info;
  pendingCapturePurpose = purpose;
  pendingVoiceTranscript = voiceTranscript;
  const bool autoApply =
      purpose == PendingCapturePurpose::Voice &&
      settingsStore.current().visionAutoApply;
  display.showCaptureConfirmation(
      services, purpose == PendingCapturePurpose::Voice, autoApply,
      autoApply ? 3 : 0,
      purpose == PendingCapturePurpose::Voice
          ? "Retake now or let auto-apply continue."
          : "Check the image before sending it.");
  if (pendingCameraFrame.size() <= kRawFrameHeaderBytes ||
      !display.drawCameraFrame(pendingCameraFrame.data() + kRawFrameHeaderBytes,
                               pendingCameraInfo.width,
                               pendingCameraInfo.height)) {
    showRecoverableError(
        "The captured frame could not be shown for confirmation.");
    return;
  }
  captureConfirmStartedAt = millis();
  lastCaptureCountdown = 3;
  Serial.printf("[camera] confirmation frame ready: purpose=%u bytes=%u auto=%s\n",
                static_cast<unsigned>(purpose),
                static_cast<unsigned>(pendingCameraFrame.size()),
                autoApply ? "yes" : "no");
  busy = false;
  noteInteraction();
}

bool uploadPendingFrame(String& imageId, String& transcript,
                        PendingCapturePurpose& purpose, String& error) {
  imageId = "";
  transcript = pendingVoiceTranscript;
  purpose = pendingCapturePurpose;
  if (purpose == PendingCapturePurpose::None || pendingCameraFrame.empty()) {
    error = "No confirmed camera frame is available.";
    return false;
  }

  display.showBusy("LOCAL VISION", "Sending the confirmed frame securely...");
  const bool uploaded = localAi.uploadRawFrame(
      pendingCameraFrame.data(), pendingCameraFrame.size(), imageId, error);
  clearPendingCapture();
  logRuntime(uploaded ? "after frame upload" : "frame upload failed");
  return uploaded;
}

void confirmPendingCapture() {
  if (busy || pendingCapturePurpose == PendingCapturePurpose::None) return;
  busy = true;
  previewEnabled = false;

  if (!ensureGatewayReady(false, true)) {
    busy = false;
    return;
  }

  String imageId;
  String transcript;
  String error;
  PendingCapturePurpose purpose = PendingCapturePurpose::None;
  if (!uploadPendingFrame(imageId, transcript, purpose, error)) {
    showRecoverableError(error);
    return;
  }

  if (purpose == PendingCapturePurpose::Vision) {
    runAssistantQuery(imageId, "", ConversationKind::Vision);
  } else if (purpose == PendingCapturePurpose::Voice) {
    runAssistantQuery(imageId, transcript, ConversationKind::Voice);
  } else {
    showRecoverableError("The confirmed frame had no pending action.");
  }
}

void retakePendingCapture() {
  const PendingCapturePurpose purpose = pendingCapturePurpose;
  const String transcript = pendingVoiceTranscript;
  clearPendingCapture();
  captureForConfirmation(purpose == PendingCapturePurpose::None
                             ? PendingCapturePurpose::Vision
                             : purpose,
                         transcript);
}

void startVoiceConversation(const bool playGreeting) {
  if (busy) return;
  busy = true;
  previewEnabled = false;
  clearPendingCapture();
  if (display.screen() == UiScreen::Conversation) {
    display.setConversationStatus("Checking speech service...", false);
  } else {
    display.showBusy("VOICE", "Checking local speech services...");
  }
  if (!ensureGatewayReady(true)) {
    busy = false;
    return;
  }
  if (playGreeting || !voiceSessionActive) clearConversationContext();
  voiceSessionActive = true;
  voiceListenScheduled = false;
  unclearTranscripts = 0;
  lastHandledTranscriptKey = "";
  lastHandledTranscriptAt = 0;
  if (polishLanguage()) polishManualListen = !playGreeting;
  suppressedEchoes = 0;
  idleNudges = 0;
  lastConversationKind = ConversationKind::Voice;
  if (playGreeting) {
    const String greeting = greetingText();
    rememberConversation(polishLanguage() ? String("Zacznij rozmowę.") : String("Start a conversation."), greeting);
    const bool willSpeak = spokenRepliesEnabled() && controls.volume > 0;
    display.showConversation("", greeting, "Ask again",
                             willSpeak ? "Preparing greeting..." : "Ready for your question");
    display.setConversationStatus(willSpeak ? "Preparing greeting..." : "Ready for your question", true);
    bool interrupted = false;
    const bool speechOk = speakText(greeting, interrupted);
    if (!speechOk) display.setConversationStatus("TTS check | Ready to listen", true);
    if (interrupted) {
      completeVoiceTurn(true, speechOk);
      return;
    }
  }
  busy = false;
  noteInteraction();
  scheduleNextVoiceListen(playGreeting ? 350U : 50U);
}

void finishVoiceSession(const String& message = "") {
  stopVoiceSession();
  busy = false;
  if (display.screen() == UiScreen::Conversation) {
    display.setConversationStatus("Mic off | Ask again", false);
  } else {
    display.showVoice(services, includeCameraInVoice, false,
                      message.length() > 0 ? message : "Conversation stopped.",
                      spokenRepliesEnabled());
  }
  noteInteraction();
}

void finishIdleVoiceSession() {
  // The confirmation screens have no microphone, and the final goodbye must
  // never reopen it. Restore the last answer rather than replacing it.
  const String lastUser = previousConversationUser;
  const String lastAnswer = previousConversationAnswer;
  const String farewell = idleFarewell();
  const bool wasChoice = display.screen() == UiScreen::CompanionChoice;
  stopVoiceSession();
  busy = true;
  if (wasChoice) display.showConversation(lastUser, lastAnswer.length() ? lastAnswer : farewell, "Ask again", "Mic off | I'm nearby");
  display.setConversationStatus("Mic off | I'm nearby", false);
  bool interrupted = false;
  const bool speechOk = speakText(farewell, interrupted);
  if (interrupted && speechBackRequested) { busy = false; showHome(); return; }
  display.setConversationStatus(speechOk ? "Mic off | I'm nearby" : "Mic off | TTS check", false);
  busy = false;
  noteInteraction();
}

// All new interactions are allow-listed and independent of model output.
// No microphone is active while a touch choice, game or game voice cache is open.
String companionLocalAnswer(CompanionIntent intent) {
  const DeviceSettings& settings = settingsStore.current();
  switch (intent) {
    case CompanionIntent::Identity:
      if (polishLanguage()) return "Jestem Vivi, twoją osobistą asystentką na ESP32. Mam głos i kamerę, ale nie jestem człowiekiem.";
      if (playfulEnglish()) {
        switch (esp_random()%3U) {
          case 0: return "I'm Vivi, your very personal desk assistant. All circuits, no human body, and a rather delightful attitude.";
          case 1: return "I'm Vivi, your little local assistant. A camera, a voice and more personality than strictly necessary.";
          default: return "I'm Vivi, your very personal assistant. I run on electronics, darling, not coffee.";
        }
      }
      return "I'm Vivi, your local ESP32 desk assistant, with a camera and a voice. I'm not a human.";
    case CompanionIntent::Capabilities: {
      if (polishLanguage()) return String("Jestem Vivi. Mogę rozmawiać, analizować zdjęcia, opowiadać żarty, podawać godzinę, losować liczby, liczyć, uruchomić grę oraz sterować światłem, jasnością i głośnością. ") +
          (settings.weatherEnabled ? "Sprawdzam także aktualną pogodę." : "Pogodę możesz włączyć w ustawieniach.");
      String text = "I can chat, look at confirmed pictures, tell jokes, check the time, play Quick Touch, pick numbers, do basic maths, and control my lights, brightness, volume and standby.";
      text += settings.weatherEnabled ? " I can check the weather too." : " Enable weather in setup for current conditions.";
      if (playfulEnglish()) text += " Quite a catch, aren't I?";
      return text;
    }
    case CompanionIntent::Joke:
      return companionJoke(settings.assistantLanguage, playfulEnglish(), esp_random());
    case CompanionIntent::Clock:
    case CompanionIntent::Weather:
      if (!local_facts::clockValid() && clientReady && WiFi.status() == WL_CONNECTED) {
        display.setConversationStatus("Synchronizing clock...", voiceSessionActive);
        refreshGateway(false);
      }
      if (intent == CompanionIntent::Clock) return local_facts::timeReply(settings, playfulEnglish());
      display.setConversationStatus("Checking weather...", voiceSessionActive);
      return local_facts::weatherReply(settings, playfulEnglish());
    case CompanionIntent::Forecast:
      return polishLanguage() ? String("Na razie znam tylko aktualną pogodę dla ustawionej lokalizacji, nie prognozę.") :
          String("I can check current weather for the configured location, not a future forecast. I'm witty, not psychic.");
    default: return "";
  }
}

void offerChoice(CompanionOffer offer, bool idle) {
  if (!voiceSessionActive || offer == CompanionOffer::None) return;
  voiceListenScheduled = false;
  audio.cancelMicrophone();
  pendingChoice = offer;
  choiceFromIdle = idle;
  deferredChoiceAction = UiAction::None;
  busy = true;
  const bool lastChance = idle && idleNudges >= 2;
  String question = (polishLanguage() && offer == CompanionOffer::Game)
      ? String("Chcesz zagrać w krótką grę zręcznościową po angielsku? Dotknij Yes lub No.")
      : lastChance ? companionLastChanceText(offer, esp_random())
                   : companionOfferText(offer, playfulEnglish(), esp_random());
  display.showCompanionChoice(lastChance ? "LAST CHANCE" : idle ? "STILL HERE?" : "VIVI ASKS", question);
  choiceSpeaking = true;
  bool interrupted = false;
  speakText(question, interrupted);
  choiceSpeaking = false;
  // Timer starts after speech. A Yes/No received during speech is retained and
  // handled by the main loop, not swallowed as a generic interruption.
  choiceExpiresAt = millis() + kChoiceTimeoutMs;
  busy = false;
  noteInteraction();
}

bool maybeOfferChoice() {
  if (!playfulEnglish() || !settingsStore.current().conversationOffers ||
      !settingsStore.current().continuousConversation || !voiceSessionActive) return false;
  if (turnsUntilInvitation > 0) --turnsUntilInvitation;
  if (turnsUntilInvitation > 0) return false;
  turnsUntilInvitation = static_cast<uint8_t>(3U + esp_random() % 3U);
  CompanionOffer choices[5] = {CompanionOffer::Joke, CompanionOffer::Game, CompanionOffer::Clock};
  size_t count = 3;
  if (settingsStore.current().weatherEnabled) choices[count++] = CompanionOffer::Weather;
  if (lastTurnWasInference) choices[count++] = CompanionOffer::More;
  offerChoice(choices[esp_random() % count], false);
  return true;
}

void restoreConversationForChoice() {
  display.showConversation(previousConversationUser,
      previousConversationAnswer.length() ? previousConversationAnswer : greetingText(),
      "Ask again", "Mic off | Your turn");
}

void handleCompanionChoice(bool accepted, bool expired = false) {
  if (pendingChoice == CompanionOffer::None || display.screen() != UiScreen::CompanionChoice) return;
  const CompanionOffer offer = pendingChoice;
  const bool idle = choiceFromIdle;
  pendingChoice = CompanionOffer::None;
  deferredChoiceAction = UiAction::None;
  choiceFromIdle = false;
  if (!accepted) {
    if (idle) {
      if (expired && idleNudges < 2) {
        ++idleNudges;
        const CompanionOffer last = esp_random() % 2U ? CompanionOffer::Joke : CompanionOffer::Game;
        offerChoice(last, true);
      } else {
        finishIdleVoiceSession();
      }
      return;
    }
    // Refusing a conversational suggestion is not refusing the whole session.
    restoreConversationForChoice();
    busy = false;
    if (settingsStore.current().continuousConversation) scheduleNextVoiceListen(200U);
    else { stopVoiceSession(); display.setConversationStatus("Mic off | Ask again", false); }
    return;
  }
  idleNudges = 0;
  turnsUntilInvitation = static_cast<uint8_t>(3U + esp_random() % 3U);
  if (offer == CompanionOffer::Game) { openGame(); startReflexGame(); return; }
  restoreConversationForChoice();
  if (offer == CompanionOffer::KeepTalking) {
    busy = false;
    scheduleNextVoiceListen(200U);
    return;
  }
  if (offer == CompanionOffer::More) {
    runAssistantQuery("", "Tell me more", ConversationKind::Voice);
    return;
  }
  CompanionIntent intent = offer == CompanionOffer::Joke ? CompanionIntent::Joke :
      offer == CompanionOffer::Clock ? CompanionIntent::Clock : CompanionIntent::Weather;
  const String label = offer == CompanionOffer::Joke ? "Tell me a joke" :
      offer == CompanionOffer::Clock ? "Tell me the time" : "Current weather";
  busy = true;
  String answer = companionLocalAnswer(intent);
  // Occasionally acknowledge a confirmed local offer in the same WAV as the
  // answer. No extra synthesis request, delay, or invented device action.
  if (playfulEnglish() && answer.length() && esp_random() % 3U == 0U)
    answer = companionAcceptedText(esp_random()) + " " + answer;
  presentLocalVoiceResult(label, answer);
}

void updateCompanionChoice() {
  if (busy || pendingChoice == CompanionOffer::None) return;
  if (display.screen() != UiScreen::CompanionChoice) {
    stopVoiceSession();
    return;
  }
  const UiAction action = deferredChoiceAction;
  deferredChoiceAction = UiAction::None;
  if (action == UiAction::ChoiceYes) handleCompanionChoice(true);
  else if (action == UiAction::ChoiceNo) handleCompanionChoice(false);
  else if (action == UiAction::Back || action == UiAction::BackHome) showHome();
  else if (static_cast<int32_t>(millis() - choiceExpiresAt) >= 0) handleCompanionChoice(false, true);
}

void handleNoSpeech() {
  if (playfulEnglish() && settingsStore.current().conversationOffers &&
      settingsStore.current().continuousConversation && voiceSessionActive && idleNudges < 2) {
    ++idleNudges;
    offerChoice(idleNudges == 1 ? CompanionOffer::KeepTalking :
                (esp_random() % 2U ? CompanionOffer::Joke : CompanionOffer::Game), true);
    return;
  }
  finishIdleVoiceSession();
}

bool gameSpeechEnabled() {
  return spokenRepliesEnabled() && controls.volume > 0;
}

void selectGameVoiceCache() {
  const auto& settings = settingsStore.current();
  const bool playful = playfulEnglish();
  // Invalidate only on changes that affect generated game audio. No IP,
  // password or key is written to the cache. Include the exact original lines.
  uint64_t key=14695981039346656037ULL;
  key=GameVoiceCache::fingerprint(key, "vivi-game-audio-v2");
  key=GameVoiceCache::fingerprint(key, aiBackendName(settings.backend));
  key=GameVoiceCache::fingerprint(key, playful ? settings.playfulTtsModel : settings.ttsModel);
  key=GameVoiceCache::fingerprint(key, playful ? settings.ttsVoice : settings.neutralTtsVoice);
  if (playful) key=GameVoiceCache::fingerprint(key, settings.playfulVoiceInstructions.length() ?
      settings.playfulVoiceInstructions : String(app_config::VIVI_VOICE_INSTRUCTIONS));
  for(uint8_t i=0;i<GameVoiceCache::kCount;++i)
    key=GameVoiceCache::fingerprint(key, GameVoiceCache::line(playful,i));
  gameVoiceCache.select(playful,key);
}

bool canPrepareGameVoices() {
  return gameSpeechEnabled() && clientReady && WiFi.status() == WL_CONNECTED;
}

void showGameMenu(const String& notice = "") {
  display.showGameMenu(gameVoiceCache.count(), GameVoiceCache::kCount, canPrepareGameVoices(), notice);
}

void openGame() {
  stopVoiceSession();
  clearGameState();
  clearPendingCapture();
  previewEnabled = false;
  remarkPending = false;
  busy = false;
  selectGameVoiceCache();
  showGameMenu(!gameSpeechEnabled() ? String("Speech muted. Silent play.") : String());
  noteInteraction();
}

void exitGame() {
  clearGameState();
  busy = false;
  display.showVoice(services, includeCameraInVoice, false, "Game finished. Mic is off.", spokenRepliesEnabled());
  noteInteraction();
}

bool ensureGameVoices(String& error) {
  if (!gameSpeechEnabled()) return true;
  selectGameVoiceCache();
  // Validate complete WAVs before the timer starts. Missing/corrupt clips are
  // synthesized once, then saved locally. No network request during a game.
  const bool playful=playfulEnglish();
  localAi.applyVoiceProfile(playful);
  bool ok=true;
  for (uint8_t i=0;i<GameVoiceCache::kCount;++i) {
    OwnedBuffer clip;
    if (gameVoiceCache.load(i,clip)) continue;
    if (!canPrepareGameVoices()) { error="Connect LocalAI to prepare voices."; ok=false; break; }
    display.showBusy("VIVI GAME VOICE", "Preparing " + String(i+1U) + "/" + String(GameVoiceCache::kCount) + ". Tap to cancel.",
                     static_cast<uint8_t>(i*100U/GameVoiceCache::kCount));
    if (userCancelCallback(nullptr)) { error="Preparation paused. Tap Start to resume."; ok=false; break; }
    String id;
    if (!localAi.synthesize(GameVoiceCache::line(playful,i), "en", false, id, error, 60000U) ||
        !localAi.downloadAudio(id,clip,error) || !gameVoiceCache.store(i,std::move(clip),error)) {
      Serial.println("[game] voice cache: " + error);
      ok=false; break;
    }
    if (userCancelCallback(nullptr)) { error="Preparation paused. Tap Start to resume."; ok=false; break; }
  }
  localAi.applyVoiceProfile(settingsStore.current().playfulPersonality);
  if (ok) {
    // Confirm persisted data is readable, not just counted from file names.
    for (uint8_t i=0;i<GameVoiceCache::kCount;++i) {
      OwnedBuffer clip;
      if (!gameVoiceCache.load(i,clip)) { error="Cached speech could not be read."; ok=false; break; }
    }
  }
  return ok;
}

void prepareGameVoices() {
  if (display.screen() != UiScreen::GameMenu) return;
  busy=true;
  String error;
  const bool ok=ensureGameVoices(error);
  busy=false;
  if (!ok) { speechNotice=error; Serial.println("[game] " + error); }
  showGameMenu(!gameSpeechEnabled() ? String("Speech muted. Enable Speech first.") :
      ok ? (gameVoiceCache.persistent() ? String("Voices ready on device.") : String("Voices ready (RAM only).")) :
      boundedContext(error,95));
  noteInteraction();
}

bool gameAudioCancelCallback(void*) {
  UiAction action = UiAction::None;
  if (display.consumeAnyTouch(&action)) {
    if (action == UiAction::Back || action == UiAction::BackHome || action == UiAction::ExitGame) {
      gameExitRequested = true;
      return true;
    }
    if (display.screen() == UiScreen::GameSummary && action == UiAction::ReplayGame) {
      gameReplayRequested = true;
      return true;
    }
  }
  if (digitalRead(board::ACTION_BUTTON) == LOW) {
    buttonConsumedByBlockingOperation = true;
    gameExitRequested = true;
    return true;
  }
  return false;
}

bool playGameVoice(uint8_t slot) {
  if (!gameSpeechEnabled()) return true;
  OwnedBuffer clip;
  String error;
  bool interrupted=false;
  busy=true;
  bool ok=gameVoiceCache.load(slot,clip);
  if(ok) ok=audio.playWavInterruptible(clip.data(),clip.size(),error,gameAudioCancelCallback,nullptr,interrupted);
  busy=false;
  if(gameExitRequested) { exitGame(); return false; }
  if(gameReplayRequested && ok) return true;
  if(!ok || interrupted) {
    if(!ok && !error.length()) error="Local game voice missing or invalid.";
    speechNotice=error;
    Serial.println("[game] playback: " + error);
    // Do not play any beep as a substitute for speech. Re-open the game menu
    // to retry preparation or explicitly mute speech for a silent game.
    reflexGame.reset();
    showGameMenu("Voice failed. Retry Start, or mute Speech.");
    noteInteraction();
    return false;
  }
  return true;
}

void startReflexGame() {
  if (display.screen() != UiScreen::GameMenu && display.screen() != UiScreen::GameSummary) return;
  stopVoiceSession();
  gameExitRequested=false;
  gameReplayRequested=false;
  busy=true;
  String error;
  const bool ok=ensureGameVoices(error);
  busy=false;
  if(!ok) {
    speechNotice=error;
    Serial.println("[game] " + error);
    showGameMenu(boundedContext(error,95));
    noteInteraction();
    return;
  }
  const uint8_t intro = gameVoiceRotation.next(playfulEnglish(), GameVoiceCue::Intro, esp_random());
  display.showGameFeedback(GameVoiceCache::line(playfulEnglish(),intro), 0, QuickTouchGame::kRounds, 0, true);
  if(!playGameVoice(intro)) return;
  // Only begin target timing once speech has ended.
  reflexGame.begin(millis());
  noteInteraction();
}

void finishGameRound(GameFeedback feedback) {
  if (reflexGame.phase != QuickTouchGame::Phase::Target) return;
  const uint32_t now = millis();
  if (reflexGame.due(now)) feedback = GameFeedback::Miss;
  const bool hit = feedback == GameFeedback::Hit;
  if (!reflexGame.resolve(hit, now)) return;
  const GameVoiceCue cue = feedback == GameFeedback::Hit ? GameVoiceCue::Hit :
      feedback == GameFeedback::Trap ? GameVoiceCue::Trap : GameVoiceCue::Miss;
  const uint8_t slot = gameVoiceRotation.next(playfulEnglish(), cue, esp_random());
  const String reaction=GameVoiceCache::line(playfulEnglish(),slot);
  display.showGameFeedback(reaction, reflexGame.round, QuickTouchGame::kRounds, reflexGame.score, hit);
  if(!playGameVoice(slot)) return;
  // No network access, model request, or beeps during a round.
  reflexGame.armFeedback(millis());
  noteInteraction();
}

void updateReflexGame() {
  if (busy || display.screen() != UiScreen::ReflexGame || !reflexGame.active() || !reflexGame.due(millis())) return;
  if (reflexGame.phase == QuickTouchGame::Phase::Target) { finishGameRound(GameFeedback::Miss); return; }
  if (reflexGame.nextRound(esp_random(), esp_random())) {
    display.showGameRound(reflexGame.round, QuickTouchGame::kRounds, reflexGame.score, reflexGame.target, reflexGame.trap);
    reflexGame.armTarget(millis());
  } else {
    const GameVoiceCue cue = reflexGame.score>=QuickTouchGame::kRounds-1U ? GameVoiceCue::High :
        reflexGame.score>=QuickTouchGame::kRounds/2U ? GameVoiceCue::Medium : GameVoiceCue::Low;
    const uint8_t slot = gameVoiceRotation.next(playfulEnglish(), cue, esp_random());
    display.showGameSummary(reflexGame.score, QuickTouchGame::kRounds, GameVoiceCache::line(playfulEnglish(),slot));
    if(!playGameVoice(slot)) return;
    if (gameReplayRequested) {
      gameReplayRequested = false;
      startReflexGame();
      return;
    }
  }
  noteInteraction();
}

// Translate a narrowly parsed local integer command to a concise spoken reply.
bool localNumberAnswer(const String& transcript, String& answer) {
  String text=transcript;
  text.replace("ą","a"); text.replace("ć","c"); text.replace("ę","e"); text.replace("ł","l");
  text.replace("ń","n"); text.replace("ó","o"); text.replace("ś","s"); text.replace("ź","z"); text.replace("ż","z");
  text.replace("Ą","a"); text.replace("Ć","c"); text.replace("Ę","e"); text.replace("Ł","l");
  text.replace("Ń","n"); text.replace("Ó","o"); text.replace("Ś","s"); text.replace("Ź","z"); text.replace("Ż","z");
  text.replace("’","'");
  using namespace number_commands;
  const Answer result=handle(std::string(text.c_str()),numberMemory,esp_random);
  const bool pl=polishLanguage(), playful=playfulEnglish();
  const String value=String(result.value);
  switch(result.result) {
    case Result::NotHandled: return false;
    case Result::Picked:
      answer=pl ? "Wylosowałam " + value + "." : "I picked " + value + (playful ? ". Your move, darling." : "."); break;
    case Result::Calculated:
      answer=pl ? "Wynik to " + value + "." : "Now it's " + value + (playful ? ". Look at us, doing maths together." : "."); break;
    case Result::Remembered:
      answer=pl ? "Moja ostatnia liczba to " + value + "." : "My last number is " + value + "."; break;
    case Result::NoNumber:
      answer=pl ? "Najpierw poproś mnie o wylosowanie liczby." : "Ask me to pick a number first."; break;
    case Result::BadRange:
      answer=pl ? "Podaj prawidłowy zakres liczb całkowitych." : "Give me a valid integer range, for example between 1 and 100."; break;
    case Result::BadOperation:
      answer=pl ? "Nie zmieniłam ostatniej liczby. Powiedz na przykład: dodaj trzy do niej." :
          (playful ? "I kept my last number safe. Try: add three to it, darling." :
                     "I kept the last number. Try: add three to it."); break;
    default:
      answer=pl ? "Obsługuję wyniki całkowite od minus miliona do miliona, bez dzielenia przez zero." : "I can do whole-number results within a million, but no dividing by zero."; break;
  }
  return true;
}

void listenForOneUtterance() {
  if (!voiceSessionActive || busy) return;
  busy = true;
  voiceListenScheduled = false;
  // Preserve the last assistant answer. The microphone status is just a
  // short header line with a Stop button, not a replacement screen.
  if (display.screen() != UiScreen::Conversation) {
    display.showConversation("", greetingText(), "Ask again", "Starting microphone...");
  }
  display.setConversationStatus("Starting microphone...", true);
  OwnedBuffer recordedWav;
  String error;
  if (!audio.prepareMicrophone(error)) {
    showRecoverableError(error);
    return;
  }
  display.setConversationStatus("Listening | Mic on", true, true);
  const bool plCapture = polishLanguage();
  const bool plAutomatic = plCapture && !polishManualListen;
  polishManualListen = false;
  const uint32_t captureStartedAt = millis();
  const bool plAfterSpeech = plAutomatic && lastPolishSpeechEndedAt != 0 &&
      captureStartedAt - lastPolishSpeechEndedAt <= 45000U;
  const AudioCaptureResult capture = audio.captureUtterance(
      recordedWav, error, userCancelCallback, audioLevelCallback, nullptr, plAutomatic);
  if (capture == AudioCaptureResult::Cancelled) {
    finishVoiceSession();
    return;
  }
  if (capture == AudioCaptureResult::NoSpeech) {
    handleNoSpeech();
    return;
  }
  if (capture != AudioCaptureResult::Success) {
    showRecoverableError(error);
    return;
  }

  display.setConversationStatus("Transcribing locally...", true);
  const uint32_t sttStarted = millis();
  String audioId;
  if (!localAi.uploadAudio(recordedWav.data(), recordedWav.size(), audioId, error)) {
    showRecoverableError(error);
    return;
  }
  recordedWav.reset();
  String transcript;
  if (!localAi.transcribe(audioId, languageCode(), transcript, error)) {
    Serial.println("[voice] transcription rejected: " + error);
    if (error != "No clear speech was recognized by LocalAI." &&
        error != "No clear speech was recognized.") {
      showRecoverableError(polishLanguage() ? String("STT (polski): ") + error : error);
      return;
    }
    ++unclearTranscripts;
    if (voiceSessionActive && settingsStore.current().continuousConversation &&
        unclearTranscripts < app_config::MAX_UNCLEAR_TRANSCRIPTS) {
      busy = false;
      scheduleNextVoiceListen(350U);
      display.setConversationStatus("Not clear | Try again", true);
    } else {
      finishIdleVoiceSession();
    }
    return;
  }
  unclearTranscripts = 0;
  idleNudges = 0;
  services.stt = true;
  services.server = true;
  gatewayReady = true;
  Serial.printf("[latency] STT ready in %lu ms; transcript bytes=%u\n",
                static_cast<unsigned long>(millis() - sttStarted),
                static_cast<unsigned>(transcript.length()));

  const uint32_t transcriptNow = millis();
  const String transcriptKey = plCapture ? polishGuardKey(transcript) : speechGuardKey(transcript);
  if (plCapture) {
    const bool echo = plAfterSpeech && polishEcho(transcriptKey, polishGuardKey(lastPolishSpoken));
    const bool duplicate = plAutomatic && lastHandledTranscriptKey.length() &&
        transcriptKey == lastHandledTranscriptKey && transcriptKey != "tak" && transcriptKey != "nie" &&
        transcriptKey != "powiedz wiecej" && transcriptKey != "mow dalej" && transcriptKey != "jeszcze raz";
    // Repeated clock/weather commands may differ by one STT word. Compare only these
    // two narrowly defined local intents, never arbitrary questions or jokes.
    const CompanionIntent currentIntent = companionIntent(transcriptKey, "");
    const CompanionIntent oldIntent = companionIntent(lastHandledTranscriptKey, "");
    const bool repeatedFact = plAfterSpeech && lastHandledTranscriptKey.length() &&
        (currentIntent == CompanionIntent::Clock || currentIntent == CompanionIntent::Weather) &&
        currentIntent == oldIntent;
    if (plAutomatic && (echo || duplicate || repeatedFact || polishSilenceArtifact(transcriptKey))) {
      Serial.println("[voice] Polish feedback/silence blocked; mic off");
      finishVoiceSession();
      display.setConversationStatus("PL: echo blocked | Ask again", false);
      return;
    }
  }
  const bool recentSpeakerOutput = lastSpeechEndedAt != 0 &&
      transcriptNow - lastSpeechEndedAt <= app_config::SPEECH_ECHO_GUARD_MS;
  const bool speakerEcho = recentSpeakerOutput &&
      likelySpeakerEcho(transcript, lastSpokenForEchoGuard);
  const bool duplicateTranscript = lastHandledTranscriptAt != 0 &&
      transcriptNow - lastHandledTranscriptAt <= app_config::DUPLICATE_TRANSCRIPT_GUARD_MS &&
      transcriptKey.length() && transcriptKey == lastHandledTranscriptKey;
  if (!plCapture && (speakerEcho || duplicateTranscript)) {
    ++suppressedEchoes;
    Serial.printf("[voice] suppressed %s transcript: %s\n",
                  speakerEcho ? "speaker-echo" : "duplicate", transcript.c_str());
    busy = false;
    if (suppressedEchoes >= app_config::MAX_SUPPRESSED_ECHOES) {
      finishVoiceSession("Repeated audio was blocked.");
      display.setConversationStatus("Mic off | Repeated audio blocked", false);
    } else {
      display.setConversationStatus("Ignored speaker echo | Listening again", true);
      scheduleNextVoiceListen(900U);
    }
    return;
  }
  suppressedEchoes = 0;
  lastHandledTranscriptKey = transcriptKey;
  lastHandledTranscriptAt = transcriptNow;
  Serial.println("[voice] transcript: " + transcript);
  noteInteraction();

  String polishCommand;
  const bool pl = polishLanguage();
  if (pl) {
    // Arduino String::toLowerCase handles ASCII, not UTF-8 Polish capitals.
    polishCommand = transcript;
    polishCommand.replace("Ą", "ą"); polishCommand.replace("Ć", "ć");
    polishCommand.replace("Ę", "ę"); polishCommand.replace("Ł", "ł");
    polishCommand.replace("Ń", "ń"); polishCommand.replace("Ó", "ó");
    polishCommand.replace("Ś", "ś"); polishCommand.replace("Ź", "ź");
    polishCommand.replace("Ż", "ż");
  }
  const String& commandTranscript = pl ? polishCommand : transcript;
  if (isStopConversationIntent(commandTranscript)) {
    stopVoiceSession();
    presentLocalVoiceResult(transcript, idleFarewell());
    return;
  }

  // Explicit local tools take precedence over fuzzy hardware matching and
  // chat. They report the actual outcome, not a model's imagined action.
  const CompanionIntent intent = companionIntent(commandTranscript, previousConversationAnswer);
  if (intent != CompanionIntent::None &&
      (intent == CompanionIntent::Capabilities || intent == CompanionIntent::Identity ||
       intent == CompanionIntent::Game || !isVisionIntent(commandTranscript))) {
    if (intent == CompanionIntent::Game) { openGame(); startReflexGame(); }
    else presentLocalVoiceResult(transcript, companionLocalAnswer(intent));
    return;
  }
  String numericAnswer;
  if (!isVisionIntent(commandTranscript) && localNumberAnswer(commandTranscript,numericAnswer)) {
    presentLocalVoiceResult(transcript,numericAnswer);
    return;
  }

  DeviceCommand command;
  if (parseDeviceCommand(commandTranscript, settingsStore.current().assistantLanguage, command)) {
    bool standbyRequested = false;
    applyVoiceDeviceCommand(command, standbyRequested);
    Serial.printf("[controls] voice command accepted confidence=%u approximate=%s\n",
                  static_cast<unsigned>(command.confidence), command.approximate ? "yes" : "no");
    if (standbyRequested) stopVoiceSession();
    presentLocalVoiceResult(transcript, command.acknowledgement);
    if (standbyRequested) {
      delay(250);
      enterStandby();
    }
    return;
  }

  if (includeCameraInVoice || isVisionIntent(commandTranscript)) {
    busy = false;
    captureForConfirmation(PendingCapturePurpose::Voice, transcript);
    return;
  }

  // Local replies never go to the LLM, and never override explicit vision or
  // hardware intents. STT and optional TTS still use the configured server.
  String quickAnswer;
  if (quickAssistantReply(commandTranscript, settingsStore.current().assistantLanguage,
                          settingsStore.current().playfulPersonality,
                          esp_random(), quickAnswer)) {
    presentLocalVoiceResult(transcript, quickAnswer);
    return;
  }
  runAssistantQuery("", transcript, ConversationKind::Voice);
}

void setControlAndRedraw(const UiAction action) {
  const UiControlState previous = controls;
  switch (action) {
    case UiAction::BrightnessDown:
      controls.brightness = controls.brightness <= 10
                                ? 10
                                : static_cast<uint8_t>(controls.brightness - 10U);
      break;
    case UiAction::BrightnessUp:
      controls.brightness = static_cast<uint8_t>(
          std::min<unsigned>(100U, static_cast<unsigned>(controls.brightness) + 10U));
      break;
    case UiAction::VolumeDown:
      controls.volume = controls.volume <= 10
                            ? 0
                            : static_cast<uint8_t>(controls.volume - 10U);
      break;
    case UiAction::VolumeUp:
      controls.volume = static_cast<uint8_t>(
          std::min<unsigned>(100U, static_cast<unsigned>(controls.volume) + 10U));
      break;
    case UiAction::ToggleWhiteLed:
      controls.whiteLed = !controls.whiteLed;
      break;
    case UiAction::CycleRgbColor: {
      uint8_t preset = controls.rgbPreset > 0 ? controls.rgbPreset
                                              : controls.rgbLastPreset;
      preset = preset >= 6 ? 1 : static_cast<uint8_t>(preset + 1U);
      controls.rgbPreset = preset;
      controls.rgbLastPreset = preset;
      break;
    }
    case UiAction::ToggleRgb:
      if (controls.rgbPreset > 0) {
        controls.rgbLastPreset = controls.rgbPreset;
        controls.rgbPreset = 0;
      } else {
        controls.rgbPreset =
            controls.rgbLastPreset >= 1 && controls.rgbLastPreset <= 6
                ? controls.rgbLastPreset
                : 1;
      }
      break;
    default:
      return;
  }

  applyControls();
  const bool saved = saveControls();
  switch (display.screen()) {
    case UiScreen::Brightness: display.showBrightness(controls); break;
    case UiScreen::Volume: display.showVolume(controls); break;
    case UiScreen::WhiteLed: display.showWhiteLed(controls); break;
    case UiScreen::Rgb: display.showRgb(controls); break;
    default: break;
  }
  if (saved && (previous.brightness != controls.brightness || previous.volume != controls.volume ||
      previous.whiteLed != controls.whiteLed || previous.rgbPreset != controls.rgbPreset)) {
    queueRemark(action == UiAction::ToggleWhiteLed
        ? (controls.whiteLed ? PersonalityEvent::LightOn : PersonalityEvent::LightOff)
        : PersonalityEvent::Saved);
  }
}

bool updateAssistantPreferences(const String& model,
                                const AssistantLanguage language,
                                const bool continuousConversation,
                                const bool visionAutoApply,
                                const uint8_t standbyMinutes) {
  String error;
  const bool modelChanged = model != settingsStore.current().aiModel;
  const bool languageChanged = language != settingsStore.current().assistantLanguage;
  if (!settingsStore.saveAssistantPreferences(
          model, language, continuousConversation, visionAutoApply,
          standbyMinutes, error)) {
    Serial.println("[settings] assistant preference save failed: " + error);
    return false;
  }
  if (modelChanged && settingsStore.hasNetworkConfiguration()) {
    services.chatCheck = false;
    lastChatError = "";
    services.visionCheck = false;
    clientReady = localAi.begin(settingsStore.current(), error);
    gatewayReady = false;
    refreshGateway(false);
  } else if (languageChanged) {
    clearConversationContext();
    localAi.applyLanguage(language);
    // Reset the previous language's transient diagnostics, not any saved setting.
    services.chatCheck = false;
    lastChatError = "";
    if (modelNotice == "Polish chat: edit optional model in Setup AP") modelNotice = "Add favorites in Setup AP";
    // The independently selected Polish chat model has its own health result.
    if (settingsStore.current().usesLocalAi() && settingsStore.current().polishChatModel.length()) {
      refreshGateway(false);
    }
    if (language == AssistantLanguage::Polish && settingsStore.current().usesLocalAi() &&
        clientReady && WiFi.status() == WL_CONNECTED &&
        (!localAi.hasModelList() || !localAi.isModelListed(localAi.resolvedTtsModel(true)))) {
      refreshGateway(false);
    }
    syncSelectedTts();
  }
  return true;
}

void cycleModel() {
  const uint8_t count = DeviceSettingsStore::allowedModelCount();
  if (count == 0) return;
  const DeviceSettings current = settingsStore.current();
  uint8_t currentIndex = static_cast<uint8_t>(count - 1U);
  for (uint8_t i = 0; i < count; ++i) {
    if (current.aiModel == DeviceSettingsStore::allowedModelAt(i)) {
      currentIndex = i;
      break;
    }
  }
  updateAssistantPreferences(
      DeviceSettingsStore::allowedModelAt(
          static_cast<uint8_t>((currentIndex + 1U) % count)),
      current.assistantLanguage, current.continuousConversation,
      current.visionAutoApply, current.standbyMinutes);
}

bool cycleSavedModel(const bool vision) {
  const DeviceSettings& current = settingsStore.current();
  if (!vision && polishLanguage()) {
    modelNotice = "Polish chat: edit optional model in Setup AP";
    return false;
  }
  const String active = vision ? current.visionModel : current.aiModel;
  const String list = vision ? current.visionFavorites : current.chatFavorites;
  String next = active;
  const bool checkInstalled = localAi.hasModelList() && gatewayReady && WiFi.status() == WL_CONNECTED;
  for (uint8_t step = 1; step < DeviceSettingsStore::MAX_SAVED_MODELS; ++step) {
    const String candidate = DeviceSettingsStore::nextSavedModel(list, active, step);
    if (candidate == active) break;
    if (!checkInstalled || localAi.isModelListed(candidate)) { next = candidate; break; }
  }
  if (next == active) {
    modelNotice = "No other saved model. Edit in Setup AP or refresh.";
    return false;
  }
  String error;
  if (!settingsStore.saveModelSelection(vision, next, error)) {
    modelNotice = error;
    return false;
  }
  if (vision) services.visionCheck = false;
  else { services.chatCheck = false; lastChatError = ""; }
  clientReady = localAi.begin(settingsStore.current(), error);
  gatewayReady = false;
  const bool online = refreshGateway(false);
  const bool listed = vision ? services.vision : services.ai;
  modelNotice = online && listed ? "Selected and saved" : "Saved; check model / API";
  return true;
}

void cycleStandbyTimeout() {
  static constexpr uint8_t values[] = {0, 1, 2, 5, 10};
  static constexpr size_t valueCount = sizeof(values) / sizeof(values[0]);
  const DeviceSettings current = settingsStore.current();
  size_t index = 0;
  for (size_t i = 0; i < valueCount; ++i) {
    if (current.standbyMinutes == values[i]) {
      index = i;
      break;
    }
  }
  updateAssistantPreferences(
      current.aiModel, current.assistantLanguage,
      current.continuousConversation, current.visionAutoApply,
      values[(index + 1U) % valueCount]);
}


uint8_t primaryScreenIndex(const UiScreen screen) {
  switch (screen) {
    case UiScreen::Camera:
    case UiScreen::CaptureConfirm:
      return 0;
    case UiScreen::Voice:
    case UiScreen::Listening:
    case UiScreen::Conversation:
      return 1;
    case UiScreen::ControlsSound:
    case UiScreen::ControlsLights:
    case UiScreen::Brightness:
    case UiScreen::Volume:
    case UiScreen::WhiteLed:
    case UiScreen::Rgb:
      return 2;
    case UiScreen::Settings:
    case UiScreen::AssistantSettings:
    case UiScreen::BehaviorSettings:
    case UiScreen::ModelSettings:
    case UiScreen::SpeechSettings:
    case UiScreen::NetworkSettings:
      return 3;
    default:
      return 0;
  }
}

void openPrimaryScreen(const uint8_t requestedIndex) {
  const uint8_t index = requestedIndex % 4U;
  resetLensState();
  previewEnabled = false;
  stopVoiceSession();
  clearGameState();
  clearPendingCapture();

  switch (index) {
    case 0:
      Serial.println("[ui] opening Camera");
      if (ensureCameraReady(true)) {
        previewEnabled = true;
        lastPreviewAt = 0;
        firstPreviewFrameLogged = false;
        display.showCamera(true, services,
                           "Preview remains local until Analyze.");
        queueRemark(PersonalityEvent::CameraOpen);
      }
      break;
    case 1:
      if (!gatewayReady || !services.stt ||
          millis() - lastGatewayAttempt >= app_config::SERVER_RETRY_INTERVAL_MS) {
        display.showBusy("VOICE", "Refreshing local Voice status...");
        refreshGateway(false);
      }
      busy = false;
      display.showVoice(services, includeCameraInVoice, false,
                        services.stt ? "Tap Start conversation."
                                     : "Connect the configured voice service first.",
                        spokenRepliesEnabled());
      break;
    case 2:
      display.showControlsSound(controls, services);
      break;
    default:
      display.showSettings(assistantUiState(), services);
      break;
  }
}

void navigatePrimary(const bool forward) {
  const UiScreen current = display.screen();
  uint8_t index = primaryScreenIndex(current);
  if (current == UiScreen::Home) {
    index = forward ? 0U : 3U;
  } else {
    index = forward ? static_cast<uint8_t>((index + 1U) % 4U)
                    : static_cast<uint8_t>((index + 3U) % 4U);
  }
  openPrimaryScreen(index);
}

void handleBackAction() {
  previewEnabled = false;
  switch (display.screen()) {
    case UiScreen::Brightness:
    case UiScreen::Volume:
      display.showControlsSound(controls, services);
      break;
    case UiScreen::WhiteLed:
    case UiScreen::Rgb:
      display.showControlsLights(controls, services);
      break;
    case UiScreen::SpeechSettings:
      display.showBehaviorSettings(assistantUiState());
      break;
    case UiScreen::ModelSettings:
    case UiScreen::BehaviorSettings:
      display.showAssistantSettings(assistantUiState());
      break;
    case UiScreen::AssistantSettings:
    case UiScreen::NetworkSettings:
      display.showSettings(assistantUiState(), services);
      break;
    case UiScreen::CaptureConfirm:
      if (pendingCapturePurpose == PendingCapturePurpose::Voice) {
        clearPendingCapture();
        stopVoiceSession();
        display.showVoice(services, includeCameraInVoice, false,
                          "Image selection cancelled.", spokenRepliesEnabled());
      } else {
        clearPendingCapture();
        previewEnabled = camera.ready();
        display.showCamera(previewEnabled, services,
                           "Frame selection cancelled.");
      }
      break;
    case UiScreen::GameMenu:
    case UiScreen::ReflexGame:
    case UiScreen::GameSummary:
      exitGame();
      break;
    case UiScreen::CompanionChoice:
      finishVoiceSession();
      break;
    case UiScreen::Listening:
      finishVoiceSession();
      break;
    case UiScreen::Camera:
    case UiScreen::Voice:
    case UiScreen::ControlsSound:
    case UiScreen::ControlsLights:
    case UiScreen::Settings:
    case UiScreen::Conversation:
    case UiScreen::Error:
      showHome();
      break;
    default:
      showHome();
      break;
  }
  noteInteraction();
}

void processUiAction(const UiAction action) {
  if (action == UiAction::None || fatalStartupError) return;
  noteInteraction();
  remarkPending = false;

  if (action == UiAction::Wake) {
    wakeFromStandby();
    return;
  }
  if (busy) return;

  switch (action) {
    case UiAction::Back:
      handleBackAction();
      break;
    case UiAction::BackHome:
      saveControls();
      showHome();
      break;
    case UiAction::NavigateNext:
      navigatePrimary(true);
      break;
    case UiAction::NavigatePrevious:
      navigatePrimary(false);
      break;
    case UiAction::OpenCamera:
      openPrimaryScreen(0);
      break;
    case UiAction::OpenVoice:
      openPrimaryScreen(1);
      break;
    case UiAction::OpenControls:
      openPrimaryScreen(2);
      break;
    case UiAction::OpenSettings:
      openPrimaryScreen(3);
      break;
    case UiAction::AskView:
      captureForConfirmation(PendingCapturePurpose::Vision);
      break;
    case UiAction::TogglePreview:
      previewEnabled = !previewEnabled;
      resetLensState();
      display.showCamera(previewEnabled, services,
                         previewEnabled ? "Live preview is active."
                                        : "Preview paused.");
      if (previewEnabled) queueRemark(PersonalityEvent::CameraOpen);
      break;
    case UiAction::ConfirmAnalyze:
      confirmPendingCapture();
      break;
    case UiAction::RetakeFrame:
      retakePendingCapture();
      break;
    case UiAction::StartConversation:
      startVoiceConversation(true);
      break;
    case UiAction::StopConversation:
      finishVoiceSession();
      break;
    case UiAction::ToggleVoiceCamera:
      includeCameraInVoice = !includeCameraInVoice;
      display.showVoice(services, includeCameraInVoice, voiceSessionActive,
                        includeCameraInVoice
                            ? "Every question can include a confirmed frame."
                            : "Vision phrases still open the camera automatically.",
                        spokenRepliesEnabled());
      break;
    case UiAction::ShowSoundControls:
      display.showControlsSound(controls, services);
      break;
    case UiAction::ShowLightControls:
      display.showControlsLights(controls, services);
      break;
    case UiAction::OpenBrightness:
      display.showBrightness(controls);
      break;
    case UiAction::OpenVolume:
      display.showVolume(controls);
      break;
    case UiAction::OpenWhiteLed:
      display.showWhiteLed(controls);
      break;
    case UiAction::OpenRgb:
      display.showRgb(controls);
      break;
    case UiAction::BrightnessDown:
    case UiAction::BrightnessUp:
    case UiAction::VolumeDown:
    case UiAction::VolumeUp:
    case UiAction::ToggleWhiteLed:
    case UiAction::CycleRgbColor:
    case UiAction::ToggleRgb:
      setControlAndRedraw(action);
      break;
    case UiAction::OpenAssistantSettings:
      display.showAssistantSettings(assistantUiState());
      break;
    case UiAction::OpenBehaviorSettings:
      display.showBehaviorSettings(assistantUiState());
      break;
    case UiAction::OpenNetworkSettings:
      display.showNetworkSettings(WiFi.localIP().toString(),
                                  localAi.gatewayDescription(), services);
      break;
    case UiAction::ToggleLanguage: {
      const DeviceSettings current = settingsStore.current();
      const AssistantLanguage next =
          current.assistantLanguage == AssistantLanguage::English
              ? AssistantLanguage::Polish
              : AssistantLanguage::English;
      const bool saved = updateAssistantPreferences(
          current.aiModel, next, current.continuousConversation,
          current.visionAutoApply, current.standbyMinutes);
      display.showAssistantSettings(assistantUiState());
      if (saved) queueRemark(PersonalityEvent::Saved);
      break;
    }
    case UiAction::OpenModelSettings:
      if (settingsStore.current().usesLocalAi()) display.showModelSettings(assistantUiState());
      else runConfigPortal("Gateway configuration");
      break;
    case UiAction::OpenSpeechSettings:
      display.showSpeechSettings(assistantUiState());
      break;
    case UiAction::NextModel:
    case UiAction::NextVisionModel: {
      const bool modelPage = display.screen() == UiScreen::ModelSettings;
      bool saved = false;
      if (settingsStore.current().usesLocalAi()) saved = cycleSavedModel(action == UiAction::NextVisionModel);
      else cycleModel();
      if (modelPage) display.showModelSettings(assistantUiState());
      else display.showAssistantSettings(assistantUiState());
      if (saved) queueRemark(PersonalityEvent::Model);
      break;
    }
    case UiAction::RefreshModelList:
      display.showBusy("MODELS", "Refreshing installed IDs...");
      modelNotice = refreshGateway(false) ? "Installed list refreshed" : "API unavailable; saved IDs kept";
      display.showModelSettings(assistantUiState());
      break;
    case UiAction::TestSpeaker: {
      stopVoiceSession();
      busy = true;
      String error;
      display.showBusy("SPEAKER TEST", "Playing a short local tone...");
      const bool ok = audio.playTestTone(error);
      speechNotice = ok ? "Tone sent. Did you hear it?" : "Tone: " + error;
      busy = false;
      noteInteraction();
      display.showSpeechSettings(assistantUiState());
      break;
    }
    case UiAction::TestSpeech: {
      stopVoiceSession();
      if (!spokenRepliesEnabled() || controls.volume == 0) {
        speechNotice = "Enable spoken replies and raise volume.";
      } else {
        busy = true;
        display.showBusy("VOICE TEST", "Requesting selected TTS voice...");
        bool interrupted = false;
        const String test = playfulEnglish()
            ? eventText(PersonalityEvent::Profile)
            : polishLanguage() ? String("Cześć. To jest test głosu.")
                               : String("Hello. This is a voice test.");
        speakText(test, interrupted);
        busy = false;
        noteInteraction();
      }
      display.showSpeechSettings(assistantUiState());
      break;
    }
    case UiAction::ToggleSpokenReplies:
    case UiAction::TogglePersonality: {
      if (action == UiAction::TogglePersonality && polishLanguage()) {
        speechNotice = "Polish uses one neutral voice.";
        display.showSpeechSettings(assistantUiState());
        break;
      }
      const DeviceSettings& current = settingsStore.current();
      const bool spoken = action == UiAction::ToggleSpokenReplies
                              ? !current.spokenReplies : current.spokenReplies;
      const bool playful = action == UiAction::TogglePersonality
                               ? !current.playfulPersonality : current.playfulPersonality;
      String error;
      if (!settingsStore.saveSpeechPreferences(spoken, playful, error)) {
        showRecoverableError(error);
        break;
      }
      localAi.applyVoiceProfile(playful);
      if (action == UiAction::TogglePersonality) syncSelectedTts();
      if (!spoken) speechNotice = "Spoken replies disabled.";
      if (display.screen() == UiScreen::Voice) {
        display.showVoice(services, includeCameraInVoice, false,
                          spoken ? "Spoken answers enabled" : "Text answers only", spoken);
      } else {
        display.showSpeechSettings(assistantUiState());
      }
      if (spoken && playful) queueRemark(PersonalityEvent::Profile);
      break;
    }
    case UiAction::ToggleEventRemarks: {
      String error;
      const bool enabled = !settingsStore.current().eventRemarks;
      if (!settingsStore.saveEventRemarks(enabled, error)) {
        showRecoverableError(error);
        break;
      }
      speechNotice = enabled ? "Automatic remarks enabled." : "Automatic remarks disabled.";
      display.showSpeechSettings(assistantUiState());
      if (enabled) queueRemark(PersonalityEvent::Saved);
      break;
    }
    case UiAction::ToggleContinuous: {
      const DeviceSettings current = settingsStore.current();
      const bool saved = updateAssistantPreferences(
          current.aiModel, current.assistantLanguage,
          !current.continuousConversation, current.visionAutoApply,
          current.standbyMinutes);
      display.showBehaviorSettings(assistantUiState());
      if (saved) queueRemark(PersonalityEvent::Saved);
      break;
    }
    case UiAction::ToggleVisionAutoApply: {
      const DeviceSettings current = settingsStore.current();
      const bool saved = updateAssistantPreferences(
          current.aiModel, current.assistantLanguage,
          current.continuousConversation, !current.visionAutoApply,
          current.standbyMinutes);
      display.showBehaviorSettings(assistantUiState());
      if (saved) queueRemark(PersonalityEvent::Saved);
      break;
    }
    case UiAction::CycleStandby:
      cycleStandbyTimeout();
      display.showBehaviorSettings(assistantUiState());
      break;
    case UiAction::RefreshHealth: {
      display.showBusy("HEALTH", "Checking Wi-Fi, AI and voice services...");
      if (WiFi.status() != WL_CONNECTED) connectWifi(false);
      refreshGateway(false);
      if (gatewayReady && services.ai && services.chatCheck && localAi.usesLocalAi()) {
        display.showBusy("HEALTH", "Testing selected chat model...");
        AssistantResponse probe;
        String error;
        const bool ok = polishLanguage()
            ? localAi.ask("", "Napisz tylko: gotowe.", "Odpowiedz jednym słowem po polsku.",
                settingsStore.current().activeChatModel(), "pl", false, probe, error)
            : localAi.ask("", "Reply with OK.", "Reply with one word only.",
                settingsStore.current().aiModel, "en", false, probe, error);
        services.chatCheck = !ok;
        lastChatError = ok ? String() : error;
        services.diagnostic = ok ? String("Chat inference OK; API/models listed") : String("Chat: ") + error;
        Serial.println("[health] " + services.diagnostic);
      }
      busy = false;
      display.showNetworkSettings(WiFi.localIP().toString(),
                                  localAi.gatewayDescription(), services);
      break;
    }
    case UiAction::OpenPortal:
      runConfigPortal("Configuration requested from the touchscreen");
      break;
    case UiAction::AskAgain:
      if (lastConversationKind == ConversationKind::Voice) {
        startVoiceConversation(false);
      } else {
        clearPendingCapture();
        if (ensureCameraReady(true)) {
          previewEnabled = true;
          lastPreviewAt = 0;
          display.showCamera(true, services,
                             "Frame a new view, then tap Analyze.");
          resetLensState();
          queueRemark(PersonalityEvent::CameraOpen);
        }
      }
      break;
    case UiAction::ChoiceYes:
      handleCompanionChoice(true);
      break;
    case UiAction::ChoiceNo:
      handleCompanionChoice(false);
      break;
    case UiAction::OpenGame:
      if (display.screen() == UiScreen::Voice) openGame();
      break;
    case UiAction::PrepareGameVoices:
      prepareGameVoices();
      break;
    case UiAction::StartGame:
    case UiAction::ReplayGame:
      startReflexGame();
      break;
    case UiAction::GameHit:
      if (display.screen() == UiScreen::ReflexGame) finishGameRound(GameFeedback::Hit);
      break;
    case UiAction::GameTrap:
      if (display.screen() == UiScreen::ReflexGame) finishGameRound(GameFeedback::Trap);
      break;
    case UiAction::GameMiss:
      if (display.screen() == UiScreen::ReflexGame) finishGameRound(GameFeedback::Miss);
      break;
    case UiAction::ExitGame:
      if (isGameScreen()) exitGame();
      break;
    case UiAction::None:
    case UiAction::Wake:
      break;
  }
}

// Cheap local RGB565 sampling; darkness is not proof of an obstructed lens.
// The reaction is once per sustained dark episode, not on every black frame.
bool isVeryDarkRgb565(const uint8_t* pixels, const size_t bytes,
                      const uint16_t width, const uint16_t height) {
  if (!pixels || !width || !height || static_cast<size_t>(width) * height > bytes / 2U) return false;
  unsigned dark = 0;
  for (unsigned y = 0; y < 8; ++y) {
    for (unsigned x = 0; x < 8; ++x) {
      const size_t i = 2U * (static_cast<size_t>((2U*y+1U)*height/16U) * width + (2U*x+1U)*width/16U);
      const uint16_t pixel = (static_cast<uint16_t>(pixels[i]) << 8U) | pixels[i+1];
      if (((pixel >> 11U) & 31U) <= 3U && ((pixel >> 5U) & 63U) <= 6U &&
          (pixel & 31U) <= 3U) ++dark;
    }
  }
  return dark >= 60;
}

void updatePreview() {
  if (busy || !previewEnabled || display.screen() != UiScreen::Camera) return;
  const uint32_t now = millis();
  if (now - lastPreviewAt < app_config::PREVIEW_INTERVAL_MS) return;
  lastPreviewAt = now;

  String error;
  camera_fb_t* frame = camera.acquireFrame(error);
  if (frame == nullptr) {
    if (now - lastPreviewErrorAt > 2000U) {
      Serial.println("[camera] preview frame failed: " + error);
      lastPreviewErrorAt = now;
    }
    return;
  }

  const uint16_t frameWidth = static_cast<uint16_t>(frame->width);
  const uint16_t frameHeight = static_cast<uint16_t>(frame->height);
  const bool rendered =
      display.drawCameraFrame(frame->buf, frameWidth, frameHeight);
  const bool dark = rendered && isVeryDarkRgb565(frame->buf, frame->len, frameWidth, frameHeight);
  camera.releaseFrame(frame);
  if (rendered && playfulEnglish() && settingsStore.current().eventRemarks) {
    if (dark) {
      brightFrames = 0;
      if (darkFrames < 8) ++darkFrames;
      if (darkFrames >= 8 && !darkRemarkIssued && queueRemark(PersonalityEvent::DarkLens)) darkRemarkIssued = true;
    } else {
      darkFrames = 0;
      if (brightFrames < 4) ++brightFrames;
      if (brightFrames >= 4) darkRemarkIssued = false;
      if (remarkPending && pendingRemark == PersonalityEvent::DarkLens) remarkPending = false;
    }
  }
  if (rendered && !firstPreviewFrameLogged) {
    firstPreviewFrameLogged = true;
    Serial.printf("[camera] first preview frame rendered: %ux%u\n",
                  static_cast<unsigned>(frameWidth),
                  static_cast<unsigned>(frameHeight));
    logRuntime("first preview frame rendered");
  }
}

void updateCaptureAutoApply() {
  if (busy || display.screen() != UiScreen::CaptureConfirm ||
      pendingCapturePurpose != PendingCapturePurpose::Voice ||
      !settingsStore.current().visionAutoApply || captureConfirmStartedAt == 0) {
    return;
  }
  const uint32_t elapsed = millis() - captureConfirmStartedAt;
  if (elapsed >= app_config::VISION_AUTO_APPLY_MS) {
    Serial.println("[camera] voice vision auto-apply confirmed the frame");
    confirmPendingCapture();
    return;
  }
  const uint8_t remaining = static_cast<uint8_t>(
      3U - std::min<uint32_t>(2U, elapsed / 1000U));
  if (remaining != lastCaptureCountdown) {
    lastCaptureCountdown = remaining;
    display.updateCaptureCountdown(remaining, true);
  }
}

void processPhysicalButton() {
  static int lastReading = HIGH;
  static int stableState = HIGH;
  static uint32_t changedAt = 0;
  static uint32_t pressedAt = 0;
  static bool longPressHandled = false;

  const uint32_t now = millis();
  const int reading = digitalRead(board::ACTION_BUTTON);
  if (reading != lastReading) {
    lastReading = reading;
    changedAt = now;
  }
  if (now - changedAt < app_config::BUTTON_DEBOUNCE_MS ||
      reading == stableState) {
    if (stableState == LOW && !longPressHandled && pressedAt != 0 && !busy &&
        now - pressedAt >= app_config::BUTTON_LONG_PRESS_MS) {
      longPressHandled = true;
      buttonConsumedByBlockingOperation = true;
      runConfigPortal("BOOT held for 5 seconds");
    }
    return;
  }

  stableState = reading;
  if (stableState == LOW) {
    pressedAt = now;
    longPressHandled = false;
  } else {
    if (buttonConsumedByBlockingOperation) {
      buttonConsumedByBlockingOperation = false;
      pressedAt = 0;
      return;
    }
    if (!longPressHandled && pressedAt != 0) {
      Serial.println("[button] BOOT short press");
      if (standbyActive) {
        wakeFromStandby();
      } else if (voiceSessionActive) {
        finishVoiceSession();
      } else {
        handleBackAction();
      }
    }
    pressedAt = 0;
  }
}

void processStandbyTimer() {
  if (standbyActive || busy || voiceSessionActive || reflexGame.active() || fatalStartupError) return;
  const uint8_t minutes = settingsStore.current().standbyMinutes;
  if (minutes == 0) return;
  const uint32_t timeout = static_cast<uint32_t>(minutes) * 60UL * 1000UL;
  if (millis() - lastInteractionAt >= timeout) enterStandby();
}
}  // namespace

void setup() {
  Serial.begin(115200);
  delay(120);
  boot_guard::begin();

  delay(650);
  Serial.println();
  Serial.printf("%s %s\n", app_config::FIRMWARE_NAME,
                app_config::FIRMWARE_VERSION);
  const esp_reset_reason_t reason = esp_reset_reason();
  Serial.printf("[boot] reset_reason=%d (%s)\n", static_cast<int>(reason),
                resetReasonName(reason));
  Serial.printf("[boot] loop stack configured=%u bytes\n", 32U * 1024U);

  pinMode(board::ACTION_BUTTON, INPUT_PULLUP);

  if (!boardPower.begin()) {
    Serial.println("[warning] continuing without AW9523 light/audio controls");
  }
  if (!display.begin()) {
    Serial.println("[fatal] display initialization failed");
    fatalStartupError = true;
    return;
  }

  boardPower.setBacklight(app_config::LCD_BACKLIGHT);
  boardPower.setSpeakerMuted(true);
  boardPower.setSensorLed(false);
  boardPower.setRgb(0, 0, 0);
  display.playBootAnimation();
  display.showStartup("Validating local configuration...", services, 22);

  if (!psramFound()) {
    fatalStartupError = true;
    display.showError(
        "PSRAM was not detected. Use the qio_opi PlatformIO environment.");
    return;
  }
  Serial.printf("[memory] PSRAM total=%u free=%u\n",
                static_cast<unsigned>(ESP.getPsramSize()),
                static_cast<unsigned>(ESP.getFreePsram()));

  String error;
  if (!settingsStore.begin(error)) {
    fatalStartupError = true;
    display.showError(error);
    return;
  }
  settingsReady = true;
  // Establish the selected local timezone even before Wi-Fi is connected.
  setenv("TZ", settingsStore.current().clockTimezone.c_str(), 1);
  tzset();
  controls = controlsFromSettings();
  applyControls();

  if (!settingsStore.hasNetworkConfiguration()) {
    services = UiServiceState{};
    WiFi.mode(WIFI_OFF);
    display.showStartup(
        "Setup is not configured. Open Setup AP on Home when you are ready.",
        services, 100);
    delay(650);
    showHome();
    lastGatewayAttempt = millis();
    lastRuntimeLogAt = millis();
    lastInteractionAt = millis();
    logRuntime("setup complete without network configuration");
    return;
  }

  if (!localAi.begin(settingsStore.current(), error)) {
    fatalStartupError = true;
    display.showError(error);
    return;
  }
  clientReady = true;
  logRuntime("startup configuration ready");

  if (!connectWifi(true)) {
    services = UiServiceState{};
    display.showStartup(
        "Wi-Fi is unavailable. Open Setup AP on Home to change settings.",
        services, 100);
    delay(700);
    showHome();
  } else {
    display.showStartup("Checking configured AI and voice services...", services,
                        84);
    refreshGateway(false);
    display.showStartup(
        gatewayReady ? "Local API reachable. Check model status in Settings."
                     : "Camera ready. See Network + health for the API error.",
        services, 100);
    delay(350);
    showHome();
  }

  lastGatewayAttempt = millis();
  lastRuntimeLogAt = millis();
  lastInteractionAt = millis();
  logRuntime("setup complete");
  queueRemark(PersonalityEvent::Boot);
}

void loop() {
  static bool bootMarkedStable = false;
  if (!bootMarkedStable && millis() > 15000U) {
    boot_guard::markStable();
    bootMarkedStable = true;
    Serial.println("[boot] runtime marked stable");
  }

  processPhysicalButton();
  if (fatalStartupError) {
    display.tick();
    delay(20);
    return;
  }

  if (standbyActive) {
    processUiAction(display.pollAction());
    delay(20);
    return;
  }

  display.tick();
  processUiAction(display.pollAction());
  updateCompanionChoice();
  updateReflexGame();
  updatePreview();
  updateCaptureAutoApply();

  if (voiceSessionActive && voiceListenScheduled && !busy &&
      static_cast<int32_t>(millis() - voiceListenAt) >= 0) {
    listenForOneUtterance();
  }

  processRemark();
  processStandbyTimer();

  const uint32_t now = millis();
  if (now - lastRuntimeLogAt >= 30000U) {
    lastRuntimeLogAt = now;
    logRuntime("periodic");
  }

  delay(4);
}
