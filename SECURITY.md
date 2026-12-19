# Security policy

## Device security model

The firmware is designed for a private LAN and an explicitly configured local gateway.

Implemented controls include:

- private and link-local IPv4 validation for the gateway;
- a unique device ID and 256-bit pairing secret generated on each camera;
- HMAC-SHA256 request and response authentication;
- body hashes and per-request nonces;
- no HTTP redirect following;
- bounded JSON, camera frame and audio sizes;
- bounded and character-validated model identifiers;
- deterministic local hardware commands only;
- optional private TLS with hostname verification and a local CA;
- a setup AP that is disabled during normal use and closes after five minutes;
- administrator authentication for the setup portal;
- mandatory replacement of the documented default administrator password before settings are opened.

## Important limitations

1. Secure Boot and Flash Encryption are not enabled. Physical access may expose Wi-Fi credentials, pairing material and other data stored in flash.
2. HMAC protects authenticity and integrity, but plain HTTP does not encrypt camera or audio traffic from other systems on the same LAN.
3. The external AI or voice service has its own security, logging and network behavior. It is not managed by this repository.
4. A guest Wi-Fi or isolated IoT network may prevent the camera from reaching a gateway even when both devices have internet access.
5. Denial of service, radio interference, power loss and physical tampering remain outside the firmware threat model.

## Recommended operation

- change the default `admin` password during first setup;
- change the AP password if the device will be configured in an untrusted location;
- keep the setup AP closed when it is not needed;
- use a trusted LAN or deliberately configured IoT VLAN;
- use private TLS when LAN traffic confidentiality is required;
- rotate the gateway pairing secret by performing an intentional configuration reset after device loss;
- do not publish flash backups, serial logs containing credentials, private CA material or setup screenshots containing pairing values.

## Reporting a vulnerability

Open a sanitized issue without real passwords, pairing secrets, certificates, camera frames or recordings. For sensitive reports, contact the repository owner privately through the channels listed on the project profile.
