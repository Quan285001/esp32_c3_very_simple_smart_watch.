# Security policy — personal ESP32-C3 smartwatch

Status: **LIGHTWEIGHT BASELINE DECIDED / IMPLEMENTATION FOLLOW-UP REQUIRED**

Scope: a privately used ESP32-C3 smartwatch and a possible second device for a family member. This is not a commercial product or a high-risk security appliance.

## 1. Project priority

The order of priorities is:

1. Reliable boot, display, storage and recovery.
2. Low RAM, Flash, CPU and power use on ESP32-C3.
3. Clear, maintainable code and a practical path for future features.
4. Basic protection against accidental or unwanted BLE control and malformed data.
5. Stronger device-hardening features only when a concrete need justifies their cost.

Do not add a security library, background task, protocol layer or cryptographic operation merely to make the design look more secure. Do not trade stability, recovery or measured performance for security features with little practical benefit.

## 2. Required lightweight safeguards

- Keep Bluetooth disabled after the boot flow completes. BLE is enabled only for an explicit feature/session that needs it, then disabled again when the session ends.
- Keep the BLE command surface small. Reject unknown commands, invalid state transitions, malformed lengths and out-of-range values.
- Do not treat a successful BLE connection as permission to perform every operation. Restrict transfer/control commands to the expected service and active session.
- Validate every WFS package before it can replace the active face. Keep writes in staging/inactive storage and preserve the current active face on failure.
- Retain bounded parsing, length checks, CRC and SHA-256 integrity checks already used by WFS1. These detect corruption and inconsistent content; they do not prove who created a package.
- Do not store passwords, private keys or other secrets unless a feature genuinely requires them. The active-face metadata record is not secret and does not need encryption solely for confidentiality.
- Fail safely: malformed or interrupted operations must return to a known state without leaving BLE enabled or damaging the active face.

## 3. BLE policy

The baseline is deliberately modest:

- BLE remains off by default and after boot.
- Transfer is user-initiated and session-scoped.
- Validate command type, state, sequence, length and payload before acting.
- Preserve duplicate/retry handling so retransmissions cannot write the same chunk twice or change an accepted command's meaning.
- If the selected BLE stack can provide pairing/bonding and link encryption with low implementation and memory cost, evaluate it during BLE integration. Do not introduce a heavyweight authentication framework or make pairing a blocker for the first stable personal build without a demonstrated need.
- If pairing is not enabled, document that a nearby BLE-capable person may be able to discover/connect during the short transfer window; session checks and BLE-off behavior reduce exposure but are not cryptographic authentication.

## 4. Explicitly deferred

Not part of the current baseline:

- Secure Boot V2 provisioning.
- Flash Encryption.
- NVS Encryption.
- eFuse key provisioning or irreversible security configuration.
- Permanent JTAG/debug lockdown.
- Signed WFS packages, certificate infrastructure or a key-management system.
- Complex multi-factor authentication, cloud identity or account infrastructure.

These can be reconsidered if the device becomes publicly distributed, stores valuable secrets, or faces a specific threat that justifies the added cost and recovery complexity. Do not burn eFuses or enable irreversible production security settings as part of routine development.

## 5. Implementation boundaries

- WFS validation and storage safety are part of normal correctness work, not a separate heavyweight security subsystem.
- BLE safeguards are implemented alongside the BLE transfer manager, not as a large standalone framework.
- No extra periodic security task is needed.
- Keep cryptographic work limited to integrity verification already required by the WFS package format unless a concrete feature requires more.
- Record RAM/Flash/build impact for any proposed security dependency or feature. Reject it if its cost is not justified.
- Security checks must have host tests for malformed input, invalid state, duplicate/replayed transfer chunks and failure cleanup where applicable.

## 6. Acceptance criteria

The lightweight policy is acceptable when:

- BLE is off after boot and returns off after a transfer session.
- Unexpected commands and invalid transfer states are rejected.
- Invalid or incomplete WFS packages never become active.
- A failed transfer/verification leaves the previously active face usable.
- No secrets are introduced without a documented need.
- Host tests and CI builds pass; actual BLE behavior, resource impact and recovery remain marked BLOCKED until tested on the physical board.

## 7. Current evidence boundary

This document records a project policy, not completed implementation. The existing WFS validators, package integrity checks, staging writer and active-face metadata codec provide useful foundations, but BLE session authorization, transfer integration, actual storage recovery and hardware resource measurements are not yet complete. No physical-board security or runtime claim is made.
