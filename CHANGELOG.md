# Changelog

## 0.9.6

- English-only firmware: remove the alternate language selector, model fields, prompts, phrase banks, translation, speech routing and local command vocabulary;
- default to the original Vivi (Playful) VoiceDesign voice on new installations, with Neutral Pocket TTS / alba available; preserve existing English voice settings and all English reply/game pools;
- migrate the retired language mode to Playful and remove obsolete NVS keys without clearing Wi-Fi, backend settings or game audio;
- retain the confirmed English conversation logic, local tools, hardware drivers, images and existing Cloudflare build/installer; simplify the website and current setup documentation. Older changelog entries describe historical releases, not supported language modes.

## 0.9.5

- isolate Polish chat selection from English; add an optional Polish-only chat model in Setup AP and check its actual health;
- add neutral feminine OmniVoice support (`omnivoice-cpp` / `omnivoice-cpp-hq`); keep configured Gosia and custom voices until the user chooses another model;
- simplify Polish prompts, correct spoken local Polish messages and remove basic markup from Polish TTS; retry valid empty Polish completions once;
- fix Polish feedback timing by measuring the start of capture instead of completion of STT; keep the whole last spoken text, require sustained voice activity for automatic follow-ups and stop the microphone immediately when suspected feedback, silence artifacts or repeated clock/weather requests are detected;
- preserve English prompts, voice settings, commands, game clips, hardware, dependencies, photos and Cloudflare-only installer.

## 0.9.4

- correct the official Polish Gosia model ID to `piper-pl_PL-gosia-medium-crispasr`; resolve older aliases against installed model IDs without altering English or custom saved settings;
- send `language: pl` for Polish TTS, refresh model discovery when needed, and report a missing Polish model or the real synthesis error;
- use dedicated Polish system prompts for chat, detail and vision; attempt one translation of clearly English prose using the configured chat model when necessary; keep the original visible on translation failure;
- normalize uppercase Polish letters for local spoken commands and clear conversation context when switching languages;
- retain the existing English voice, instructions, replies, game recordings, hardware, dependencies, photos and Cloudflare-only installer.

## 0.9.3

- recognize natural game and current-time requests locally even when speech-to-text adds a wake word, politeness, filler words or common wake-word errors; keep schedule and image-clock questions out of the local clock route;
- expand the deterministic remembered-number parser for common follow-ups, spoken-number ranges and STT variants, while rejecting ambiguous arithmetic instead of letting the language model invent a result;
- add a post-playback delay, speaker-echo matching and duplicate-transcript guard for continuous conversation so a local time or other spoken reply cannot repeatedly trigger itself in silence;
- preserve intentional short follow-ups such as “tell me more”, “go on” and “play again”, and retain the existing Vivi voice, game lines, hardware drivers, website and Cloudflare-only build flow.

## 0.9.2

- expand Quick Touch to 28 cached spoken lines per English profile (eight hits, six misses, six traps, two intros and two endings per score tier); independently shuffle each pool without repeats across consecutive games;
- use a bounded per-clip PCM cache budget, invalidate the old game recordings once, and retain offline playback, resumable preparation and silent mode; no beeps or network calls during rounds;
- ask whether to play again or rest after each game; accept the summary controls during spoken feedback;
- refine the original Playful VoiceDesign instructions for warmer, more expressive and teasing speech; add varied confirmation and invitation lines without changing saved voice overrides, neutral or Polish settings;
- preserve hardware, partition layout, photos and the Cloudflare-only installer.

## 0.9.1

- always use Vivi as the first-person local device identity, including neutral and Polish profiles, and answer identity and capability questions locally;
- expand explicit game-command recognition and launch Quick Touch directly on a spoken request or accepted invitation;
- automatically prepare ten validated speech clips when needed, persist them in the existing storage partition, reuse them offline, and remove game-tone fallbacks; oversized clips are compacted to bounded PCM WAVs, without changing ordinary playback;
- use hardware RNG for bounded random integers and remember the real result for basic integer arithmetic, independently of model chat history;
- simplify the website around real voice commands, retaining all original photos, project links, documentation and the existing Cloudflare build/installer.

## 0.9.0

- dedicated rotating jokes, real local clock and optional HTTPS Open-Meteo current weather with original playful comments;
- touch-confirmed conversation offers and bounded idle invitations, with microphone closed during choices;
- eight-round local Quick Touch reflex game with green targets, red traps, instant text/tones and optional six RAM-cached voice clips;
- retain short conversational responses, existing voice selection, larger WAV chunks, hardware drivers, images and Cloudflare-only installer.

## 0.8.9

- conversational voice answers default to one short natural sentence; explicit requests for detail or acceptance of a detail offer use a longer spoken answer;
- retain one bounded previous text exchange in RAM during a voice session in direct LocalAI mode; clear it when listening ends, never retain images or audio for history;
- add rotating conversation starters and occasional contextual invitations to hear a joke, choose a topic or expand an answer; never pretend to have live weather or time;
- synthesize normal replies in one WAV (up to 480 UTF-8 bytes), with larger sentence-aware chunks for long replies and a bounded smaller-chunk fallback on oversized audio; keep the existing audio memory limit;
- refine English Vivi VoiceDesign with a more alluring, smiling, lightly husky and expressive delivery; add an optional saved voice description to Setup AP; keep existing neutral, Polish, model and voice selections;
- document optional reusable original synthetic Voice Library profiles; preserve working audio and camera drivers, installer, photos, and the Cloudflare-only build.

## 0.8.8

- more expressive adult English Vivi voice instructions, retained selected English models and voices;
- use neutral Polish only; match known Gosia aliases to installed model IDs, retain custom IDs, expose actual TTS/backend errors;
- reduced stored reply text to English Vivi and neutral Polish: 275 lines in 33 independently rotating pools, plus essential fixed English prompts;
- speak long answers in UTF-8-safe chunks with a shorter first phrase and bounded retry for oversized WAVs; pause listening after TTS errors;
- interrupt active voice playback by touch/BOOT, acknowledge and reopen the microphone; Back still exits, no microphone during playback;
- explicitly probe a listed chat model after an inference failure on manual Network health check; retain real error and increase discovery cache to 60 seconds;
- preserved the working hardware drivers, model settings, dependencies, photos, website installer and existing build entrypoint.

## 0.8.7

- added two original bilingual alternatives to every existing reply pool and three variants for formerly fixed Neutral responses; 269 bilingual entries in 31 pools, including 12 Playful startup introductions;
- replaced modulo-based selection with independent randomized, non-repeating cycles for each event, profile and language; no immediate repeat even at a cycle boundary;
- persisted the startup rotation separately for each profile and language using one small NVS word after successful startup speech; other reply history stays in RAM;
- refined the optional English VoiceDesign instructions for a warm, velvety, lightly flirtatious, mischievous delivery with natural comic timing; documented Pocket TTS alternatives and preserved every existing voice/model selection;
- retained the working audio, camera, settings, dependencies, photos, website installer and Cloudflare-only build.

## 0.8.6

- introduced Vivi, an original Playful character with 190 bilingual short reply and UI-event variants, optional startup introduction, rate-limited settings and camera remarks, and a local dark-preview heuristic;
- default English voices are now `eponine` (Playful) and `alba` (Neutral); migrated old built-in presets without resetting custom model choices or NVS;
- added independent English profile model/voice settings and Polish TTS routing, with optional Piper Gosia setup and English VoiceDesign support;
- added a persistent Auto remarks switch, separate from spoken replies; retained speaker tests, saved model favorites and continuous conversation controls;
- preserved the working audio, camera, pins, partitions, dependencies, photos, other project links and Cloudflare-only installer build.

## 0.8.5

- added saved chat and vision model lists (up to eight IDs per role) in the existing Setup AP, with touchscreen cycling and installed-list refresh;
- added a dedicated Models screen and a Voice & profile screen, with persistent Playful and Neutral voice/personality profiles (superseded by the v0.8.6 presets);
- extended the original witty, cheeky replies and prompt, without copying third-party voices or recordings;
- removed stale model-discovery gating of TTS, added speech endpoint fallback for HTTP 404/405, and retained playback errors on the Voice & profile screen;
- accepted bounded PCM16/24/32 and float32 WAV files, including compatible extensible WAV, duplicated mono into both I2S output slots, and drained the speaker before muting;
- added a local offline speaker tone and a separate LocalAI voice test; retained V1.1 amplifier polarity and all microphone and camera pins;
- migrated saved settings without clearing NVS, preserved existing selected models and custom voices, and kept all website assets, partitions, dependencies and the Cloudflare build command unchanged.

## 0.8.4

- enabled spoken replies by default with a persistent touchscreen and Setup AP switch; volume zero skips TTS;
- kept the last answer visible through listening, transcription and text generation, with compact microphone and speech status instead of a full-screen listening view;
- stopped continuous capture after roughly 20 seconds without speech or two consecutive unclear transcriptions; optional spoken idle farewell, mic closed before playback;
- separated chat/vision text rendering from optional speech synthesis, reduced unnecessary service discovery and removed the repeated generic follow-up question;
- added per-request thinking override, 768-token chat/vision budget, one conditional 1536-token retry, bounded response size and better empty-answer diagnostics based on the working panel integration;
- separated chat/vision/TTS inference issues from API and STT readiness; retained independent model IDs and saved configurations;
- added original bilingual on-device quick replies, jokes, mild roasts and a persistent Friendly/Playful setting (Playful by default); retained the selected TTS voice and did not add third-party voice recordings;
- selected a dedicated Gemma chat example for new setups while preserving existing model settings; retained the separate Moondream vision default;
- right-aligned the short firmware version and prevented the title and Home animation from overlapping it;
- retained device photographs, other projects, existing hardware configuration, dependencies, NVS schema and partition layout, browser installer and Cloudflare-only build flow.

## 0.8.3

- redesigned the public website for clearer navigation, shorter reading paths and better separation between device, network and LocalAI responsibilities;
- added a concise architecture overview and simplified the LocalAI quick-start into three visible steps;
- moved long GPU image and troubleshooting notes into expandable sections without removing the detailed repository documentation;
- added a dedicated English and Polish guidance panel linking to the complete LocalAI setup notes;
- replaced the text-only project grid with photographs, screenshots, clearer descriptions and direct project/source links;
- retained CrowPanel Pocket Arcade and the ESP32 E-Paper Weather Station, and added links to the CrowPanel AI Assistant, ESP32 Admin Pocket Toolkit, ESP32 PC Control Deck and ASCII Camera Studio;
- improved mobile navigation, responsive card layouts, keyboard focus styling and reduced-motion behavior;
- kept firmware code, hardware pins, dependencies, partition layout, browser installer IDs and Cloudflare-only build flow unchanged.

## 0.8.2

- identified the exact supported hardware as the Elecrow AI Camera Development Board, SKU `SAD00006D`, using the V1.1 AW9523 reset and pin layout;
- added direct links to the Elecrow product page and hardware Wiki in the README and website;
- documented the difference between Elecrow's 320 x 240 marketing specification and the tested 240 x 284 firmware display mapping without changing the working geometry;
- added a prominent hardware compatibility section to the website and clarified unsupported boards;
- clarified that one LocalAI Docker instance can serve multiple compatible cameras, panels and clients while sharing host resources;
- expanded the English and Polish guidance, including the requirement for a Polish-capable TTS model for spoken Polish answers;
- documented the Cloudflare-only build settings and retained local PlatformIO builds;
- fixed horizontal overflow in the LocalAI section on narrow mobile screens;
- retained the safer browser update package containing boot components and the application while preserving NVS when erase is disabled;
- kept all device photographs, project links, existing compatibility-gateway support, hardware pins, dependencies and flash partition layout unchanged.

## 0.8.1

- Use `/v1/models` to check the direct API; do not require `/readyz` or a particular model to declare the server reachable.
- Separate chat, vision, STT and TTS model status and report real endpoint errors. Explain gateway HTTP 404 rather than silently switching a signed connection to unsigned HTTP.
- Discover installed models from Setup AP, with manual entry still available. Keep existing settings and migrate the old combined model to both roles.
- Use separate chat and image models, shorter generation limits, and more explicit voice-service errors.
- No changes to the flash partition layout, hardware pins or dependency versions.

## 0.8.0

- clarified the website hero so the project is immediately presented as a local AI camera with a built-in voice and vision assistant;
- reduced the oversized top heading and refocused the page on firmware updates, setup, LocalAI connection and the creator's other projects;
- added direct support for the official LocalAI API for general chat, image understanding, speech transcription and spoken responses;
- documented the official Docker Compose quick start and official CPU, NVIDIA, AMD, Intel and Vulkan container images without bundling server code;
- retained the signed compatibility gateway for existing installations and documented how another compatible LAN server can be used;
- added editable device name and setup AP SSID;
- kept `admin / admin` as a permitted default without password length or complexity enforcement;
- stopped the setup AP from opening automatically on first boot;
- added upward-swipe exit from the AP screen and retained the five-minute automatic AP timeout;
- documented Home, Camera, Voice, Controls, Settings and Setup AP pages together with all supported gestures;
- preserved NVS settings during normal firmware updates and kept clean installation as the explicit reset path.

## 0.7.3

- Fixed ESP32 compiler type deduction in LovyanGFX text centering by specifying `int32_t` explicitly for both `std::max` calls.
- Made text length comparisons explicitly use `size_t` in the voice command parser for portability across Arduino and desktop toolchains.
- Kept the same dependencies, hardware settings, partition layout, setup portal and update mechanism.

## 0.7.2

- changed PlatformIO library discovery from `deep+` to `deep`, avoiding the Arduino-ESP32 3.x `Network.h` dependency-resolution failure;
- removed stale project build output before each firmware build so a previous dependency graph cannot be reused;
- corrected the HTTP response timeout to a valid 16-bit value accepted by the ESP32 `HTTPClient` API;
- retained the same hardware configuration, touch mapping, AP behavior, partition layout and user settings format.

## 0.7.1

- Fixed version-header generation when PlatformIO executes the pre-build script through SCons without defining `__file__`.
- Retained direct Python execution for the website build. No firmware settings, hardware logic, dependency versions or partition layout changes.

## 0.7.0

### Repository and website

- narrowed the repository to the camera firmware, browser update page and connection documentation;
- kept external AI and optional voice services independent from the device package;
- refocused the static page on firmware updates, setup instructions, other projects, the blog and YouTube;
- kept a single device firmware build and a small website export step.

### Device setup

- added a visible **Setup AP** action to the Home screen;
- changed the setup AP to be off during normal operation;
- added automatic AP shutdown after five minutes;
- kept automatic AP startup only for an unconfigured device;
- documented the default AP password `localvision`;
- added administrator login with default credentials `admin / admin`;
- required a password change after the first default login;
- accepted any non-empty administrator password other than the documented default, without minimum-length or complexity rules;
- preserved the option to open setup by holding BOOT for five seconds.

### Firmware updates

- added a normal browser update manifest that writes boot components and the application separately without touching the NVS partition;
- retained an explicit installer erase choice for users who intentionally want a clean reset;
- kept a separate merged factory image for new devices and recovery;
- synchronized the camera and release version through the repository `VERSION` file.
- reserved `0xE000` to `0xFFFF` for OTA boot data so the browser update image does not overlap another data partition.
- generated browser-installable boot images with a DIO boot header, as required for a prebuilt image that cannot be patched during browser flashing.

### Touch and navigation

- aligned touch geometry with the 240 x 284 display;
- removed the obsolete vertical coordinate offset;
- dispatched taps after finger release;
- separated brightness, volume, white LED and RGB hit areas;
- added left and right swipes between Camera, Voice, Controls and Settings;
- added swipe up to save changes and return Home;
- highlighted the active bottom navigation icon.

## 0.5.0

Initial supplied PlatformIO version with camera preview, local assistant requests, voice flow, display controls and local gateway communication.
