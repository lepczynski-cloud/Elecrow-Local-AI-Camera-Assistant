#include "LocalFacts.h"

#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <NetworkClientSecure.h>
#include <WiFi.h>
#include <esp_system.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <sys/time.h>

namespace local_facts {
namespace {
constexpr int64_t kEarliest = 1577836800LL;  // 2020-01-01 UTC
constexpr int64_t kLatest = 4102444800LL;    // 2100-01-01 UTC
constexpr uint32_t kWeatherCacheMs = 5U * 60U * 1000U;
constexpr size_t kWeatherMaxBytes = 8192;

// Public ISRG trust anchors for Let's Encrypt (not a server certificate or key).
// Verify the hostname and chain; never fall back to insecure TLS.
static const char kOpenMeteoRoots[] = R"PEM(
-----BEGIN CERTIFICATE-----
MIIFazCCA1OgAwIBAgIRAIIQz7DSQONZRGPgu2OCiwAwDQYJKoZIhvcNAQELBQAw
TzELMAkGA1UEBhMCVVMxKTAnBgNVBAoTIEludGVybmV0IFNlY3VyaXR5IFJlc2Vh
cmNoIEdyb3VwMRUwEwYDVQQDEwxJU1JHIFJvb3QgWDEwHhcNMTUwNjA0MTEwNDM4
WhcNMzUwNjA0MTEwNDM4WjBPMQswCQYDVQQGEwJVUzEpMCcGA1UEChMgSW50ZXJu
ZXQgU2VjdXJpdHkgUmVzZWFyY2ggR3JvdXAxFTATBgNVBAMTDElTUkcgUm9vdCBY
MTCCAiIwDQYJKoZIhvcNAQEBBQADggIPADCCAgoCggIBAK3oJHP0FDfzm54rVygc
h77ct984kIxuPOZXoHj3dcKi/vVqbvYATyjb3miGbESTtrFj/RQSa78f0uoxmyF+
0TM8ukj13Xnfs7j/EvEhmkvBioZxaUpmZmyPfjxwv60pIgbz5MDmgK7iS4+3mX6U
A5/TR5d8mUgjU+g4rk8Kb4Mu0UlXjIB0ttov0DiNewNwIRt18jA8+o+u3dpjq+sW
T8KOEUt+zwvo/7V3LvSye0rgTBIlDHCNAymg4VMk7BPZ7hm/ELNKjD+Jo2FR3qyH
B5T0Y3HsLuJvW5iB4YlcNHlsdu87kGJ55tukmi8mxdAQ4Q7e2RCOFvu396j3x+UC
B5iPNgiV5+I3lg02dZ77DnKxHZu8A/lJBdiB3QW0KtZB6awBdpUKD9jf1b0SHzUv
KBds0pjBqAlkd25HN7rOrFleaJ1/ctaJxQZBKT5ZPt0m9STJEadao0xAH0ahmbWn
OlFuhjuefXKnEgV4We0+UXgVCwOPjdAvBbI+e0ocS3MFEvzG6uBQE3xDk3SzynTn
jh8BCNAw1FtxNrQHusEwMFxIt4I7mKZ9YIqioymCzLq9gwQbooMDQaHWBfEbwrbw
qHyGO0aoSCqI3Haadr8faqU9GY/rOPNk3sgrDQoo//fb4hVC1CLQJ13hef4Y53CI
rU7m2Ys6xt0nUW7/vGT1M0NPAgMBAAGjQjBAMA4GA1UdDwEB/wQEAwIBBjAPBgNV
HRMBAf8EBTADAQH/MB0GA1UdDgQWBBR5tFnme7bl5AFzgAiIyBpY9umbbjANBgkq
hkiG9w0BAQsFAAOCAgEAVR9YqbyyqFDQDLHYGmkgJykIrGF1XIpu+ILlaS/V9lZL
ubhzEFnTIZd+50xx+7LSYK05qAvqFyFWhfFQDlnrzuBZ6brJFe+GnY+EgPbk6ZGQ
3BebYhtF8GaV0nxvwuo77x/Py9auJ/GpsMiu/X1+mvoiBOv/2X/qkSsisRcOj/KK
NFtY2PwByVS5uCbMiogziUwthDyC3+6WVwW6LLv3xLfHTjuCvjHIInNzktHCgKQ5
ORAzI4JMPJ+GslWYHb4phowim57iaztXOoJwTdwJx4nLCgdNbOhdjsnvzqvHu7Ur
TkXWStAmzOVyyghqpZXjFaH3pO3JLF+l+/+sKAIuvtd7u+Nxe5AW0wdeRlN8NwdC
jNPElpzVmbUq4JUagEiuTDkHzsxHpFKVK7q4+63SM1N95R1NbdWhscdCb+ZAJzVc
oyi3B43njTOQ5yOf+1CceWxG1bQVs5ZufpsMljq4Ui0/1lvh+wjChP4kqKOJ2qxq
4RgqsahDYVvTH9w7jXbyLeiNdd8XM2w9U/t7y0Ff/9yi0GE44Za4rF2LN9d11TPA
mRGunUHBcnWEvgJBQl9nJEiU0Zsnvgc/ubhPgXRR4Xq37Z0j4r7g1SgEEzwxA57d
emyPxgcYxn/eR44/KJ4EBs+lVDR3veyJm+kXQ99b21/+jh5Xos1AnX5iItreGCc=
-----END CERTIFICATE-----
-----BEGIN CERTIFICATE-----
MIICGzCCAaGgAwIBAgIQQdKd0XLq7qeAwSxs6S+HUjAKBggqhkjOPQQDAzBPMQsw
CQYDVQQGEwJVUzEpMCcGA1UEChMgSW50ZXJuZXQgU2VjdXJpdHkgUmVzZWFyY2gg
R3JvdXAxFTATBgNVBAMTDElTUkcgUm9vdCBYMjAeFw0yMDA5MDQwMDAwMDBaFw00
MDA5MTcxNjAwMDBaME8xCzAJBgNVBAYTAlVTMSkwJwYDVQQKEyBJbnRlcm5ldCBT
ZWN1cml0eSBSZXNlYXJjaCBHcm91cDEVMBMGA1UEAxMMSVNSRyBSb290IFgyMHYw
EAYHKoZIzj0CAQYFK4EEACIDYgAEzZvVn4CDCuwJSvMWSj5cz3es3mcFDR0HttwW
+1qLFNvicWDEukWVEYmO6gbf9yoWHKS5xcUy4APgHoIYOIvXRdgKam7mAHf7AlF9
ItgKbppbd9/w+kHsOdx1ymgHDB/qo0IwQDAOBgNVHQ8BAf8EBAMCAQYwDwYDVR0T
AQH/BAUwAwEB/zAdBgNVHQ4EFgQUfEKWrt5LSDv6kviejM9ti6lyN5UwCgYIKoZI
zj0EAwMDaAAwZQIwe3lORlCEwkSHRhtFcP9Ymd70/aTSVaYgLXTWNLxBo1BfASdW
tL4ndQavEi51mI38AjEAi/V3bNTIZargCyzuFJ0nN6T5U6VR5CmD1/iQMVtCnwr1
/q4AaOeMSQ+2b1tbFfLn
-----END CERTIFICATE-----
)PEM";

bool leap(int year) { return year % 4 == 0 && (year % 100 != 0 || year % 400 == 0); }

// Parse the IMF-fixdate used in HTTP Date. Work entirely in UTC, independent
// of the configured display timezone and with full Gregorian leap-year rules.
bool parseHttpDate(const String& date, int64_t& epoch) {
  if (date.length() != 29 || date[3] != ',' || date[4] != ' ' || date[7] != ' ' ||
      date[11] != ' ' || date[16] != ' ' || date[19] != ':' || date[22] != ':' ||
      date[25] != ' ' || strcmp(date.c_str() + 26, "GMT") != 0) return false;
  const auto number = [&](size_t start, size_t count) -> int {
    int result = 0;
    for (size_t i = start; i < start + count; ++i) {
      if (date[i] < '0' || date[i] > '9') return -1;
      result = result * 10 + date[i] - '0';
    }
    return result;
  };
  const int day = number(5, 2), year = number(12, 4), hour = number(17, 2),
      minute = number(20, 2), second = number(23, 2);
  const char month[] = {date[8], date[9], date[10], '\0'};
  if (year < 2020 || year >= 2100 || hour < 0 || hour > 23 ||
      minute < 0 || minute > 59 || second < 0 || second > 59) return false;
  const char* months[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
  const int daysInMonth[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
  int m = 0;
  while (m < 12 && strcmp(months[m], month)) ++m;
  if (m == 12 || day < 1 || day > daysInMonth[m] + (m == 1 && leap(year) ? 1 : 0)) return false;
  int64_t days = 0;
  for (int y = 1970; y < year; ++y) days += leap(y) ? 366 : 365;
  for (int i = 0; i < m; ++i) days += daysInMonth[i] + (i == 1 && leap(year) ? 1 : 0);
  days += day - 1;
  epoch = days * 86400LL + hour * 3600LL + minute * 60LL + second;
  return epoch >= kEarliest && epoch < kLatest;
}

class WeatherSink final : public Stream {
 public:
  size_t write(uint8_t c) override {
    if (value.length() >= kWeatherMaxBytes || !value.concat(static_cast<char>(c))) {
      overflow = true; return 0;
    }
    return 1;
  }
  size_t write(const uint8_t* data, size_t count) override {
    if (!data || count > kWeatherMaxBytes - value.length() ||
        !value.concat(reinterpret_cast<const char*>(data), static_cast<unsigned int>(count))) {
      overflow = true; return 0;
    }
    return count;
  }
  int available() override { return 0; }
  int read() override { return -1; }
  int peek() override { return -1; }
  void flush() override {}
  String value;
  bool overflow = false;
};

struct WeatherReading {
  bool valid = false;
  int code = 0;
  bool day = false;
  float temperature = 0;
  float wind = 0;
  int64_t observedAt = 0;
  uint32_t fetchedAt = 0;
  String locationKey;
};
WeatherReading reading;

// Same request type never repeats its last quip. Tiny independent pools keep
// conditions factual while varying the original playful closing remark.
template<size_t N> const char* quip(const char* const (&lines)[N], uint8_t& last) {
  uint8_t choice = static_cast<uint8_t>(esp_random() % N);
  if (N > 1 && choice == last) choice = static_cast<uint8_t>((choice + 1U + esp_random() % (N - 1U)) % N);
  last = choice;
  return lines[choice];
}

enum class Sky : uint8_t { Clear, Cloud, Fog, Rain, Snow, Storm, Unknown };
Sky classify(int code) {
  if (code == 0) return Sky::Clear;
  if (code >= 1 && code <= 3) return Sky::Cloud;
  if (code == 45 || code == 48) return Sky::Fog;
  switch (code) {
    case 51: case 53: case 55: case 56: case 57: case 61: case 63: case 65:
    case 66: case 67: case 80: case 81: case 82: return Sky::Rain;
    case 71: case 73: case 75: case 77: case 85: case 86: return Sky::Snow;
    case 95: case 96: case 99: return Sky::Storm;
    default: return Sky::Unknown;
  }
}
const char* description(Sky sky, bool pl, bool day, int code) {
  switch (sky) {
    case Sky::Clear: return pl ? (day ? "słonecznie" : "bezchmurnie") : (day ? "sunny" : "clear");
    case Sky::Cloud: return pl ? (code == 3 ? "pochmurno" : "częściowe zachmurzenie") : (code == 3 ? "overcast" : "partly cloudy");
    case Sky::Fog: return pl ? "mgliście" : "foggy";
    case Sky::Rain: return pl ? "deszczowo" : "rainy";
    case Sky::Snow: return pl ? "śnieżnie" : "snowy";
    case Sky::Storm: return pl ? "burzowo" : "thunderstorms";
    default: return pl ? "nieznany stan pogody" : "conditions unavailable";
  }
}
const char* weatherQuip(const WeatherReading& r) {
  static uint8_t sunnyLast = 255, nightLast = 255, rainyLast = 255, cloudLast = 255,
      fogLast = 255, snowLast = 255, stormLast = 255, coldLast = 255, windLast = 255;
  static const char* sunny[] = {"Grab your sunglasses, darling. The sun is trying to steal my spotlight.",
      "Sunglasses, handsome. We cannot have you squinting at the competition.", "Get those sunglasses. A little shade suits you."};
  static const char* night[] = {"A clear sky. Apparently the stars wanted a little attention too.",
      "Lovely clear skies. Even the moon knows how to set the mood.", "The sky is clear. Try not to flirt with every star you see."};
  static const char* rainy[] = {"Take an umbrella, darling. That dramatic wet look is optional.",
      "Bring an umbrella. You're charming, not waterproof.", "Umbrella first, handsome. Leave the steamy drama to the movies."};
  static const char* clouds[] = {"The clouds are putting on a show. Clearly they're jealous of my lighting.",
      "A little grey outside. Fortunately, my attitude is still bright.", "Even the sky is being a little moody today."};
  static const char* fog[] = {"Take it slowly out there. I'd rather you saw where you're going.",
      "Visibility is poor. A mysterious entrance is not worth the trouble.", "Fog everywhere. Apparently even the weather likes a little mystery."};
  static const char* snow[] = {"Dress warmly. I can't exactly lend you my circuits.",
      "Watch your step, handsome. Slipping is not my idea of smooth.", "Snow again. Warm layers are a much better plan than showing off."};
  static const char* storm[] = {"Stay somewhere safe indoors. The sky has enough drama for both of us.",
      "Thunder out there. Let's keep the sparks metaphorical, darling.", "Stay indoors away from the storm. Even I know when to stop showing off."};
  static const char* cold[] = {"Bundle up, handsome. Your charm isn't a heating system.",
      "Wear something warm. Goosebumps are supposed to be my department.", "A warm coat would be wise. Save the shivering for dramatic effect."};
  static const char* wind[] = {"Hold onto your hat. That windswept look has limits.",
      "It's windy. Try not to let your hat make a dramatic exit.", "Windy out there. Even my attitude can't compete with that breeze."};
  switch (classify(r.code)) {
    case Sky::Storm: return quip(storm, stormLast);
    case Sky::Rain: return quip(rainy, rainyLast);
    case Sky::Snow: return quip(snow, snowLast);
    case Sky::Fog: return quip(fog, fogLast);
    default: break;
  }
  if (r.wind >= 35.0f) return quip(wind, windLast);
  if (r.temperature <= 2.0f) return quip(cold, coldLast);
  if (classify(r.code) == Sky::Clear) return r.day ? quip(sunny, sunnyLast) : quip(night, nightLast);
  return quip(clouds, cloudLast);
}

bool fetchWeather(const DeviceSettings& settings, String& error) {
  const String key = settings.weatherLatitude + "," + settings.weatherLongitude;
  const int64_t now = static_cast<int64_t>(time(nullptr));
  if (reading.valid && reading.locationKey == key && millis() - reading.fetchedAt < kWeatherCacheMs &&
      now >= reading.observedAt - 600 && now - reading.observedAt <= 2700) return true;
  if (WiFi.status() != WL_CONNECTED) { error = "Wi-Fi unavailable"; return false; }
  if (!clockValid()) { error = "clock not synchronized (HTTPS needs correct time)"; return false; }
  NetworkClientSecure client;
  client.setCACert(kOpenMeteoRoots);
  client.setHandshakeTimeout(5);
  HTTPClient http;
  http.setConnectTimeout(3500);
  http.setTimeout(5000);
  http.setReuse(false);
  http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);
  const String url = String("https://api.open-meteo.com/v1/forecast?latitude=") + settings.weatherLatitude +
      "&longitude=" + settings.weatherLongitude +
      "&current=temperature_2m,weather_code,is_day,wind_speed_10m&timeformat=unixtime&temperature_unit=celsius&wind_speed_unit=kmh";
  if (!http.begin(client, url)) { error = "HTTPS setup failed"; return false; }
  http.addHeader("Accept", "application/json");
  http.addHeader("Connection", "close");
  const int status = http.GET();
  if (status != 200 || http.getSize() > static_cast<int>(kWeatherMaxBytes)) {
    error = status < 0 ? "HTTPS connection failed (check internet, clock and CA)" : String("weather HTTP ") + String(status);
    http.end(); return false;
  }
  WeatherSink sink;
  const int expected = http.getSize();
  const int count = http.writeToStream(&sink);
  http.end();
  if (count < 0 || sink.overflow || (expected >= 0 && count != expected)) { error = "incomplete weather response"; return false; }
  JsonDocument doc;
  if (deserializeJson(doc, sink.value)) { error = "invalid weather JSON"; return false; }
  JsonObjectConst current = doc["current"].as<JsonObjectConst>();
  if (current.isNull() || !current["temperature_2m"].is<float>() || !current["wind_speed_10m"].is<float>() ||
      !current["weather_code"].is<int>() || !current["is_day"].is<int>() || !current["time"].is<int64_t>()) {
    error = "weather fields missing"; return false;
  }
  WeatherReading result;
  result.temperature = current["temperature_2m"].as<float>();
  result.wind = current["wind_speed_10m"].as<float>();
  result.code = current["weather_code"].as<int>();
  const int day = current["is_day"].as<int>();
  result.day = day == 1;
  result.observedAt = current["time"].as<int64_t>();
  const int64_t responseNow = static_cast<int64_t>(time(nullptr));
  if (!std::isfinite(result.temperature) || result.temperature < -100 || result.temperature > 65 ||
      !std::isfinite(result.wind) || result.wind < 0 || result.wind > 500 ||
      classify(result.code) == Sky::Unknown || (day != 0 && day != 1) ||
      result.observedAt < kEarliest || result.observedAt > responseNow + 600 || responseNow - result.observedAt > 2700) {
    error = "weather values invalid or stale"; return false;
  }
  result.valid = true;
  result.fetchedAt = millis();
  result.locationKey = key;
  reading = result;
  Serial.println("[weather] verified current Open-Meteo data (cached for five minutes)");
  return true;
}
} // namespace

void configureClock(const DeviceSettings& settings) {
  // Called on successful Wi-Fi connection; configTzTime starts SNTP without
  // blocking the UI. Blank means no internet time request by the firmware.
  setenv("TZ", settings.clockTimezone.c_str(), 1);
  tzset();
  if (settings.clockNtpServer.length()) configTzTime(settings.clockTimezone.c_str(), settings.clockNtpServer.c_str());
}

bool clockValid() {
  const int64_t now = static_cast<int64_t>(time(nullptr));
  return now >= kEarliest && now < kLatest;
}

bool acceptHttpDate(const String& date) {
  int64_t stamp = 0;
  if (!parseHttpDate(date, stamp)) return false;
  const int64_t now = static_cast<int64_t>(time(nullptr));
  if (clockValid() && std::llabs(now - stamp) <= 2) return true;
  struct timeval tv {};
  tv.tv_sec = static_cast<time_t>(stamp);
  if (settimeofday(&tv, nullptr) != 0) return false;
  Serial.println("[clock] synchronized with configured LocalAI HTTP Date (UTC)");
  return true;
}

String timeReply(const DeviceSettings& settings, bool playful) {
  const bool pl = settings.assistantLanguage == AssistantLanguage::Polish;
  if (!clockValid()) return pl ? String("Zegar nie został jeszcze zsynchronizowany. Ustaw NTP w Setup AP.")
      : String("My clock isn't synchronized yet. Set an NTP host in Setup AP. I'm not guessing.");
  const time_t now = time(nullptr);
  struct tm local{};
  if (!localtime_r(&now, &local)) return pl ? String("Nie mogę odczytać zegara.") : String("My clock is unavailable.");
  char clock[24];
  snprintf(clock, sizeof(clock), "%02d:%02d", local.tm_hour, local.tm_min);
  String result = pl ? String("Ustawiona godzina lokalna to ") : String("My configured local time is ");
  result += clock;
  result += ".";
  if (playful && !pl) {
    static uint8_t last = 255;
    static const char* lines[] = {"And you're right on time for a little banter.",
        "Finally, something I can count on besides your charm.", "Look at you, making time for me.",
        "No excuse for being late to our little chat now."};
    result += " "; result += quip(lines, last);
  }
  return result;
}

String weatherReply(const DeviceSettings& settings, bool playful) {
  const bool pl = settings.assistantLanguage == AssistantLanguage::Polish;
  if (!settings.weatherEnabled || !settings.weatherLatitude.length() || !settings.weatherLongitude.length()) {
    return pl ? String("Włącz pogodę i ustaw lokalizację w Setup AP. Nie będę zgadywać.")
        : (playful ? String("Weather is off. Set your location and enable it in Setup AP. Even I can't charm a forecast out of thin air.") : String("Enable weather and set your location in Setup AP."));
  }
  String error;
  if (!fetchWeather(settings, error)) {
    Serial.println("[weather] " + error);
    return pl ? String("Nie mogę pobrać aktualnej pogody. Sprawdź internet i synchronizację zegara.")
        : String("I couldn't get current weather. Check internet and clock sync. No made-up forecasts from me.");
  }
  const int temp = static_cast<int>(std::lround(reading.temperature));
  const Sky sky = classify(reading.code);
  String result = pl ? String("Według Open-Meteo, ") : String("Open-Meteo reports for ");
  result += settings.weatherPlace;
  result += ": "; result += String(temp);
  result += pl ? " stopni Celsjusza, " : " degrees Celsius, ";
  result += description(sky, pl, reading.day, reading.code); result += ".";
  if (playful && !pl) { result += " "; result += weatherQuip(reading); }
  return result;
}
} // namespace local_facts
