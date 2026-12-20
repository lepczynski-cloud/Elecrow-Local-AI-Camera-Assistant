# LocalAI backend setup

The easiest backend for this camera is one official LocalAI container. It provides compatible endpoints for text chat, image understanding, speech-to-text and text-to-speech, so this repository does not need to include or maintain a separate AI server.

This setup is only an example. The device can also connect to another OpenAI-compatible service already running on your local network, or to the optional signed compatibility gateway described in [COMPATIBILITY_GATEWAY.md](COMPATIBILITY_GATEWAY.md).

## 1. Start the official LocalAI container

The recommended quick start uses the Compose file published by the LocalAI project:

```bash
curl -fsSL https://localai.io/install/docker-compose.yaml -o docker-compose.yaml
docker compose up -d
```

Open the LocalAI interface after the container starts:

```text
http://SERVER_LAN_IP:8080
```

The official Compose file uses persistent volumes for models, backends, configuration and application data. Recreating or updating the container therefore does not remove the installed models.

### Select the image for your hardware

The downloaded Compose file uses the CPU image by default. Change its `image:` value when another official image better matches the host:

| Hardware | Official image |
| --- | --- |
| CPU only | `localai/localai:latest` |
| NVIDIA GPU, CUDA 12 | `localai/localai:latest-gpu-nvidia-cuda-12` |
| NVIDIA GPU, CUDA 13 | `localai/localai:latest-gpu-nvidia-cuda-13` |
| AMD GPU, ROCm | `localai/localai:latest-gpu-hipblas` |
| Intel GPU | `localai/localai:latest-gpu-intel` |
| Vulkan | `localai/localai:latest-gpu-vulkan` |

Use images published by the LocalAI project. Do not replace them with similarly named images from unknown publishers.

Official references:

- <https://localai.io/docs/start/quickstart/>
- <https://localai.io/docs/start/install/containers/>
- <https://github.com/mudler/LocalAI>

## 2. Install models in LocalAI

Open **Models** in the LocalAI web interface and install the functions you want to use.

A small starting configuration is:

| Camera setting | Example LocalAI model | Purpose |
| --- | --- | --- |
| Vision and chat model | `moondream2-20250414` | General questions and questions about a camera frame |
| Speech-to-text model | `whisper-1` | Voice transcription |
| Text-to-speech model | `pocket-tts` | Spoken answers |
| TTS voice | `alba` | Built-in Pocket TTS voice |

The model identifiers entered in the camera portal must exactly match the identifiers installed in LocalAI.

`moondream2-20250414` is a compact example intended to make first setup easier. A larger vision model may answer more accurately, but it can require substantially more RAM, VRAM and processing time.

Pocket TTS loads an English model by default. Current LocalAI documentation lists several languages for Pocket TTS, but Polish is not among the documented options. For Polish speech output, install another LocalAI TTS model that supports Polish and enter that model and voice in the camera portal. Text answers and Polish speech recognition can still be used independently of spoken output.

## 3. Optional API key

LocalAI can be used without an API key on a trusted isolated LAN, but an API key is recommended when other clients can access the network.

When LocalAI is configured with a key, enter the same value in the camera portal. The device sends it as:

```text
Authorization: Bearer YOUR_KEY
```

Do not expose LocalAI port `8080` directly to the internet. This firmware is intended to connect to a private IPv4 address on the local network.

## 4. Configure the camera

1. Start the camera. The setup AP remains off, including on the first boot.
2. Tap **Setup AP** on Home, or hold the BOOT button for five seconds.
3. Join the AP shown on the display. Its default name is `Local-Vision-XXXX` and its default Wi-Fi password is `localvision`.
4. Open `http://192.168.4.1`.
5. Log in with `admin / admin`, unless the administrator password was changed earlier. Keeping `admin` is allowed, although changing it is safer.
6. Select **LocalAI direct**.
7. Enter the private IPv4 address of the computer running LocalAI. Do not use `127.0.0.1` or `localhost`, because those values would point back to the camera itself.
8. Leave the port at `8080`, unless the container was published on a different port.
9. Enter the exact vision, STT, TTS and voice names.
10. Enter the LocalAI API key only when one is configured on the server.
11. Optionally edit the device name and the setup AP name.
12. Save. The camera restarts and checks the LocalAI service.

The camera and the LocalAI host must be able to reach each other. Guest Wi-Fi and client-isolation settings often block communication between devices even when both devices have internet access.

The setup AP closes automatically after five minutes. Swipe upward on the camera while the AP screen is visible to close it immediately and return to Home.

## 5. API routes used by the camera

Direct LocalAI mode uses these LocalAI/OpenAI-compatible routes:

- `GET /readyz`
- `GET /v1/models`
- `POST /v1/chat/completions`
- `POST /v1/audio/transcriptions`
- `POST /v1/audio/speech`

The device converts a confirmed RGB565 camera frame to JPEG in memory and includes it in a vision request. A frame is not sent merely because the preview is open.

## 6. Use an existing local server

LocalAI is not mandatory. A server already running on the LAN can be used when it provides compatible behavior for:

- `/v1/chat/completions`, including image input for visual questions;
- `/v1/audio/transcriptions` for recorded questions;
- `/v1/audio/speech` returning WAV audio for spoken answers;
- `/v1/models` for model discovery;
- `/readyz` or an equivalent healthy response expected by the selected mode.

Enter its private IPv4 address, port, model names and optional Bearer key in the portal.

Existing installations that use the project-specific signed API can select **Existing Local Vision compatibility gateway** instead. Its interface is documented in [COMPATIBILITY_GATEWAY.md](COMPATIBILITY_GATEWAY.md). No server source code or container definition is bundled with this device repository.

## 7. Updating LocalAI

With the official Compose setup:

```bash
docker compose pull
docker compose up -d
```

Persistent volumes retain models and LocalAI data. Review LocalAI release notes before major updates, especially when using GPU-specific images or custom models.

## 8. Troubleshooting

- **AI offline**: open `http://SERVER_IP:8080/readyz` from another computer on the same LAN.
- **Model not found**: compare the names in the camera portal with `GET /v1/models` or the LocalAI Models page.
- **401 Unauthorized**: enter the same API key in both LocalAI and the camera portal.
- **Camera works but voice does not**: verify that both STT and TTS models are installed. Vision and text questions do not require TTS.
- **No Polish spoken answer**: use a TTS model with documented Polish support instead of the default Pocket TTS example.
- **No network route**: disable client isolation for the relevant private network, or place both devices on a LAN where local clients may communicate.
- **Slow response**: use a smaller quantized model, select a supported GPU image, or shorten the expected answer.
- **Setup AP still visible**: wait up to five minutes, swipe upward on the device, or restart the camera.
