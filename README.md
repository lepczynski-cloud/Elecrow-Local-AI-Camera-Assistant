# Elecrow Local AI Camera Assistant

**Local Vision** turns the Elecrow ESP32-S3 AI Camera Module into a touchscreen AI camera and voice assistant. Ask an ordinary question, speak to the assistant, or confirm a camera frame and ask what the camera can see.

Current release: **v0.8.1**

[Update the device](https://local-vision.lepczynski.it/) · [Issues](https://github.com/lepczynski-cloud/Elecrow-Local-AI-Camera-Assistant/issues) · [Blog](https://lepczynski.it/) · [YouTube](https://www.youtube.com/@WojciechLepczynski)

<p align="center">
  <img src="docs/images/device-camera-preview.webp" alt="Elecrow Local Vision AI camera showing a live preview" width="820">
</p>

<table>
  <tr>
    <td width="50%"><img src="docs/images/device-home-screen.webp" alt="Local Vision home screen on the real device"></td>
    <td width="50%"><img src="docs/images/device-boot-screen.webp" alt="Local Vision startup screen on the real device"></td>
  </tr>
  <tr>
    <td align="center">Camera, Voice, Controls and Settings</td>
    <td align="center">Startup status on the real device</td>
  </tr>
</table>

## What runs where

The assistant interface is built into the camera firmware. The AI models run separately on a computer, NAS or home server in the same local network.

```text
Camera + microphone + touchscreen
              |
              | private LAN
              v
LocalAI or another compatible local service
              |
              +-- vision and chat
              +-- speech-to-text
              +-- text-to-speech
```

This repository contains only the device firmware, its temporary setup portal, the browser update page and device documentation. It does not contain a separate AI or voice server that must be maintained together with the camera.

## Main features

- live 240 x 284 camera preview
- visual questions about a frame confirmed by the user
- general voice questions without an image
- spoken answers when STT and TTS models are available
- touch controls for screen brightness, volume, white camera light and RGB light
- English and Polish assistant modes
- direct connection to an official LocalAI container
- optional connection to another OpenAI-compatible local service
- optional compatibility with the earlier signed Local Vision gateway
- temporary configuration AP that is off during normal operation
- browser firmware update that preserves saved configuration

## Supported hardware

The ready firmware targets the **Elecrow ESP32-S3 AI Camera Module** used by this project:

- ESP32-S3 with PSRAM
- 16 MB flash
- 240 x 284 ST7789 display
- capacitive touch controller
- GC2145 camera
- microphone and speaker
- white sensor LED and RGB LED
- microSD slot

The supplied firmware images are not intended for unrelated ESP32-S3 boards or different display and camera pinouts.

## Updating the camera

The recommended path is the browser installer at [local-vision.lepczynski.it](https://local-vision.lepczynski.it/).

Requirements:

- desktop Chrome or Edge
- USB data cable
- Elecrow device in download mode

### Update and keep settings

1. Connect the camera over USB.
2. Hold **BOOT**, press **RESET** once, then release **BOOT**.
3. Select **Update device** on the project page.
4. Keep **Erase device** disabled.
5. Restart the camera after flashing.

The normal update writes the boot components and application without writing the NVS configuration partition at `0x9000`. Wi-Fi, device name, AP name, administrator password, LocalAI address, API key and local preferences remain available.

### Clean installation

Use **Clean installation** for a new board, damaged flash contents, a changed partition layout or a deliberate reset. A full erase removes the saved configuration, so Wi-Fi and the local AI connection must be configured again.

## First boot and temporary setup AP

The camera opens Home after the first boot. It does **not** start an access point automatically.

Open the temporary setup AP in either way:

- tap **Setup AP** on Home
- hold **BOOT** for five seconds

The AP closes automatically after five minutes. Swipe upward on the display to close it immediately and return Home.

### Default setup values

| Item | Default value |
| --- | --- |
| Setup network | `Local-Vision-XXXX` |
| Setup network password | `localvision` |
| Setup page | `http://192.168.4.1` |
| Administrator username | `admin` |
| Administrator password | `admin` |

The administrator password may remain `admin`. Changing it is optional. When changed, any non-empty value without line breaks is accepted. There is no minimum length or complexity rule.

The AP password must remain 8 to 63 characters because it protects a WPA2 access point.

The **device name**, **AP name** and **AP password** can all be changed in the setup portal.

## Simplest backend: one official LocalAI container

The camera can connect directly to LocalAI. One LocalAI instance can provide vision, chat, speech-to-text and text-to-speech through OpenAI-compatible endpoints.

This is an example configuration, not a requirement. Another local service may be used when it exposes the same endpoints, or the earlier signed compatibility gateway can be selected in the portal.

### 1. Start the official container

The LocalAI project recommends its official Docker Compose file because it keeps models, backends, settings and data in persistent volumes:

```bash
curl -fsSL https://localai.io/install/docker-compose.yaml -o docker-compose.yaml
docker compose up -d
```

Open the LocalAI interface at:

```text
http://SERVER_LAN_IP:8080
```

Do not use `localhost` or `127.0.0.1` in the camera portal. Those addresses would refer to the camera itself. Enter the private IPv4 address of the computer running LocalAI.

### 2. Choose the correct official image

| Hardware | Official image |
| --- | --- |
| CPU only | `localai/localai:latest` |
| NVIDIA CUDA 12 | `localai/localai:latest-gpu-nvidia-cuda-12` |
| NVIDIA CUDA 13 | `localai/localai:latest-gpu-nvidia-cuda-13` |
| AMD ROCm | `localai/localai:latest-gpu-hipblas` |
| Intel GPU | `localai/localai:latest-gpu-intel` |
| Vulkan | `localai/localai:latest-gpu-vulkan` |

For an NVIDIA container, change the image in `docker-compose.yaml` and enable the NVIDIA GPU block included in that official file. A direct `docker run` setup needs `--gpus all`.

### 3. Install models in LocalAI

Open **Models** in the LocalAI web interface and install:

| Camera function | Example model or alias |
| --- | --- |
| Chat | `gemma-4-e2b-it-qat-q4_0` |
| Vision | `moondream2-20250414` |
| Speech-to-text | `whisper-1` |
| Text-to-speech | `pocket-tts` |
| Pocket TTS voice | `alba` |

These are examples from the LocalAI model gallery and documentation, not required downloads. Choose models appropriate for your host. Moondream is a small vision model, not an ideal general-purpose chat model. You can use one compatible multimodal model for both roles or choose different models. If upgrading from v0.8.0, your previous combined model is initially retained for both roles. Model names must exactly match the identifiers returned by `GET /v1/models`. `alba` is a voice name, not a separate model.

Pocket TTS is a lightweight English example. For Polish speech output, install a LocalAI TTS model that supports Polish, then enter that model and its supported voice in the camera portal. Vision and transcription can still work when TTS is not installed.

### 4. Optional API key

LocalAI can be started with a shared API key:

```text
LOCALAI_API_KEY=replace-with-a-private-key
```

The camera sends this value as:

```text
Authorization: Bearer <key>
```

The key is optional. Keep LocalAI on a trusted LAN and do not expose port `8080` directly to the internet.

### 5. Connect the camera

1. Start LocalAI on a computer, NAS or home server reachable from the camera LAN.
2. Tap **Setup AP** on the camera.
3. Join the AP shown on the display.
4. Open `http://192.168.4.1`.
5. Log in using `admin / admin`, unless it was changed earlier.
6. Enter the camera Wi-Fi settings.
7. Select **LocalAI direct**.
8. Enter the server private IPv4 address and port `8080`.
9. Enter the optional LocalAI API key (leave it empty if authentication is disabled). Tap **Detect LocalAI / load models** to test the connection from the camera itself and populate the installed model lists. Successful discovery selects LocalAI direct in the form, but does not save anything until you confirm.
10. Select the chat, vision, STT and TTS models from the lists, or enter their exact IDs manually. Enter a supported TTS voice, such as `alba` for Pocket TTS.
11. If the camera is not connected to its saved Wi-Fi yet, enter the model IDs manually, save, then reopen Setup AP to discover models. Optionally edit the device name, AP name and AP password.
12. Select **Save and restart**. On the camera, open **Settings > Network + health > Check services**. The API connection and the four model names are checked independently using `/v1/models`.

The camera and LocalAI host must be able to communicate on the LAN. Guest Wi-Fi and client-isolation modes can prevent device-to-device traffic.

If the display shows `Gateway HTTP 404`, select **LocalAI direct**, discover models, and save. A signed compatibility gateway is never silently switched to unsigned HTTP. HTTP 200 on `/v1/models` means the API responded; a missing model is reported separately. Listed models can still fail when loaded or called. The detailed backend guide, including direct API tests, is in [docs/LOCALAI_SETUP.md](docs/LOCALAI_SETUP.md).

## Interface and gestures

The four main pages are shown in the bottom navigation bar:

```text
Camera -> Voice -> Controls -> Settings -> Camera
```

| Gesture or control | Result |
| --- | --- |
| Swipe right to left | Open the next main page |
| Swipe left to right | Open the previous main page |
| Swipe upward | Save local changes and return Home |
| Swipe upward while Setup AP is open | Close the AP and return Home |
| Tap a bottom icon | Open that main page directly |
| Tap the top-left control | Return to the previous level |
| Hold BOOT for five seconds | Open the five-minute setup AP |

A complete description of Home, Camera, Voice, Controls, Settings and Setup AP is available in [docs/DEVICE_INTERFACE.md](docs/DEVICE_INTERFACE.md).

## Connecting another local server

LocalAI direct is the easiest example, but it is not mandatory.

You can use another local service that implements these routes:

- `GET /v1/models` (required for discovery and the API check)
- `POST /v1/chat/completions`
- `POST /v1/audio/transcriptions`
- `POST /v1/audio/speech`

The camera sends vision images as JPEG base64 data URLs in an OpenAI-style `image_url` message part.

An existing installation may instead select **Existing Local Vision compatibility gateway**. Its signed API contract is documented in [docs/COMPATIBILITY_GATEWAY.md](docs/COMPATIBILITY_GATEWAY.md).

No gateway or model-server source code is bundled in this repository, so those services can be maintained independently from the camera firmware.

## Building the firmware from source

Requirements:

- Python 3.10 or newer
- Git
- the pinned PlatformIO tools from this repository

```bash
python3 -m venv .venv
. .venv/bin/activate
python -m pip install -r tools/requirements-build.txt
python -m platformio run -e elecrow_ai_camera
```

Upload over USB:

```bash
python -m platformio run -e elecrow_ai_camera -t upload
```

Generate the browser-installable firmware files after a successful build:

```bash
python tools/export_web.py
```

Or run the complete local site build:

```bash
bash scripts/build_site.sh
```

The version is defined once in `VERSION` and generated into `include/generated_version.h`. The number shown on the camera and in browser firmware manifests comes from the same source.

## Project layout

```text
include/          Firmware configuration and board definitions
src/              ESP32-S3 camera firmware
scripts/          Version generation and build entry point
tools/            Firmware export utility and pinned build requirements
web/              Static update page and device photographs
docs/             LocalAI, interface and compatibility documentation
```

## Privacy and security notes

- No home Wi-Fi password or deployment secret is stored in this repository.
- LocalAI requests are sent only to the configured LAN address.
- The optional API key is stored in device NVS and is not included in public firmware.
- Only a frame confirmed by the user is sent for visual analysis.
- The setup AP is off during normal operation and closes after five minutes.
- The documented web login is `admin / admin`; changing it is optional.
- Normal browser updates preserve NVS when erase is disabled.
- Direct LocalAI uses HTTP on the private LAN and does not encrypt local traffic.
- The optional compatibility gateway supports HMAC authentication and private TLS.
- Secure Boot and Flash Encryption are not enabled.

See [SECURITY.md](SECURITY.md) for the complete security model.

## More projects

- [CrowPanel Rotary Buddy](https://crowpanel-rotary-buddy.lepczynski.it/)
- [CrowPanel Pocket Arcade](https://pocket-arcade.lepczynski.it/)
- [Admin Toolkit](https://admintoolkit.lepczynski.it/)
- [ESP32 E-Paper Weather Station](https://github.com/lepczynski-cloud/esp32-e-paper-weather-station)

## License

MIT. See [LICENSE](LICENSE).
