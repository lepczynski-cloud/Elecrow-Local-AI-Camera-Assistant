# Migration from 0.5.x to 0.6.0

Version 0.6.0 changes the backend contract. Read this before updating an existing panel.

## What changed

Old design:

```text
Panel -> Ollama :11434
Panel -> custom Python voice server :8080
```

New design:

```text
Panel -> LocalAI :8080
          /v1/models
          /v1/chat/completions
          /v1/audio/transcriptions
          /v1/audio/speech
```

The old `server/` folder, Windows launchers, faster-whisper environment and Piper downloads are removed.

## Settings retained by an app-only update

- Wi-Fi SSID
- Wi-Fi password
- server host
- reply language
- spoken-reply toggle

## New settings

- LocalAI port, default `8080`
- optional LocalAI API key
- chat model, default `gemma-4-e2b-it-qat-q4_0`
- STT model, default `whisper-1`
- TTS model, default `pocket-tts`
- TTS voice, default `alba`

The old Ollama model is not copied into the new chat-model field. Ollama tags and LocalAI model IDs are not guaranteed to match.

## Recommended migration

1. Start the official LocalAI Docker Compose stack.
2. Install the required models.
3. Verify `http://SERVER_IP:8080/v1/models` from another LAN device.
4. Flash the 0.6.0 app update without erasing NVS.
5. Open **Settings > Server** and enter the LocalAI address, port and optional key.
6. Open **Settings > Models** and enter exact model IDs.
7. Open **Settings > Voice** and review the TTS voice and language.
8. Run **Health**.
9. Test Type, Voice and optional TTS separately.

## Factory image warning

A factory installation can overwrite the settings partition. Use the update image for an existing compatible installation when you want to retain NVS data. Keep a record of the Wi-Fi and LocalAI values before any factory recovery.

## Old backend cleanup

After the panel and camera work through LocalAI, remove the old voice-server virtual environment and startup shortcuts from the host. Uninstall Ollama only when no other application still uses it.
