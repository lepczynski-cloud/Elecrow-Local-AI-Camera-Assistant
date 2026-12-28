# Browser installation and downloads

## Supported hardware

The public binary is compiled for the [CrowPanel Advance 7-inch ESP32-S3, 800 x 480](https://www.elecrow.com/crowpanel-advance-7-hmi-esp32-ai-display-800x480-ai-ips-touch-screen.html). The default profile uses 16 MB flash, PSRAM, the default GT911 address and the V1.2-compatible standard I2S microphone path.

Do not flash the [1024 x 600 ESP32-P4 panel](https://www.elecrow.com/crowpanel-advanced-7inch-esp32-p4-hmi-ai-display-1024x600-ips-touch-screen-with-wifi-6-compatible-with-arduino-lvgl-micropython.html) with this image.

## Flash in a browser

1. Open the project website in desktop Chrome or Edge over HTTPS.
2. Connect the S3 panel with a USB data cable.
3. If required, hold BOOT, tap RESET and release BOOT.
4. Choose **Factory installation** for a new board or recovery. It can overwrite NVS settings.
5. Choose **Update firmware** only for an existing compatible project layout. Do not select **Erase device** when preserving settings.
6. Select the serial port and follow the ESP Web Tools dialog.
7. Press RESET after flashing if needed.
8. Configure Wi-Fi, LocalAI and model IDs on the touchscreen.

The ESP Web Tools module is loaded only after the user enables the browser installer. Direct binary downloads do not need the module.

## Published artifacts

| File | Purpose |
|---|---|
| `local-desk-ai.factory.bin` | merged image written at `0x0`; can overwrite settings |
| `local-desk-ai.update.bin` | app image written at `0x10000`; compatible app0 layout required |
| `SHA256SUMS.txt` | integrity digests |
| `build-info.json` | version, target, offsets, sizes and digests |

Version 0.6.0 no longer publishes a Voice companion ZIP. Chat, STT and TTS are provided by the shared LocalAI Docker backend.

## Manual flashing

Factory image:

```powershell
python -m pip install esptool==4.11.0
python -m esptool --chip esp32s3 --port COM3 write_flash 0x0 local-desk-ai.factory.bin
```

Compatible app-only update:

```powershell
python -m esptool --chip esp32s3 --port COM3 write_flash 0x10000 local-desk-ai.update.bin
```

Verify a digest:

```powershell
Get-FileHash .\local-desk-ai.factory.bin -Algorithm SHA256
```

Checksums verify integrity, not an author signature.

## After installation

Start the official LocalAI Docker Compose stack and install the required models. Follow [LOCALAI_DOCKER_SETUP.md](LOCALAI_DOCKER_SETUP.md), then run **Settings > Health** on the panel.

For black-screen recovery, see [TROUBLESHOOTING_BLACK_SCREEN.md](TROUBLESHOOTING_BLACK_SCREEN.md). For alternate S3 touch or microphone targets, build locally with [UPLOAD_WITH_CLION.md](UPLOAD_WITH_CLION.md).
