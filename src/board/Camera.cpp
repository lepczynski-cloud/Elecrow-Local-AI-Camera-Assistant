#include "Camera.h"

#include <esp_heap_caps.h>
#include <Wire.h>

#include <cstdlib>
#include <cstring>

#include "app_config.h"
#include "board_pins.h"

namespace {
constexpr size_t kRawHeaderBytes = 12;
constexpr uint8_t kRawFormatRgb565BigEndian = 1;

// The UI/touch/AW9523 bus uses I2C controller 0. esp32-camera otherwise picks
// its default SCCB controller and can reconfigure that same peripheral.
// GC2145 control is isolated on the framework-provided Wire1 object so
// entering Camera cannot invalidate Wire transactions used by touch or power
// controls on controller 0.

void writeU16Be(uint8_t* output, const uint16_t value) {
  output[0] = static_cast<uint8_t>((value >> 8U) & 0xFFU);
  output[1] = static_cast<uint8_t>(value & 0xFFU);
}
}  // namespace

bool Camera::begin(String& error) {
  if (ready_) return true;

  if (!psramFound()) {
    error = "PSRAM is required for the camera preview.";
    return false;
  }

  if (!heap_caps_check_integrity_all(true)) {
    error = "Heap integrity check failed before camera initialization.";
    return false;
  }

  if (!Wire1.begin(board::CAMERA_SIOD, board::CAMERA_SIOC, 100000)) {
    error = "Cannot start the dedicated camera control bus.";
    return false;
  }
  Serial.printf("[camera] dedicated SCCB bus: I2C1 SDA=%d SCL=%d at 100 kHz\n",
                board::CAMERA_SIOD, board::CAMERA_SIOC);
  delay(15);

  camera_config_t config{};
  config.pin_pwdn = board::CAMERA_PWDN;
  config.pin_reset = board::CAMERA_RESET;
  config.pin_xclk = board::CAMERA_XCLK;
  // Use the already initialized I2C controller 1 instead of allowing the
  // camera driver to own/reconfigure controller 0.
  config.pin_sccb_sda = -1;
  config.pin_sccb_scl = -1;
  config.sccb_i2c_port = 1;
  config.pin_d7 = board::CAMERA_D7;
  config.pin_d6 = board::CAMERA_D6;
  config.pin_d5 = board::CAMERA_D5;
  config.pin_d4 = board::CAMERA_D4;
  config.pin_d3 = board::CAMERA_D3;
  config.pin_d2 = board::CAMERA_D2;
  config.pin_d1 = board::CAMERA_D1;
  config.pin_d0 = board::CAMERA_D0;
  config.pin_vsync = board::CAMERA_VSYNC;
  config.pin_href = board::CAMERA_HREF;
  config.pin_pclk = board::CAMERA_PCLK;
  config.xclk_freq_hz = 10000000;
  config.ledc_timer = LEDC_TIMER_0;
  config.ledc_channel = LEDC_CHANNEL_0;

  // GC2145 does not produce hardware JPEG. QVGA RGB565 with a single buffer
  // is deliberately used here: two buffers put the non-JPEG driver into a
  // continuous high-pressure path and were the main instability risk in the
  // previous build.
  config.pixel_format = PIXFORMAT_RGB565;
  config.frame_size = FRAMESIZE_QVGA;
  config.jpeg_quality = 12;  // ignored for RGB565
  config.fb_count = 1;
  config.fb_location = CAMERA_FB_IN_PSRAM;
  config.grab_mode = CAMERA_GRAB_WHEN_EMPTY;

  Serial.printf("[camera] init start, heap=%u, psram=%u\n",
                static_cast<unsigned>(ESP.getFreeHeap()),
                static_cast<unsigned>(ESP.getFreePsram()));
  const esp_err_t result = esp_camera_init(&config);
  if (result != ESP_OK) {
    error = "Cannot initialize the camera: 0x" +
            String(static_cast<uint32_t>(result), HEX);
    Wire1.end();
    ready_ = false;
    return false;
  }

  sensor_t* sensor = esp_camera_sensor_get();
  if (sensor != nullptr) {
    sensor->set_framesize(sensor, FRAMESIZE_QVGA);
  }

  camera_fb_t* warmup = esp_camera_fb_get();
  if (warmup == nullptr) {
    esp_camera_deinit();
    Wire1.end();
    error = "The sensor initialized but did not return a warm-up frame.";
    ready_ = false;
    return false;
  }
  CameraFrameInfo warmupInfo;
  String warmupError;
  const bool warmupValid = validateFrame(warmup, warmupInfo, warmupError);
  esp_camera_fb_return(warmup);
  if (!warmupValid) {
    esp_camera_deinit();
    Wire1.end();
    error = "The first camera frame is invalid: " + warmupError;
    ready_ = false;
    return false;
  }

  if (!heap_caps_check_integrity_all(true)) {
    esp_camera_deinit();
    Wire1.end();
    error = "Heap integrity check failed after camera initialization.";
    ready_ = false;
    return false;
  }

  ready_ = true;
  Serial.printf("[camera] ready: RGB565 QVGA, one framebuffer, heap=%u, psram=%u\n",
                static_cast<unsigned>(ESP.getFreeHeap()),
                static_cast<unsigned>(ESP.getFreePsram()));
  return true;
}

void Camera::end() {
  if (!ready_) return;
  esp_camera_deinit();
  Wire1.end();
  ready_ = false;
  Serial.println("[camera] stopped");
}

bool Camera::validateFrame(const camera_fb_t* frame, CameraFrameInfo& info,
                           String& error) const {
  if (frame == nullptr || frame->buf == nullptr) {
    error = "The camera did not return a frame.";
    return false;
  }
  if (frame->format != PIXFORMAT_RGB565) {
    error = "The camera returned an unexpected pixel format.";
    return false;
  }
  if (frame->width == 0 || frame->height == 0 || frame->width > 640 ||
      frame->height > 480) {
    error = "The camera returned unsafe frame dimensions.";
    return false;
  }

  const size_t expected = static_cast<size_t>(frame->width) *
                          static_cast<size_t>(frame->height) * 2U;
  if (expected == 0 || expected > app_config::MAX_RAW_FRAME_BYTES ||
      frame->len < expected) {
    error = "The camera frame length is invalid.";
    return false;
  }

  info.width = static_cast<uint16_t>(frame->width);
  info.height = static_cast<uint16_t>(frame->height);
  info.pixelBytes = expected;
  return true;
}

camera_fb_t* Camera::acquireFrame(String& error) {
  if (!ready_) {
    error = "The camera is not initialized.";
    return nullptr;
  }
  camera_fb_t* frame = esp_camera_fb_get();
  CameraFrameInfo ignored;
  if (!validateFrame(frame, ignored, error)) {
    if (frame != nullptr) esp_camera_fb_return(frame);
    return nullptr;
  }
  return frame;
}

void Camera::releaseFrame(camera_fb_t* frame) {
  if (frame != nullptr) esp_camera_fb_return(frame);
}

bool Camera::captureRawFrame(OwnedBuffer& packet, CameraFrameInfo& info,
                             String& error) {
  packet.reset();
  if (!ready_ && !begin(error)) return false;

  if (!heap_caps_check_integrity_all(true)) {
    error = "Heap integrity check failed before camera capture.";
    return false;
  }

  camera_fb_t* frame = esp_camera_fb_get();
  if (!validateFrame(frame, info, error)) {
    if (frame != nullptr) esp_camera_fb_return(frame);
    return false;
  }

  const size_t packetSize = kRawHeaderBytes + info.pixelBytes;
  uint8_t* output = static_cast<uint8_t*>(
      heap_caps_malloc(packetSize, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
  if (output == nullptr) output = static_cast<uint8_t*>(std::malloc(packetSize));
  if (output == nullptr) {
    esp_camera_fb_return(frame);
    error = "Not enough memory to copy the camera frame safely.";
    return false;
  }

  output[0] = 'E';
  output[1] = 'R';
  output[2] = 'F';
  output[3] = '1';
  writeU16Be(output + 4, info.width);
  writeU16Be(output + 6, info.height);
  output[8] = kRawFormatRgb565BigEndian;
  output[9] = 0;
  output[10] = 0;
  output[11] = 0;
  std::memcpy(output + kRawHeaderBytes, frame->buf, info.pixelBytes);

  // Releasing the DMA buffer here is intentional. TLS, HMAC and gateway requests can
  // now take as long as needed without keeping a live camera buffer pinned.
  esp_camera_fb_return(frame);
  packet.reset(output, packetSize);

  if (!heap_caps_check_integrity_all(true)) {
    packet.reset();
    error = "Heap integrity check failed after camera capture.";
    return false;
  }

  Serial.printf("[camera] copied ERF1 frame: %ux%u, %u bytes, heap=%u, psram=%u\n",
                info.width, info.height, static_cast<unsigned>(packetSize),
                static_cast<unsigned>(ESP.getFreeHeap()),
                static_cast<unsigned>(ESP.getFreePsram()));
  return true;
}
