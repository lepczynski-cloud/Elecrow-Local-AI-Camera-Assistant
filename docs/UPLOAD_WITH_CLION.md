# Upload with CLion and PlatformIO

This repository is a PlatformIO project for the CrowPanel Advance 7-inch ESP32-S3, 800 x 480. It is not a build target for the 1024 x 600 ESP32-P4 panel.

## Required tools

- CLion
- PlatformIO plugin or PlatformIO Core
- Git in `PATH`
- an ESP32-S3 USB driver when required by Windows

## Open the project

1. Start CLion.
2. Select **File > Open**.
3. Choose the project folder or `platformio.ini`.
4. Allow PlatformIO to install the pinned dependencies.

## Optional first-boot defaults

Copy:

```text
include/secrets.example.h
```

to:

```text
include/secrets.h
```

Example:

```cpp
#define WIFI_SSID "YOUR_WIFI_NAME"
#define WIFI_PASSWORD "YOUR_WIFI_PASSWORD"
#define DEFAULT_AI_HOST "192.168.10.20"
#define DEFAULT_LOCALAI_PORT 8080
#define DEFAULT_LOCALAI_API_KEY ""
#define DEFAULT_CHAT_MODEL "gemma-4-e2b-it-qat-q4_0"
#define DEFAULT_STT_MODEL "whisper-1"
#define DEFAULT_TTS_MODEL "pocket-tts"
#define DEFAULT_TTS_VOICE "alba"
```

`include/secrets.h` is ignored by Git. These values are only first-boot defaults. Runtime settings can be edited on the touchscreen and stored in NVS.

## Build and upload

```bash
pio run -e crowpanel_v12_local_ai
pio run -e crowpanel_v12_local_ai -t upload
pio device monitor -b 115200
```

Do not erase flash during a normal update when you want to keep Wi-Fi and LocalAI settings.

## Alternative S3 targets

```text
crowpanel_v12_local_ai_touch_0x14
crowpanel_v12_local_ai_mic_pdm
crowpanel_v12_local_ai_mic_pdm_touch_0x14
```

Use an alternative only for a specific touch or microphone diagnosis.

## Clean a stale PlatformIO cache

Close CLion and run in PowerShell:

```powershell
Remove-Item -Recurse -Force "$env:USERPROFILE\.platformio\.cache"
Remove-Item -Recurse -Force "$env:USERPROFILE\.platformio\platforms\espressif32*"
```

Reopen the project and build again.
