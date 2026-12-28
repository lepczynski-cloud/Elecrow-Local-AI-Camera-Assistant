# Device interface and gestures

The interface is designed around four main pages. The active page is highlighted in the navigation bar at the bottom of the display.

## Home

Home shows the configured device name and Wi-Fi, chat and speech-to-text indicators. All service indicators are available in Network + health.

Buttons:

- **Setup AP**: opens the temporary configuration network for five minutes.
- **Camera**: opens the live camera preview.
- **Voice**: opens the voice assistant page and checks the configured services.
- **Controls**: opens brightness, volume and light controls.
- **Settings**: opens assistant, behavior and network settings.

The setup AP is off during normal operation and does not open automatically on the first boot.

## Camera

The Camera page shows a live local preview.

- **Analyze**: freezes a frame and asks for confirmation before sending it to the configured local AI service.
- **Pause / Live**: pauses or resumes the preview.
- A confirmed frame can be used with a general question such as “What can you see?” or with a voice question about a specific object.

## Voice

The Voice page controls the spoken assistant.

- **Start conversation**: opens a conversation, displays a greeting and starts listening after optional spoken playback. No recording starts automatically at boot.
- **Camera included / Voice only**: decides whether every question includes a confirmed frame; explicit vision phrases can still open image confirmation.
- **Spoken replies: ON/OFF**: toggles speech synthesis without disabling transcription. The choice is saved immediately and survives reboot and firmware update. Volume zero also skips TTS.
- **Stop / Ask again**: stops or resumes a listening session. Touching the screen or pressing BOOT interrupts active recording or playback; an in-flight HTTP request is not asynchronously cancellable.

The conversation screen displays the last answer throughout the next listening and transcription stages. A compact header status indicates **Listening | Mic on**, **Recording | Mic on**, thinking, speech playback or **Mic off**. The next answer replaces the old one only when ready; it appears before TTS generation. A vision request still opens the image confirmation screen as before.

Continuous conversation stops after approximately 20 seconds without detected speech (after microphone preparation). Two consecutive empty/unclear transcriptions also end the session. The microphone closes before the idle farewell, the previous answer stays on screen, and no new capture is scheduled. If spoken replies are enabled and TTS is available, the assistant says it will be nearby. The normal display standby timeout is independent. Tap **Ask again** to resume.

### Personality and local replies

Use **Settings > Assistant > Voice & behavior > Voice & profile** to choose Neutral or Playful (default on fresh installs). Playful adds original, light computer-themed humor without explicit or offensive content. In Neutral mode greetings and acknowledgements are neutral, jokes remain harmless and teasing requests suggest Playful mode. Exact short English and Polish phrases for greetings, thanks, identity, mood, jokes, gentle roasts, compliments, playful banter and presence are recognized after STT directly by the ESP32; normal questions go to the LLM. No original Spirit voice, dialogue or source code is used. Direct LocalAI uses the active English profile voice: `eponine` (Playful / Vivi) or `alba` (Neutral) for Pocket TTS by default. Each English profile can select its own TTS model and voice, with a separate Polish model and speaker. The optional English VoiceDesign model uses original, warm and lightly flirtatious style instructions with natural comic timing. Pocket TTS has fixed voices; `azelma` and `cosette` are alternatives to `eponine`. Existing voice selections remain unchanged. Change these settings in Setup AP; the signed gateway uses its own voice. **Auto remarks** enables a short boot introduction and occasional Playful reactions to camera and settings events. It is independent of spoken replies and does not open the microphone. A very dark live preview may trigger one remark per dark episode, even in a dark room; no image is sent to AI for this reaction. Each reply category, language and profile rotates through its pool before repeating; startup introductions additionally remember their selection across reboots. See [LocalAI setup](LOCALAI_SETUP.md#english-and-polish).

## Controls

Controls has two subpages:

### Sound and screen

- Screen brightness
- Speaker volume
- Link to light controls

### Board lights

- White camera light
- RGB status light
- Link back to sound controls

Each value is saved when leaving the current mode or returning Home.

## Settings

### Assistant

- Conversation language
- Chat model: tap to cycle through saved chat IDs.
- **Models & setup**: tap Chat or Vision to cycle independently, refresh installed IDs, or open Setup AP to edit favorites. Up to eight IDs per role are saved, including the active one. If the last installed list is valid, unavailable saved IDs are skipped.
- **Voice & behavior**: continuous conversation, frame confirmation delay and standby timeout.
- **Voice & profile** (inside Voice & behavior): Spoken replies, profile/voice switching, **Test speaker (tone)** without the network, and **Test selected voice** using LocalAI. The last audio diagnostic remains visible on this page.

The temporary web portal includes **Detect LocalAI / load models** and separate chat, vision, STT, TTS, saved-model and two voice fields. The favorites fields accept comma-separated exact IDs or selection from discovery. The compatibility gateway retains the older model selector.

### Network and health

- Camera LAN address
- Configured LocalAI or compatibility gateway address
- **Check services**: Wi-Fi, API, Chat, Vision, STT and TTS are shown separately. For direct mode, model OK means the ID appears in the server model list or a recent inference succeeded; listing alone does not prove inference or modality. Amber CHECK identifies missing models or a failed inference, rather than declaring the entire API offline. Voice readiness is based on STT, independently of Chat. The latest status or specific error appears below the indicators.
- Setup AP shortcut

## Setup AP screen

The display shows:

- AP name
- AP password
- web login information
- portal address `192.168.4.1`
- reminder that an upward swipe closes the AP

The AP closes automatically after five minutes. It can also be closed immediately by swiping upward on the screen.

## Gestures

| Gesture | Result |
| --- | --- |
| Swipe from right to left | Open the next main page |
| Swipe from left to right | Open the previous main page |
| Swipe upward | Save local changes and return Home |
| Swipe upward while Setup AP is open | Close the AP and return Home |
| Tap a highlighted bottom icon | Open that main page directly |
| Tap the top-left back control | Return to the previous level |

Main page order:

```text
Camera -> Voice -> Controls -> Settings -> Camera
```

Gestures are recognized after the finger is released. This prevents a slight movement during a tap from activating a neighboring control.
