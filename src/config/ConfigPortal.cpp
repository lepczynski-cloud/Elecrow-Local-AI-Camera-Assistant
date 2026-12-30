#include "ConfigPortal.h"

#include "net/LocalAiClient.h"

#include <WiFi.h>
#include <esp_system.h>

#include "app_config.h"

namespace {
constexpr uint16_t kDnsPort = 53;
constexpr char kAdminUser[] = "admin";
constexpr char kSessionCookie[] = "lv_session";

String pageShell(const String& title, const String& content) {
  String page;
  page.reserve(content.length() + 4700);
  page += F("<!doctype html><html lang='en'><head><meta charset='utf-8'>");
  page += F("<meta name='viewport' content='width=device-width,initial-scale=1'>");
  page += F("<meta name='theme-color' content='#071321'><title>");
  page += title;
  page += F("</title><style>");
  page += F("*{box-sizing:border-box}body{font-family:system-ui,-apple-system,Segoe UI,sans-serif;background:#071321;color:#edf7ff;margin:0;padding:18px}");
  page += F("main{max-width:760px;margin:auto;background:#0d1d2c;border:1px solid #26465d;border-radius:18px;padding:24px;box-shadow:0 20px 70px #0007}");
  page += F("h1{font-size:1.55rem;margin:0 0 7px}h2{font-size:1.05rem;margin:28px 0 8px}.muted{color:#9db1c3}.note{background:#0b3145;border-left:4px solid #39c7ff;padding:13px;margin:17px 0;border-radius:7px}.ok{background:#123a28;border-left-color:#42d58a}.err{background:#472020;border-left-color:#ff6478}.warn{background:#4a3616;border-left-color:#ffb744}");
  page += F("label{display:block;font-weight:700;margin:15px 0 6px}input,select,textarea{width:100%;padding:11px 12px;border-radius:9px;border:1px solid #3a6178;background:#071321;color:#edf7ff;font:inherit}textarea{min-height:150px;resize:vertical;font-family:ui-monospace,SFMono-Regular,Consolas,monospace;font-size:.82rem;line-height:1.35}");
  page += F("input[readonly]{color:#a7efff;background:#0a1724}.pair{display:grid;grid-template-columns:1fr;gap:8px}.pair code{display:block;overflow-wrap:anywhere;background:#071321;border:1px solid #29495e;border-radius:8px;padding:10px;color:#a7efff}");
  page += F("input[type=checkbox]{width:auto;margin-right:8px}.check{font-weight:500}.grid{display:grid;grid-template-columns:1fr 1fr;gap:14px}.actions{display:flex;gap:12px;flex-wrap:wrap;margin-top:22px}");
  page += F("button,.button{display:inline-block;border:0;border-radius:9px;padding:11px 16px;font-weight:800;cursor:pointer;background:#1689be;color:white;text-decoration:none}.secondary{background:#314b60}.danger{background:#a6203c}code{background:#071321;padding:2px 5px;border-radius:4px}");
  page += F(".version{float:right;color:#6ddcff;font-size:.8rem;font-weight:800}.advanced{border:1px solid #29495e;border-radius:12px;padding:0 14px 14px;margin-top:14px}.advanced summary{cursor:pointer;padding:13px 0;font-weight:800}.tag{display:inline-block;padding:3px 8px;border:1px solid #2f6079;border-radius:999px;color:#a7efff;font-size:.78rem;margin-right:5px}");
  page += F("@media(max-width:560px){body{padding:10px}main{padding:18px}.grid{grid-template-columns:1fr}.version{float:none;display:block;margin-bottom:8px}}");
  page += F("</style></head><body><main>");
  page += content;
  page += F("</main></body></html>");
  return page;
}
}  // namespace

ConfigPortal::ConfigPortal(DeviceSettingsStore& settingsStore)
    : settingsStore_(settingsStore) {}

bool ConfigPortal::begin(String& error) {
  if (active_) return true;

  apSsid_ = settingsStore_.current().setupApSsid;
  apPassword_ = settingsStore_.current().setupApPassword;
  if (apSsid_.length() < 1 || apSsid_.length() > 32) {
    error = "The temporary setup network name is invalid.";
    return false;
  }
  if (apPassword_.length() < 8 || apPassword_.length() > 63) {
    error = "The temporary setup network password is invalid.";
    return false;
  }

  sessionToken_ = randomToken();
  csrfToken_ = randomToken();

  const bool stationConnected = WiFi.status() == WL_CONNECTED;
  WiFi.mode(stationConnected ? WIFI_AP_STA : WIFI_AP);
  if (!WiFi.softAPConfig(apAddress_, apAddress_, IPAddress(255, 255, 255, 0))) {
    error = "Cannot configure the setup access point address.";
    return false;
  }
  if (!WiFi.softAP(apSsid_.c_str(), apPassword_.c_str(), 1, false, 2)) {
    error = "Cannot start the setup Wi-Fi access point.";
    return false;
  }

  dns_.setErrorReplyCode(DNSReplyCode::NoError);
  if (!dns_.start(kDnsPort, "*", apAddress_)) {
    WiFi.softAPdisconnect(true);
    error = "Cannot start the captive portal DNS service.";
    return false;
  }

  if (!headersRegistered_) {
    const char* headers[] = {"Cookie"};
    server_.collectHeaders(headers, 1);
    headersRegistered_ = true;
  }
  registerRoutes();
  server_.begin();
  startedAt_ = millis();
  restartAt_ = 0;
  active_ = true;
  Serial.printf("[setup] AP started for 5 minutes: %s, URL=http://%s\n",
                apSsid_.c_str(), apAddress_.toString().c_str());
  return true;
}

bool ConfigPortal::handle() {
  if (!active_) return false;
  dns_.processNextRequest();
  server_.handleClient();

  if (restartAt_ != 0 && static_cast<int32_t>(millis() - restartAt_) >= 0) {
    delay(100);
    ESP.restart();
  }
  if (restartAt_ == 0 &&
      millis() - startedAt_ >= app_config::CONFIG_PORTAL_TIMEOUT_MS) {
    Serial.println("[setup] five-minute setup window ended");
    end();
    return false;
  }
  delay(3);
  return true;
}

void ConfigPortal::end() {
  if (!active_) return;
  dns_.stop();
  server_.stop();
  WiFi.softAPdisconnect(true);
  active_ = false;
  sessionToken_ = "";
  csrfToken_ = "";
  if (settingsStore_.hasNetworkConfiguration()) {
    WiFi.mode(WIFI_STA);
  } else {
    WiFi.mode(WIFI_OFF);
  }
  Serial.println("[setup] temporary AP stopped");
}

uint32_t ConfigPortal::remainingSeconds() const {
  if (!active_) return 0;
  const uint32_t elapsed = millis() - startedAt_;
  if (elapsed >= app_config::CONFIG_PORTAL_TIMEOUT_MS) return 0;
  return (app_config::CONFIG_PORTAL_TIMEOUT_MS - elapsed + 999U) / 1000U;
}

void ConfigPortal::registerRoutes() {
  if (routesRegistered_) return;
  routesRegistered_ = true;

  server_.on("/", HTTP_GET, [this]() { handleRoot(); });
  server_.on("/login", HTTP_POST, [this]() { handleLogin(); });
  server_.on("/password", HTTP_GET, [this]() { handlePasswordPage(); });
  server_.on("/password", HTTP_POST, [this]() { handlePasswordChange(); });
  server_.on("/settings", HTTP_GET, [this]() { handleSettingsPage(); });
  server_.on("/save", HTTP_POST, [this]() { handleSave(); });
  server_.on("/discover-models", HTTP_POST, [this]() { handleDiscoverModels(); });
  server_.on("/reset", HTTP_POST, [this]() { handleReset(); });
  server_.on("/logout", HTTP_POST, [this]() { handleLogout(); });

  server_.on("/generate_204", HTTP_ANY, [this]() { handleCaptiveRedirect(); });
  server_.on("/hotspot-detect.html", HTTP_ANY, [this]() { handleCaptiveRedirect(); });
  server_.on("/connecttest.txt", HTTP_ANY, [this]() { handleCaptiveRedirect(); });
  server_.on("/ncsi.txt", HTTP_ANY, [this]() { handleCaptiveRedirect(); });
  server_.onNotFound([this]() { handleCaptiveRedirect(); });
}

void ConfigPortal::handleRoot() {
  if (!isAuthenticated()) {
    sendHtml(200, renderLogin());
    return;
  }
  sendRedirect("/settings");
}

void ConfigPortal::handleLogin() {
  const String username = server_.arg("username");
  const String password = server_.arg("password");
  if (username != kAdminUser ||
      !secureEquals(password, settingsStore_.current().adminPassword)) {
    sendHtml(401, renderLogin("Incorrect username or password."));
    return;
  }
  sessionToken_ = randomToken();
  setSessionCookie();
  sendRedirect("/settings");
}

void ConfigPortal::handlePasswordPage() {
  if (!requireAuthenticated()) return;
  sendHtml(200, renderPasswordChange());
}

void ConfigPortal::handlePasswordChange() {
  if (!requireAuthenticated()) return;
  if (!validCsrf()) {
    sendHtml(403, renderPasswordChange(
                      "The setup session token is invalid. Reload the page."));
    return;
  }
  const String password = server_.arg("new_password");
  const String confirmation = server_.arg("confirm_password");
  if (password != confirmation) {
    sendHtml(400, renderPasswordChange("The two passwords do not match."));
    return;
  }
  String error;
  if (!settingsStore_.saveAdminPassword(password, error)) {
    sendHtml(400, renderPasswordChange(error));
    return;
  }
  sendRedirect("/settings");
}

void ConfigPortal::handleSettingsPage() {
  if (!requireAuthenticated()) return;
  sendHtml(200, renderSettings());
}

void ConfigPortal::handleDiscoverModels() {
  auto reply = [this](const int status, const String& message) {
    JsonDocument document;
    document["error"] = message;
    String body;
    serializeJson(document, body);
    server_.sendHeader("Cache-Control", "no-store");
    server_.send(status, "application/json", body);
  };
  if (!isAuthenticated() || !validCsrf()) {
    reply(403, "Log in again before checking models.");
    return;
  }
  if (WiFi.status() != WL_CONNECTED) {
    reply(409, "Save Wi-Fi settings first, then reopen Setup AP after the camera connects.");
    return;
  }
  const DeviceSettings& saved = settingsStore_.current();
  DeviceSettings candidate = saved;
  IPAddress target;
  uint16_t port = 0;
  if (!target.fromString(server_.arg("server_ip")) ||
      !DeviceSettingsStore::isPrivateIpv4(target) ||
      target == apAddress_ || target == WiFi.localIP() ||
      !parsePort(server_.arg("server_port"), port)) {
    reply(400, "Enter the LocalAI host private IPv4 address and port, not the camera address.");
    return;
  }
  candidate.backend = AiBackend::LocalAi;
  candidate.useTls = false;
  candidate.gatewayIp = target;
  candidate.gatewayPort = port;
  candidate.localAiApiKey = "";
  if (!server_.hasArg("clear_api_key")) {
    const String submitted = server_.arg("api_key");
    if (submitted.length()) {
      candidate.localAiApiKey = submitted;
    } else if (saved.usesLocalAi() && saved.gatewayIp == target && saved.gatewayPort == port) {
      candidate.localAiApiKey = saved.localAiApiKey;
    }
  }
  LocalAiClient probe;
  String error;
  JsonDocument models;
  if (!probe.begin(candidate, error) || !probe.discoverModels(models, error)) {
    reply(502, error.length() ? error : String("Local API discovery failed."));
    return;
  }
  JsonDocument response;
  response["status"] = probe.lastHttpStatus();
  JsonArray ids = response["models"].to<JsonArray>();
  for (JsonVariant item : models["data"].as<JsonArray>()) {
    const String id = String(item["id"] | "");
    if (DeviceSettingsStore::isAllowedModel(id)) ids.add(id);
    if (ids.size() >= 128) break;
  }
  String body;
  serializeJson(response, body);
  server_.sendHeader("Cache-Control", "no-store");
  server_.send(200, "application/json", body);
}

void ConfigPortal::handleSave() {
  if (!requireAuthenticated()) return;
  if (!validCsrf()) {
    sendHtml(403, renderSettings(
                      "The setup session token is invalid. Reload the page."));
    return;
  }

  DeviceSettings candidate = settingsStore_.current();
  candidate.networkConfigured = true;
  candidate.deviceName = server_.arg("device_name");
  candidate.deviceName.trim();
  candidate.setupApSsid = server_.arg("setup_ap_ssid");
  candidate.setupApSsid.trim();

  candidate.wifiSsid = server_.arg("ssid");
  candidate.wifiSsid.trim();
  const bool openNetwork = server_.hasArg("open_network");
  const String submittedPassword = server_.arg("wifi_password");
  if (openNetwork) {
    candidate.wifiPassword = "";
  } else if (submittedPassword.length() > 0) {
    candidate.wifiPassword = submittedPassword;
  }

  candidate.backend = server_.arg("backend") == "gateway"
                          ? AiBackend::LocalVisionGateway
                          : AiBackend::LocalAi;

  IPAddress serverAddress;
  const String serverText = server_.arg("server_ip");
  if (!serverAddress.fromString(serverText)) {
    sendHtml(400, renderSettings(
                      "Server IP must be a literal private IPv4 address from your local network."));
    return;
  }
  candidate.gatewayIp = serverAddress;
  if (!parsePort(server_.arg("server_port"), candidate.gatewayPort)) {
    sendHtml(400, renderSettings("Server port must be a number from 1 to 65535."));
    return;
  }

  if (candidate.backend == AiBackend::LocalAi) {
    if (candidate.gatewayIp != settingsStore_.current().gatewayIp ||
        candidate.gatewayPort != settingsStore_.current().gatewayPort ||
        !settingsStore_.current().usesLocalAi()) {
      candidate.localAiApiKey = "";
    }
    candidate.useTls = false;
    candidate.tlsServerName = "";
    candidate.serverCaPem = "";
    candidate.timePort = 8081;
    if (server_.hasArg("clear_api_key")) {
      candidate.localAiApiKey = "";
    } else {
      const String submittedApiKey = server_.arg("api_key");
      if (submittedApiKey.length() > 0) candidate.localAiApiKey = submittedApiKey;
    }
  } else {
    candidate.localAiApiKey = "";
    if (!parsePort(server_.arg("time_port"), candidate.timePort)) {
      sendHtml(400, renderSettings(
                        "Gateway time port must be a number from 1 to 65535."));
      return;
    }
    candidate.useTls = server_.hasArg("use_tls");
    candidate.tlsServerName = server_.arg("tls_server_name");
    candidate.tlsServerName.trim();
    candidate.serverCaPem = server_.arg("server_ca_pem");
    candidate.serverCaPem.trim();
    if (!candidate.useTls) {
      candidate.tlsServerName = "";
      candidate.serverCaPem = "";
    }
  }

  candidate.aiModel = server_.arg("ai_model");
  candidate.aiModel.trim();
  if (server_.hasArg("chat_pl_model")) {
    candidate.polishChatModel = server_.arg("chat_pl_model");
    candidate.polishChatModel.trim();
  }
  candidate.visionModel = server_.arg("vision_model");
  candidate.visionModel.trim();
  candidate.sttModel = server_.arg("stt_model");
  candidate.sttModel.trim();
  candidate.ttsModel = server_.arg("tts_model");
  candidate.ttsModel.trim();
  candidate.ttsVoice = server_.arg("tts_voice");
  candidate.ttsVoice.trim();
  candidate.neutralTtsVoice = server_.arg("tts_neutral");
  candidate.neutralTtsVoice.trim();
  candidate.playfulTtsModel = server_.arg("tts_play_model");
  candidate.playfulTtsModel.trim();
  if (server_.hasArg("tts_style")) {
    candidate.playfulVoiceInstructions = server_.arg("tts_style");
    candidate.playfulVoiceInstructions.replace("\r", " ");
    candidate.playfulVoiceInstructions.replace("\n", " ");
    candidate.playfulVoiceInstructions.trim();
  }
  candidate.polishTtsModel = server_.arg("tts_pl_model");
  candidate.polishTtsModel.trim();
  candidate.polishTtsVoice = server_.arg("tts_pl_voice");
  candidate.polishTtsVoice.trim();
  candidate.eventRemarks = server_.hasArg("event_remarks");
  if (server_.hasArg("companion_settings")) {
    candidate.conversationOffers = server_.hasArg("conv_offers");
    candidate.clockTimezone = server_.arg("clock_tz"); candidate.clockTimezone.trim();
    candidate.clockNtpServer = server_.arg("clock_ntp"); candidate.clockNtpServer.trim();
    candidate.weatherEnabled = server_.hasArg("weather_on");
    candidate.weatherPlace = server_.arg("weather_place"); candidate.weatherPlace.trim();
    candidate.weatherLatitude = server_.arg("weather_lat"); candidate.weatherLatitude.trim();
    candidate.weatherLongitude = server_.arg("weather_lon"); candidate.weatherLongitude.trim();
  }
  candidate.chatFavorites = server_.arg("chat_favs");
  candidate.visionFavorites = server_.arg("vision_favs");
  candidate.assistantLanguage =
      server_.arg("assistant_language") == "pl"
          ? AssistantLanguage::Polish
          : AssistantLanguage::English;
  candidate.spokenReplies = server_.hasArg("spoken_replies");
  candidate.playfulPersonality = server_.hasArg("playful_personality");
  candidate.continuousConversation = server_.hasArg("continuous_conversation");
  candidate.visionAutoApply = server_.hasArg("vision_auto_apply");

  const String standbyText = server_.arg("standby_minutes");
  uint16_t standbyValue = 0;
  if (!parsePort(standbyText == "0" ? String("1") : standbyText,
                 standbyValue) ||
      standbyValue > 60U) {
    sendHtml(400, renderSettings("Standby timeout must be 0 to 60 minutes."));
    return;
  }
  candidate.standbyMinutes =
      standbyText == "0" ? 0 : static_cast<uint8_t>(standbyValue);

  const String submittedApPassword = server_.arg("setup_ap_password");
  if (submittedApPassword.length() > 0) {
    candidate.setupApPassword = submittedApPassword;
  }

  String error;
  if (!DeviceSettingsStore::validate(candidate, error)) {
    sendHtml(400, renderSettings(error));
    return;
  }
  if (!settingsStore_.save(candidate, error)) {
    sendHtml(400, renderSettings(error));
    return;
  }

  String body;
  body += F("<h1>Settings saved</h1><div class='note ok'>The camera will restart and use the new Wi-Fi and local AI settings.</div>");
  body += F("<p class='muted'>You can disconnect from the temporary setup Wi-Fi now.</p>");
  sendHtml(200, pageShell("Settings saved", body));
  restartAt_ = millis() + 1800;
}

void ConfigPortal::handleReset() {
  if (!requireAuthenticated()) return;
  if (!validCsrf()) {
    sendMessage(403, "Request rejected",
                "The setup session token is invalid.", "/settings");
    return;
  }

  String error;
  if (!settingsStore_.resetToDefaults(error)) {
    sendMessage(500, "Reset failed", error, "/settings");
    return;
  }

  String body;
  body += F("<h1>Settings reset</h1><div class='note ok'>Network, AI server, pairing and local setup settings were removed. The camera will restart with documented defaults.</div>");
  sendHtml(200, pageShell("Settings reset", body));
  restartAt_ = millis() + 1800;
}

void ConfigPortal::handleLogout() {
  if (!validCsrf()) {
    sendMessage(403, "Request rejected",
                "The setup session token is invalid.");
    return;
  }
  clearSessionCookie();
  sessionToken_ = randomToken();
  sendRedirect("/");
}

void ConfigPortal::handleCaptiveRedirect() {
  server_.sendHeader("Location",
                     String("http://") + apAddress_.toString() + "/", true);
  server_.send(302, "text/plain", "Open the setup page.");
}

bool ConfigPortal::isAuthenticated() const {
  if (sessionToken_.length() == 0) return false;
  const String cookie = server_.header("Cookie");
  const String expected = String(kSessionCookie) + "=" + sessionToken_;
  return cookie.indexOf(expected) >= 0;
}

bool ConfigPortal::requireAuthenticated() {
  if (!isAuthenticated()) {
    sendRedirect("/");
    return false;
  }
  return true;
}

bool ConfigPortal::validCsrf() const {
  return server_.hasArg("csrf") && server_.arg("csrf") == csrfToken_;
}

void ConfigPortal::setSessionCookie() {
  server_.sendHeader("Set-Cookie",
                     String(kSessionCookie) + "=" + sessionToken_ +
                         "; Path=/; HttpOnly; SameSite=Strict");
}

void ConfigPortal::clearSessionCookie() {
  server_.sendHeader("Set-Cookie",
                     String(kSessionCookie) +
                         "=; Path=/; Max-Age=0; HttpOnly; SameSite=Strict");
}

void ConfigPortal::sendRedirect(const String& path) {
  server_.sendHeader("Location", path, true);
  server_.send(303, "text/plain", "Continue.");
}

void ConfigPortal::sendHtml(const int statusCode, const String& html) {
  server_.sendHeader("Cache-Control", "no-store, max-age=0");
  server_.sendHeader("Pragma", "no-cache");
  server_.sendHeader("X-Content-Type-Options", "nosniff");
  server_.sendHeader("X-Frame-Options", "DENY");
  server_.sendHeader(
      "Content-Security-Policy",
      String("default-src 'none'; style-src 'unsafe-inline'; connect-src 'self'; script-src 'nonce-") +
          csrfToken_ + "'; form-action 'self'; base-uri 'none'; frame-ancestors 'none'");
  server_.send(statusCode, "text/html; charset=utf-8", html);
}

void ConfigPortal::sendMessage(const int statusCode, const String& title,
                               const String& message,
                               const String& returnPath) {
  String body;
  body += "<h1>" + htmlEscape(title) + "</h1>";
  body += "<div class='note err'>" + htmlEscape(message) + "</div>";
  body += "<p><a class='button' href='" + htmlEscape(returnPath) +
          "'>Return</a></p>";
  sendHtml(statusCode, pageShell(title, body));
}

String ConfigPortal::renderLogin(const String& notice) const {
  String body;
  body.reserve(3000);
  body += F("<span class='version'>firmware v");
  body += app_config::FIRMWARE_VERSION;
  body += F("</span><h1>Local Vision setup</h1>");
  body += F("<p class='muted'>Configure Wi-Fi, the local AI server and device preferences. This temporary access point closes after five minutes.</p>");
  if (notice.length() > 0) {
    body += "<div class='note err'>" + htmlEscape(notice) + "</div>";
  }
  if (settingsStore_.current().adminPasswordIsDefault()) {
    body += F("<div class='note warn'><strong>Default login:</strong> username <code>admin</code>, password <code>admin</code>. Keeping this password is allowed, although changing it is recommended.</div>");
  }
  body += F("<form method='post' action='/login' autocomplete='off'>");
  body += F("<label for='username'>Username</label><input id='username' name='username' value='admin' maxlength='16' required>");
  body += F("<label for='password'>Administrator password</label><input id='password' name='password' type='password' required autofocus>");
  body += F("<div class='actions'><button type='submit'>Log in</button></div></form>");
  body += F("<p class='muted'>Open <code>http://192.168.4.1</code>. Swipe up on the camera screen at any time to close setup and return Home.</p>");
  return pageShell("Local Vision login", body);
}

String ConfigPortal::renderPasswordChange(const String& notice) const {
  String body;
  body.reserve(2900);
  body += F("<span class='version'>firmware v");
  body += app_config::FIRMWARE_VERSION;
  body += F("</span><h1>Administrator password</h1>");
  body += F("<p class='muted'>Changing the password is optional. The documented <code>admin</code> password may remain in use.</p>");
  if (notice.length() > 0) {
    body += "<div class='note err'>" + htmlEscape(notice) + "</div>";
  }
  body += F("<div class='note'>There is no minimum length or complexity rule. Use any non-empty value without line breaks, including <code>admin</code>.</div>");
  body += F("<form method='post' action='/password' autocomplete='off'>");
  body += "<input type='hidden' name='csrf' value='" + htmlEscape(csrfToken_) + "'>";
  body += F("<label for='new_password'>New administrator password</label><input id='new_password' name='new_password' type='password' required autofocus>");
  body += F("<label for='confirm_password'>Repeat password</label><input id='confirm_password' name='confirm_password' type='password' required>");
  body += F("<div class='actions'><button type='submit'>Save password</button><a class='button secondary' href='/settings'>Cancel</a></div></form>");
  return pageShell("Administrator password", body);
}

String ConfigPortal::renderSettings(const String& notice) const {
  const DeviceSettings& settings = settingsStore_.current();
  String body;
  body.reserve(17000 + settings.serverCaPem.length() + settings.playfulVoiceInstructions.length());
  body += F("<span class='version'>firmware v");
  body += app_config::FIRMWARE_VERSION;
  body += F("</span><h1>Local Vision camera</h1>");
  body += F("<p class='muted'>This camera has a local AI assistant. It can answer ordinary questions, listen to your voice and use a confirmed camera frame when you ask what it can see.</p>");
  body += F("<p><span class='tag'>camera</span><span class='tag'>vision AI</span><span class='tag'>voice</span><span class='tag'>local network</span></p>");
  if (notice.length() > 0) {
    body += "<div class='note err'>" + htmlEscape(notice) + "</div>";
  }

  body += F("<form method='post' action='/save' autocomplete='off'>");
  body += "<input type='hidden' name='csrf' value='" + htmlEscape(csrfToken_) + "'>";

  body += F("<h2>Device</h2><label for='device_name'>Device name</label>");
  body += "<input id='device_name' name='device_name' maxlength='32' required value='" +
          htmlEscape(settings.deviceName) + "'>";

  body += F("<h2>Camera Wi-Fi</h2><label for='ssid'>Wi-Fi SSID</label>");
  body += "<input id='ssid' name='ssid' maxlength='32' required value='" +
          htmlEscape(settings.wifiSsid) + "'>";
  body += F("<label for='wifi_password'>New Wi-Fi password</label>");
  body += F("<input id='wifi_password' name='wifi_password' type='password' maxlength='63' placeholder='Leave blank to keep the saved password'>");
  body += F("<label class='check'><input type='checkbox' name='open_network' value='1'>This Wi-Fi network has no password</label>");

  body += F("<h2>Local AI connection</h2><div class='note'><strong>Simplest option:</strong> select LocalAI direct and enter the LAN address of one official LocalAI container. The camera then uses its OpenAI-compatible vision, transcription and speech endpoints without a separate camera server.</div>");
  body += F("<label for='backend'>Backend type</label><select id='backend' name='backend'>");
  body += String("<option value='localai'") +
          (settings.backend == AiBackend::LocalAi ? " selected" : "") +
          ">LocalAI direct (recommended)</option>";
  body += String("<option value='gateway'") +
          (settings.backend == AiBackend::LocalVisionGateway ? " selected" : "") +
          ">Existing Local Vision compatibility gateway</option></select>";
  body += F("<label for='server_ip'>Server IPv4 on the same LAN</label>");
  body += "<input id='server_ip' name='server_ip' inputmode='decimal' required value='" +
          htmlEscape(settings.gatewayIp.toString()) + "'>";
  body += F("<label for='server_port'>Server port</label>");
  body += "<input id='server_port' name='server_port' inputmode='numeric' required value='" +
          String(settings.gatewayPort) + "'>";
  body += F("<p class='muted'>Use the computer or server LAN address, not <code>127.0.0.1</code>. The official LocalAI container normally listens on port <code>8080</code>.</p>");

  body += F("<h2>LocalAI models</h2><p class='muted'>Choose the installed model for each role. A small vision model is not necessarily a good general assistant. Model discovery reads the configured server from the camera itself. No changes are saved until you select Save and restart.</p>");
  body += F("<label for='api_key'>LocalAI API key (optional)</label><input id='api_key' name='api_key' type='password' maxlength='256' placeholder='Blank keeps the saved key for the same server'>");
  body += F("<label class='check'><input id='clear_api_key' type='checkbox' name='clear_api_key' value='1'>Remove the saved LocalAI API key</label>");
  body += F("<div class='actions'><button type='button' id='discover_models'>Detect LocalAI / load models</button></div><p id='discovery_status' role='status' class='muted'>If Wi-Fi is not yet connected, save and reopen Setup AP. You can also enter model IDs manually.</p>");
  auto modelField = [&](const char* name, const char* label, const String& value) {
    body += "<label for='" + String(name) + "'>" + label + "</label>";
    body += "<input id='" + String(name) + "' name='" + name + "' maxlength='96' required value='" + htmlEscape(value) + "'>";
    body += "<select hidden id='" + String(name) + "_pick' aria-label='Select installed model'></select>";
  };
  modelField("ai_model", "Chat model", settings.aiModel);
  body += F("<label for='chat_pl_model'>Polish chat model (optional; blank = shared Chat model)</label>");
  body += "<input id='chat_pl_model' name='chat_pl_model' maxlength='96' value='" +
          htmlEscape(settings.polishChatModel) + "'>";
  body += F("<select hidden id='chat_pl_model_pick' aria-label='Select installed Polish chat model'></select><p class='muted'>Direct LocalAI only. Try a multilingual non-thinking instruct model or a Polish-trained model. This does not change the English selection.</p>");
  modelField("vision_model", "Vision model", settings.visionModel);
  if (settings.usesLocalAi()) {
    body += F("<p class='muted'>Save up to eight model IDs per role (including the active one). The camera cycles through saved, installed models. Select from discovery or type exact IDs separated by commas.</p>");
  } else {
    body += F("<p class='muted'>Favorites are used in LocalAI direct mode; the compatibility gateway retains its original model selection.</p>");
  }
  auto favoritesField = [&](const char* name, const char* label, const String& value) {
    body += "<label for='" + String(name) + "'>" + label + "</label>";
    body += "<input id='" + String(name) + "' name='" + name + "' maxlength='800' value='" + htmlEscape(value) + "'>";
    body += "<select hidden id='" + String(name) + "_pick' aria-label='Add installed model'></select>";
  };
  favoritesField("chat_favs", "Saved chat models (comma-separated)", settings.chatFavorites);
  favoritesField("vision_favs", "Saved vision models (comma-separated)", settings.visionFavorites);
  modelField("stt_model", "Speech-to-text model", settings.sttModel);
  modelField("tts_model", "Neutral English TTS model", settings.ttsModel);
  modelField("tts_play_model", "Playful English TTS model", settings.playfulTtsModel);
  modelField("tts_pl_model", "Polish TTS model (Neutral only)", settings.polishTtsModel);
  body += F("<p class='muted'>The same compatible model can be used for chat and vision. The installed list is not a guarantee of model capability. Recommended example: Gemma for chat, Moondream for vision, Whisper for STT and Pocket TTS for English speech.</p>");
  body += F("<label for='tts_voice'>Playful English voice (Pocket TTS: eponine, azelma, cosette)</label>");
  body += "<input id='tts_voice' name='tts_voice' maxlength='160' required value='" +
          htmlEscape(settings.ttsVoice) + "'>";
  body += F("<label for='tts_style'>Optional Playful English voice description (VoiceDesign)</label>");
  body += "<textarea id='tts_style' name='tts_style' maxlength='900' spellcheck='false' placeholder='" +
          htmlEscape(String(app_config::VIVI_VOICE_INSTRUCTIONS)) + "'>" +
          htmlEscape(settings.playfulVoiceInstructions) + "</textarea>";
  body += F("<p class='muted'>Leave blank for the current firmware voice design. Paste a description you have auditioned in LocalAI if you want to adjust timbre, pitch, pace or acting without flashing again. Only instruction-capable English Playful TTS models use it; fixed voice presets and Polish are unaffected.</p>");
  body += F("<label for='tts_neutral'>Neutral English voice (Pocket TTS: alba)</label>");
  body += "<input id='tts_neutral' name='tts_neutral' maxlength='160' required value='" +
          htmlEscape(settings.neutralTtsVoice) + "'>";
  body += F("<label for='tts_pl_voice'>Polish voice (default = model speaker)</label>");
  body += "<input id='tts_pl_voice' name='tts_pl_voice' maxlength='160' required value='" +
          htmlEscape(settings.polishTtsVoice) + "'>";
  body += F("<p class='muted'>Each English profile has its own model and voice. Use default to omit the voice field for models with a configured speaker. For more expressive English, install qwen3-tts-cpp-1.7b-voicedesign and select it for Playful with voice default; the firmware sends an original expressive, lightly husky, flirtatious voice description unless you enter a custom one. Pocket TTS has fixed voices; try azelma or cosette if eponine sounds too serious. Existing selections are not changed automatically. For a more natural Polish voice, install omnivoice-cpp (or omnivoice-cpp-hq) in LocalAI, select its exact ID and set Polish voice to default. The firmware sends a neutral feminine voice design. Existing Gosia IDs still work: piper-pl_PL-gosia-medium-crispasr or piper-pl-gosia. Use Detect LocalAI to confirm the exact ID and save. Polish uses only the neutral style. Pocket TTS is not a Polish model. The signed gateway uses its own voice.</p>");

  body += F("<h2>Assistant behavior</h2><label for='assistant_language'>Conversation language</label>");
  body += F("<select id='assistant_language' name='assistant_language'>");
  body += String("<option value='en'") +
          (settings.assistantLanguage == AssistantLanguage::English ? " selected" : "") +
          ">English</option>";
  body += String("<option value='pl'") +
          (settings.assistantLanguage == AssistantLanguage::Polish ? " selected" : "") +
          ">Polish</option></select>";
  body += String("<label class='check'><input type='checkbox' name='spoken_replies' value='1'") +
          (settings.spokenReplies ? " checked" : "") +
          ">Speak answers with the configured TTS voice</label>";
  body += String("<label class='check'><input type='checkbox' name='playful_personality' value='1'") +
          (settings.playfulPersonality ? " checked" : "") +
          ">English Playful voice profile (witty, cheeky and gently sarcastic); unchecked = Neutral. Polish is always neutral.</label>";
  body += String("<label class='check'><input type='checkbox' name='event_remarks' value='1'") +
          (settings.eventRemarks ? " checked" : "") +
          ">Speak a short introduction at boot and optional Playful menu/camera comments</label>";
  body += String("<label class='check'><input type='checkbox' name='continuous_conversation' value='1'") +
          (settings.continuousConversation ? " checked" : "") +
          ">Continue listening after each answer</label>";
  body += String("<label class='check'><input type='checkbox' name='vision_auto_apply' value='1'") +
          (settings.visionAutoApply ? " checked" : "") +
          ">Automatically analyze a voice-requested frame after 3 seconds</label>";
  body += F("<label for='standby_minutes'>Standby after inactivity</label><select id='standby_minutes' name='standby_minutes'>");
  const uint8_t standbyOptions[] = {0, 1, 2, 5, 10};
  for (const uint8_t minutes : standbyOptions) {
    body += "<option value='" + String(minutes) + "'";
    if (minutes == settings.standbyMinutes) body += " selected";
    body += ">" +
            (minutes == 0 ? String("Off")
                          : String(minutes) + " minutes") +
            "</option>";
  }
  body += F("</select>");

  body += F("<h2>Vivi interactions, clock and weather</h2><input type='hidden' name='companion_settings' value='1'>");
  body += String("<label class='check'><input type='checkbox' name='conv_offers' value='1'") +
          (settings.conversationOffers ? " checked" : "") +
          ">Occasional English Vivi Yes/No offers and up to two idle nudges</label>";
  body += F("<label for='clock_tz'>Clock timezone (POSIX)</label>");
  body += "<input id='clock_tz' name='clock_tz' maxlength='96' required value='" + htmlEscape(settings.clockTimezone) + "'>";
  body += F("<label for='clock_ntp'>Optional NTP host (LAN or public)</label>");
  body += "<input id='clock_ntp' name='clock_ntp' maxlength='96' value='" + htmlEscape(settings.clockNtpServer) + "' placeholder='Blank: use LocalAI HTTP Date'>";
  body += F("<p class='muted'>Default clock zone is Poland (CET/CEST with summer time). The clock can use the configured local server HTTP Date; if unavailable, optionally use a LAN NTP host or pool.ntp.org. The latter requires internet. No clock is invented when synchronization fails.</p>");
  body += String("<label class='check'><input type='checkbox' name='weather_on' value='1'") +
          (settings.weatherEnabled ? " checked" : "") + ">Allow current weather from Open-Meteo (HTTPS; internet required)</label>";
  body += F("<label for='weather_place'>Weather location label</label>");
  body += "<input id='weather_place' name='weather_place' maxlength='48' value='" + htmlEscape(settings.weatherPlace) + "' placeholder='e.g. Poznan'>";
  body += F("<label for='weather_lat'>Latitude (decimal)</label>");
  body += "<input id='weather_lat' name='weather_lat' maxlength='16' inputmode='decimal' value='" + htmlEscape(settings.weatherLatitude) + "' placeholder='e.g. 52.4064'>";
  body += F("<label for='weather_lon'>Longitude (decimal)</label>");
  body += "<input id='weather_lon' name='weather_lon' maxlength='16' inputmode='decimal' value='" + htmlEscape(settings.weatherLongitude) + "' placeholder='e.g. 16.9252'>";
  body += F("<p class='muted'>Only configured coordinates are sent to Open-Meteo, on an accepted weather request. No audio, images, prompts, location lookup or LocalAI key are sent. Current conditions only; free API for non-commercial use. Keep disabled for a LAN-only device.</p>");

  body += F("<h2>Temporary setup access point</h2><p class='muted'>The AP is normally off. Open it from Home or by holding BOOT for five seconds. It closes after five minutes, or immediately after an upward swipe on the device.</p>");
  body += F("<label for='setup_ap_ssid'>AP name</label>");
  body += "<input id='setup_ap_ssid' name='setup_ap_ssid' maxlength='32' required value='" +
          htmlEscape(settings.setupApSsid) + "'>";
  body += F("<label for='setup_ap_password'>New AP password</label><input id='setup_ap_password' name='setup_ap_password' type='password' minlength='8' maxlength='63' placeholder='Leave blank to keep the current password'>");

  body += F("<details class='advanced'><summary>Advanced: existing signed compatibility gateway</summary>");
  body += F("<p class='muted'>Use this only when you already run a service implementing the older Local Vision API. New installations should use LocalAI direct.</p>");
  body += F("<div class='pair'><label>Device ID</label><code>");
  body += htmlEscape(settings.deviceId);
  body += F("</code><label>Pairing secret</label><input readonly spellcheck='false' onclick='this.select()' value='");
  body += htmlEscape(settings.sharedSecretHex);
  body += F("'></div>");
  body += F("<label for='time_port'>Signed time bootstrap port</label>");
  body += "<input id='time_port' name='time_port' inputmode='numeric' required value='" +
          String(settings.timePort) + "'>";
  body += String("<label class='check'><input id='use_tls' type='checkbox' name='use_tls' value='1'") +
          (settings.useTls ? " checked" : "") +
          ">Use local TLS with a private CA</label>";
  body += F("<label for='tls_server_name'>TLS server name</label>");
  body += "<input id='tls_server_name' name='tls_server_name' maxlength='253' value='" +
          htmlEscape(settings.tlsServerName) + "'>";
  body += F("<label for='server_ca_pem'>Local CA certificate in PEM format</label>");
  body += "<textarea id='server_ca_pem' name='server_ca_pem' spellcheck='false'>" +
          htmlEscape(settings.serverCaPem) + "</textarea></details>";

  body += F("<div class='actions'><button type='submit'>Save and restart</button><a class='button secondary' href='/password'>Admin password</a></div></form>");

  body += F("<h2>Session</h2><form method='post' action='/logout'>");
  body += "<input type='hidden' name='csrf' value='" + htmlEscape(csrfToken_) + "'>";
  body += F("<button class='secondary' type='submit'>Log out</button></form>");

  body += F("<h2>Factory reset</h2><form method='post' action='/reset'>");
  body += "<input type='hidden' name='csrf' value='" + htmlEscape(csrfToken_) + "'>";
  body += F("<button class='danger' type='submit'>Erase device configuration</button></form>");
  body += F("<p class='muted'>Normal firmware updates do not erase these settings. Saving or resetting restarts the camera.</p>");
  body += "<script nonce='" + htmlEscape(csrfToken_) + "'>";
  body += F(R"JS(
(() => {
  const el = id => document.getElementById(id);
  const fields = ['ai_model','chat_pl_model','vision_model','stt_model','tts_model','tts_play_model','tts_pl_model'];
  const favorites = ['chat_favs','vision_favs'];
  const button = el('discover_models');
  const status = el('discovery_status');
  const hideLists = () => [...fields,...favorites].forEach(id => { el(id + '_pick').hidden = true; });
  fields.forEach(id => {
    const pick = el(id + '_pick');
    pick.addEventListener('change', () => { if (pick.value) el(id).value = pick.value; });
  });
  favorites.forEach(id => {
    const pick = el(id + '_pick');
    pick.addEventListener('change', () => {
      if (!pick.value) return;
      const entries = el(id).value.split(',').map(s => s.trim()).filter(Boolean);
      const role = id === 'chat_favs' ? 'ai_model' : 'vision_model';
      const active = el(role).value.trim();
      const next = [...new Set([...entries,pick.value])];
      if (new Set([...next,active].filter(Boolean)).size <= 8) el(id).value = next.join(', ');
      else status.textContent = 'Maximum 8 models per role, including the active model.';
      pick.value = '';
    });
  });
  ['server_ip','server_port','api_key','clear_api_key','backend'].forEach(id => {
    el(id).addEventListener('change', hideLists);
  });
  button.addEventListener('click', async () => {
    hideLists();
    button.disabled = true;
    status.textContent = 'Checking the server from the camera...';
    try {
      const params = new URLSearchParams();
      const ip = el('server_ip').value, port = el('server_port').value;
      params.set('csrf', document.querySelector('input[name=csrf]').value);
      params.set('server_ip', ip);
      params.set('server_port', port);
      params.set('api_key', el('api_key').value);
      if (el('clear_api_key').checked) params.set('clear_api_key','1');
      const response = await fetch('/discover-models', {method:'POST', body:params, cache:'no-store'});
      const result = await response.json();
      if (!response.ok) throw new Error(result.error || ('HTTP ' + response.status));
      if (ip !== el('server_ip').value || port !== el('server_port').value) throw new Error('Address changed; check again.');
      if (!Array.isArray(result.models)) throw new Error('Invalid model list');
      el('backend').value = 'localai';
      const gosiaIds = ['piper-pl_PL-gosia-medium-crispasr','piper-pl-gosia-medium-crispasr','piper-pl-gosia'];
      const plField = el('tts_pl_model');
      const plAlias = gosiaIds.includes(plField.value) && !result.models.includes(plField.value)
        ? gosiaIds.find(id => result.models.includes(id)) : undefined;
      if (plAlias) plField.value = plAlias;
      fields.forEach(id => {
        const pick = el(id + '_pick');
        pick.replaceChildren(new Option('Choose an installed model...', ''));
        result.models.forEach(name => pick.add(new Option(name, name)));
        if (result.models.includes(el(id).value)) pick.value = el(id).value;
        pick.hidden = !result.models.length;
      });
      favorites.forEach(id => {
        const pick = el(id + '_pick');
        pick.replaceChildren(new Option('Add an installed model...', ''));
        result.models.forEach(name => pick.add(new Option(name, name)));
        pick.hidden = !result.models.length;
      });
      const speechField = el('assistant_language').value === 'pl' ? 'tts_pl_model' : (document.querySelector('input[name=playful_personality]').checked ? 'tts_play_model' : 'tts_model');
      const activeFields = [speechField === 'tts_pl_model' && el('chat_pl_model').value.trim() ? 'chat_pl_model' : 'ai_model','vision_model','stt_model'];
      if (document.querySelector('input[name=spoken_replies]').checked) activeFields.push(speechField);
      const missing = activeFields.filter(id => !result.models.includes(el(id).value));
      status.textContent = 'HTTP ' + result.status + ': compatible API detected. ' + result.models.length + ' model(s) listed. ' +
        (missing.length ? 'Check the fields whose values are not listed. ' : 'All active model names are listed. ') + (plAlias ? 'Polish Gosia ID matched: ' + plAlias + '. ' : '') + 'Save to use LocalAI direct.';
    } catch (error) {
      status.textContent = error.message || 'Discovery failed.';
    } finally { button.disabled = false; }
  });
})();
)JS");
  body += F("</script>");
  return pageShell("Local Vision setup", body);
}

String ConfigPortal::htmlEscape(const String& value) {
  String escaped;
  escaped.reserve(value.length() + 16);
  for (size_t i = 0; i < value.length(); ++i) {
    switch (value[i]) {
      case '&': escaped += F("&amp;"); break;
      case '<': escaped += F("&lt;"); break;
      case '>': escaped += F("&gt;"); break;
      case '\"': escaped += F("&quot;"); break;
      case '\'': escaped += F("&#39;"); break;
      default: escaped += value[i]; break;
    }
  }
  return escaped;
}

bool ConfigPortal::parsePort(const String& value, uint16_t& output) {
  if (value.length() == 0 || value.length() > 5) return false;
  uint32_t parsed = 0;
  for (size_t i = 0; i < value.length(); ++i) {
    const char c = value[i];
    if (c < '0' || c > '9') return false;
    parsed = parsed * 10U + static_cast<uint32_t>(c - '0');
  }
  if (parsed == 0 || parsed > 65535U) return false;
  output = static_cast<uint16_t>(parsed);
  return true;
}

String ConfigPortal::randomToken() {
  char buffer[33];
  for (size_t i = 0; i < 16; ++i) {
    const uint8_t value = static_cast<uint8_t>(esp_random() & 0xFFU);
    snprintf(buffer + i * 2, 3, "%02x", value);
  }
  buffer[32] = '\0';
  return String(buffer);
}

bool ConfigPortal::secureEquals(const String& left, const String& right) {
  const size_t maximum =
      left.length() > right.length() ? left.length() : right.length();
  uint8_t difference = static_cast<uint8_t>(left.length() ^ right.length());
  for (size_t i = 0; i < maximum; ++i) {
    const uint8_t a =
        i < left.length() ? static_cast<uint8_t>(left[i]) : 0U;
    const uint8_t b =
        i < right.length() ? static_cast<uint8_t>(right[i]) : 0U;
    difference |= static_cast<uint8_t>(a ^ b);
  }
  return difference == 0;
}
