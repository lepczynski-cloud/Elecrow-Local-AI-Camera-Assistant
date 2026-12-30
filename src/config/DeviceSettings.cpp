#include "DeviceSettings.h"
#include "app_config.h"

#include <Preferences.h>
#include <esp_system.h>

#include <cstdio>
#include <cstdlib>
#include <cmath>

namespace {
constexpr char kNamespace[] = "local-ai";
constexpr uint32_t kSchemaVersion = 7;
constexpr size_t kMaximumCaBytes = 4096;
constexpr size_t kMaximumApiKeyBytes = 256;
constexpr char kDefaultSetupApPassword[] = "localvision";
constexpr char kDefaultAdminPassword[] = "admin";
constexpr char kDefaultAiModel[] = "gemma-4-e2b-it-qat-q4_0";
constexpr char kDefaultVisionModel[] = "moondream2-20250414";
constexpr char kDefaultSttModel[] = "whisper-1";
constexpr char kDefaultTtsModel[] = "pocket-tts";
constexpr char kDefaultTtsVoice[] = "eponine";
constexpr const char* kAllowedAiModels[] = {
    "moondream2-20250414",
    "gemma-4-e2b-it-qat-q4_0",
    "smolvlm-instruct",
    "smolvlm2-2.2b-instruct",
};

bool isSafeText(const String& value) {
  for (size_t i = 0; i < value.length(); ++i) {
    const char c = value[i];
    if (c == '\0' || c == '\r' || c == '\n') return false;
  }
  return true;
}

bool isSafeName(const String& value, const size_t maximumBytes) {
  return value.length() >= 1 && value.length() <= maximumBytes &&
         isSafeText(value);
}

bool isClockZone(const String& value) {
  if (!value.length() || value.length() > 96) return false;
  bool offset = false;
  for (size_t i = 0; i < value.length(); ++i) {
    if (value[i] >= '0' && value[i] <= '9') offset = true;
    const char c = value[i];
    if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
          (c >= '0' && c <= '9') || c == '+' || c == '-' || c == ',' ||
          c == '.' || c == '/' || c == ':' || c == '<' || c == '>')) return false;
  }
  return offset; // reject IANA names such as Europe/Warsaw (no tzdata on the device)
}

bool validCoordinate(const String& text, double limit) {
  if (!text.length() || text.length() > 16) return false;
  for (size_t i = 0; i < text.length(); ++i) {
    const char c = text[i];
    if (!((c >= '0' && c <= '9') || c == '.' || (i == 0 && c == '-'))) return false;
  }
  char* end = nullptr;
  const double v = std::strtod(text.c_str(), &end);
  return end && end != text.c_str() && *end == '\0' && std::isfinite(v) && v >= -limit && v <= limit;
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

String chipSuffix(const size_t digits) {
  const uint64_t chip = ESP.getEfuseMac();
  char value[13];
  snprintf(value, sizeof(value), "%012llX",
           static_cast<unsigned long long>(chip & 0xFFFFFFFFFFFFULL));
  const String full(value);
  return full.substring(full.length() - digits);
}

String generatedDeviceId() {
  const uint64_t chip = ESP.getEfuseMac();
  char suffix[13];
  snprintf(suffix, sizeof(suffix), "%012llx",
           static_cast<unsigned long long>(chip & 0xFFFFFFFFFFFFULL));
  return String("elecrow-camera-") + suffix;
}

String generatedDeviceName() {
  return String("Local Vision ") + chipSuffix(4);
}

String generatedApSsid() {
  return String("Local-Vision-") + chipSuffix(4);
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
  settings_.backend = AiBackend::LocalAi;
  settings_.gatewayIp.fromString("10.0.0.2");
  settings_.gatewayPort = 8080;
  settings_.timePort = 8081;
  settings_.useTls = false;
  settings_.deviceId = generatedDeviceId();
  settings_.sharedSecretHex = randomHex(32);
  settings_.deviceName = generatedDeviceName();
  settings_.setupApSsid = generatedApSsid();
  settings_.setupApPassword = kDefaultSetupApPassword;
  settings_.adminPassword = kDefaultAdminPassword;
  settings_.aiModel = kDefaultAiModel;
  settings_.visionModel = kDefaultVisionModel;
  settings_.sttModel = kDefaultSttModel;
  settings_.ttsModel = kDefaultTtsModel;
  settings_.ttsVoice = kDefaultTtsVoice;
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
  const String savedDeviceName = preferences.getString("device_name", "");
  const String savedApSsid = preferences.getString("ap_ssid", "");
  const String savedApPassword = preferences.getString("ap_pw", "");
  const String savedAdminPassword = preferences.getString("admin_pw", "");

  settings_.deviceId = isSafeDeviceId(savedDeviceId)
                           ? savedDeviceId
                           : generatedDeviceId();
  settings_.sharedSecretHex = isLowerHex(savedSecret, 64)
                                  ? savedSecret
                                  : randomHex(32);
  settings_.deviceName = isSafeName(savedDeviceName, 32)
                             ? savedDeviceName
                             : generatedDeviceName();
  settings_.setupApSsid = isSafeName(savedApSsid, 32)
                              ? savedApSsid
                              : generatedApSsid();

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
  if (savedDeviceName != settings_.deviceName) {
    identitySaved = preferences.putString("device_name", settings_.deviceName) > 0 &&
                    identitySaved;
  }
  if (savedApSsid != settings_.setupApSsid) {
    identitySaved = preferences.putString("ap_ssid", settings_.setupApSsid) > 0 &&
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
  if ((schema >= 1 && schema <= kSchemaVersion) && ready) {
    DeviceSettings candidate = settings_;
    candidate.networkConfigured = true;
    candidate.wifiSsid = preferences.getString("ssid", "");
    candidate.wifiPassword = preferences.getString("wifi_pw", "");
    const String serverAddress = preferences.getString("gw_ip", "");
    candidate.gatewayPort = preferences.getUShort("gw_port", candidate.gatewayPort);
    candidate.timePort = preferences.getUShort("time_port", candidate.timePort);
    candidate.useTls = preferences.getBool("use_tls", candidate.useTls);
    candidate.tlsServerName = preferences.getString("tls_name", candidate.tlsServerName);
    candidate.serverCaPem = preferences.getString("ca_pem", candidate.serverCaPem);

    // Versions up to 0.7.x only supported the signed compatibility gateway.
    // Preserve that behavior when an existing installation is upgraded.
    if (schema < 4) {
      candidate.backend = AiBackend::LocalVisionGateway;
    } else {
      const uint8_t backendValue = preferences.getUChar("backend", 0);
      candidate.backend = backendValue == static_cast<uint8_t>(AiBackend::LocalVisionGateway)
                              ? AiBackend::LocalVisionGateway
                              : AiBackend::LocalAi;
      candidate.localAiApiKey = preferences.getString("api_key", "");
      candidate.sttModel = preferences.getString("stt_model", candidate.sttModel);
      candidate.ttsModel = preferences.getString("tts_model", candidate.ttsModel);
      candidate.ttsVoice = preferences.getString("tts_voice", candidate.ttsVoice);
    }

    IPAddress gatewayIp;
    String validationError;
    if (gatewayIp.fromString(serverAddress)) {
      candidate.gatewayIp = gatewayIp;
      if (validate(candidate, validationError)) {
        settings_ = candidate;
        Serial.printf("[settings] loaded %s configuration from NVS\n",
                      aiBackendName(settings_.backend));
      } else {
        Serial.println("[settings] ignored invalid NVS network settings: " +
                       validationError);
      }
    } else {
      Serial.println("[settings] ignored NVS settings with an invalid server address");
    }
  } else {
    Serial.println("[settings] network and local AI are not configured");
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
  const String savedPlChat = preferences.getString("chat_pl_model", "");
  settings_.polishChatModel = isAllowedModel(savedPlChat) ? savedPlChat : String();
  // v0.8.0 and older used one model for both roles. Preserve that choice.
  const String savedVision = schema >= 5
      ? preferences.getString("vision_model", settings_.visionModel)
      : (schema >= 1 ? settings_.aiModel : String(kDefaultVisionModel));
  settings_.visionModel = isAllowedModel(savedVision) ? savedVision : String(kDefaultVisionModel);
  if (schema >= 4) {
    const String savedStt = preferences.getString("stt_model", settings_.sttModel);
    const String savedTts = preferences.getString("tts_model", settings_.ttsModel);
    const String savedVoice = preferences.getString("tts_voice", settings_.ttsVoice);
    settings_.sttModel = isAllowedModel(savedStt) ? savedStt : String(kDefaultSttModel);
    settings_.ttsModel = isAllowedModel(savedTts) ? savedTts : String(kDefaultTtsModel);
    settings_.ttsVoice = isSafeName(savedVoice, 160) ? savedVoice : String(kDefaultTtsVoice);
  }
  // Migrate the old built-in presets without replacing custom model/voice IDs.
  // English and Polish now have separate TTS routes. An English Pocket TTS
  // model is never selected merely because the conversation is in Polish.
  const String savedPlayfulModel = preferences.getString("tts_play_model", settings_.ttsModel);
  settings_.playfulTtsModel = isAllowedModel(savedPlayfulModel) ? savedPlayfulModel : settings_.ttsModel;
  // Optional key: older firmware has no custom style, and keeps its settings.
  const String savedStyle = preferences.getString("tts_style", "");
  settings_.playfulVoiceInstructions =
      savedStyle.length() <= app_config::MAX_VOICE_STYLE_BYTES && isSafeText(savedStyle)
          ? savedStyle : String();
  const String neutralDefault = settings_.ttsModel == "pocket-tts"
      ? String("alba") : settings_.ttsVoice;
  const String savedNeutral = preferences.getString("tts_neutral", neutralDefault);
  settings_.neutralTtsVoice = isSafeName(savedNeutral, 160) ? savedNeutral : neutralDefault;
  if (schema < 7 && settings_.ttsModel == "pocket-tts") {
    if (settings_.ttsVoice == "alba" || settings_.ttsVoice == "marius") settings_.ttsVoice = kDefaultTtsVoice;
    if (settings_.neutralTtsVoice == "marius") settings_.neutralTtsVoice = "alba";
  }
  const String savedPolishModel = preferences.getString("tts_pl_model", settings_.polishTtsModel);
  settings_.polishTtsModel = isAllowedModel(savedPolishModel) ? savedPolishModel : String("piper-pl_PL-gosia-medium-crispasr");
  const String savedPolishVoice = preferences.getString("tts_pl_voice", settings_.polishTtsVoice);
  settings_.polishTtsVoice = isSafeName(savedPolishVoice, 160) ? savedPolishVoice : String("default");
  settings_.eventRemarks = preferences.getBool("event_remarks", true);
  settings_.conversationOffers = preferences.getBool("conv_offers", true);
  const String savedZone = preferences.getString("clock_tz", settings_.clockTimezone);
  if (isClockZone(savedZone)) settings_.clockTimezone = savedZone;
  const String savedNtp = preferences.getString("clock_ntp", "");
  if (savedNtp.length() <= 96 && (!savedNtp.length() || isSafeTlsHost(savedNtp))) settings_.clockNtpServer = savedNtp;
  const String savedPlace = preferences.getString("weather_place", "");
  const String savedLat = preferences.getString("weather_lat", "");
  const String savedLon = preferences.getString("weather_lon", "");
  if (isSafeName(savedPlace, 48) && validCoordinate(savedLat, 90.0) && validCoordinate(savedLon, 180.0)) {
    settings_.weatherPlace = savedPlace;
    settings_.weatherLatitude = savedLat;
    settings_.weatherLongitude = savedLon;
    settings_.weatherEnabled = preferences.getBool("weather_on", false);
  }
  if (!normalizeModelList(preferences.getString("chat_favs", ""),
                          settings_.aiModel, settings_.chatFavorites)) {
    settings_.chatFavorites = settings_.aiModel;
  }
  if (!normalizeModelList(preferences.getString("vision_favs", ""),
                          settings_.visionModel, settings_.visionFavorites)) {
    settings_.visionFavorites = settings_.visionModel;
  }
  settings_.assistantLanguage =
      preferences.getUChar("lang", static_cast<uint8_t>(settings_.assistantLanguage)) == 1
          ? AssistantLanguage::Polish
          : AssistantLanguage::English;
  if (schema >= 4 && schema < 7 && settings_.assistantLanguage == AssistantLanguage::Polish &&
      settings_.ttsModel != "pocket-tts") {
    settings_.polishTtsModel = settings_.ttsModel;
    settings_.polishTtsVoice = settings_.ttsVoice;
  }
  settings_.spokenReplies = preferences.getBool("spoken_reply", true);
  settings_.playfulPersonality = preferences.getBool("playful", true);
  settings_.continuousConversation =
      preferences.getBool("cont_voice", settings_.continuousConversation);
  settings_.visionAutoApply =
      preferences.getBool("auto_frame", settings_.visionAutoApply);
  settings_.standbyMinutes =
      preferences.getUChar("standby_min", settings_.standbyMinutes);
  if (settings_.standbyMinutes > 60) settings_.standbyMinutes = 2;

  if (schema != kSchemaVersion) {
    preferences.putUChar("backend", static_cast<uint8_t>(settings_.backend));
    preferences.putString("device_name", settings_.deviceName);
    preferences.putString("ap_ssid", settings_.setupApSsid);
    preferences.putString("vision_model", settings_.visionModel);
    preferences.putString("stt_model", settings_.sttModel);
    preferences.putString("tts_model", settings_.ttsModel);
    preferences.putString("tts_voice", settings_.ttsVoice);
    preferences.putString("tts_neutral", settings_.neutralTtsVoice);
    preferences.putString("tts_play_model", settings_.playfulTtsModel);
    preferences.putString("tts_pl_model", settings_.polishTtsModel);
    preferences.putString("tts_pl_voice", settings_.polishTtsVoice);
    preferences.putBool("event_remarks", settings_.eventRemarks);
    preferences.putString("chat_favs", settings_.chatFavorites);
    preferences.putString("vision_favs", settings_.visionFavorites);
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
  ok = preferences.putUChar("backend", static_cast<uint8_t>(candidate.backend)) ==
           sizeof(uint8_t) &&
       ok;
  ok = preferences.putString("gw_ip", candidate.gatewayIp.toString()) > 0 && ok;
  ok = preferences.putUShort("gw_port", candidate.gatewayPort) == sizeof(uint16_t) && ok;
  ok = preferences.putUShort("time_port", candidate.timePort) == sizeof(uint16_t) && ok;
  ok = preferences.putBool("use_tls", candidate.useTls) == 1 && ok;
  if (candidate.localAiApiKey.length() == 0) {
    preferences.remove("api_key");
  } else {
    ok = preferences.putString("api_key", candidate.localAiApiKey) > 0 && ok;
  }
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
  ok = preferences.putString("device_name", candidate.deviceName) > 0 && ok;
  ok = preferences.putString("ap_ssid", candidate.setupApSsid) > 0 && ok;
  ok = preferences.putString("ap_pw", candidate.setupApPassword) > 0 && ok;
  ok = preferences.putString("admin_pw", candidate.adminPassword) > 0 && ok;
  ok = preferences.putString("ai_model", candidate.aiModel) > 0 && ok;
  ok = preferences.putString("vision_model", candidate.visionModel) > 0 && ok;
  ok = preferences.putString("stt_model", candidate.sttModel) > 0 && ok;
  ok = preferences.putString("tts_model", candidate.ttsModel) > 0 && ok;
  ok = preferences.putString("tts_voice", candidate.ttsVoice) > 0 && ok;
  ok = preferences.putString("tts_neutral", candidate.neutralTtsVoice) > 0 && ok;
  ok = preferences.putString("tts_play_model", candidate.playfulTtsModel) > 0 && ok;
  if (candidate.playfulVoiceInstructions.length()) {
    ok = preferences.putString("tts_style", candidate.playfulVoiceInstructions) > 0 && ok;
  } else if (preferences.isKey("tts_style")) {
    ok = preferences.remove("tts_style") && ok;
  }
  ok = preferences.putString("tts_pl_model", candidate.polishTtsModel) > 0 && ok;
  ok = preferences.putString("tts_pl_voice", candidate.polishTtsVoice) > 0 && ok;
  ok = preferences.putBool("event_remarks", candidate.eventRemarks) == 1 && ok;
  ok = preferences.putBool("conv_offers", candidate.conversationOffers) == 1 && ok;
  ok = preferences.putString("clock_tz", candidate.clockTimezone) > 0 && ok;
  const auto saveOptional = [&](const char* key, const String& value) {
    if (value.length()) ok = preferences.putString(key, value) > 0 && ok;
    else if (preferences.isKey(key)) ok = preferences.remove(key) && ok;
  };
  saveOptional("chat_pl_model", candidate.polishChatModel);
  saveOptional("clock_ntp", candidate.clockNtpServer);
  saveOptional("weather_place", candidate.weatherPlace);
  saveOptional("weather_lat", candidate.weatherLatitude);
  saveOptional("weather_lon", candidate.weatherLongitude);
  ok = preferences.putBool("weather_on", candidate.weatherEnabled) == 1 && ok;
  String chatList, visionList;
  normalizeModelList(candidate.chatFavorites, candidate.aiModel, chatList);
  normalizeModelList(candidate.visionFavorites, candidate.visionModel, visionList);
  ok = preferences.putString("chat_favs", chatList) > 0 && ok;
  ok = preferences.putString("vision_favs", visionList) > 0 && ok;
  ok = preferences.putUChar("lang", static_cast<uint8_t>(candidate.assistantLanguage)) ==
           sizeof(uint8_t) &&
       ok;
  ok = preferences.putBool("spoken_reply", candidate.spokenReplies) == 1 && ok;
  ok = preferences.putBool("playful", candidate.playfulPersonality) == 1 && ok;
  ok = preferences.putBool("cont_voice", candidate.continuousConversation) == 1 && ok;
  ok = preferences.putBool("auto_frame", candidate.visionAutoApply) == 1 && ok;
  ok = preferences.putUChar("standby_min", candidate.standbyMinutes) ==
           sizeof(uint8_t) &&
       ok;
  ok = preferences.putUInt("schema", kSchemaVersion) == sizeof(uint32_t) && ok;
  ok = preferences.putBool("ready", true) == 1 && ok;
  preferences.end();

  if (!ok) {
    error = "The settings could not be saved completely.";
    return false;
  }

  settings_ = candidate;
  settings_.chatFavorites = chatList;
  settings_.visionFavorites = visionList;
  settings_.networkConfigured = true;
  Serial.printf("[settings] saved %s configuration to NVS\n",
                aiBackendName(settings_.backend));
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

// Only spoken startup remarks persist their rotation, at most one small
// NVS write per boot. Versioned keys keep future pool changes independent.
static const char* bootReplyKey(const bool playful, const AssistantLanguage language) {
  const bool polish = language == AssistantLanguage::Polish;
  return playful ? (polish ? "bp_pl_v1" : "bp_en_v1")
                 : (polish ? "bn_pl_v1" : "bn_en_v1");
}

uint32_t DeviceSettingsStore::loadBootReplyHistory(const bool playful,
                                                  const AssistantLanguage language) const {
  Preferences preferences;
  if (!preferences.begin(kNamespace, true)) return 0xFF000000U;
  const uint32_t history = preferences.getUInt(
      bootReplyKey(playful, language), 0xFF000000U);
  preferences.end();
  return history;
}

bool DeviceSettingsStore::saveBootReplyHistory(const bool playful,
                                               const AssistantLanguage language,
                                               const uint32_t history) {
  Preferences preferences;
  if (!preferences.begin(kNamespace, false)) return false;
  const bool ok = preferences.putUInt(bootReplyKey(playful, language), history) == sizeof(history);
  preferences.end();
  return ok;
}

bool DeviceSettingsStore::saveEventRemarks(const bool enabled, String& error) {
  Preferences preferences;
  if (!preferences.begin(kNamespace, false)) { error = "Cannot open assistant preferences."; return false; }
  const bool ok = preferences.putBool("event_remarks", enabled) == 1;
  preferences.end();
  if (!ok) { error = "Cannot save automatic remarks preference."; return false; }
  settings_.eventRemarks = enabled;
  return true;
}

bool DeviceSettingsStore::saveSpeechPreferences(const bool spokenReplies,
                                                const bool playfulPersonality,
                                                String& error) {
  Preferences preferences;
  if (!preferences.begin(kNamespace, false)) {
    error = "Cannot open assistant preferences.";
    return false;
  }
  const bool speechOk = preferences.putBool("spoken_reply", spokenReplies) == 1;
  const bool styleOk = preferences.putBool("playful", playfulPersonality) == 1;
  preferences.end();
  if (!speechOk || !styleOk) {
    error = "Cannot save speech preferences.";
    return false;
  }
  settings_.spokenReplies = spokenReplies;
  settings_.playfulPersonality = playfulPersonality;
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
  if (!isAllowedModel(candidate.aiModel) ||
      (candidate.polishChatModel.length() && !isAllowedModel(candidate.polishChatModel)) ||
      !isAllowedModel(candidate.visionModel) ||
      !isAllowedModel(candidate.sttModel) ||
      !isAllowedModel(candidate.ttsModel) ||
      !isAllowedModel(candidate.playfulTtsModel) ||
      !isAllowedModel(candidate.polishTtsModel)) {
    error = "One of the configured model names contains unsupported characters.";
    return false;
  }
  String normalized;
  if (!normalizeModelList(candidate.chatFavorites, candidate.aiModel, normalized) ||
      !normalizeModelList(candidate.visionFavorites, candidate.visionModel, normalized)) {
    error = "Save at most 8 distinct valid model IDs per role, including the selected model.";
    return false;
  }
  if (!isSafeName(candidate.ttsVoice, 160) ||
      !isSafeName(candidate.neutralTtsVoice, 160) ||
      !isSafeName(candidate.polishTtsVoice, 160)) {
    error = "The TTS voice must contain 1 to 160 characters and no line breaks.";
    return false;
  }
  if (!isClockZone(candidate.clockTimezone) || candidate.clockNtpServer.length() > 96 ||
      (candidate.clockNtpServer.length() && !isSafeTlsHost(candidate.clockNtpServer))) {
    error = "Use a POSIX clock timezone and an optional NTP hostname or IPv4 address.";
    return false;
  }
  const bool anyWeatherLocation = candidate.weatherPlace.length() || candidate.weatherLatitude.length() || candidate.weatherLongitude.length();
  if ((candidate.weatherEnabled || anyWeatherLocation) &&
      (!isSafeName(candidate.weatherPlace, 48) || !validCoordinate(candidate.weatherLatitude, 90.0) ||
       !validCoordinate(candidate.weatherLongitude, 180.0))) {
    error = "Weather needs a place label and decimal latitude (-90..90) and longitude (-180..180). Clear all three fields if not needed.";
    return false;
  }
  if (candidate.playfulVoiceInstructions.length() > app_config::MAX_VOICE_STYLE_BYTES ||
      !isSafeText(candidate.playfulVoiceInstructions)) {
    error = "The English Playful voice description must be at most 900 bytes without line breaks.";
    return false;
  }
  if (candidate.localAiApiKey.length() > kMaximumApiKeyBytes ||
      !isSafeText(candidate.localAiApiKey)) {
    error = "The LocalAI API key is too long or contains a line break.";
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
  if (!isSafeName(candidate.deviceName, 32)) {
    error = "Device name must contain 1 to 32 bytes and no line breaks.";
    return false;
  }
  if (!isSafeName(candidate.setupApSsid, 32)) {
    error = "Setup AP name must contain 1 to 32 bytes and no line breaks.";
    return false;
  }
  if (candidate.setupApPassword.length() < 8 ||
      candidate.setupApPassword.length() > 63 ||
      !isSafeText(candidate.setupApPassword)) {
    error = "The setup Wi-Fi password must contain 8 to 63 characters.";
    return false;
  }
  if (!validateAdminPassword(candidate.adminPassword, error)) return false;

  if (candidate.backend == AiBackend::LocalAi && candidate.useTls) {
    error = "Direct LocalAI mode uses HTTP inside the private LAN. Use an API key, or select the compatibility gateway for private TLS.";
    return false;
  }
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
    error = "Server address must be a private IPv4 address from the local network.";
    return false;
  }
  if (candidate.gatewayPort == 0) {
    error = "Server port must be between 1 and 65535.";
    return false;
  }
  if (candidate.backend == AiBackend::LocalVisionGateway) {
    if (candidate.timePort == 0) {
      error = "Gateway time port must be between 1 and 65535.";
      return false;
    }
    if (candidate.useTls && candidate.gatewayPort == candidate.timePort) {
      error = "HTTPS and time bootstrap ports must be different.";
      return false;
    }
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

bool DeviceSettingsStore::normalizeModelList(const String& input,
                                             const String& selected,
                                             String& output) {
  output = "";
  if (input.length() > MAX_SAVED_MODELS * 100U || !isAllowedModel(selected)) return false;
  String items[MAX_SAVED_MODELS];
  uint8_t count = 0;
  auto add = [&](const String& item) -> bool {
    if (!isAllowedModel(item)) return false;
    for (uint8_t i = 0; i < count; ++i) if (items[i] == item) return true;
    if (count >= MAX_SAVED_MODELS) return false;
    items[count++] = item;
    return true;
  };
  size_t start = 0;
  for (size_t i = 0; i <= input.length(); ++i) {
    if (i != input.length() && input[i] != ',') continue;
    String item = input.substring(start, i);
    item.trim();
    if (item.length() && !add(item)) return false;
    start = i + 1U;
  }
  if (!add(selected)) return false;
  for (uint8_t i = 0; i < count; ++i) {
    if (i) output += ',';
    output += items[i];
  }
  return true;
}

String DeviceSettingsStore::nextSavedModel(const String& list,
                                           const String& current,
                                           const uint8_t step) {
  String normalized;
  if (!normalizeModelList(list, current, normalized)) return current;
  String items[MAX_SAVED_MODELS];
  uint8_t count = 0, selected = 0;
  size_t start = 0;
  for (size_t i = 0; i <= normalized.length(); ++i) {
    if (i != normalized.length() && normalized[i] != ',') continue;
    items[count] = normalized.substring(start, i);
    if (items[count] == current) selected = count;
    ++count;
    start = i + 1U;
  }
  return count ? items[(selected + step) % count] : current;
}

bool DeviceSettingsStore::saveModelSelection(const bool vision,
                                             const String& model,
                                             String& error) {
  const String& current = vision ? settings_.visionModel : settings_.aiModel;
  const String& list = vision ? settings_.visionFavorites : settings_.chatFavorites;
  bool found = model == current;
  for (uint8_t i = 1; i < MAX_SAVED_MODELS && !found; ++i) {
    found = nextSavedModel(list, current, i) == model;
  }
  if (!found || !isAllowedModel(model)) { error = "Model is not in the saved list."; return false; }
  if (model == current) return true;
  Preferences preferences;
  if (!preferences.begin(kNamespace, false)) { error = "Cannot open model settings."; return false; }
  const bool ok = preferences.putString(vision ? "vision_model" : "ai_model", model) > 0;
  preferences.end();
  if (!ok) { error = "Cannot save selected model."; return false; }
  if (vision) settings_.visionModel = model;
  else settings_.aiModel = model;
  return true;
}

uint8_t DeviceSettingsStore::allowedModelCount() {
  return static_cast<uint8_t>(sizeof(kAllowedAiModels) / sizeof(kAllowedAiModels[0]));
}

String DeviceSettingsStore::allowedModelAt(const uint8_t index) {
  if (index >= allowedModelCount()) return String();
  return String(kAllowedAiModels[index]);
}
