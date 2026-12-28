# Optional Local Vision compatibility gateway

New installations should normally use **LocalAI direct**. This signed gateway interface is kept for users who already have a project-specific service or want to adapt another local stack.

No gateway implementation is included in this repository.

## Pairing

The temporary setup portal shows a device ID and a 64-character lowercase hexadecimal pairing secret. Store both in your gateway configuration.

Every request includes:

```text
X-Device-Id: <device ID>
X-Nonce: <32 lowercase hexadecimal characters>
X-Body-SHA256: <SHA-256 of the request body>
X-Signature: <HMAC-SHA256 signature>
X-Firmware-Version: <firmware version>
```

The request signature is the lowercase hexadecimal HMAC-SHA256 of:

```text
METHOD\nPATH\nDEVICE_ID\nNONCE\nBODY_SHA256
```

The HMAC key is the 32-byte value represented by the pairing secret.

Every successful response must contain:

```text
X-Response-Body-SHA256: <SHA-256 of the response body>
X-Response-Signature: <HMAC-SHA256 signature>
```

The response signature is calculated from:

```text
STATUS_CODE\nPATH\nDEVICE_ID\nREQUEST_NONCE\nRESPONSE_BODY_SHA256
```

## API routes

| Method and path | Purpose | Minimum response |
| --- | --- | --- |
| `GET /api/v1/health` | Service status | `{"status":"ok","ai_ready":true,"stt":false,"tts":false,"ai_model":"model-name"}` |
| `POST /api/v1/blobs/frame` | Upload an ERF1 RGB565 camera packet | `{"id":"safe-blob-id"}` |
| `POST /api/v1/assistant` | Ask a vision or text question | `{"text":"answer"}` |
| `POST /api/v1/blobs/image` | Optional JPEG upload compatibility | `{"id":"safe-blob-id"}` |
| `POST /api/v1/blobs/audio` | Upload WAV audio | `{"id":"safe-blob-id"}` |
| `POST /api/v1/transcribe` | Convert an uploaded recording to text | `{"transcript":"recognized text"}` |
| `POST /api/v1/speech` | Create spoken output | `{"audio_id":"safe-audio-id"}` |
| `GET /api/v1/blobs/audio-output/{id}` | Download signed WAV output | PCM WAV body |
| `GET /api/v1/time` | Signed Unix time for private TLS bootstrap | `{"unix":1760000000}` |

Blob IDs must contain 16 to 128 letters, digits, hyphens or underscores.

## Assistant request

`POST /api/v1/assistant` receives the fields required by the current request:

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

## ERF1 frame format

`POST /api/v1/blobs/frame` uses `application/x-elecrow-rgb565`.

| Offset | Value |
| --- | --- |
| `0..3` | ASCII `ERF1` |
| `4..5` | width, unsigned 16-bit big-endian |
| `6..7` | height, unsigned 16-bit big-endian |
| `8` | pixel format `1`, RGB565 big-endian |
| `9..11` | reserved, currently zero |

The remaining bytes contain `width * height * 2` RGB565 pixel data.

## Voice support

Voice routes are optional. The health response controls the user interface:

- `stt: true` enables recording and transcription
- `tts: true` enables spoken output and signed WAV download

A vision-only gateway can return both values as `false`.

## Transport

Plain HTTP is restricted by the firmware to a private IPv4 address. It authenticates and protects message integrity with HMAC, but it does not encrypt local traffic.

For an existing private HTTPS deployment, the portal supports a TLS server name, a private CA certificate and a separate signed time-bootstrap port.
