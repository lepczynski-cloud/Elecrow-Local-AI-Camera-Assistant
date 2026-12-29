# Security policy

## Intended deployment

The firmware is intended for a trusted private LAN. The camera, microphone and AI backend should not be exposed directly to the public internet.

The device supports two backend modes:

1. **LocalAI direct**, using an optional Bearer API key over the local network.
2. **Existing Local Vision compatibility gateway**, using per-device HMAC-SHA256 request and response authentication and optional private TLS.

## Implemented controls

- only private and link-local IPv4 backend addresses are accepted;
- the temporary setup AP is off during normal operation and does not start automatically on first boot;
- the setup AP closes after five minutes and can be closed immediately with an upward swipe;
- AP SSID, AP password, device name and administrator password can be changed;
- setup pages require administrator authentication;
- LocalAI requests can include an API key in the `Authorization: Bearer` header;
- compatibility-gateway requests use a unique device ID, a generated 256-bit pairing secret, HMAC-SHA256, body hashes and nonces;
- HTTP redirects are not followed;
- model identifiers, JSON bodies, image buffers and audio buffers are bounded;
- camera frames are sent for analysis only after a user action confirms the frame;
- local hardware commands are parsed through a limited deterministic command set;
- optional private TLS with hostname verification and a local CA remains available in compatibility-gateway mode;
- ordinary firmware updates do not overwrite the NVS partition containing configuration.

## Default credentials

The documented defaults are:

```text
Setup AP password: localvision
Portal username:   admin
Portal password:   admin
```

The firmware allows the administrator password to remain `admin` and does not impose length or complexity rules. This keeps first setup simple, but the default password is publicly documented. Change the administrator and AP passwords when untrusted people may be within Wi-Fi range or have access to the device.

## Important limitations

1. Secure Boot and Flash Encryption are not enabled. Physical access may expose Wi-Fi credentials, API keys, pairing material and other data stored in flash.
2. Direct LocalAI mode currently uses HTTP on the private LAN. A Bearer key authenticates requests but does not encrypt camera frames, audio or answers in transit.
3. HMAC in compatibility-gateway mode protects authenticity and integrity, but plain HTTP still does not provide confidentiality.
4. The external AI service has its own security, model licenses, logs, retention behavior and update process. It is not managed by this repository.
5. The setup portal is intended for short local sessions, not hostile networks. A person with physical access can start the AP with the device controls.
6. Guest networks and isolated IoT networks can prevent communication between the camera and a local backend.
7. Denial of service, radio interference, malicious models, power loss and physical tampering remain outside the firmware threat model.

## Recommended operation

- keep the setup AP closed except during configuration;
- use a dedicated private LAN or deliberately configured IoT VLAN that permits only the required camera-to-backend traffic;
- change the default AP and administrator passwords when the environment is not trusted;
- configure a LocalAI API key and do not forward LocalAI port `8080` from the internet;
- use the signed compatibility gateway with private TLS when LAN confidentiality is required;
- review model licenses and use only model/container sources you trust;
- do not publish flash backups, serial logs containing credentials, API keys, pairing secrets, private CA material, camera frames or recordings;
- use a clean installation only when intentionally clearing saved settings. Normal application updates should leave **Erase device** disabled.

## Reporting a vulnerability

Open a sanitized issue without real passwords, API keys, pairing secrets, certificates, camera frames or recordings. For sensitive reports, contact the repository owner privately through the channels listed on the project profile.

### Optional live services

Weather is off by default. When enabled, configured coordinates are sent to Open-Meteo using verified HTTPS; no microphone, image, question or LocalAI key is included. Optional NTP contacts only the configured time host. HTTP Date from the configured LAN backend is trusted for clock synchronization; keep that server clock accurate. Game clips are temporary RAM data.
