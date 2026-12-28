#pragma once

#include <Arduino.h>
#include <esp_camera.h>

#include "owned_buffer.h"

struct CameraFrameInfo {
  uint16_t width = 0;
  uint16_t height = 0;
  size_t pixelBytes = 0;
};

class Camera {
 public:
  bool begin(String& error);
  void end();

  // Acquire/release is used only for the short live-preview draw operation.
  // The returned frame must never be retained after releaseFrame().
  camera_fb_t* acquireFrame(String& error);
  void releaseFrame(camera_fb_t* frame);

  // Creates a self-contained ERF1 packet in PSRAM and releases the camera DMA
  // buffer before any network operation starts.
  bool captureRawFrame(OwnedBuffer& packet, CameraFrameInfo& info, String& error);

  bool ready() const { return ready_; }

 private:
  bool validateFrame(const camera_fb_t* frame, CameraFrameInfo& info,
                     String& error) const;

  bool ready_ = false;
};
