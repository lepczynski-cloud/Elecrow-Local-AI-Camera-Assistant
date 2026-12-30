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
- **Speech: ON/OFF**: toggles speech synthesis without disabling transcription. The choice is saved immediately and survives reboot and firmware update. Volume zero also skips TTS.
- **Stop / Ask again**: stops or resumes a listening session. Touching the screen or pressing BOOT interrupts active recording or playback; an in-flight HTTP request is not asynchronously cancellable.

The conversation screen displays the last answer throughout the next listening and transcription stages. A compact header status indicates **Listening | Mic on**, **Recording | Mic on**, thinking, speech playback or **Mic off**. The next answer replaces the old one only when ready; it appears before TTS generation. A vision request still opens the image confirmation screen as before.

After approximately 20 seconds without detected speech (after microphone preparation), or two consecutive unclear transcriptions, the microphone closes. English Vivi with conversation offers enabled can show up to two Yes/No invitations, each with a 15-second decision window after speech. No or Stop ends the session; after the final timeout the farewell plays if audio is enabled. No microphone capture happens on choice screens. The normal display standby timeout is independent. Tap **Ask again** to resume.

### Personality and local replies

Use **Settings > Assistant > Voice & behavior > Voice & profile** to choose Neutral or Playful in English. Polish always uses its single neutral speaker and neutral Polish replies; the stored English selection is restored when switching back to English. Vivi has original English cheeky comebacks and light flirtation without profanity; Neutral English sends ordinary questions to the LLM. Exact short English Playful and neutral Polish greetings, jokes and other phrases can bypass chat inference. The same saved profile voice can be configured through Setup AP. English defaults remain `eponine` (Playful) and `alba` (Neutral) in Pocket TTS. The optional English VoiceDesign model receives an original adult, alluring, lightly husky and teasing voice description. Edit **Playful English voice description (VoiceDesign)** in Setup AP to audition your own style; leave blank to restore the built-in description. The fixed Pocket TTS speaker cannot reliably reproduce that style. For Polish use the actual installed Gosia model ID (e.g. `piper-pl_PL-gosia-medium-crispasr` or the manual `piper-pl-gosia` alias) and `default` voice. **Auto remarks** enables an optional boot introduction and occasional English Vivi camera and settings reactions; it never opens the mic. A dark room can trigger the same local brightness heuristic as a covered lens. Reply pools rotate without repeats until exhausted; startup history persists for Vivi and Polish neutral greetings. See [LocalAI setup](LOCALAI_SETUP.md#english-and-polish).

Voice answers are intentionally short (one sentence by default). Say “Tell me more”, “The long version” or accept an offer of more detail to get a longer answer. One previous text exchange is held in RAM during an active direct-LocalAI voice session, so follow-up questions can refer to the prior answer; it is cleared when the session ends. No old images or audio are attached. In English Playful mode, occasional conversation starters invite a joke or another topic. Say “What should we talk about?” or “Surprise me” to use the local reply pools. Normal speech up to 480 UTF-8 bytes uses one WAV if it fits the unchanged 2 MiB limit. Longer answers use larger bounded audio chunks, which may still have pauses during synthesis. The mic stays closed during synthesis and playback; it resumes only after speech finishes successfully. During a voice response, **Interrupt** or BOOT stops playback, plays a short acknowledgment and starts listening; a second interruption of the acknowledgment ends the session. **Back** goes Home instead. **Stop** while listening closes the mic. If speech fails the text remains and **Ask again** is available. Voice-only barge-in (speaking over the device) is not supported. Synchronous HTTP calls can delay response to a touch. If Chat remains amber, **Network > Check services** probes the selected listed chat model after a failed inference and reports the result.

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

## Quick Touch and local interactions

**Voice > Play > Start game**, saying “Can you play a game with me?” or accepting a game invitation starts Quick Touch. Touch the green target before the deadline and never touch red. There are eight rounds. The next target timer starts after the spoken feedback ends. Back exits; choose **Rest** or **Again** at the end, even while the summary is speaking.

With Speech on, the first game automatically prepares missing English voice clips using the selected LocalAI voice. **Prepare voices** also fills the cache before play. The 28 clips (8 hits, 6 misses, 6 traps, 2 intros, 2 endings per score tier) are validated and saved to the existing storage partition, up to 2.875 MiB of WAV data per profile. Each group has an independent shuffled pool across games. The new cache version regenerates the earlier game clips once. No network request or tone is used during a round. A normal update without erase and a restart preserve cached clips. A changed voice configuration requires regenerating the affected profile; an unavailable filesystem uses bounded RAM instead. Cancel preparation by touching the screen; the next attempt resumes at missing clips. If synthesis or playback fails, the game returns to the menu with a diagnostic instead of playing a beep. Turn Speech off or set volume to zero to play silently. The microphone remains off throughout.

**Local commands:** say “Who are you?”, “What can you do?”, “Vivi, let's play a game”, “What time is it?”, “Pick a random number”, “Pick a number between 1 and 10”, “Add three to it”, “Subtract two from that number”, “Multiply it by two”, or “Divide it by two”. The game and current-time routes accept common wake-word, politeness and speech-to-text variations. Vivi uses its real local capabilities, with a saved integer result in RAM until reboot. The default random range is 1–100 inclusive; the bounded calculator supports signed integers up to ±1,000,000 and exact integer division. Follow-up phrases such as “and add three”, “take two away from it” and “double it” are deterministic. Ambiguous arithmetic is kept local and rejected instead of being guessed by the language model. For lights, say “Turn on the white light”, “Turn off the white light”, “Set RGB to purple”; for controls, “Set brightness to 60 percent”, “Set volume to 50 percent”, or “Go to sleep”. Other questions continue through the existing LocalAI chat path.

After Vivi finishes speaking, the microphone opens only after a short guard delay. A recent speaker echo or duplicated transcript is ignored, preventing local time, weather and other answers from repeatedly triggering themselves while the user is silent. Short intentional follow-ups such as “tell me more”, “go on” and “play again” remain valid.

Vivi can also display Yes/No cards after a few turns or when idle; these are actual touch actions, not text generated by the model. The clock, current weather and jokes use dedicated local functions. See [LocalAI setup](LOCALAI_SETUP.md) for time and weather settings.
