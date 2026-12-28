# Security

## Supported version

Security fixes are applied to the latest repository version.

## Network model

The firmware is designed for a trusted private LAN. It connects to LocalAI over plain HTTP and can add an optional Bearer API key.

- Do not expose LocalAI directly to the Internet.
- Restrict the LocalAI port with a host firewall.
- Prefer a dedicated trusted VLAN or subnet for local devices.
- Treat a guest Wi-Fi network as untrusted unless its routing and client isolation are explicitly controlled.
- An API key provides access control but does not encrypt HTTP traffic.

## Stored credentials

Wi-Fi credentials and the optional LocalAI API key are stored in ESP32 NVS and masked in the touchscreen interface. This project does not add hardware-backed encryption for those values. Physical access to the device or a full flash dump should be treated as sensitive.

`include/secrets.h`, `.env` files, private keys, firmware binaries and local runtime data are ignored by Git. Do not commit generated files containing credentials.

## Reporting

Report a suspected vulnerability privately to the repository owner before publishing exploit details. Include the firmware version, hardware revision, reproduction steps and expected impact.
