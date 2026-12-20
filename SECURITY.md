# Security policy

This 1.0.0 candidate is for controlled evaluation. No external security audit, production certification or support window has been established.

## Private reports

Use GitHub private vulnerability reporting on the official repository when enabled. If unavailable, request a private contact from the maintainer without disclosing details publicly. Include affected version, board, profile, expected behavior, observed impact and a minimal redacted reproduction. Never attach credentials, unredacted logs or firmware containing secrets to a public issue.

## Deployment boundaries

- Protect UART, boot straps and physical access. UART configuration and OTA control are local maintenance functions. Disable unused interfaces. Keep outputs disconnected during provisioning and test external default levels before attaching loads.
- Use TLS, unique device credentials and a fresh per-device proof of possession. Plain MQTT exposes login credentials. AES payload protection does not hide transport credentials. Keep local CoAP on an isolated network.
- NVS, the build tree and images can contain readable secrets. This configuration does not enable flash encryption, encrypted NVS, Secure Boot or hardware anti-rollback.
- HTTPS OTA verifies image integrity against a caller-supplied digest. Release signing, trusted version policy and rollback on boot failure are deployment prerequisites outside this implementation.
- Application code, callbacks, channel tables, storage keys and service registrations share one trust boundary. The runtime does not sandbox manufacturer code. Queue limits can drop notifications and network failures can lose telemetry.
- Do not use this sample for life safety, mains switching, medical or other safety-critical control. Validate failure behavior, recovery and update policy on the actual product.
