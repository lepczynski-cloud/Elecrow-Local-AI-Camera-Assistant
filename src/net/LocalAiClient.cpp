#include "LocalAiClient.h"

#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <NetworkClientSecure.h>
#include <WiFi.h>
#include <esp_heap_caps.h>

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <sys/time.h>

#include "Crypto.h"
#include "app_config.h"

namespace {
const char* RESPONSE_HEADER_NAMES[] = {
    "X-Response-Body-SHA256",
    "X-Response-Signature",
};

class FixedTargetSecureClient final : public NetworkClientSecure {
 public:
  FixedTargetSecureClient(const IPAddress& target, const char* tlsHost, const char* ca)
      : target_(target), tlsHost_(tlsHost), ca_(ca) {}

  int connect(const char* /*host*/, const uint16_t port) override {
    return NetworkClientSecure::connect(target_, port, tlsHost_, ca_, nullptr, nullptr);
  }

  int connect(const char* /*host*/, const uint16_t port,
              const int32_t timeout) override {
    _timeout = timeout;
    return NetworkClientSecure::connect(target_, port, tlsHost_, ca_, nullptr, nullptr);
  }

 private:
  IPAddress target_;
  const char* tlsHost_;
  const char* ca_;
};

class BoundedStringSink final : public Stream {
 public:
  explicit BoundedStringSink(const size_t capacity) : capacity_(capacity) {
    value_.reserve(capacity);
  }

  size_t write(const uint8_t value) override {
    if (value_.length() >= capacity_) {
      overflow_ = true;
      return 0;
    }
    value_ += static_cast<char>(value);
    return 1;
  }

  size_t write(const uint8_t* buffer, const size_t size) override {
    if (buffer == nullptr || size == 0) return 0;
    const size_t remaining = capacity_ - value_.length();
    const size_t accepted = std::min(size, remaining);
    for (size_t i = 0; i < accepted; ++i) value_ += static_cast<char>(buffer[i]);
    if (accepted != size) overflow_ = true;
    return accepted;
  }

  int available() override { return 0; }
  int read() override { return -1; }
  int peek() override { return -1; }
  void flush() override {}

  const String& value() const { return value_; }
  bool overflowed() const { return overflow_; }

 private:
  String value_;
  size_t capacity_;
  bool overflow_ = false;
};

class BoundedBufferSink final : public Stream {
 public:
  BoundedBufferSink(uint8_t* data, const size_t capacity)
      : data_(data), capacity_(capacity) {}

  size_t write(const uint8_t value) override {
    if (size_ >= capacity_) {
      overflow_ = true;
      return 0;
    }
    data_[size_++] = value;
    return 1;
  }

  size_t write(const uint8_t* buffer, const size_t size) override {
    if (buffer == nullptr || size == 0) return 0;
    const size_t accepted = std::min(size, capacity_ - size_);
    if (accepted > 0) std::memcpy(data_ + size_, buffer, accepted);
    size_ += accepted;
    if (accepted != size) overflow_ = true;
    return accepted;
  }

  int available() override { return 0; }
  int read() override { return -1; }
  int peek() override { return -1; }
  void flush() override {}

  size_t size() const { return size_; }
  bool overflowed() const { return overflow_; }

 private:
  uint8_t* data_;
  size_t capacity_;
  size_t size_ = 0;
  bool overflow_ = false;
};

String httpError(const int code) {
  if (code > 0) return "HTTP " + String(code);
  const String text = HTTPClient::errorToString(code);
  return text.length() > 0 ? text : "network error " + String(code);
}

String endpoint(const IPAddress& address, const uint16_t port) {
  return address.toString() + ":" + String(port);
}

bool parseJsonId(const String& body, String& id, String& error) {
  JsonDocument document;
  const DeserializationError parseError = deserializeJson(document, body);
  if (parseError) {
    error = "The gateway returned invalid JSON.";
    return false;
  }
  id = String(document["id"] | "");
  if (id.length() == 0) {
    error = "The gateway response does not contain a data identifier.";
    return false;
  }
  return true;
}
}  // namespace

bool LocalAiClient::begin(const DeviceSettings& settings, String& error) {
  ready_ = false;
  timeSynchronized_ = false;
  capabilities_ = GatewayCapabilities{};
  settings_ = settings;

  if (!DeviceSettingsStore::validate(settings_, error)) return false;
  if (!local_crypto::isLowerHex(settings_.sharedSecretHex, 64)) {
    error = "The HMAC pairing secret must contain 64 lowercase hex characters.";
    return false;
  }
  if (settings_.useTls) {
    if (settings_.serverCaPem.indexOf("-----BEGIN CERTIFICATE-----") < 0 ||
        settings_.serverCaPem.indexOf("-----END CERTIFICATE-----") < 0) {
      error = "The local CA certificate is missing from device settings.";
      return false;
    }
    if (settings_.tlsServerName.length() == 0) {
      error = "The TLS server name is missing from device settings.";
      return false;
    }
    baseUrl_ = "https://" + settings_.tlsServerName + ":" +
               String(settings_.gatewayPort);
  } else {
    baseUrl_ = "http://" + settings_.gatewayIp.toString() + ":" +
               String(settings_.gatewayPort);
  }

  ready_ = true;
  const String targetText = endpoint(settings_.gatewayIp, settings_.gatewayPort);
  const String hostText = settings_.useTls
                              ? settings_.tlsServerName
                              : settings_.gatewayIp.toString();
  Serial.printf("[gateway] configured target=%s, TLS=%s, Host=%s\n",
                targetText.c_str(), settings_.useTls ? "yes" : "no",
                hostText.c_str());
  return true;
}

String LocalAiClient::gatewayDescription() const {
  return endpoint(settings_.gatewayIp, settings_.gatewayPort);
}

bool LocalAiClient::healthCheck(String& error) {
  capabilities_ = GatewayCapabilities{};
  if (settings_.useTls && !synchronizeTime(error)) return false;

  String body;
  if (!signedStringRequest("GET", "/api/v1/health", nullptr, nullptr, 0, body, error)) {
    return false;
  }
  JsonDocument document;
  if (deserializeJson(document, body)) {
    error = "The gateway health endpoint returned invalid JSON.";
    return false;
  }
  if (String(document["status"] | "") != "ok") {
    error = "The local gateway is not ready.";
    return false;
  }

  capabilities_.aiReady = document["ai_ready"] | false;
  capabilities_.sttReady = document["stt"] | false;
  capabilities_.ttsReady = document["tts"] | false;
  capabilities_.aiModel = String(document["ai_model"] | "");
  capabilities_.aiError = String(document["ai_error"] | "");
  capabilities_.voiceError = String(document["voice_error"] | "");

  if (!capabilities_.aiReady) {
    error = "Gateway is reachable, but its AI backend or model is not ready";
    if (capabilities_.aiError.length() > 0) error += ": " + capabilities_.aiError;
    return false;
  }
  return true;
}

bool LocalAiClient::uploadImage(const uint8_t* data, const size_t size, String& blobId,
                                String& error) {
  if (data == nullptr || size == 0 || size > app_config::MAX_JPEG_BYTES) {
    error = "Invalid image size.";
    return false;
  }
  String response;
  if (!signedStringRequest("POST", "/api/v1/blobs/image", "image/jpeg", data, size,
                           response, error)) {
    return false;
  }
  if (!parseJsonId(response, blobId, error) || !isSafeBlobId(blobId)) {
    if (error.length() == 0) error = "The gateway returned an unsafe image identifier.";
    return false;
  }
  return true;
}

bool LocalAiClient::uploadRawFrame(const uint8_t* data, const size_t size,
                                   String& blobId, String& error) {
  if (data == nullptr || size <= 12 || size > app_config::MAX_RAW_FRAME_PACKET_BYTES) {
    error = "Invalid raw camera frame size.";
    return false;
  }
  String response;
  if (!signedStringRequest("POST", "/api/v1/blobs/frame",
                           "application/x-elecrow-rgb565", data, size,
                           response, error)) {
    return false;
  }
  if (!parseJsonId(response, blobId, error) || !isSafeBlobId(blobId)) {
    if (error.length() == 0) error = "The gateway returned an unsafe frame identifier.";
    return false;
  }
  return true;
}

bool LocalAiClient::uploadAudio(const uint8_t* data, const size_t size, String& blobId,
                                String& error) {
  if (data == nullptr || size <= 44 || size > app_config::MAX_WAV_UPLOAD_BYTES) {
    error = "Invalid audio recording size.";
    return false;
  }
  String response;
  if (!signedStringRequest("POST", "/api/v1/blobs/audio", "audio/wav", data, size,
                           response, error)) {
    return false;
  }
  if (!parseJsonId(response, blobId, error) || !isSafeBlobId(blobId)) {
    if (error.length() == 0) error = "The gateway returned an unsafe audio identifier.";
    return false;
  }
  return true;
}

bool LocalAiClient::transcribe(const String& audioId,
                                  const String& language,
                                  String& transcript, String& error) {
  transcript = "";
  if (!isSafeBlobId(audioId)) {
    error = "Invalid audio input identifier.";
    return false;
  }

  JsonDocument requestDocument;
  requestDocument["audio_id"] = audioId;
  requestDocument["language"] = language;
  String requestBody;
  serializeJson(requestDocument, requestBody);

  String responseBody;
  if (!signedStringRequest(
          "POST", "/api/v1/transcribe", "application/json",
          reinterpret_cast<const uint8_t*>(requestBody.c_str()),
          requestBody.length(), responseBody, error)) {
    return false;
  }

  JsonDocument responseDocument;
  if (deserializeJson(responseDocument, responseBody)) {
    error = "The transcription gateway returned invalid JSON.";
    return false;
  }
  transcript = String(responseDocument["transcript"] | "");
  transcript.trim();
  if (transcript.length() == 0 || transcript.length() > 2000) {
    error = "No clear speech was recognized.";
    return false;
  }
  return true;
}

bool LocalAiClient::ask(const String& imageId, const String& transcript,
                        const String& prompt, const String& model,
                        const String& language, const bool synthesizeOutput,
                        AssistantResponse& response, String& error) {
  response = AssistantResponse{};
  const bool hasImage = imageId.length() > 0;
  const bool hasTranscript = transcript.length() > 0;
  if (!hasImage && !hasTranscript) {
    error = "The assistant request requires a camera frame or transcript.";
    return false;
  }
  if (hasImage && !isSafeBlobId(imageId)) {
    error = "Invalid assistant image identifier.";
    return false;
  }
  if (transcript.length() > 2000 || prompt.length() == 0 ||
      prompt.length() > 2000 || model.length() == 0 || model.length() > 96) {
    error = "Invalid assistant request text or model.";
    return false;
  }

  JsonDocument requestDocument;
  if (hasImage) requestDocument["image_id"] = imageId;
  if (hasTranscript) requestDocument["transcript"] = transcript;
  requestDocument["prompt"] = prompt;
  requestDocument["model"] = model;
  requestDocument["language"] = language;
  requestDocument["synthesize"] = synthesizeOutput;
  String requestBody;
  serializeJson(requestDocument, requestBody);

  String responseBody;
  if (!signedStringRequest(
          "POST", "/api/v1/assistant", "application/json",
          reinterpret_cast<const uint8_t*>(requestBody.c_str()),
          requestBody.length(), responseBody, error)) {
    return false;
  }

  JsonDocument responseDocument;
  if (deserializeJson(responseDocument, responseBody)) {
    error = "The assistant gateway returned invalid JSON.";
    return false;
  }

  response.text = String(responseDocument["text"] | "");
  response.transcript = String(responseDocument["transcript"] | transcript);
  response.audioId = String(responseDocument["audio_id"] | "");
  response.requestId = String(responseDocument["request_id"] | "");
  response.model = String(responseDocument["model"] | model);
  response.language = String(responseDocument["language"] | language);
  response.text.trim();

  if (response.text.length() == 0) {
    error = "The gateway did not return a visible text answer.";
    return false;
  }
  if (response.audioId.length() > 0 && !isSafeBlobId(response.audioId)) {
    error = "The gateway returned an unsafe output audio identifier.";
    return false;
  }
  return true;
}

bool LocalAiClient::synthesize(const String& text, const String& language,
                               const bool appendFollowUp, String& audioId,
                               String& error) {
  audioId = "";
  if (text.length() == 0 || text.length() > 1200) {
    error = "Invalid speech text length.";
    return false;
  }
  JsonDocument requestDocument;
  requestDocument["text"] = text;
  requestDocument["language"] = language;
  requestDocument["append_follow_up"] = appendFollowUp;
  String requestBody;
  serializeJson(requestDocument, requestBody);

  String responseBody;
  if (!signedStringRequest(
          "POST", "/api/v1/speech", "application/json",
          reinterpret_cast<const uint8_t*>(requestBody.c_str()),
          requestBody.length(), responseBody, error)) {
    return false;
  }
  JsonDocument responseDocument;
  if (deserializeJson(responseDocument, responseBody)) {
    error = "The speech gateway returned invalid JSON.";
    return false;
  }
  audioId = String(responseDocument["audio_id"] | "");
  if (audioId.length() == 0) {
    error = "Text-to-speech is not ready.";
    return false;
  }
  if (!isSafeBlobId(audioId)) {
    error = "The gateway returned an unsafe speech identifier.";
    audioId = "";
    return false;
  }
  return true;
}

bool LocalAiClient::downloadAudio(const String& audioId, OwnedBuffer& wav, String& error) {
  wav.reset();
  if (!isSafeBlobId(audioId)) {
    error = "Invalid output audio identifier.";
    return false;
  }
  return signedBinaryGet("/api/v1/blobs/audio-output/" + audioId,
                         app_config::MAX_WAV_DOWNLOAD_BYTES, wav, error);
}

bool LocalAiClient::synchronizeTime(String& error) {
  if (!settings_.useTls || timeSynchronized_) return true;
  if (WiFi.status() != WL_CONNECTED) {
    error = "Wi-Fi is not connected, so TLS time bootstrap cannot run.";
    return false;
  }
  if (settings_.timePort == 0 || settings_.timePort == settings_.gatewayPort) {
    error = "The signed time port is invalid.";
    return false;
  }

  const String bootstrapBaseUrl =
      "http://" + settings_.gatewayIp.toString() + ":" + String(settings_.timePort);
  const String target = endpoint(settings_.gatewayIp, settings_.timePort);
  WiFiClient client;
  String body;
  if (!performStringRequest(client, bootstrapBaseUrl, target, "GET", "/api/v1/time",
                            nullptr, nullptr, 0, body, error)) {
    error = "Time bootstrap failed at " + target + ". " + error;
    return false;
  }

  JsonDocument document;
  if (deserializeJson(document, body)) {
    error = "The signed time endpoint returned invalid JSON.";
    return false;
  }
  const int64_t unixTime = document["unix"].as<int64_t>();
  constexpr int64_t kEarliestAccepted = 1704067200LL;  // 2024-01-01 UTC
  constexpr int64_t kLatestAccepted = 4102444800LL;    // 2100-01-01 UTC
  if (unixTime < kEarliestAccepted || unixTime > kLatestAccepted) {
    error = "The signed server time is outside the accepted range.";
    return false;
  }

  timeval value{};
  value.tv_sec = static_cast<time_t>(unixTime);
  value.tv_usec = 0;
  if (settimeofday(&value, nullptr) != 0) {
    error = "Cannot set the device clock for TLS.";
    return false;
  }
  if (time(nullptr) < static_cast<time_t>(kEarliestAccepted)) {
    error = "The device clock did not accept the signed time.";
    return false;
  }

  timeSynchronized_ = true;
  Serial.printf("[tls] authenticated local time=%lld\n",
                static_cast<long long>(time(nullptr)));
  return true;
}

bool LocalAiClient::signedStringRequest(const String& method, const String& path,
                                        const char* contentType, const uint8_t* body,
                                        const size_t bodySize, String& responseBody,
                                        String& error) {
  if (!ready_) {
    error = "The local AI client is not initialized.";
    return false;
  }

  const String target = endpoint(settings_.gatewayIp, settings_.gatewayPort);
  if (settings_.useTls) {
    FixedTargetSecureClient client(settings_.gatewayIp, settings_.tlsServerName.c_str(),
                                   settings_.serverCaPem.c_str());
    client.setHandshakeTimeout(15);
    return performStringRequest(client, baseUrl_, target, method, path, contentType, body,
                                bodySize, responseBody, error);
  }

  WiFiClient client;
  return performStringRequest(client, baseUrl_, target, method, path, contentType, body,
                              bodySize, responseBody, error);
}

bool LocalAiClient::signedBinaryGet(const String& path, const size_t maximumBytes,
                                    OwnedBuffer& output, String& error) {
  if (!ready_) {
    error = "The local AI client is not initialized.";
    return false;
  }

  if (settings_.useTls) {
    FixedTargetSecureClient client(settings_.gatewayIp, settings_.tlsServerName.c_str(),
                                   settings_.serverCaPem.c_str());
    client.setHandshakeTimeout(15);
    return performBinaryGet(client, path, maximumBytes, output, error);
  }

  WiFiClient client;
  return performBinaryGet(client, path, maximumBytes, output, error);
}

bool LocalAiClient::performStringRequest(NetworkClient& client,
                                         const String& requestBaseUrl,
                                         const String& targetDescription,
                                         const String& method, const String& path,
                                         const char* contentType, const uint8_t* body,
                                         const size_t bodySize, String& responseBody,
                                         String& error) {
  HTTPClient http;
  http.setConnectTimeout(app_config::SERVER_CONNECT_TIMEOUT_MS);
  http.setTimeout(app_config::SERVER_REQUEST_TIMEOUT_MS);
  http.setReuse(false);
  http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);

  if (!http.begin(client, requestBaseUrl + path)) {
    error = "Cannot prepare the HTTP request to " + targetDescription + ".";
    return false;
  }
  http.collectHeaders(RESPONSE_HEADER_NAMES,
                      sizeof(RESPONSE_HEADER_NAMES) / sizeof(RESPONSE_HEADER_NAMES[0]));

  http.addHeader("Accept", "application/json");
  http.addHeader("Connection", "close");
  if (contentType != nullptr) http.addHeader("Content-Type", contentType);
  String requestNonce;
  if (!addSignatureHeaders(http, method, path, body, bodySize, requestNonce, error)) {
    http.end();
    return false;
  }

  int statusCode = 0;
  if (method == "GET") {
    statusCode = http.GET();
  } else {
    statusCode = http.sendRequest(method.c_str(), const_cast<uint8_t*>(body), bodySize);
  }

  if (statusCode < 200 || statusCode >= 300) {
    String serverMessage;
    if (statusCode > 0 && http.getSize() >= 0 && http.getSize() <= 4096) {
      serverMessage = http.getString();
    }

    if (statusCode < 0) {
      error = "Cannot connect to " + targetDescription + " (" + httpError(statusCode) +
              "). Check the configured LAN address, port and gateway service. The camera requires the Local Vision API and cannot connect directly to a model runtime.";
    } else {
      error = "Gateway request failed: " + httpError(statusCode);
      if (serverMessage.length() > 0) {
        JsonDocument document;
        if (!deserializeJson(document, serverMessage)) {
          const String detail = String(document["detail"] | "");
          if (detail.length() > 0) error += " - " + detail;
        }
      }
    }
    http.end();
    return false;
  }

  const int declaredSize = http.getSize();
  if (declaredSize > static_cast<int>(app_config::MAX_JSON_RESPONSE_BYTES)) {
    error = "The JSON response exceeds the size limit.";
    http.end();
    return false;
  }

  BoundedStringSink sink(app_config::MAX_JSON_RESPONSE_BYTES);
  const int copied = http.writeToStream(&sink);
  if (copied < 0 || sink.overflowed() ||
      (declaredSize >= 0 && sink.value().length() != static_cast<size_t>(declaredSize))) {
    responseBody = "";
    error = "The JSON response is incomplete or exceeds the size limit.";
    http.end();
    return false;
  }
  responseBody = sink.value();
  if (!verifyResponseSignature(
          statusCode, path, requestNonce,
          reinterpret_cast<const uint8_t*>(responseBody.c_str()), responseBody.length(),
          http.header("X-Response-Body-SHA256"), http.header("X-Response-Signature"),
          error)) {
    responseBody = "";
    http.end();
    return false;
  }
  http.end();
  return true;
}

bool LocalAiClient::performBinaryGet(NetworkClient& client, const String& path,
                                     const size_t maximumBytes, OwnedBuffer& output,
                                     String& error) {
  HTTPClient http;
  http.setConnectTimeout(app_config::SERVER_CONNECT_TIMEOUT_MS);
  http.setTimeout(app_config::SERVER_REQUEST_TIMEOUT_MS);
  http.setReuse(false);
  http.setFollowRedirects(HTTPC_DISABLE_FOLLOW_REDIRECTS);

  if (!http.begin(client, baseUrl_ + path)) {
    error = "Cannot prepare the output audio download.";
    return false;
  }
  http.collectHeaders(RESPONSE_HEADER_NAMES,
                      sizeof(RESPONSE_HEADER_NAMES) / sizeof(RESPONSE_HEADER_NAMES[0]));

  http.addHeader("Accept", "audio/wav");
  http.addHeader("Connection", "close");
  String requestNonce;
  if (!addSignatureHeaders(http, "GET", path, nullptr, 0, requestNonce, error)) {
    http.end();
    return false;
  }

  const int statusCode = http.GET();
  if (statusCode < 200 || statusCode >= 300) {
    if (statusCode < 0) {
      error = "Cannot connect to " + gatewayDescription() + " (" +
              httpError(statusCode) +
              "). Check that the configured gateway is running and exposes the Local Vision API on the selected LAN address and port.";
    } else {
      error = "Output audio download failed: " + httpError(statusCode);
    }
    http.end();
    return false;
  }

  const int declaredSize = http.getSize();
  if (declaredSize == 0 || declaredSize > static_cast<int>(maximumBytes)) {
    error = "The gateway returned an invalid output audio size.";
    http.end();
    return false;
  }

  const size_t capacity = declaredSize > 0 ? static_cast<size_t>(declaredSize) : maximumBytes;
  uint8_t* data = static_cast<uint8_t*>(
      heap_caps_malloc(capacity, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  if (data == nullptr) data = static_cast<uint8_t*>(std::malloc(capacity));
  if (data == nullptr) {
    error = "Not enough memory for the output audio.";
    http.end();
    return false;
  }

  BoundedBufferSink sink(data, capacity);
  const int copied = http.writeToStream(&sink);
  const size_t received = sink.size();
  if (copied < 0 || sink.overflowed() || received <= 44 ||
      (declaredSize >= 0 && received != static_cast<size_t>(declaredSize))) {
    std::free(data);
    error = "The output audio response is incomplete.";
    http.end();
    return false;
  }
  if (!verifyResponseSignature(
          statusCode, path, requestNonce, data, received,
          http.header("X-Response-Body-SHA256"), http.header("X-Response-Signature"),
          error)) {
    std::free(data);
    http.end();
    return false;
  }

  http.end();
  output.reset(data, received);
  return true;
}

bool LocalAiClient::addSignatureHeaders(HTTPClient& http, const String& method,
                                        const String& path, const uint8_t* body,
                                        const size_t bodySize, String& requestNonce,
                                        String& error) {
  String bodyHash;
  String nonce;
  String signature;
  if (!local_crypto::sha256Hex(body, bodySize, bodyHash) ||
      !local_crypto::randomHex(16, nonce)) {
    error = "Cannot calculate the cryptographic request hash.";
    return false;
  }

  const String canonical = method + "\n" + path + "\n" + settings_.deviceId +
                           "\n" + nonce + "\n" + bodyHash;
  if (!local_crypto::hmacSha256Hex(settings_.sharedSecretHex.c_str(), canonical,
                                   signature)) {
    error = "Cannot calculate the request HMAC signature.";
    return false;
  }

  http.addHeader("X-Device-Id", settings_.deviceId);
  http.addHeader("X-Nonce", nonce);
  http.addHeader("X-Body-SHA256", bodyHash);
  http.addHeader("X-Signature", signature);
  http.addHeader("X-Firmware-Version", app_config::FIRMWARE_VERSION);
  requestNonce = nonce;
  return true;
}

bool LocalAiClient::verifyResponseSignature(
    const int statusCode, const String& path, const String& requestNonce,
    const uint8_t* body, const size_t bodySize, const String& bodyHashHeader,
    const String& signatureHeader, String& error) {
  if (!local_crypto::isLowerHex(bodyHashHeader, 64) ||
      !local_crypto::isLowerHex(signatureHeader, 64)) {
    error = "The gateway response is missing a valid HMAC signature.";
    return false;
  }

  String actualBodyHash;
  if (!local_crypto::sha256Hex(body, bodySize, actualBodyHash) ||
      !local_crypto::constantTimeEquals(bodyHashHeader, actualBodyHash)) {
    error = "The gateway response hash does not match.";
    return false;
  }

  const String canonical = String(statusCode) + "\n" + path + "\n" +
                           settings_.deviceId + "\n" + requestNonce + "\n" +
                           actualBodyHash;
  String expectedSignature;
  if (!local_crypto::hmacSha256Hex(settings_.sharedSecretHex.c_str(), canonical,
                                   expectedSignature) ||
      !local_crypto::constantTimeEquals(signatureHeader, expectedSignature)) {
    error = "The gateway response HMAC signature is invalid.";
    return false;
  }
  return true;
}

bool LocalAiClient::isSafeBlobId(const String& value) const {
  if (value.length() < 16 || value.length() > 128) return false;
  for (size_t i = 0; i < value.length(); ++i) {
    const char c = value[i];
    if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
          (c >= '0' && c <= '9') || c == '-' || c == '_')) {
      return false;
    }
  }
  return true;
}
