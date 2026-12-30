#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>
#include <NetworkClient.h>

#include "config/DeviceSettings.h"
#include "owned_buffer.h"

struct AssistantResponse {
  String text;
  String transcript;
  String audioId;
  String requestId;
  String model;
  String language;
  bool polishTranslationFailed = false;
};

struct GatewayCapabilities {
  bool aiReady = false;
  bool visionReady = false;
  bool sttReady = false;
  bool ttsReady = false;
  String aiModel;
  String aiError;
  String visionError;
  String voiceError;
};

class LocalAiClient {
 public:
  bool begin(const DeviceSettings& settings, String& error);
  // True means the service API is reachable and its response is valid.
  // Model presence is reported independently in capabilities().
  bool healthCheck(String& error);
  bool discoverModels(JsonDocument& models, String& error);
  int lastHttpStatus() const { return lastHttpStatus_; }
  bool hasModelList() const { return modelListValid_; }
  bool isModelListed(const String& model) const;
  String resolvedTtsModel(bool polish) const;
  void applyVoiceProfile(bool playful) { settings_.playfulPersonality = playful; }
  void applyLanguage(AssistantLanguage language) { settings_.assistantLanguage = language; }

  bool uploadImage(const uint8_t* data, size_t size, String& blobId,
                   String& error);
  bool uploadRawFrame(const uint8_t* data, size_t size, String& blobId,
                      String& error);
  bool uploadAudio(const uint8_t* data, size_t size, String& blobId,
                   String& error);

  // Voice remains split into deterministic stages. This lets firmware detect
  // allow-listed device commands and camera intent before involving the LLM.
  bool transcribe(const String& audioId, const String& language,
                  String& transcript, String& error);
  bool ask(const String& imageId, const String& transcript,
           const String& prompt, const String& model, const String& language,
           bool synthesize, AssistantResponse& response, String& error,
           const String& previousUser = String(),
           const String& previousAssistant = String());
  bool synthesize(const String& text, const String& language,
                  bool appendFollowUp, String& audioId, String& error,
                  uint16_t timeoutMs = 0);
  bool downloadAudio(const String& audioId, OwnedBuffer& wav, String& error);

  bool usesTls() const { return settings_.useTls; }
  bool usesLocalAi() const { return settings_.backend == AiBackend::LocalAi; }
  IPAddress serverAddress() const { return settings_.gatewayIp; }
  uint16_t serverPort() const { return settings_.gatewayPort; }
  uint16_t timePort() const { return settings_.timePort; }
  const GatewayCapabilities& capabilities() const { return capabilities_; }
  String gatewayDescription() const;

 private:
  bool synchronizeTime(String& error);
  bool isSafeBlobId(const String& value) const;

  // Direct LocalAI adapter. The camera talks to the official OpenAI-compatible
  // endpoints and only stages one confirmed image/audio clip at a time.
  bool directHealthCheck(String& error);
  bool directTranscribe(const String& language, String& transcript,
                        String& error);
  bool directAsk(const String& transcript, const String& prompt,
                 const String& model, const String& language,
                 AssistantResponse& response, String& error,
                 const String& previousUser, const String& previousAssistant);
  bool directSynthesize(const String& text, const String& language,
                        bool appendFollowUp, String& audioId, String& error,
                        uint16_t timeoutMs = 0);
  bool directStringRequest(const String& method, const String& path,
                           const char* contentType, const uint8_t* body,
                           size_t bodySize, String& responseBody,
                           size_t maximumResponseBytes, String& error);
  bool directBinaryPost(const String& path, const char* contentType,
                        const uint8_t* body, size_t bodySize,
                        size_t maximumBytes, OwnedBuffer& output,
                        String& error, uint16_t timeoutMs = 0);
  bool rawFrameToJpeg(const uint8_t* data, size_t size, OwnedBuffer& jpeg,
                      String& error);
  bool copyToPsram(const uint8_t* data, size_t size, OwnedBuffer& output,
                   String& error, const char* description);

  // Optional signed Local Vision compatibility gateway.
  bool signedStringRequest(const String& method, const String& path,
                           const char* contentType, const uint8_t* body,
                           size_t bodySize, String& responseBody, String& error);
  bool signedBinaryGet(const String& path, size_t maximumBytes,
                       OwnedBuffer& output, String& error);
  bool performStringRequest(NetworkClient& client,
                            const String& requestBaseUrl,
                            const String& targetDescription,
                            const String& method, const String& path,
                            const char* contentType, const uint8_t* body,
                            size_t bodySize, String& responseBody,
                            String& error);
  bool performBinaryGet(NetworkClient& client, const String& path,
                        size_t maximumBytes, OwnedBuffer& output,
                        String& error);
  bool addSignatureHeaders(class HTTPClient& http, const String& method,
                           const String& path, const uint8_t* body,
                           size_t bodySize, String& requestNonce,
                           String& error);
  bool verifyResponseSignature(int statusCode, const String& path,
                               const String& requestNonce, const uint8_t* body,
                               size_t bodySize, const String& bodyHashHeader,
                               const String& signatureHeader, String& error);

  DeviceSettings settings_;
  GatewayCapabilities capabilities_;
  JsonDocument installedModels_;
  bool modelListValid_ = false;
  String baseUrl_;
  OwnedBuffer directImageJpeg_;
  OwnedBuffer directAudioWav_;
  OwnedBuffer directSpeechWav_;
  bool timeSynchronized_ = false;
  bool ready_ = false;
  int lastHttpStatus_ = 0;
};
