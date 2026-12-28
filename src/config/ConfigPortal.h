#pragma once

#include <Arduino.h>
#include <DNSServer.h>
#include <WebServer.h>

#include "DeviceSettings.h"

class ConfigPortal {
 public:
  explicit ConfigPortal(DeviceSettingsStore& settingsStore);

  bool begin(String& error);
  bool handle();
  void end();

  bool active() const { return active_; }
  bool restartPending() const { return restartAt_ != 0; }
  const String& apSsid() const { return apSsid_; }
  const String& apPassword() const { return apPassword_; }
  IPAddress apAddress() const { return apAddress_; }
  uint32_t remainingSeconds() const;

 private:
  void registerRoutes();
  void handleRoot();
  void handleLogin();
  void handlePasswordPage();
  void handlePasswordChange();
  void handleSettingsPage();
  void handleSave();
  void handleDiscoverModels();
  void handleReset();
  void handleLogout();
  void handleCaptiveRedirect();

  bool isAuthenticated() const;
  bool requireAuthenticated();
  bool validCsrf() const;
  void setSessionCookie();
  void clearSessionCookie();
  void sendRedirect(const String& path);
  void sendHtml(int statusCode, const String& html);
  void sendMessage(int statusCode, const String& title, const String& message,
                   const String& returnPath = "/");

  String renderLogin(const String& notice = "") const;
  String renderPasswordChange(const String& notice = "") const;
  String renderSettings(const String& notice = "") const;

  static String htmlEscape(const String& value);
  static bool parsePort(const String& value, uint16_t& output);
  static String randomToken();
  static bool secureEquals(const String& left, const String& right);

  DeviceSettingsStore& settingsStore_;
  DNSServer dns_;
  WebServer server_{80};
  String apSsid_;
  String apPassword_;
  String sessionToken_;
  String csrfToken_;
  IPAddress apAddress_{192, 168, 4, 1};
  uint32_t startedAt_ = 0;
  uint32_t restartAt_ = 0;
  bool active_ = false;
  bool routesRegistered_ = false;
  bool headersRegistered_ = false;
};
