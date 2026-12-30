#pragma once

#include <Arduino.h>
#include <IPAddress.h>

#include <cstdint>

enum class AssistantLanguage : uint8_t {
  English = 0,
  Polish = 1,
};

inline const char* assistantLanguageCode(const AssistantLanguage language) {
  return language == AssistantLanguage::Polish ? "pl" : "en";
}

inline const char* assistantLanguageName(const AssistantLanguage language) {
  return language == AssistantLanguage::Polish ? "Polish" : "English";
}

enum class AiBackend : uint8_t {
  LocalAi = 0,
  LocalVisionGateway = 1,
};

inline const char* aiBackendName(const AiBackend backend) {
  return backend == AiBackend::LocalVisionGateway
             ? "Local Vision gateway"
             : "LocalAI direct";
}

struct DeviceSettings {
  bool networkConfigured = false;
  String wifiSsid;
  String wifiPassword;

  // The same address and port fields are used by both supported backends.
  // In LocalAI mode they point directly at the official LocalAI container.
  // In gateway mode they point at the optional Local Vision compatibility API.
  AiBackend backend = AiBackend::LocalAi;
  IPAddress gatewayIp;
  uint16_t gatewayPort = 8080;
  uint16_t timePort = 8081;
  bool useTls = false;
  String localAiApiKey;

  // A fixed pairing identity is retained for the optional signed gateway mode.
  // It is generated on the device and is never embedded in public firmware.
  String deviceId;
  String sharedSecretHex;

  // User-facing names can be changed from the temporary setup portal.
  String deviceName;
  String setupApSsid;
  String setupApPassword = "localvision";
  String adminPassword = "admin";
  String tlsServerName;
  String serverCaPem;

  uint8_t brightness = 70;
  uint8_t volume = 70;
  bool whiteLed = false;
  uint8_t rgbPreset = 0;
  uint8_t rgbLastPreset = 1;

  String aiModel = "gemma-4-e2b-it-qat-q4_0";  // General text chat
  String polishChatModel;  // Optional override in direct LocalAI mode; empty = shared chat
  const String& activeChatModel() const {
    return backend == AiBackend::LocalAi && assistantLanguage == AssistantLanguage::Polish &&
        polishChatModel.length() ? polishChatModel : aiModel;
  }
  String visionModel = "moondream2-20250414";  // Requests containing a frame
  String sttModel = "whisper-1";
  String ttsModel = "pocket-tts";  // Neutral English model
  String playfulTtsModel = "pocket-tts";
  String ttsVoice = "eponine";  // Playful English profile
  String playfulVoiceInstructions;  // Optional override, empty = firmware default
  String neutralTtsVoice = "alba";
  String polishTtsModel = "piper-pl_PL-gosia-medium-crispasr";
  String polishTtsVoice = "default";  // Use the Polish model's own speaker
  bool eventRemarks = true;  // Boot introduction and optional Playful UI remarks
  bool conversationOffers = true; // English Vivi touch choices and bounded idle nudges
  String clockTimezone = "CET-1CEST,M3.5.0,M10.5.0/3"; // Poland, including DST
  String clockNtpServer; // optional LAN or public NTP host, blank = server HTTP Date
  bool weatherEnabled = false; // explicit opt-in; coordinates go to Open-Meteo
  String weatherPlace;
  String weatherLatitude;
  String weatherLongitude;
  String chatFavorites;   // canonical comma-separated IDs, includes selected model
  String visionFavorites;
  const String& ttsModelForLanguage(bool polish) const {
    return polish ? polishTtsModel : (playfulPersonality ? playfulTtsModel : ttsModel);
  }
  const String& ttsVoiceForLanguage(bool polish) const {
    return polish ? polishTtsVoice : (playfulPersonality ? ttsVoice : neutralTtsVoice);
  }
  const String& activeTtsModel() const {
    return ttsModelForLanguage(assistantLanguage == AssistantLanguage::Polish);
  }
  const String& activeTtsVoice() const {
    return ttsVoiceForLanguage(assistantLanguage == AssistantLanguage::Polish);
  }
  AssistantLanguage assistantLanguage = AssistantLanguage::English;
  bool spokenReplies = true;
  bool playfulPersonality = true;
  bool continuousConversation = true;
  bool visionAutoApply = true;
  uint8_t standbyMinutes = 2;

  String gatewayIpText() const { return gatewayIp.toString(); }
  bool adminPasswordIsDefault() const { return adminPassword == "admin"; }
  bool usesLocalAi() const { return backend == AiBackend::LocalAi; }
};

class DeviceSettingsStore {
 public:
  bool begin(String& error);
  const DeviceSettings& current() const { return settings_; }
  bool hasNetworkConfiguration() const { return settings_.networkConfigured; }
  bool save(const DeviceSettings& candidate, String& error);
  bool saveAdminPassword(const String& password, String& error);
  bool resetToDefaults(String& error);
  bool saveControls(uint8_t brightness, uint8_t volume, bool whiteLed,
                    uint8_t rgbPreset, String& error);
  bool saveAssistantPreferences(const String& aiModel,
                                AssistantLanguage language,
                                bool continuousConversation,
                                bool visionAutoApply,
                                uint8_t standbyMinutes,
                                String& error);

  bool saveModelSelection(bool vision, const String& model, String& error);
  static bool normalizeModelList(const String& input, const String& selected,
                                 String& output);
  static String nextSavedModel(const String& list, const String& current,
                               uint8_t step);
  static constexpr uint8_t MAX_SAVED_MODELS = 8;

  uint32_t loadBootReplyHistory(bool playful, AssistantLanguage language) const;
  bool saveBootReplyHistory(bool playful, AssistantLanguage language, uint32_t history);
  bool saveEventRemarks(bool enabled, String& error);
  bool saveSpeechPreferences(bool spokenReplies, bool playfulPersonality,
                             String& error);

  static bool validate(const DeviceSettings& candidate, String& error);
  static bool validateCore(const DeviceSettings& candidate, String& error);
  static bool validateAdminPassword(const String& password, String& error);
  static bool isPrivateIpv4(const IPAddress& address);
  static bool isAllowedModel(const String& model);
  static uint8_t allowedModelCount();
  static String allowedModelAt(uint8_t index);

 private:
  void loadDefaults();
  bool loadFromNvs(String& error);

  DeviceSettings settings_;
};
