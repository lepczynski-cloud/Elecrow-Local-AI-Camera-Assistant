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

struct DeviceSettings {
  bool networkConfigured = false;
  String wifiSsid;
  String wifiPassword;
  IPAddress gatewayIp;
  uint16_t gatewayPort = 8443;
  uint16_t timePort = 8080;
  bool useTls = false;

  // A unique identity is created on the device and retained in NVS. It is not
  // embedded in the public firmware image.
  String deviceId;
  String sharedSecretHex;
  String setupApPassword = "localvision";
  String adminPassword = "admin";
  String tlsServerName;
  String serverCaPem;

  uint8_t brightness = 70;
  uint8_t volume = 70;
  bool whiteLed = false;
  uint8_t rgbPreset = 0;
  uint8_t rgbLastPreset = 1;

  String aiModel = "qwen3-vl:8b";
  AssistantLanguage assistantLanguage = AssistantLanguage::English;
  bool continuousConversation = true;
  bool visionAutoApply = true;
  uint8_t standbyMinutes = 2;

  String gatewayIpText() const { return gatewayIp.toString(); }
  bool adminPasswordIsDefault() const { return adminPassword == "admin"; }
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
