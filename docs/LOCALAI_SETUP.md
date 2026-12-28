# LocalAI backend setup

The easiest backend for this camera is one official LocalAI container. It provides compatible endpoints for text chat, image understanding, speech-to-text and text-to-speech, so this repository does not need to include or maintain a separate AI server.

The same LocalAI instance can serve multiple cameras, CrowPanel assistants and other compatible clients. Devices may select different models from the same server. They still share the host CPU, RAM and GPU memory, so concurrent requests can increase latency or exhaust resources.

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

The quick start uses the moving `latest` tag. That is convenient for a first installation. After validating the setup, pin a tested LocalAI version or image digest when reproducible upgrades are more important than automatically receiving the newest release.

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


## Shared backend for several devices

One LocalAI host can be reused by this camera and the CrowPanel assistant. Install each required model once, then configure every device with the same private server IP and port. Each device stores its own optional API key and selected model IDs.

The clients do not need identical hardware or identical model selections. For example, the camera can use `moondream2-20250414` for vision while a panel uses only a text model. The limitation is the server capacity, not the ESP32 type. Vision, STT and TTS models may all compete for the same RAM or VRAM. When several devices are active at once, use smaller models, warm them before use, stagger requests or split heavy workloads across separate LocalAI instances.

Do not expose a shared LocalAI endpoint directly to the public internet. Keep it on a trusted LAN or a deliberately configured IoT VLAN.

## 2. Install models in LocalAI

Open **Models** in the LocalAI web interface and install the functions you want to use.

A small starting configuration is:

| Camera setting | Example LocalAI model | Purpose |
| --- | --- | --- |
| Chat model | `gemma-4-e2b-it-qat-q4_0` | General questions without an image |
| Vision model | `moondream2-20250414` | Questions about a confirmed camera frame |
| Speech-to-text model | `whisper-1` | Voice transcription |
| Text-to-speech model | `pocket-tts` | Spoken answers |
| TTS voices | `alba` / `marius` | Playful / Neutral built-in Pocket TTS voices |

The model identifiers entered in the camera portal must exactly match the identifiers installed in LocalAI.

`moondream2-20250414` is a compact vision model. Use a dedicated chat model for general questions. The Gemma example above is also documented in the official LocalAI quickstart; choose the quantization that fits your hardware. One multimodal model can fill both roles if it supports text and images. Existing v0.8.0 settings retain the previous model for both roles after updating. Existing 0.8.1+ installations keep their separately selected IDs. Fresh installations default to the Gemma chat and Moondream vision examples above. If you already installed `gemma-4-e2b-it` for a CrowPanel, enter that exact model ID in the camera Chat field rather than downloading a duplicate model.

The LocalAI browser chat page may enable agent tools or MCP by default. Their schemas consume context, especially with a small 2K-token vision model. The camera uses direct `/v1/chat/completions` requests with no agent tools. A context error in the browser chat therefore does not automatically mean the camera API is broken. Use a larger-context chat model or turn off tools in the browser chat; do not increase the configured context beyond what a model supports.

### English and Polish

Pocket TTS loads an English model by default. The simplest complete voice setup is therefore English. For Polish, select Polish in the camera settings, use a suitable chat model and `whisper-1` for transcription, and install a separate LocalAI TTS model that explicitly supports Polish when spoken answers are required. Text answers, vision and Polish speech recognition continue to work when TTS is disabled with the saved **Spoken replies** touchscreen switch. TTS is enabled by default, but an installed, compatible model and a suitable voice are still required. Use the built-in English `alba` (Playful) and `marius` (Neutral) voices; no voice cloning or commercial gadget recordings are required.

### Konfiguracja po polsku

1. W Setup AP ustaw **LocalAI direct**, adres IP serwera oraz port (zwykle `8080`). Wybierz dokładne identyfikatory modeli z listy `/v1/models`. Jeśli panel korzysta już z `gemma-4-e2b-it`, kamera może używać tego samego modelu do czatu. Model do obrazów musi obsługiwać vision.
2. Wybierz `whisper-1` dla STT i **Polish** jako język rozmowy. Do odczytywania po polsku wybierz model TTS i głos, które jawnie wspierają język polski. Domyślne `pocket-tts` z `alba` jest przykładem angielskim, a nie gotową polską syntezą.
3. W **Voice** możesz wyłączyć **Spoken replies**. Kamera nadal będzie rozpoznawać mowę i wyświetlać odpowiedzi. Ustawienie jest zapamiętywane.
4. W **Settings > Assistant > Voice & behavior > Voice & profile** wybierz **Playful** (autorskie żarty, lekki flirt i sarkazm, głos `alba`) albo **Neutral** (głos `marius`). Spróbuj powiedzieć „Cześć”, „Opowiedz mi żart”, „Dogryź mi” lub „Jak się masz?”. Te krótkie frazy mogą zwrócić gotową odpowiedź bez uruchamiania modelu czatu. Synteza mowy nadal wymaga LocalAI.
5. Po około 20 sekundach ciszy kamera wyłącza mikrofon. Poprzednia odpowiedź pozostaje widoczna, a przy włączonym i działającym TTS urządzenie odczytuje krótkie pożegnanie. **Ask again** wznawia rozmowę; na starcie urządzenie nie nasłuchuje automatycznie.

Jeżeli odpowiedź się nie pojawia, sprawdź dokładny model czatu i logi LocalAI. Od wersji 0.8.4 kamera ogranicza rozumowanie na poziomie pojedynczego zapytania (bez zmiany ustawień wspólnego serwera), używa 768 tokenów i ponawia tylko pustą odpowiedź z oznaką wyczerpania limitu lub samego rozumowania, maksymalnie raz z 1536 tokenami. Tekst pojawia się przed syntezą głosu.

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
9. Enter the API key only when one is configured on the server. Blank keeps a saved key for the same direct endpoint; changing the address or port requires entering the key again. Select **Remove the saved LocalAI API key** to clear it.
10. Tap **Detect LocalAI / load models**. This request is made by the camera over its saved Wi-Fi connection, not by the browser or a remote service. On success, the form selects LocalAI direct and displays the installed model IDs for each role. Choose models by their capabilities; the list does not prove that inference or a particular modality works.
11. If Wi-Fi is not yet connected, enter the exact IDs manually, save and reopen the portal after connecting. Choose the supported voice name and optionally edit the device name and AP name.
12. Select **Save and restart**. Open **Settings > Network + health > Check services** to check Wi-Fi, API, Chat, Vision, STT and TTS independently. Normal updates preserve these settings.

The camera and the LocalAI host must be able to reach each other. Guest Wi-Fi and client-isolation settings often block communication between devices even when both devices have internet access.

The setup AP closes automatically after five minutes. Swipe upward on the camera while the AP screen is visible to close it immediately and return to Home.

## 5. API routes used by the camera

Direct LocalAI mode uses these LocalAI/OpenAI-compatible routes:

- `GET /v1/models` (model discovery and connection check)
- `POST /v1/chat/completions`
- `POST /v1/audio/transcriptions`
- `POST /v1/audio/speech`

The device converts a confirmed RGB565 camera frame to JPEG in memory and includes it in a vision request. A frame is not sent merely because the preview is open.

## 6. Use an existing local server

LocalAI is not mandatory. A server already running on the LAN can be used when it provides compatible behavior for:

- `/v1/chat/completions`, including image input for visual questions;
- `/v1/audio/transcriptions` for recorded questions;
- `/v1/audio/speech` returning WAV audio for spoken answers;
- `/v1/models` returning an OpenAI-style `data` array of model IDs for discovery and connection checks.

`/readyz` is an optional manual LocalAI diagnostic; the camera no longer requires it.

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

- **Gateway HTTP 404**: the legacy compatibility mode is selected, but LocalAI does not implement that signed gateway health route. Open Setup AP, select LocalAI direct (or use Detect LocalAI / load models), then save. The camera does not downgrade signed/TLS gateway connections automatically.
- **API connection failed**: open `http://SERVER_IP:8080/v1/models` from another LAN device. Then run discovery in Setup AP to verify the route from the camera itself. Check the camera LAN IP and the actual server IP, including their subnets. If discovery fails, read the reported HTTP status or network error.
- **HTTP 200 / model missing**: the API is accessible, but the specified identifier is absent. Choose an installed model from the discovery list. Model status means listed, not that the backend is loaded or capable of the requested task.
- **401/403**: use the API key configured in LocalAI, or clear a stale saved key when authentication is disabled.
- **Camera works but voice does not**: verify the STT model for recording/transcription. For spoken answers, check **Spoken replies**, volume, the TTS model and supported voice. Vision and text output do not require TTS.
- **No Polish spoken answer**: use a TTS model with documented Polish support instead of the default Pocket TTS example.
- **No network route**: disable client isolation for the relevant private network, or place both devices on a LAN where local clients may communicate.
- **Slow response or read timeout**: the camera allows up to 60 seconds of HTTP read inactivity for inference; a cold model may take longer. Warm up each model with one request from LocalAI first, use a smaller quantized model or a supported GPU image and verify GPU access. Direct chat and vision requests use `max_tokens: 768` and per-request `metadata.enable_thinking: "false"` (supported by compatible LocalAI backends). A valid empty final answer with `finish_reason: length` or reasoning evidence is retried once with 1536 tokens; HTTP failures are not blindly retried and reasoning is not spoken. Text is displayed before the separate TTS call. On serial, `[latency] STT`, `[latency] assistant text` and `[latency] TTS` timings help isolate a slow stage. HTTP inference and TTS remain synchronous; speed depends on model, CPU/GPU, cold loading and shared server workload.
- **Context window too small in the LocalAI web chat**: disable unnecessary agent tools/MCP or select a suitable text chat model. The camera uses the simpler API, not the agent chat session.
- **Speech errors**: check the returned endpoint and status. If TTS fails, text output can still work. `alba` and `marius` are Pocket TTS voices, not additional models to install.
- **Setup AP still visible**: wait up to five minutes, swipe upward on the device, or restart the camera.

### Direct API checks (optional)

Use the same installed model IDs as the camera. Replace the example address with the actual LAN address; add an Authorization header only when LocalAI requires a key.

```bash
curl -i http://SERVER_IP:8080/v1/models
curl -i http://SERVER_IP:8080/readyz
curl http://SERVER_IP:8080/v1/chat/completions \
  -H 'Content-Type: application/json' \
  -d '{"model":"gemma-4-e2b-it-qat-q4_0","messages":[{"role":"user","content":"Say hello in one sentence."}],"max_tokens":768,"stream":false,"metadata":{"enable_thinking":"false"}}'
curl http://SERVER_IP:8080/v1/audio/speech \
  -H 'Content-Type: application/json' \
  -d '{"model":"pocket-tts","voice":"alba","input":"Hello from Local Vision.","response_format":"wav"}' \
  -o speech.wav
```

A successful chat reply confirms that the selected model accepts text inference. It does not confirm vision, STT or TTS support. Check `docker compose logs -f --tail=50` while pressing Check services or using the assistant; the direct API check sends `GET /v1/models`, not `/api/v1/health`.

Official documentation: [chat API](https://localai.io/docs/models/capabilities/text/), [vision](https://localai.io/docs/models/capabilities/vision/), [audio](https://localai.io/docs/models/capabilities/audio/), [agent chats](https://localai.io/docs/features/chats/).


## Diagnose speech output

1. Set the camera's language to English for Pocket TTS. Check the volume under **Controls**, then open **Settings > Assistant > Voice & behavior > Voice & profile**.
2. Tap **Test speaker (tone)**. It exercises local I2S playback and the amplifier without a network or TTS model. A success message only confirms that audio was sent to the speaker path. If inaudible, verify the physical speaker connection and read the serial log (`115200`, `[audio] output ... peak=...`).
3. Enable **Spoken replies**, select a profile and tap **Test selected voice**. A tone that works while the voice fails points to TTS, the returned WAV, or the selected voice. Read the error on screen and the LocalAI logs.
4. From the LocalAI host, test the same endpoint (PowerShell):

```powershell
$body = @{model='pocket-tts'; input='Hello. This is a voice test.'; voice='alba'; response_format='wav'} | ConvertTo-Json
Invoke-WebRequest -Uri 'http://localhost:8080/v1/audio/speech' -Method Post -ContentType 'application/json' -Body $body -OutFile 'test.wav'
```

If authentication is enabled, include `-Headers @{Authorization="Bearer $env:LOCALAI_API_KEY"}` with your own key in that environment variable. Play `test.wav` locally. Repeat with `voice='marius'` if needed. No separate TTS container is required. Run `docker compose logs --tail=100` from the directory of your existing LocalAI Compose stack.

The camera accepts bounded mono/stereo PCM16/24/32 and float32 WAV at 8-48 kHz, with compatible WAVE_FORMAT_EXTENSIBLE support. On HTTP 404 or 405 it tries LocalAI's legacy `/tts` route once. A successful model-list response alone does not establish that synthesis or playback works.

**Po polsku:** Najpierw przetestuj lokalny dźwięk (**Test speaker (tone)**), następnie syntezę mowy (**Test selected voice**). Jeśli oba profile milczą, sprawdź komunikat na ekranie, logi LocalAI oraz plik WAV zapisany powyższym poleceniem. Pocket TTS w tym przykładzie jest angielski; polski głos wymaga osobnego, zgodnego modelu TTS i właściwych identyfikatorów głosów. Ulubione modele czatu i obrazu dodasz w lokalnym portalu Setup AP. Po zapisaniu ustawień przełączasz je dotykiem na ekranie Models & setup, bez restartu i bez zmiany serwera.
