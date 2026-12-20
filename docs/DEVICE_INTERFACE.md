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

- **Start conversation**: records speech, transcribes it locally and asks the configured AI model.
- **Camera included / Voice only**: decides whether camera-related questions can include a confirmed frame.
- **Stop conversation**: stops continuous listening and returns to the page.

The assistant can answer general questions without a picture. When a question concerns the visible scene, it can use a confirmed camera frame.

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
- Models (Setup AP): opens the setup portal for chat, vision, STT and TTS model selection in direct mode
- Continuous conversation
- Automatic confirmation delay for a voice-requested frame
- Standby timeout

The temporary web portal includes **Detect LocalAI / load models** and separate chat, vision, STT, TTS and voice fields. The compatibility gateway retains the older model selector.

### Network and health

- Camera LAN address
- Configured LocalAI or compatibility gateway address
- **Check services**: Wi-Fi, API, Chat, Vision, STT and TTS are shown separately. For direct mode, model OK means the ID appears in the server model list; it does not prove inference or modality. The last HTTP status or specific connection error appears below the indicators.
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
