#include "DeviceSettings.h"

#include <Preferences.h>
#include <esp_system.h>

#include <cstdio>

namespace {
constexpr char kNamespace[] = "local-ai";
constexpr uint32_t kSchemaVersion = 3;
constexpr size_t kMaximumCaBytes = 4096;
constexpr char kDefaultSetupApPassword[] = "localvision";
constexpr char kDefaultAdminPassword[] = "admin";
constexpr char kDefaultAiModel[] = "qwen3-vl:8b";
constexpr const char* kAllowedAiModels[] = {
    "qwen3-vl:8b",
    "qwen2.5vl:7b",
    "gemma3:4b",
};

bool isSafeText(const String& value) {
  for (size_t i = 0; i < value.length(); ++i) {
    const char c = value[i];
    if (c == '\0' || c == '\r' || c == '\n') return false;
  }
  return true;
}

bool isSafeDeviceId(const String& value) {
  if (value.length() < 1 || value.length() > 64) return false;
  for (size_t i = 0; i < value.length(); ++i) {
    const char c = value[i];
    if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
          (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '-')) {
      return false;
    }
  }
  return true;
}

bool isSafeTlsHost(const String& value) {
  if (value.length() < 1 || value.length() > 253) return false;
  for (size_t i = 0; i < value.length(); ++i) {
    const char c = value[i];
    if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
          (c >= '0' && c <= '9') || c == '.' || c == '-')) {
      return false;
    }
  }
  return true;
}

bool isLowerHex(const String& value, const size_t expectedLength) {
  if (value.length() != expectedLength) return false;
  for (size_t i = 0; i < value.length(); ++i) {
    const char c = value[i];
    if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
  }
  return true;
}

String randomHex(const size_t byteCount) {
  static constexpr char kHex[] = "0123456789abcdef";
  String output;
  output.reserve(byteCount * 2U);
  uint32_t randomValue = 0;
  uint8_t available = 0;
  for (size_t i = 0; i < byteCount; ++i) {
    if (available == 0) {
      randomValue = esp_random();
      available = 4;
    }
    const uint8_t value = static_cast<uint8_t>(randomValue & 0xFFU);
    randomValue >>= 8U;
    --available;
    output += kHex[value >> 4U];
    output += kHex[value & 0x0FU];
  }
  return output;
}

String generatedDeviceId() {
  const uint64_t chip = ESP.getEfuseMac();
  char suffix[13];
  snprintf(suffix, sizeof(suffix), "%012llx",
           static_cast<unsigned long long>(chip & 0xFFFFFFFFFFFFULL));
  return String("elecrow-camera-") + suffix;
}

size_t utf8Bytes(const String& value) { return value.length(); }
}  // namespace

bool DeviceSettingsStore::begin(String& error) {
  loadDefaults();
  if (!loadFromNvs(error)) return false;
  if (!validateCore(settings_, error)) return false;
  if (settings_.networkConfigured && !validate(settings_, error)) return false;
  return true;
}

void DeviceSettingsStore::loadDefaults() {
  settings_ = DeviceSettings{};
  settings_.networkConfigured = false;
  settings_.gatewayIp.fromString("10.0.0.2");
  settings_.gatewayPort = 8443;
  settings_.timePort = 8080;
  settings_.useTls = false;
  settings_.setupApPassword = kDefaultSetupApPassword;
  settings_.adminPassword = kDefaultAdminPassword;
  settings_.aiModel = kDefaultAiModel;
}

bool DeviceSettingsStore::loadFromNvs(String& error) {
  Preferences preferences;
  if (!preferences.begin(kNamespace, false)) {
    error = "Cannot open or create the settings storage.";
    return false;
  }

  const uint32_t schema = preferences.getUInt("schema", 0);
  const String savedDeviceId = preferences.getString("device_id", "");
  const String savedSecret = preferences.getString("shared_key", "");
  const String savedApPassword = preferences.getString("ap_pw", "");
  const String savedAdminPassword = preferences.getString("admin_pw", "");

  settings_.deviceId = isSafeDeviceId(savedDeviceId)
                           ? savedDeviceId
                           : generatedDeviceId();
  settings_.sharedSecretHex = isLowerHex(savedSecret, 64)
                                  ? savedSecret
                                  : randomHex(32);

  // Versions before schema 3 generated a random AP password that was difficult
  // to recover after an update. Migrate those devices to the documented
  // default. Any password saved by schema 3 or newer is retained.
  if (schema >= 3 && savedApPassword.length() >= 8 &&
      savedApPassword.length() <= 63 && isSafeText(savedApPassword)) {
    settings_.setupApPassword = savedApPassword;
  }
  if (schema >= 3 && savedAdminPassword.length() >= 1 &&
      isSafeText(savedAdminPassword)) {
    settings_.adminPassword = savedAdminPassword;
  }

  bool identitySaved = true;
  if (savedDeviceId != settings_.deviceId) {
    identitySaved = preferences.putString("device_id", settings_.deviceId) > 0 &&
                    identitySaved;
  }
  if (savedSecret != settings_.sharedSecretHex) {
    identitySaved = preferences.putString("shared_key", settings_.sharedSecretHex) > 0 &&
                    identitySaved;
  }
  if (savedApPassword != settings_.setupApPassword) {
    identitySaved = preferences.putString("ap_pw", settings_.setupApPassword) > 0 &&
                    identitySaved;
  }
  if (savedAdminPassword != settings_.adminPassword) {
    identitySaved = preferences.putString("admin_pw", settings_.adminPassword) > 0 &&
                    identitySaved;
  }
  if (!identitySaved) {
    preferences.end();
    error = "Cannot persist the device identity and setup credentials.";
    return false;
  }

  const bool ready = preferences.getBool("ready", false);
  if ((schema == 1 || schema == 2 || schema == kSchemaVersion) && ready) {
    DeviceSettings candidate = settings_;
    candidate.networkConfigured = true;
    candidate.wifiSsid = preferences.getString("ssid", "");
    candidate.wifiPassword = preferences.getString("wifi_pw", "");
    const String gateway = preferences.getString("gw_ip", "");
    candidate.gatewayPort = preferences.getUShort("gw_port", 0);
    candidate.timePort = preferences.getUShort("time_port", 0);
    candidate.useTls = preferences.getBool("use_tls", settings_.useTls);
    candidate.tlsServerName = preferences.getString("tls_name", settings_.tlsServerName);
    candidate.serverCaPem = preferences.getString("ca_pem", settings_.serverCaPem);

    IPAddress gatewayIp;
    String validationError;
    if (gatewayIp.fromString(gateway)) {
      candidate.gatewayIp = gatewayIp;
      if (validate(candidate, validationError)) {
        settings_ = candidate;
        Serial.println("[settings] loaded network and gateway settings from NVS");
      } else {
        Serial.println("[settings] ignored invalid NVS network settings: " + validationError);
      }
    } else {
      Serial.println("[settings] ignored NVS settings with an invalid gateway address");
    }
  } else {
    Serial.println("[settings] first-time setup is required");
  }

  settings_.brightness = preferences.getUChar("brightness", settings_.brightness);
  settings_.volume = preferences.getUChar("volume", settings_.volume);
  settings_.whiteLed = preferences.getBool("white_led", settings_.whiteLed);
  settings_.rgbPreset = preferences.getUChar("rgb", settings_.rgbPreset);
  settings_.rgbLastPreset = preferences.getUChar("rgb_last", settings_.rgbLastPreset);
  if (settings_.brightness > 100) settings_.brightness = 70;
  if (settings_.volume > 100) settings_.volume = 70;
  if (settings_.rgbPreset > 6) settings_.rgbPreset = 0;
  if (settings_.rgbLastPreset < 1 || settings_.rgbLastPreset > 6) {
    settings_.rgbLastPreset = settings_.rgbPreset > 0 ? settings_.rgbPreset : 1;
  }
  if (settings_.rgbPreset > 0) settings_.rgbLastPreset = settings_.rgbPreset;

  const String savedModel = preferences.getString("ai_model", settings_.aiModel);
  settings_.aiModel = isAllowedModel(savedModel) ? savedModel : String(kDefaultAiModel);
  settings_.assistantLanguage =
      preferences.getUChar("lang", static_cast<uint8_t>(settings_.assistantLanguage)) == 1
          ? AssistantLanguage::Polish
          : AssistantLanguage::English;
  settings_.continuousConversation =
      preferences.getBool("cont_voice", settings_.continuousConversation);
  settings_.visionAutoApply =
      preferences.getBool("auto_frame", settings_.visionAutoApply);
  settings_.standbyMinutes =
      preferences.getUChar("standby_min", settings_.standbyMinutes);
  if (settings_.standbyMinutes > 60) settings_.standbyMinutes = 2;

  if (schema != kSchemaVersion) {
    preferences.putUInt("schema", kSchemaVersion);
  }
  preferences.end();
  return true;
}

bool DeviceSettingsStore::save(const DeviceSettings& candidate, String& error) {
  if (!validate(candidate, error)) return false;

  Preferences preferences;
  if (!preferences.begin(kNamespace, false)) {
    error = "Cannot open the settings storage for writing.";
    return false;
  }

  bool ok = true;
  ok = preferences.putBool("ready", false) == 1 && ok;
  ok = preferences.putString("ssid", candidate.wifiSsid) > 0 && ok;
  if (candidate.wifiPassword.length() == 0) {
    preferences.remove("wifi_pw");
  } else {
    ok = preferences.putString("wifi_pw", candidate.wifiPassword) > 0 && ok;
  }
  ok = preferences.putString("gw_ip", candidate.gatewayIp.toString()) > 0 && ok;
  ok = preferences.putUShort("gw_port", candidate.gatewayPort) == sizeof(uint16_t) && ok;
  ok = preferences.putUShort("time_port", candidate.timePort) == sizeof(uint16_t) && ok;
  ok = preferences.putBool("use_tls", candidate.useTls) == 1 && ok;
  if (candidate.tlsServerName.length() == 0) {
    preferences.remove("tls_name");
  } else {
    ok = preferences.putString("tls_name", candidate.tlsServerName) > 0 && ok;
  }
  if (candidate.serverCaPem.length() == 0) {
    preferences.remove("ca_pem");
  } else {
    ok = preferences.putString("ca_pem", candidate.serverCaPem) > 0 && ok;
  }
  ok = preferences.putString("device_id", candidate.deviceId) > 0 && ok;
  ok = preferences.putString("shared_key", candidate.sharedSecretHex) > 0 && ok;
  ok = preferences.putString("ap_pw", candidate.setupApPassword) > 0 && ok;
  ok = preferences.putString("admin_pw", candidate.adminPassword) > 0 && ok;
  ok = preferences.putUInt("schema", kSchemaVersion) == sizeof(uint32_t) && ok;
  ok = preferences.putBool("ready", true) == 1 && ok;
  preferences.end();

  if (!ok) {
    error = "The settings could not be saved completely.";
    return false;
  }

  settings_ = candidate;
  settings_.networkConfigured = true;
  Serial.println("[settings] network, gateway and setup settings saved to NVS");
  return true;
}

bool DeviceSettingsStore::saveAdminPassword(const String& password,
                                            String& error) {
  if (!validateAdminPassword(password, error)) return false;
  Preferences preferences;
  if (!preferences.begin(kNamespace, false)) {
    error = "Cannot open the settings storage for writing.";
    return false;
  }
  const bool ok = preferences.putString("admin_pw", password) > 0;
  preferences.end();
  if (!ok) {
    error = "The administrator password could not be saved.";
    return false;
  }
  settings_.adminPassword = password;
  return true;
}

bool DeviceSettingsStore::saveControls(const uint8_t brightness,
                                       const uint8_t volume,
                                       const bool whiteLed,
                                       const uint8_t rgbPreset,
                                       String& error) {
  if (brightness > 100 || volume > 100 || rgbPreset > 6) {
    error = "Invalid local control value.";
    return false;
  }

  Preferences preferences;
  if (!preferences.begin(kNamespace, false)) {
    error = "Cannot open the settings storage for controls.";
    return false;
  }
  bool ok = true;
  ok = preferences.putUChar("brightness", brightness) == sizeof(uint8_t) && ok;
  ok = preferences.putUChar("volume", volume) == sizeof(uint8_t) && ok;
  ok = preferences.putBool("white_led", whiteLed) == 1 && ok;
  ok = preferences.putUChar("rgb", rgbPreset) == sizeof(uint8_t) && ok;
  const uint8_t lastRgb = rgbPreset > 0 ? rgbPreset : settings_.rgbLastPreset;
  ok = preferences.putUChar("rgb_last", lastRgb) == sizeof(uint8_t) && ok;
  preferences.end();
  if (!ok) {
    error = "Cannot save all local control values.";
    return false;
  }

  settings_.brightness = brightness;
  settings_.volume = volume;
  settings_.whiteLed = whiteLed;
  settings_.rgbPreset = rgbPreset;
  if (rgbPreset > 0) settings_.rgbLastPreset = rgbPreset;
  return true;
}

bool DeviceSettingsStore::saveAssistantPreferences(
    const String& aiModel, const AssistantLanguage language,
    const bool continuousConversation, const bool visionAutoApply,
    const uint8_t standbyMinutes, String& error) {
  if (!isAllowedModel(aiModel)) {
    error = "The model name must contain 1 to 96 letters, digits or . _ - : / characters.";
    return false;
  }
  if (standbyMinutes > 60) {
    error = "Standby timeout must be between 0 and 60 minutes.";
    return false;
  }

  Preferences preferences;
  if (!preferences.begin(kNamespace, false)) {
    error = "Cannot open the settings storage for assistant preferences.";
    return false;
  }
  bool ok = true;
  ok = preferences.putString("ai_model", aiModel) > 0 && ok;
  ok = preferences.putUChar("lang", static_cast<uint8_t>(language)) == sizeof(uint8_t) && ok;
  ok = preferences.putBool("cont_voice", continuousConversation) == 1 && ok;
  ok = preferences.putBool("auto_frame", visionAutoApply) == 1 && ok;
  ok = preferences.putUChar("standby_min", standbyMinutes) == sizeof(uint8_t) && ok;
  preferences.end();
  if (!ok) {
    error = "Cannot save all assistant preferences.";
    return false;
  }

  settings_.aiModel = aiModel;
  settings_.assistantLanguage = language;
  settings_.continuousConversation = continuousConversation;
  settings_.visionAutoApply = visionAutoApply;
  settings_.standbyMinutes = standbyMinutes;
  return true;
}

bool DeviceSettingsStore::resetToDefaults(String& error) {
  Preferences preferences;
  if (!preferences.begin(kNamespace, false)) {
    error = "Cannot open the settings storage for reset.";
    return false;
  }
  const bool ok = preferences.clear();
  preferences.end();
  if (!ok) {
    error = "Cannot clear the settings storage.";
    return false;
  }
  return begin(error);
}

bool DeviceSettingsStore::validateAdminPassword(const String& password,
                                                String& error) {
  if (password.length() < 1 || !isSafeText(password)) {
    error = "Administrator password must be non-empty and contain no line breaks.";
    return false;
  }
  return true;
}

bool DeviceSettingsStore::validateCore(const DeviceSettings& candidate,
                                       String& error) {
  if (candidate.brightness > 100 || candidate.volume > 100 ||
      candidate.rgbPreset > 6 || candidate.rgbLastPreset < 1 ||
      candidate.rgbLastPreset > 6) {
    error = "Local control values are outside the accepted range.";
    return false;
  }
  if (!isAllowedModel(candidate.aiModel)) {
    error = "The model name contains unsupported characters.";
    return false;
  }
  if (candidate.standbyMinutes > 60) {
    error = "The standby timeout is outside the accepted range.";
    return false;
  }
  if (!isSafeDeviceId(candidate.deviceId)) {
    error = "The camera device ID contains unsupported characters.";
    return false;
  }
  if (!isLowerHex(candidate.sharedSecretHex, 64)) {
    error = "The camera pairing secret must contain 64 lowercase hex characters.";
    return false;
  }
  if (candidate.setupApPassword.length() < 8 ||
      candidate.setupApPassword.length() > 63 ||
      !isSafeText(candidate.setupApPassword)) {
    error = "The setup Wi-Fi password must contain 8 to 63 characters.";
    return false;
  }
  if (!validateAdminPassword(candidate.adminPassword, error)) return false;
  if (candidate.useTls) {
    if (!isSafeTlsHost(candidate.tlsServerName)) {
      error = "TLS server name must contain only letters, digits, dots and dashes.";
      return false;
    }
    if (candidate.serverCaPem.length() < 100 ||
        candidate.serverCaPem.length() > kMaximumCaBytes ||
        candidate.serverCaPem.indexOf("-----BEGIN CERTIFICATE-----") < 0 ||
        candidate.serverCaPem.indexOf("-----END CERTIFICATE-----") < 0) {
      error = "A valid local CA certificate is required when TLS is enabled.";
      return false;
    }
  }
  return true;
}

bool DeviceSettingsStore::validate(const DeviceSettings& candidate,
                                   String& error) {
  if (!validateCore(candidate, error)) return false;
  const size_t ssidLength = utf8Bytes(candidate.wifiSsid);
  const size_t passwordLength = utf8Bytes(candidate.wifiPassword);
  if (ssidLength < 1 || ssidLength > 32 || !isSafeText(candidate.wifiSsid)) {
    error = "Wi-Fi SSID must contain 1 to 32 bytes and no line breaks.";
    return false;
  }
  if (passwordLength != 0 && (passwordLength < 8 || passwordLength > 63)) {
    error = "Wi-Fi password must be empty or contain 8 to 63 bytes.";
    return false;
  }
  if (!isSafeText(candidate.wifiPassword)) {
    error = "Wi-Fi password contains unsupported control characters.";
    return false;
  }
  if (!isPrivateIpv4(candidate.gatewayIp)) {
    error = "Gateway address must be a private IPv4 address.";
    return false;
  }
  if (candidate.gatewayPort == 0 || candidate.timePort == 0) {
    error = "Gateway ports must be between 1 and 65535.";
    return false;
  }
  if (candidate.useTls && candidate.gatewayPort == candidate.timePort) {
    error = "HTTPS and time bootstrap ports must be different.";
    return false;
  }
  return true;
}

bool DeviceSettingsStore::isPrivateIpv4(const IPAddress& address) {
  const uint8_t a = address[0];
  const uint8_t b = address[1];
  if (a == 10) return true;
  if (a == 172 && b >= 16 && b <= 31) return true;
  if (a == 192 && b == 168) return true;
  if (a == 169 && b == 254) return true;
  return false;
}

bool DeviceSettingsStore::isAllowedModel(const String& model) {
  if (model.length() == 0 || model.length() > 96) return false;
  for (size_t i = 0; i < model.length(); ++i) {
    const char c = model[i];
    if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
          (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '-' ||
          c == ':' || c == '/')) {
      return false;
    }
  }
  return true;
}

uint8_t DeviceSettingsStore::allowedModelCount() {
  return static_cast<uint8_t>(sizeof(kAllowedAiModels) / sizeof(kAllowedAiModels[0]));
}

String DeviceSettingsStore::allowedModelAt(const uint8_t index) {
  if (index >= allowedModelCount()) return String();
  return String(kAllowedAiModels[index]);
}
