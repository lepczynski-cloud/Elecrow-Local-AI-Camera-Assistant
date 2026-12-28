# On-device network and LocalAI configuration

All normal runtime values can be entered on the touchscreen. Compile-time secrets are optional.

## Wi-Fi tab

- **Wi-Fi name**: SSID
- **Wi-Fi password**: stored in ESP32 NVS and masked in the UI
- **Reconnect**: applies the saved values
- **Panel address**: current IP and RSSI

## Server tab

- **LocalAI host**: server private IP or LAN hostname, without scheme or path
- **LocalAI port**: default `8080`
- **API key**: optional LocalAI Bearer key, masked in the UI
- **Service state**: API and chat-model readiness

The firmware currently uses plain HTTP. Use it only on a trusted network.

## Models tab

- **Chat model**: exact LocalAI chat model ID
- **STT model**: exact speech-to-text model ID
- **TTS model**: exact text-to-speech model ID
- **Model state**: result of the last `/v1/models` health check

Suggested values:

```text
Chat: gemma-4-e2b-it-qat-q4_0
STT:  whisper-1
TTS:  pocket-tts
```

## Voice tab

- **TTS voice**: example `alba`
- **Reply language**: English, Polish or Auto
- **Spoken reply**: independent TTS toggle
- **Microphone profile**: selected by the PlatformIO hardware environment

## Health check

Tap **Health** after changing the server or model values. The health check requests `/v1/models` and compares exact model IDs.

## Compile-time first-boot defaults

Copy `include/secrets.example.h` to `include/secrets.h` and edit it only when a preconfigured first boot is useful. `include/secrets.h` is ignored by Git.

Touchscreen values stored in NVS take precedence after the first save. A normal app-only firmware update preserves NVS. A factory image or erase operation may remove it.
