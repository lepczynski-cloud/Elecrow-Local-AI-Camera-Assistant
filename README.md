# Elecrow Local AI Camera Assistant

**Local Vision** is firmware for the Elecrow ESP32-S3 AI Camera Module. It provides a live camera preview, touch controls, optional voice interaction and a configurable connection to an existing local AI gateway.

Current release: **v0.7.0**

[Update the device](https://local-vision.lepczynski.it/) · [Issues](https://github.com/lepczynski-cloud/Elecrow-Local-AI-Camera-Assistant/issues) · [Blog](https://lepczynski.it/) · [YouTube](https://www.youtube.com/@WojciechLepczynski)

<p align="center">
  <img src="docs/images/device-camera-preview.webp" alt="Elecrow Local Vision showing a live camera preview" width="820">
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

## Repository scope

This repository is dedicated to the camera device:

- ESP32-S3 firmware
- touch interface and gestures
- temporary setup access point and web portal
- browser firmware update page
- build files required to generate current firmware images
- documentation for connecting an existing local gateway

The repository is limited to the device firmware, its browser update page and the interface documentation needed to connect an existing local service.

## Main features

- 240 x 284 live camera preview
- explicit confirmation before a captured frame is sent
- camera, microphone, brightness, speaker, white LED and RGB controls
- English and Polish assistant modes
- connection to an existing LAN gateway
- per-device ID and 256-bit pairing secret generated on the camera
- HMAC-SHA256 authenticated requests and responses
- optional local TLS with a private CA
- temporary setup AP that is normally disabled
- browser update that can preserve Wi-Fi, pairing and preferences
- swipe navigation and active bottom navigation indicator

## Supported hardware

The ready firmware image targets the **Elecrow ESP32-S3 AI Camera Module** used by this project:

- ESP32-S3 with PSRAM
- 16 MB flash
- 240 x 284 ST7789 display
- capacitive touch controller
- GC2145 camera
- microphone and speaker
- white sensor LED and RGB LED
- microSD slot

The supplied browser images are not intended for unrelated ESP32-S3 boards or different display and camera pinouts.

## Updating the device

The recommended path is the browser installer at [local-vision.lepczynski.it](https://local-vision.lepczynski.it/).

Requirements:

- desktop Chrome or Edge
- USB data cable
- Elecrow device in download mode

### Normal update that keeps configuration

1. Connect the device over USB.
2. Hold **BOOT**, press **RESET** once, then release **BOOT**.
3. Select **Update device** on the project page.
4. Keep **Erase device** disabled in the installer.
5. Restart the camera after flashing.

The update manifest writes the bootloader, partition table, boot application marker and application as separate flash parts. It does not write the NVS partition at `0x9000` unless the user explicitly selects a full erase. Wi-Fi, administrator password, pairing identity and local preferences therefore remain available after a normal update.

### Clean installation or intentional reset

Use **Clean installation** for a new board, a changed partition layout, damaged flash contents or a deliberate reset. The merged factory image clears the existing configuration. The setup process must then be completed again.

## Temporary setup access point

The setup AP is disabled during normal operation.

It starts in only two situations:

- automatically when the device has never been configured
- manually after selecting **Setup AP** on the Home screen or holding **BOOT** for five seconds

The AP closes automatically after five minutes. It also closes when settings are saved and the camera restarts.

### Default setup values

| Item | Default value |
|---|---|
| Setup network | `Local-Vision-XXXX` |
| Setup network password | `localvision` |
| Setup page | `http://192.168.4.1` |
| Administrator username | `admin` |
| Administrator password | `admin` |

The first successful login with `admin / admin` opens the password-change page. The new administrator password is required before device settings can be opened. There is no minimum-length or complexity policy. Use any non-empty password other than the documented default. Line breaks are rejected.

The Wi-Fi AP password must remain 8 to 63 characters because it protects a WPA2 access point.

### Configuration sequence

1. Open **Setup AP** on the Home screen.
2. Join `Local-Vision-XXXX` using `localvision`, unless the AP password was changed previously.
3. Open `http://192.168.4.1`.
4. Log in using `admin / admin` on a new or reset device.
5. Choose a new administrator password.
6. Enter the 2.4 GHz Wi-Fi SSID and password.
7. Enter the LAN IPv4 address and port of an existing Local Vision gateway.
8. Copy the generated device ID and pairing secret into that gateway.
9. Save. The camera restarts and the temporary AP is disabled.

A failed connection to the saved Wi-Fi does not leave an AP running in the background. The Home screen remains available so the user can explicitly open **Setup AP** again.

## Touch and gesture navigation

The primary section order is:

`Camera -> Voice -> Controls -> Settings -> Camera`

| Action | Result |
|---|---|
| Swipe from right to left | Open the next primary section |
| Swipe from left to right | Open the previous primary section |
| Swipe up | Save current control values and return Home |
| Tap and release | Execute one action at the release position |
| Tap a bottom icon | Open Camera, Voice, Controls or Settings directly |
| Hold BOOT for five seconds | Open the five-minute setup AP |

The active bottom icon is highlighted. Brightness, volume, white LED and RGB controls use separate touch areas and execute only after finger release to avoid triggering a neighboring control.

## Connecting an existing local gateway

The camera connects to an existing service through the small Local Vision API below. That service can use any compatible AI, speech or model runtime and must associate the device ID with the pairing secret shown in the setup portal.

A gateway can run on a workstation, NAS, home server or container host. Its implementation and model choices are intentionally outside this repository.

The camera does not connect directly to Ollama, Whisper, Piper or another model process. An existing gateway must expose the authenticated HTTP interface documented below and may then forward requests to whichever local AI and speech services you already use. A vision-only gateway needs only the health, frame-upload and assistant endpoints. Speech endpoints are optional.

### Existing AI and voice services

The model runtimes remain separate from this repository. Use services you already operate, or install them from their maintained upstream projects:

- [Ollama quickstart](https://docs.ollama.com/quickstart) for a local multimodal model runtime
- [whisper.cpp](https://github.com/ggml-org/whisper.cpp) for optional local speech recognition
- [Piper](https://github.com/OHF-Voice/piper1-gpl) for optional local speech output

Start those services according to their own documentation, then connect them through an existing gateway that implements the Local Vision API below. The camera must be configured with the gateway host address, not the direct Ollama, Whisper or Piper port. This keeps model-specific setup and updates outside the device repository.

### Basic connection steps

1. Give the gateway host a stable private LAN address.
2. Run the gateway on the port entered in the device portal.
3. Add the camera device ID and 64-character lowercase hexadecimal secret to the gateway configuration.
4. Implement request and response HMAC verification.
5. Expose the required camera endpoints and any optional voice endpoints.
6. Open **Settings -> Network + health -> Check services** on the device.

For plain HTTP, the gateway address must be a private IPv4 address. For private HTTPS, the portal also accepts a TLS server name, local CA certificate and a separate signed time-bootstrap port.

### Request authentication

Every request includes:

```text
X-Device-Id: <device ID>
X-Nonce: <32 lowercase hexadecimal characters>
X-Body-SHA256: <SHA-256 of the request body>
X-Signature: <HMAC-SHA256 signature>
X-Firmware-Version: <firmware version>
```

The request signature is the lowercase hexadecimal HMAC-SHA256 of this canonical string:

```text
METHOD\nPATH\nDEVICE_ID\nNONCE\nBODY_SHA256
```

The HMAC key is the 32-byte pairing secret represented by the 64 hexadecimal characters shown in the setup portal.

Every successful response must include:

```text
X-Response-Body-SHA256: <SHA-256 of the response body>
X-Response-Signature: <HMAC-SHA256 signature>
```

The response signature uses:

```text
STATUS_CODE\nPATH\nDEVICE_ID\nREQUEST_NONCE\nRESPONSE_BODY_SHA256
```

### Required and optional endpoints

| Method and path | Purpose | Minimum response |
|---|---|---|
| `GET /api/v1/health` | Service status | `{"status":"ok","ai_ready":true,"stt":false,"tts":false,"ai_model":"model-name"}` |
| `POST /api/v1/blobs/frame` | Upload an ERF1 RGB565 camera packet | `{"id":"safe-blob-id"}` |
| `POST /api/v1/assistant` | Ask a vision or text question | `{"text":"answer"}` |
| `POST /api/v1/blobs/image` | Optional JPEG upload compatibility | `{"id":"safe-blob-id"}` |
| `POST /api/v1/blobs/audio` | Upload WAV audio for speech recognition | `{"id":"safe-blob-id"}` |
| `POST /api/v1/transcribe` | Convert an uploaded recording to text | `{"transcript":"recognized text"}` |
| `POST /api/v1/speech` | Create spoken output | `{"audio_id":"safe-audio-id"}` |
| `GET /api/v1/blobs/audio-output/{id}` | Download signed WAV output | WAV body |
| `GET /api/v1/time` | Signed Unix time for private TLS bootstrap | `{"unix":1760000000}` |

Blob IDs must contain 16 to 128 letters, digits, hyphens or underscores.

### Assistant request body

`POST /api/v1/assistant` receives JSON with the fields needed by the current request:

```json
{
  "image_id": "optional-frame-id",
  "transcript": "optional-recognized-question",
  "prompt": "firmware-provided instruction",
  "model": "selected-model-name",
  "language": "en",
  "synthesize": true
}
```

A successful response may include:

```json
{
  "text": "Visible answer for the device screen",
  "transcript": "recognized question",
  "audio_id": "optional-output-audio-id",
  "request_id": "optional-request-id",
  "model": "model-name",
  "language": "en"
}
```

### ERF1 camera packet

`POST /api/v1/blobs/frame` uses content type `application/x-elecrow-rgb565`.

The first 12 bytes are:

| Offset | Value |
|---|---|
| `0..3` | ASCII `ERF1` |
| `4..5` | width, unsigned 16-bit big-endian |
| `6..7` | height, unsigned 16-bit big-endian |
| `8` | pixel format `1`, RGB565 big-endian |
| `9..11` | reserved, currently zero |

The remaining bytes contain `width * height * 2` RGB565 pixel data.

### Voice endpoints

Voice support is optional. The health endpoint controls what the camera enables:

- `stt: true` enables recording upload and transcription
- `tts: true` enables speech generation and signed WAV download

A gateway that implements only camera vision can return both values as `false`.

## Building the firmware from source

Requirements:

- Python 3.10 or newer
- PlatformIO
- Git

Create a virtual environment and install the pinned build tools:

```bash
python3 -m venv .venv
. .venv/bin/activate
python -m pip install -r tools/requirements-build.txt
```

Build the device firmware:

```bash
python -m platformio run -e elecrow_ai_camera
```

Upload over USB:

```bash
python -m platformio run -e elecrow_ai_camera -t upload
```

Generate the static website firmware files after a successful build:

```bash
python tools/export_web.py
```

Or run the complete website build entry point:

```bash
bash scripts/build_site.sh
```

The version is defined once in `VERSION` and generated into `include/generated_version.h` during the build. The number displayed on the camera, website manifest and downloaded firmware metadata therefore comes from the same source.

## Project layout

```text
include/          Firmware configuration and board definitions
src/              ESP32-S3 device firmware
scripts/          Version generation and website build entry point
tools/            Firmware export utility and pinned build requirements
web/              Static update page and device photographs
docs/images/      Photographs used in this README
```


## Privacy and security notes

- No home Wi-Fi password or private deployment secret is stored in this repository.
- Device ID and pairing secret are generated independently on each camera.
- Setup and device preferences are stored in NVS.
- Normal browser updates preserve NVS when erase is disabled.
- The setup AP is off during normal operation and closes after five minutes.
- The administrator password must be changed from the documented default before settings can be opened.
- HMAC protects authenticity and integrity, but plain HTTP does not encrypt LAN traffic.
- Private TLS can be enabled with a local CA when transport confidentiality is required.

See [SECURITY.md](SECURITY.md) for reporting and device-specific security details.

## More projects

- [CrowPanel Rotary Buddy](https://crowpanel-rotary-buddy.lepczynski.it/)
- [CrowPanel Pocket Arcade](https://pocket-arcade.lepczynski.it/)
- [Admin Toolkit](https://admintoolkit.lepczynski.it/)
- [ESP32 E-Paper Weather Station](https://github.com/lepczynski-cloud/esp32-e-paper-weather-station)
- [More projects on GitHub](https://github.com/lepczynski-cloud)
- [Blog](https://lepczynski.it/)
- [YouTube](https://www.youtube.com/@WojciechLepczynski)

## License

MIT. See [LICENSE](LICENSE).
