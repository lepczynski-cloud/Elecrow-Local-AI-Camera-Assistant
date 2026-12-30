# Elecrow Local AI Camera Assistant

**Vivi (Local Vision)** turns the Elecrow AI Camera Development Board (`SAD00006D`) into a very personal local desk assistant. Talk, play, give real voice commands or confirm a camera frame for AI analysis. Vivi is an ESP32 device with a voice and personality, not a person.

Current release: **v0.9.5**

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
- spoken answers enabled by default when a compatible TTS model is available, with a saved touchscreen mute toggle
- the previous answer remains visible while listening for a follow-up; the microphone closes after about 20 seconds without detected speech
- Neutral and Vivi (Playful) profiles, with original English Vivi replies, neutral Polish replies and optional boot, menu and camera remarks
- Saved chat and vision model favorites, selectable on the touchscreen
- Separate offline speaker-tone and LocalAI voice tests
- display text before synthesizing speech, with bounded LocalAI chat retries and separate chat, vision and voice status
- actual voice commands and touch controls for screen brightness, volume, white camera light, RGB light and standby
- English Quick Touch game with persistent local spoken feedback, and a local random-number and integer-maths tool
- English and Polish assistant modes
- direct connection to an official LocalAI container
- optional connection to another OpenAI-compatible local service
- optional compatibility with the earlier signed Local Vision gateway
- temporary configuration AP that is off during normal operation
- browser firmware update that preserves saved configuration

## Talk to Vivi

Try the following commands. The device handles supported actions directly instead of relying on the language model to guess or claim an action happened.

| Say | What happens |
| --- | --- |
| “Who are you?” / “What can you do?” | First-person introduction and real capabilities |
| “Let's play a game” / “Can you play a game with me?” | Starts Quick Touch, preparing missing game voices first if needed |
| “Pick a random number” | Picks an integer from 1 to 100 locally |
| “Pick a number between 1 and 10” | Picks within the inclusive requested range |
| “Add three to it” / “Multiply it by two” | Updates the actual saved result (whole-number arithmetic, ±1,000,000) |
| “Tell me a joke” | Selects a rotating local joke |
| “What time is it?” / “What's the weather?” | Reads real local time and optional configured current weather |
| “Turn on the white light” / “Set RGB to purple” | Changes the physical lights |
| “Set volume to 50 percent” / “Set brightness to 60 percent” | Changes actual settings |
| “What can you see?” | Opens frame confirmation before image analysis |

The numeric result stays in RAM until replaced or rebooted; it does not depend on the chat history. Supported operations include adding, subtracting, multiplying and exact integer division. Follow-up forms such as “and add three”, “take two away from it”, “double it” and common STT variants are handled locally. Ambiguous arithmetic is rejected instead of being sent to the language model with a possibly stale number. Complex expressions and arbitrary actions are not executed. Other questions use LocalAI. English and Polish support the local identity, number and supported command routes; game speech is English.

Game and clock commands tolerate a wake word, politeness and common speech-to-text variations. During continuous conversation, the firmware waits briefly after playback and blocks a recent speaker echo or duplicated transcript so a time, weather or game reply is not executed repeatedly when the user is silent.

### Quick Touch: spoken reactions on the device

Open **Voice > Play > Start game** or ask Vivi to play. When Speech is on, the first game automatically prepares 28 short English voice clips with the selected voice: eight hits, six misses, six traps, two introductions and two endings for each of three score tiers. Independent shuffled pools avoid repeats until exhausted, even across consecutive games. At the end Vivi asks whether to play again or rest. This one-time preparation may take a while, especially with VoiceDesign. **Prepare voices** can also fill the cache ahead of play. A canceled or failed preparation keeps valid clips and the next attempt fills the missing ones. The game starts only when the required audio is ready; there is no fallback to beeps. Turn Speech off if you want to play silently.

The clips are saved in the board's existing `storage` SPIFFS partition, with no change to the partition table, up to 2.875 MiB of WAV data per English profile (5.75 MiB for both). Version 0.9.2 regenerates the old clips once to apply the new lines and voice style; no flash erase is required. They survive reboot and a normal firmware update without flash erase. The game reads one clip at a time into PSRAM and makes no speech requests during rounds. Changing the selected game voice, model or voice description invalidates the corresponding cache. If storage cannot safely mount or write, a bounded RAM fallback works until restart; the camera never formats a nonblank unknown partition. Full flash erase removes the cache. Speech recognition and new free-form responses still require the local backend.

### Time, weather and invitations

Time uses the configured local server HTTP Date or optional NTP, with Poland CET/CEST by default. Weather is opt-in in Setup AP: enter a label, latitude and longitude for your location. Only current modeled conditions from [Open-Meteo](https://open-meteo.com/) are supported, not forecasts or arbitrary locations. Internet and a valid clock are required for verified HTTPS; otherwise Vivi reports the failure. No question, image or audio is sent to Open-Meteo. Its public free API is for non-commercial use; see its terms.

In English Playful mode, occasional Yes/No cards offer another topic, a joke or a game. The microphone stays closed during the choice. After silence Vivi offers at most two invitations (15 seconds each after the prompt); No or Stop ends the session. Disable conversation offers in Setup AP to skip them. Read the [device interface guide](docs/DEVICE_INTERFACE.md) for all commands and setup details.

## Supported hardware

This firmware is built for the following device:

**[Elecrow AI Camera Development Board Powered by ESP32 with 1.83-inch screen](https://www.elecrow.com/ai-camera-development-board-vision-sensor-board-powered-by-esp32.html)**

| Item | Supported target |
| --- | --- |
| Elecrow model / SKU | `SAD00006D` |
| Hardware revision | **V1.1** pin and reset layout used by this repository |
| Main chip | ESP32-S3R8, dual-core, up to 240 MHz |
| Memory | 8 MB PSRAM, 16 MB Flash |
| Camera | GC2145, 2 MP |
| Display | 1.83-inch capacitive touchscreen with the tested ST7789 mapping |
| Audio | Built-in MEMS microphone and 8 ohm / 1 W speaker |
| Other hardware used | White fill light, RGB LED, BOOT/AI button and USB-C |

The ready firmware is **not** intended for a generic ESP32-CAM, a CrowPanel display, another Elecrow camera board, or a board with different display, touch, camera, audio or AW9523 wiring.

The implementation in `include/board_pins.h` targets the Elecrow **V1.1** reset and IO-expander layout. Elecrow documents that V1.1 moved the LCD, camera and touch reset signals to the AW9523 expander. V1.0 has not been validated with this firmware.

Elecrow's current sales material describes the screen as 320 x 240, while this working firmware uses a 240 x 284 display and touch canvas. The tested firmware geometry is intentionally left unchanged. Do not alter the display constants only to match the marketing table without testing the physical board.

Hardware references:

- [Elecrow product page](https://www.elecrow.com/ai-camera-development-board-vision-sensor-board-powered-by-esp32.html)
- [Elecrow hardware Wiki](https://www.elecrow.com/wiki/AI-Camera-Development-Board-Vision-Sensor-Board-Powered-By-ESP32.html)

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
| Pocket TTS voices (English) | `eponine` (Playful), `alba` (Neutral) |
| Optional expressive English TTS | `qwen3-tts-cpp-1.7b-voicedesign` |
| Polish TTS (install separately) | `omnivoice-cpp` (try for natural speech), or `piper-pl_PL-gosia-medium-crispasr`, voice `default` |

These are examples from the LocalAI model gallery and documentation, not required downloads. Choose models appropriate for your host. Moondream is a small vision model, not an ideal general-purpose chat model. You can use one compatible multimodal model for both roles or choose different models. If upgrading from v0.8.0, your previous combined model is initially retained for both roles. Model names must exactly match the identifiers returned by `GET /v1/models`. `alba` and `eponine` are voice names, not separate models.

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
10. Select the chat, vision, STT and TTS models from the lists, or enter their exact IDs manually. Add favorite chat and vision IDs from the installed lists (up to eight per role, including the selected ID). Enter the model and voice for each English profile, and the separate Polish TTS model and voice. See [language and voice setup](docs/LOCALAI_SETUP.md#english-and-polish).
11. If the camera is not connected to its saved Wi-Fi yet, enter the model IDs manually, save, then reopen Setup AP to discover models. Optionally edit the device name, AP name and AP password.
12. Select **Save and restart**. On the camera, open **Settings > Network + health > Check services**. The API connection and the four model names are checked independently using `/v1/models`.

The camera and LocalAI host must be able to communicate on the LAN. Guest Wi-Fi and client-isolation modes can prevent device-to-device traffic.

### One backend, multiple devices

A single LocalAI instance can serve this camera, the CrowPanel assistant and other compatible clients. Devices do not need to be the same model. Each client only needs network access to the same API and the model identifiers it uses.

Models are installed once on the LocalAI host. Every device keeps its own server address, optional API key and selected model names. Concurrent vision, chat, STT and TTS requests still share the host CPU, RAM and GPU memory, so a small server may need requests to be staggered or heavier models to be split across separate LocalAI instances.

### English and Polish

The easiest complete voice setup is English because the documented Pocket TTS example loads an English model by default. Polish text answers and Polish speech recognition can be used with a suitable chat model and `whisper-1`. Spoken Polish answers require a LocalAI TTS model and voice that explicitly support Polish. TTS can also be disabled using **Voice > Spoken replies** while camera analysis, chat and transcription continue to work. See the [Polish configuration notes](docs/LOCALAI_SETUP.md#konfiguracja-po-polsku).

### Voice, personality and quick replies

Open **Voice > Start conversation**. Audio output is enabled by default; tap **Speech: ON/OFF** on the Voice screen to switch between voice and text-only answers. The same saved setting is available under **Settings > Assistant > Voice & behavior > Voice & profile** and in Setup AP. Volume zero also skips speech synthesis. The microphone is not started automatically at boot.

The answer appears as soon as LocalAI returns its final text, before TTS is requested. The optional **Playful English voice description (VoiceDesign)** in Setup AP lets you tune the acting and timbre of a supported model without reflashing; leave it blank for the original built-in Vivi design. In continuous mode, a small status line shows when the mic is on, recording, transcribing or preparing speech. After about 20 seconds without detected speech, the device closes the mic. English Vivi can offer two bounded touch-confirmed invitations before saying goodbye; other profiles end the session normally. The last answer stays on screen until the next answer or standby. Tap **Ask again** to start a new listening session. Normal voice answers are brief (ideally 8–18 words) and usually synthesized in one WAV, avoiding the pause between separate requests. Ask “Tell me more” or “the long version” for a longer answer. During an active direct-LocalAI voice session, one bounded previous text exchange is retained in RAM for follow-up questions; it is cleared when the session ends. Vivi occasionally invites a joke or a new topic, and “What should we talk about?” or “Surprise me” uses local reply pools. Long answers are spoken in larger UTF-8-safe chunks without truncating them; these may still pause while the next WAV is generated. In a voice session, tap **Interrupt** or press BOOT during playback to take the turn: Vivi briefly acknowledges you, then opens the mic. Back stops and returns Home; Stop during listening ends the session. If TTS fails, the answer stays visible and listening pauses until Ask again. The mic remains closed during playback; spoken barge-in is not implemented. HTTP requests are still synchronous, so a touch during synthesis may need to wait until the request finishes.

**Profile: Playful** (Vivi) is the default for new installations. It uses Pocket TTS `eponine` as a lightweight English voice, with cheeky double meanings, quick comebacks and light flirtation without profanity. **Neutral** uses the existing `alba` English voice and straightforward replies. For more expressive speech, install LocalAI's optional `qwen3-tts-cpp-1.7b-voicedesign` model and select it only for Playful in Setup AP. The camera supplies an original adult, silky, breathy, playfully seductive voice-style description with expressive pitch, pauses and comic timing, not a cloned reference voice. Pocket TTS uses fixed voices; try `azelma` or `cosette` as alternatives to `eponine`. Existing selections are not changed automatically. Voice quality and latency depend on the backend; audition using Test selected voice. See [voice setup and comparison](docs/LOCALAI_SETUP.md#more-expressive-vivi). English and Polish TTS are configured independently. For a more natural Polish voice, try `omnivoice-cpp` or `omnivoice-cpp-hq` with voice `default`. Optionally set a separate Polish chat model in Setup AP. Existing English profiles remain unchanged. As a lightweight fallback, use the installed `piper-pl_PL-gosia-medium-crispasr` ID (if available in your gallery) or the manually configured `piper-pl-gosia` alias as described in the [LocalAI setup guide](docs/LOCALAI_SETUP.md#konfiguracja-po-polsku). The firmware matches the three known Gosia IDs (including the old misspelling) against `/v1/models`. Polish always uses the neutral style and its configured speaker; English Pocket TTS is not used as a fallback. The old English presets migrate automatically; custom choices and the active personality are preserved. The compatibility gateway controls its own voice.

In **Settings > Assistant > Voice & behavior > Voice & profile**, switch **Auto remarks** on/off independently of spoken answers. When enabled (default), the direct LocalAI assistant says a short introduction after boot if its TTS is available. Vivi also makes occasional remarks when opening the camera, saving options or switching lights/models. Sustained very dark preview frames can trigger one playful comment per dark episode; darkness is only a local brightness heuristic, not proof of an obstructed lens. Automatic speech does not enable the microphone or send preview frames to LocalAI. Remarks are debounced and rate-limited (at least eight seconds apart), and can be skipped during busy operations or when TTS is unavailable. The UI remains serial while the speech request is in flight; for faster menu interaction disable Auto remarks, especially with larger TTS models.

The 33 reply pools contain 275 single-language lines: English Vivi and neutral Polish only, plus a few fixed functional English prompts. Each pool rotates in random order without repetition until exhausted; the next cycle also avoids repeating the last line. The 12 Vivi boot introductions and the 3 Polish neutral introductions retain their separate history across restarts in NVS; other pools retain history in RAM until reboot. Neutral English questions go to the LLM instead of a second stored reply bank.

Try `Hello`, `Tell me a joke`, `Roast me`, `How are you?`, `Flirt with me` or `You are cute` (Polish equivalents: `Cześć`, `Opowiedz mi żart`, `Dogryź mi`, `Jak się masz?`, `Jesteś urocza`). In English Playful or neutral Polish, these complete short phrases can select original replies directly on the ESP32 without a chat-model call. STT and optional TTS still use LocalAI. Explicit hardware commands and image questions retain their normal routing. No third-party voice recordings are bundled.

### Switch saved models without restarting

In the camera's temporary Setup AP web portal, use **Detect LocalAI / load models**, then add installed IDs to **Saved chat models** and **Saved vision models** (or enter comma-separated IDs manually). Save and restart once. Tap **Chat model** in Assistant or tap either role under **Models & setup** to cycle through saved IDs. A successful installed-model check lets the camera skip missing IDs; if the API is unavailable, the saved list remains usable. Use **Refresh installed list** after installing new models. The list does not guarantee that a model supports a given role.

### Diagnose missing sound

In **Settings > Assistant > Voice & behavior > Voice & profile**, first tap **Test speaker (tone)**. It plays a short generated WAV without LocalAI. Then enable Spoken replies, raise the speaker volume and tap **Test selected voice** to request a short spoken sentence from LocalAI. A successful software playback does not prove that the physical speaker produced sound. If the tone works but the voice fails, check the TTS model, selected voice and LocalAI logs. If neither is audible, check the physical speaker connection and the serial audio diagnostics. The detailed API test is in [docs/LOCALAI_SETUP.md](docs/LOCALAI_SETUP.md#diagnose-speech-output).

Fresh installations default to the documented Gemma chat example and Moondream vision example. Existing installations retain their saved model IDs. If your shared server already uses `gemma-4-e2b-it`, select that exact ID for Chat instead of the quantized example. Choose a compatible vision model separately.

If the display shows `Gateway HTTP 404`, select **LocalAI direct**, discover models, and save. A signed compatibility gateway is never silently switched to unsigned HTTP. HTTP 200 on `/v1/models` means the API responded; a missing model is reported separately. Listed models can still fail when loaded or called. If Chat is amber after an inference error, **Network > Check services** retries a one-word chat probe using the selected chat model and displays its actual result. The ordinary model discovery cache lasts 60 seconds; it does not send extra chat probes. Serial logs contain STT, chat and individual TTS timings. The detailed backend guide, including direct API tests, is in [docs/LOCALAI_SETUP.md](docs/LOCALAI_SETUP.md).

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

### Cloudflare Pages publishing

This repository does not use GitHub Actions. Cloudflare Pages is the only automatic build path.

Use these project settings:

```text
Build command:          bash scripts/build_site.sh
Build output directory: web
Root directory:         repository root
```

On every deployment, Cloudflare compiles the ESP32-S3 firmware, recreates `web/firmware/`, generates both browser manifests and publishes the updated static site. Local compilation remains available through the PlatformIO commands above.

The normal browser update publishes the bootloader, partition table, OTA boot data and application, but does not write the NVS partition at `0x9000`. Keeping **Erase device** disabled preserves settings. The clean-install manifest uses the merged factory image and is the intentional reset path.

## Project layout

```text
include/          Firmware configuration and board definitions
src/              ESP32-S3 camera firmware
scripts/          Version generation and build entry point
tools/            Firmware export utility and pinned build requirements
web/              Static update page, device photographs and project previews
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

The project page also links to other open-source hardware and local-first tools. The images below are real project photographs or application screenshots unless a preview is explicitly marked as illustrative.

<table>
  <tr>
    <td width="50%">
      <a href="https://crowpanel-rotary-buddy.lepczynski.it/"><img src="web/assets/projects/rotary-buddy.webp" alt="Real CrowPanel Rotary Buddy device on a desk"></a><br>
      <strong>CrowPanel Rotary Buddy</strong><br>
      A USB media controller that becomes an animated desk companion when the controls are idle.<br>
      <a href="https://crowpanel-rotary-buddy.lepczynski.it/">Project site</a> · <a href="https://github.com/lepczynski-cloud/CrowPanel-Rotary-Buddy">Source</a>
    </td>
    <td width="50%">
      <a href="https://pocket-arcade.lepczynski.it/"><img src="web/assets/projects/pocket-arcade.webp" alt="Illustrative preview of the six CrowPanel Pocket Arcade games"></a><br>
      <strong>CrowPanel Pocket Arcade</strong><br>
      Six original touchscreen games running directly on the 2.8-inch CrowPanel. The image is an illustrative project preview.<br>
      <a href="https://pocket-arcade.lepczynski.it/">Project site</a> · <a href="https://github.com/lepczynski-cloud/crowpanel-pocket-arcade">Source</a>
    </td>
  </tr>
  <tr>
    <td width="50%">
      <a href="https://admintoolkit.lepczynski.it/"><img src="web/assets/projects/admin-toolkit.webp" alt="Admin Toolkit browser dashboard"></a><br>
      <strong>Online Admin Toolkit</strong><br>
      Browser tools for CIDR, chmod, cron, time zones and everyday administration, with calculations performed locally.<br>
      <a href="https://admintoolkit.lepczynski.it/">Open tools</a> · <a href="https://github.com/lepczynski-cloud/admin-toolkit">Source</a>
    </td>
    <td width="50%">
      <a href="https://asciicamera.lepczynski.it/"><img src="web/assets/projects/ascii-camera-studio.webp" alt="ASCII Camera Studio application preview"></a><br>
      <strong>ASCII Camera Studio</strong><br>
      Convert camera input, images and videos into customizable ASCII art without uploading source files.<br>
      <a href="https://asciicamera.lepczynski.it/">Open studio</a> · <a href="https://github.com/lepczynski-cloud/ascii-camera-studio">Source</a>
    </td>
  </tr>
</table>

More from the same workbench:

- [CrowPanel AI Assistant](https://github.com/lepczynski-cloud/crowpanel_AI_assistant) - LocalAI-powered assistant for the 7-inch ESP32-S3 panel.
- [ESP32 Admin Pocket Toolkit](https://esp32-admin-toolkit.lepczynski.it/) - Eight offline networking, Linux and infrastructure tools on a small touchscreen.
- [ESP32 PC Control Deck](https://github.com/lepczynski-cloud/ESP32-PC-Control-Deck) - PC telemetry and configurable actions over one USB connection.
- [ESP32 E-Paper Weather Station](https://github.com/lepczynski-cloud/esp32-e-paper-weather-station) - Weather information with local greenhouse sensor nodes and an e-paper display.

## License

MIT. See [LICENSE](LICENSE).
