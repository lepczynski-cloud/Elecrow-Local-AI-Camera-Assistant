# Architecture decision: one shared LocalAI API

## Status

Accepted for release 0.6.0.

## Context

The 0.5.x panel used two independent host services:

- Ollama for chat through Ollama-specific `/api/*` routes;
- a project-owned Python service for faster-whisper speech recognition and Piper speech synthesis.

The Elecrow Local AI Camera Assistant already uses OpenAI-compatible LocalAI routes. A future CrowPanel ESP32-P4 project is also planned. Maintaining a different backend and deployment method for each device would duplicate setup, updates, security work and troubleshooting.

## Decision

The panel firmware is a thin client of one LocalAI service. Docker Compose is the default deployment path, and the repository fetches the official LocalAI Compose file instead of carrying a modified copy.

The shared client contract is:

- `GET /v1/models`
- `POST /v1/chat/completions`
- `POST /v1/audio/transcriptions`
- `POST /v1/audio/speech`
- optional `Authorization: Bearer ...`

The panel, camera and future clients may use the same LocalAI instance while selecting different model identifiers. They do not need to use the same ESP32 family or peripherals.

## Why this is better than containerizing the old stack unchanged

Putting the old Ollama and Python services into separate containers would improve host isolation, but it would preserve two APIs, two health-check designs and project-owned speech-server code. Standardizing the clients on LocalAI removes that integration layer and makes the camera and panel use the same service contract.

Docker improves repeatability and cleanup, but it is not the reason that several devices can share the service. Sharing is possible because the backend exposes a network API and has enough CPU, RAM, VRAM and request capacity.

## Consequences

### Benefits

- one documented backend setup for multiple projects;
- no project-specific Python environment or downloaded speech-server bundle;
- independent model selection for chat, vision, STT and TTS;
- simpler firmware settings and diagnostics;
- easier migration of future clients to the same API contract;
- persistent LocalAI data managed by the official Compose configuration.

### Costs and limitations

- all clients compete for host CPU, memory and accelerator resources;
- a single host is a single point of failure;
- loading several models can increase first-request latency and memory use;
- a moving `latest` image is convenient for evaluation but is not reproducible;
- the current ESP32 client uses HTTP, so an API key authenticates requests but does not encrypt LAN traffic;
- LocalAI compatibility still depends on the selected model backend and response format, so each model must be tested with the device function that uses it.

## Deployment guidance

For a home lab or a small number of devices, start with one LocalAI instance and monitor latency, RAM and VRAM use. Pin a tested image tag or digest after validation. Keep the service on a trusted LAN or isolated VLAN, restrict its port with a firewall and avoid direct Internet exposure.

If vision, chat and speech workloads interfere with each other, split them into separate LocalAI instances or workers. Keep the same API contract so device firmware does not need another integration redesign.

## S3 and P4 repository strategy

This repository remains specific to the 800 x 480 CrowPanel Advance ESP32-S3. The 1024 x 600 ESP32-P4 product should use a separate firmware repository because its SoC, display, wireless architecture, board support and build chain differ.

The future P4 project should reuse the API contract and documentation concepts, not the S3 hardware implementation. Common client behavior can later be extracted into a small shared library only after both firmware targets prove that their request, authentication and response-handling needs are actually identical.

A separate backend template repository may eventually be useful when several device repositories require the same pinned LocalAI deployment. Until then, fetching the official Compose file avoids duplicating upstream configuration and keeps this repository focused on the panel firmware.
