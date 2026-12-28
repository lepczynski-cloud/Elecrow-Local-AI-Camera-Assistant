# Local Desk AI for CrowPanel Advance 7-inch ESP32-S3

A local-first touchscreen AI assistant for the **Elecrow CrowPanel Advance 7-inch ESP32-S3, 800 x 480**. The panel is a thin client. Chat, speech recognition and optional text-to-speech run on a shared [LocalAI](https://localai.io/) server on your own network.

The recommended backend is one official LocalAI container started with Docker Compose. The same LocalAI instance can serve this panel, the [Elecrow Local AI Camera Assistant](https://github.com/lepczynski-cloud/Elecrow-Local-AI-Camera-Assistant), and other API-compatible clients.

## Release 0.6.0

Version 0.6.0 replaces the previous two-service design:

- removed direct Ollama `/api/*` calls;
- removed the custom Python, faster-whisper and Piper companion server;
- added direct OpenAI-compatible LocalAI endpoints for chat, STT and TTS;
- added one LocalAI host, one port and an optional API key;
- added separate chat, STT and TTS model identifiers plus a TTS voice;
- added shared-backend documentation for multiple devices;
- cleaned old server launchers, downloaded-model paths and release artifacts from the repository.

See [CHANGELOG.md](CHANGELOG.md) and [the v0.5 migration guide](docs/MIGRATION_FROM_0.5.md).

## Supported hardware

### Supported and tested target

[Elecrow CrowPanel Advance 7-inch HMI ESP32 AI Display](https://www.elecrow.com/crowpanel-advance-7-hmi-esp32-ai-display-800x480-ai-ips-touch-screen.html)

- ESP32-S3
- 7-inch 800 x 480 IPS RGB display
- 16 MB flash and PSRAM profile used by this project
- GT911 touch controller
- built-in microphone and speaker path used by the firmware
- current default hardware profile: CrowPanel V1.2-compatible startup sequence

Check the product label and board revision before flashing. Alternate touch and microphone PlatformIO environments are included for supported S3 variants.

### Not compatible with this firmware

[Elecrow CrowPanel Advanced 7-inch ESP32-P4 HMI AI Display](https://www.elecrow.com/crowpanel-advanced-7inch-esp32-p4-hmi-ai-display-1024x600-ips-touch-screen-with-wifi-6-compatible-with-arduino-lvgl-micropython.html)

The P4 product uses a different SoC, a 1024 x 600 display, a different wireless architecture and different board support. It requires its own firmware target and should live in a separate repository. Do not flash this S3 build to the P4 panel.

## Architecture

```text
CrowPanel S3                Elecrow AI Camera             Future CrowPanel P4
Touch / mic / speaker       Camera / mic / speaker       Separate firmware target
        |                            |                              |
        +----------------------------+------------------------------+
                                     |
                         trusted LAN, HTTP API
                                     |
                         one LocalAI Docker service
                          http://SERVER_IP:8080
                                     |
          +--------------------------+--------------------------+
          |                          |                          |
  /v1/chat/completions      /v1/audio/transcriptions    /v1/audio/speech
       chat / vision                   STT                        TTS
```

The ESP32 does not run the AI model. It records input, sends API requests, renders answers and optionally plays returned PCM WAV audio.

The rationale, tradeoffs and future S3/P4 repository strategy are recorded in [docs/ARCHITECTURE_DECISION.md](docs/ARCHITECTURE_DECISION.md).

A shared server is not limited to identical devices. Each client can select different model IDs. For example, the camera can use a vision model while this panel uses a separate chat model. All clients can share the same STT and TTS models.

## What the panel supports

- touch keyboard with a visible movable caret;
- configurable quick prompts;
- English, Polish and automatic reply language;
- microphone recording and LocalAI speech-to-text;
- optional spoken answers through LocalAI text-to-speech;
- configurable LocalAI host, port and optional API key;
- separate chat, STT and TTS model identifiers;
- health check against `/v1/models`;
- browser firmware installer and PlatformIO source build;
- local NVS storage for panel settings.

## Start LocalAI with Docker

Docker is the primary and documented backend path. It avoids installing Ollama, Python packages, faster-whisper and Piper directly on the host.

### Official quick start

```bash
curl -fsSL https://localai.io/install/docker-compose.yaml -o docker-compose.yaml
docker compose up -d
```

Open `http://localhost:8080` on the server and install the models you want to expose. The official Compose setup keeps models, backends, configuration and application data in persistent named volumes.

Windows users can run the optional helper in [`backend/start-localai.ps1`](backend/start-localai.ps1). Linux and macOS users can run [`backend/start-localai.sh`](backend/start-localai.sh). The helpers download the official Compose file instead of maintaining a project-specific copy.

### Choose the correct official image

The downloaded Compose file starts with the CPU image. For acceleration, select the image documented by LocalAI for your hardware and enable the matching device block in the Compose file.

| Hardware | Official image tag |
|---|---|
| CPU | `localai/localai:latest` |
| NVIDIA CUDA 13 | `localai/localai:latest-gpu-nvidia-cuda-13` |
| NVIDIA CUDA 12 | `localai/localai:latest-gpu-nvidia-cuda-12` |
| AMD ROCm/HIP | `localai/localai:latest-gpu-hipblas` |
| Intel GPU | `localai/localai:latest-gpu-intel` |
| Vulkan | `localai/localai:latest-gpu-vulkan` |

`latest` is convenient but moves over time. After validating your setup, pin a tested LocalAI release tag or image digest when reproducible upgrades matter.

### Suggested model IDs

These examples match the camera project documentation and allow both projects to use one backend:

| Capability | Example LocalAI model ID | Used by this panel |
|---|---|---|
| Chat | `gemma-4-e2b-it-qat-q4_0` | Yes |
| Vision | `moondream2-20250414` | No, camera only |
| Speech-to-text | `whisper-1` | Yes |
| Text-to-speech | `pocket-tts` | Optional |
| TTS voice | `alba` | Optional |

Model IDs must exactly match the values returned by:

```bash
curl http://SERVER_IP:8080/v1/models
```

`pocket-tts` with `alba` is an English example shared with the camera project. The panel can still display Polish answers, but Polish spoken replies require a LocalAI TTS model or configuration that explicitly supports Polish. Change the TTS model and voice in **Settings > Models** and **Settings > Voice** when using another speech backend.

Detailed setup, GPU notes, authentication and shared-server guidance are in [docs/LOCALAI_DOCKER_SETUP.md](docs/LOCALAI_DOCKER_SETUP.md).

## Configure the panel

On the touchscreen:

1. Open **Settings > Wi-Fi** and save the network name and password.
2. Tap **Reconnect**.
3. Open **Settings > Server**.
4. Enter the LocalAI server private IP address or LAN hostname without `http://`.
5. Keep port `8080` unless the host maps LocalAI to another port.
6. Enter an API key only when LocalAI requires one.
7. Open **Settings > Models** and enter the installed chat, STT and TTS model IDs.
8. Open **Settings > Voice** to select the TTS voice, reply language and spoken-reply option.
9. Tap **Health**.

The panel calls:

- `GET /v1/models`
- `POST /v1/chat/completions`
- `POST /v1/audio/transcriptions`
- `POST /v1/audio/speech`

A different local service can be used if it implements these routes with compatible request and response formats.

## Install firmware from the browser

The project website supports ESP Web Tools in desktop Chrome and Edge over HTTPS.

- **Factory installation** writes the complete image and overwrites stored settings.
- **Update firmware** writes the app partition only. Do not choose an erase option when preserving NVS settings.

See [docs/WEB_INSTALL.md](docs/WEB_INSTALL.md).

## Build with PlatformIO

```bash
pio run -e crowpanel_v12_local_ai
pio run -e crowpanel_v12_local_ai -t upload
pio device monitor -b 115200
```

Alternative S3 environments:

- `crowpanel_v12_local_ai_touch_0x14`
- `crowpanel_v12_local_ai_mic_pdm`
- `crowpanel_v12_local_ai_mic_pdm_touch_0x14`

Copy `include/secrets.example.h` to `include/secrets.h` only when compile-time first-boot defaults are useful. The file is ignored by Git. It is not required because all settings can be entered on the touchscreen.

CLion instructions are in [docs/UPLOAD_WITH_CLION.md](docs/UPLOAD_WITH_CLION.md).

## Migrating from 0.5.x

The old host, Wi-Fi credentials, language and TTS toggle remain in NVS after an app-only update. Version 0.6.0 uses new LocalAI-specific keys for the port and model IDs, so it starts with LocalAI defaults:

- port `8080`;
- chat `gemma-4-e2b-it-qat-q4_0`;
- STT `whisper-1`;
- TTS `pocket-tts`;
- voice `alba`.

The old Ollama model value is intentionally not migrated because an Ollama tag does not guarantee a matching LocalAI model ID. Run **Health** after entering the LocalAI settings.

## Shared backend limits

Docker improves repeatability and isolation, but it does not create unlimited capacity.

- Several devices can call one LocalAI endpoint.
- Simultaneous chat, vision, STT and TTS requests compete for CPU, RAM and VRAM.
- First requests may be slower while a model backend loads.
- A single LocalAI host is a single point of failure.
- Larger installations may need request limits, separate model workers or separate LocalAI instances.

For a home lab and a small number of panels, one shared instance is usually simpler than one backend per device. Monitor memory use and latency before adding more clients.

## Security and privacy

- Keep LocalAI on a trusted LAN or isolated VLAN.
- Restrict port `8080` with the host firewall.
- Do not expose LocalAI directly to the Internet.
- Configure a LocalAI API key when other devices share the network. A legacy shared key has broad access, so use full LocalAI authentication when per-user roles or quotas are required.
- The current panel client uses plain HTTP. An API key controls access but does not encrypt LAN traffic.
- The API key and Wi-Fi password are stored in ESP32 NVS and are masked in the UI, not hardware-encrypted by this project.
- Private serial diagnostics are disabled unless explicitly enabled at build time.

See [SECURITY.md](SECURITY.md) and [docs/LOCAL_NETWORK_CHECKLIST.md](docs/LOCAL_NETWORK_CHECKLIST.md).

## Native LocalAI installation

A native LocalAI binary can work because the panel uses the same OpenAI-compatible endpoints. It is an alternative for advanced users, not the primary setup documented by this repository. Manual Ollama and custom Python voice-server installation are no longer part of the project.

## Repository layout

```text
backend/              helpers that fetch and run the official LocalAI Compose file
docs/                 setup, migration, network, web installer and hardware notes
include/              board and first-boot configuration
scripts/              website release build helper
src/main.cpp           CrowPanel S3 firmware
web/                   project website and ESP Web Tools installer
tools/                 firmware release export and verification
platformio.ini         tested S3 PlatformIO environments
```

## License

Firmware, website and helper scripts are released under the license in [LICENSE](LICENSE). LocalAI and downloaded models are separate projects with their own licenses. See [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
