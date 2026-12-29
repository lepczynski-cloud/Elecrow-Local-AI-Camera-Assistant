# Third-party notices

Project firmware, website files and documentation are distributed under the MIT License in `LICENSE`.

The build references third-party projects including:

- Arduino-ESP32 and esp32-camera;
- PlatformIO;
- pioarduino platform-espressif32;
- LovyanGFX;
- Adafruit AW9523;
- ArduinoJson;
- esptool;
- ESP Web Tools.

Each project retains its own copyright and license terms. Review those terms before redistribution.

Elecrow names are used only to describe compatible hardware. This repository does not bundle vendor firmware, vendor UI assets, AI models, speech models, cloud credentials, private certificates or external AI and voice servers.

## Optional voice models (not bundled)

- [Pocket TTS](https://github.com/kyutai-labs/pocket-tts): review the upstream model and voice licenses. The `eponine` voice uses a speaker from the [VCTK corpus](https://datashare.ed.ac.uk/handle/10283/3443) (CC BY 4.0); credit the VCTK corpus authors (Junichi Yamagishi, Christophe Veaux and Kirsten MacDonald) when applicable. The `alba` voice is by Alba MacKenna, distributed via [Kyutai voices](https://huggingface.co/kyutai/tts-voices/tree/main/alba-mackenna) under CC BY 4.0. See the [license terms](https://creativecommons.org/licenses/by/4.0/).
- [Qwen3-TTS VoiceDesign](https://huggingface.co/Qwen/Qwen3-TTS-12Hz-1.7B-VoiceDesign): optional upstream Apache 2.0 model; the firmware supplies original style descriptions, not reference recordings.
- [Piper Gosia medium v1.0.0](https://huggingface.co/rhasspy/piper-voices/tree/v1.0.0/pl/pl_PL/gosia/medium): optional upstream Polish speaker; see its model card and the voice repository license. The voice's training data is listed as CC0.

No commercial gadget recording, cloned voice or third-party dialogue is distributed.

### Optional weather data

Current weather data: [Open-Meteo](https://open-meteo.com/), [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/), subject to [API terms](https://open-meteo.com/en/terms). The weather TLS trust anchors are public [ISRG root certificates](https://letsencrypt.org/certificates/).
