# Third-party notices

This repository uses or interoperates with the following projects. Their licenses apply to their own code and binaries.

## Firmware dependencies

- Arduino core for ESP32
- LovyanGFX
- ArduinoJson
- PlatformIO and the Espressif32 platform for development builds

Dependency versions are declared in `platformio.ini`.

## Browser installer

The website can load ESP Web Tools only after the user enables the browser installer. The reviewed version is pinned in `web/assets/site.js`.

## LocalAI

LocalAI is not bundled into the firmware or repository release. The helper scripts download the official LocalAI Docker Compose file from `localai.io`, and Docker pulls an official LocalAI container image selected by the user.

LocalAI, its backends and every downloaded model may use different licenses. Review the license and usage terms for each model before installation or redistribution.

## Docker

Docker Desktop, Docker Engine, container runtimes and GPU drivers are not distributed by this repository. Their licenses and platform requirements apply separately.
