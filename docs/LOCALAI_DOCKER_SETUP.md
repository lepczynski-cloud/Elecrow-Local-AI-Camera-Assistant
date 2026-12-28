# LocalAI Docker setup

This project uses one LocalAI API for chat, speech-to-text and optional text-to-speech. The same instance can also serve the Elecrow Local AI Camera Assistant and future clients.

## Why Docker is the default

Docker provides a repeatable runtime, keeps model data in persistent volumes and removes the old host-specific Python voice environment. It also makes it easier to replace or upgrade the LocalAI container without reinstalling the ESP32 firmware.

Docker is packaging and isolation, not automatic scaling. Every request still consumes resources on the host.

## 1. Install Docker

Install Docker Desktop on Windows or macOS, or Docker Engine with the Compose plugin on Linux. Confirm:

```bash
docker version
docker compose version
```

## 2. Download the official Compose file

Create a directory for LocalAI and run:

```bash
mkdir localai
cd localai
curl -fsSL https://localai.io/install/docker-compose.yaml -o docker-compose.yaml
docker compose up -d
```

The project helper scripts perform the same operation:

Windows PowerShell:

```powershell
.\backend\start-localai.ps1
```

Linux or macOS:

```bash
./backend/start-localai.sh
```

The helpers save the official Compose file under a local runtime directory outside the repository. They do not generate or maintain a custom LocalAI image.

## 3. Select CPU or GPU

The official Compose quick start uses the CPU image. For GPU acceleration, edit the downloaded Compose file as described by LocalAI and enable the matching device reservation.

| Host | Image |
|---|---|
| CPU | `localai/localai:latest` |
| NVIDIA CUDA 13 | `localai/localai:latest-gpu-nvidia-cuda-13` |
| NVIDIA CUDA 12 | `localai/localai:latest-gpu-nvidia-cuda-12` |
| AMD ROCm/HIP | `localai/localai:latest-gpu-hipblas` |
| Intel GPU | `localai/localai:latest-gpu-intel` |
| Vulkan | `localai/localai:latest-gpu-vulkan` |

For NVIDIA on Windows, Docker Desktop must be using the WSL 2 backend and the NVIDIA driver must support container GPU access. Verify the selected image can see the GPU before diagnosing the panel.

Do not assume the largest image is the best one. Use the image that matches the host driver and accelerator. The panel itself does not care which backend image is used.

## 4. Start and inspect LocalAI

```bash
docker compose up -d
docker compose ps
docker compose logs -f
```

Open the LocalAI interface on the server:

```text
http://localhost:8080
```

From another machine on the LAN, replace `localhost` with the server private IP address.

## 5. Install models

Install models from the LocalAI model gallery or use the LocalAI command-line workflow. A practical shared set is:

| Capability | Model ID | Client |
|---|---|---|
| Chat | `gemma-4-e2b-it-qat-q4_0` | panel and camera general chat |
| Vision | `moondream2-20250414` | camera |
| STT | `whisper-1` | panel and camera |
| TTS | `pocket-tts` | panel and camera |
| Voice | `alba` | panel and camera |

These are examples, not mandatory choices. Use model IDs that fit the host and are returned by `/v1/models`. The default `pocket-tts` plus `alba` example is intended for English speech. Selecting Polish as the panel reply language does not automatically make that TTS model Polish-capable. For Polish spoken replies, install and configure a LocalAI TTS model that explicitly supports Polish, then enter its exact model ID and voice in the panel. Text-only Polish replies continue to work independently of TTS.

Verify:

```bash
curl http://localhost:8080/v1/models
```

Test chat:

```bash
curl http://localhost:8080/v1/chat/completions \
  -H "Content-Type: application/json" \
  -d '{"model":"gemma-4-e2b-it-qat-q4_0","messages":[{"role":"user","content":"Say hello in one sentence."}],"max_tokens":80,"stream":false}'
```

Test TTS:

```bash
curl http://localhost:8080/v1/audio/speech \
  -H "Content-Type: application/json" \
  -d '{"model":"pocket-tts","voice":"alba","input":"Hello from Local Desk AI.","response_format":"wav"}' \
  --output localai-test.wav
```

## 6. Optional API key

The simplest LocalAI access control uses a legacy shared API key. Add `LOCALAI_API_KEY` to the `localai` service environment in the downloaded Compose file, then recreate the container. Merge this value into the existing `environment` section rather than adding a second section.

```yaml
services:
  localai:
    environment:
      - LOCALAI_API_KEY=replace-with-a-long-random-key
```

```bash
docker compose up -d
```

Enter the same value under **Settings > Server > API key** on the panel. Requests include:

```text
Authorization: Bearer YOUR_KEY
```

A legacy shared key protects the API but has broad access and no per-device role separation. Use LocalAI's full authentication system when several users need separate identities, roles or quotas. An API key does not encrypt plain HTTP traffic. Keep the service on a trusted LAN or place it behind an HTTPS reverse proxy for clients that support HTTPS. The current panel firmware connects by HTTP and should not be used across an untrusted network.

## 7. Configure multiple devices

Point each client to the same server IP and port `8080`.

Example:

```text
LocalAI server: 192.168.10.20:8080
Panel S3:       chat + STT + TTS
Camera:         chat + vision + STT + TTS
Future P4:      model set chosen by its own firmware
```

The clients do not need to be the same hardware. They need compatible API routes and installed model IDs.

A shared server should contain the union of capabilities required by its clients. The panel does not need the vision model, but the camera does.

## 8. Capacity and concurrency

Before adding more devices, test:

- cold-start time for every model;
- memory and VRAM use when chat, vision, STT and TTS overlap;
- response time with two or more clients;
- behavior when a model is unavailable;
- container restart and host reboot recovery.

One large model may consume most available VRAM. Additional requests may queue or fail, and CPU/GPU placement depends on the selected backend and model configuration. Do not rely on an automatic safe fallback. If latency becomes unpredictable, split workloads into separate instances or hosts.

## 9. Persistent data and upgrades

The official Compose setup uses named volumes for models, backends, configuration and data. Do not delete those volumes during a routine container upgrade.

Typical update:

```bash
docker compose pull
docker compose up -d
```

For repeatable installations, replace `latest` with a tested release tag or digest. Read release notes before upgrading and keep a copy of the Compose file and configuration used by the working setup.

## 10. Firewall

Allow inbound TCP port `8080` only from trusted client addresses or the trusted device subnet. Do not create router port forwarding for LocalAI.

When a guest Wi-Fi network uses client isolation, the panel may have Internet access but still be unable to reach the LocalAI server. Place both devices in a network where the required LAN path is allowed, or add an explicit routed firewall rule.

## 11. Troubleshooting

### The panel shows API offline

1. Open `http://SERVER_IP:8080` from another LAN device.
2. Run `curl http://SERVER_IP:8080/v1/models`.
3. Check `docker compose ps` and `docker compose logs -f`.
4. Confirm the panel stores only the IP or hostname, not `http://` or a path.
5. Confirm the host firewall allows the panel.
6. Confirm Wi-Fi client isolation is not blocking local traffic.

### API works but the model is missing

The panel health check compares configured IDs with `/v1/models`. Copy the exact ID returned by LocalAI into **Settings > Models**.

### First request is slow

A backend may be downloading, installing or loading a model. Watch the LocalAI logs and wait for the model to become ready. Subsequent requests are usually faster while the model remains loaded.

### Chat works but voice does not

Check `whisper-1` and `pocket-tts` independently. STT and TTS are separate capabilities. The panel can continue to show text answers when TTS is disabled or unavailable.

## Native LocalAI alternative

The panel can use a non-container LocalAI installation if it exposes the same routes. This is intentionally not the primary workflow. The repository no longer documents a manual Ollama installation or a custom Python voice server.
