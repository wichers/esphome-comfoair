# Tests

From the repository root, create a Python 3.12 virtual environment and use the
same ESPHome version as the native CI job. The native build requires a local
C++ toolchain with AddressSanitizer and UndefinedBehaviorSanitizer (e.g. clang
on macOS, g++ on Linux). The first build can download toolchains or packages.

```sh
python3.12 -m venv .venv
. .venv/bin/activate
python -m pip install -r requirements-dev.txt
sh tests/lab.sh              # Python suite, 5 YAML fixtures, and native fake-UART tests
sh tests/lab.sh config       # Python tests and 5 YAML fixtures only
sh tests/lab.sh native       # native fake-UART suite only
sh tests/lab.sh compile esp32-s3  # compile a firmware image, never upload
sh tests/lab.sh diagnose     # focused checks for status recovery and undefined bypass
sh tests/lab.sh ccease       # characterize the CC Ease reply and ACK path with fake UARTs
```

The compile targets are `esp32-s3` (default), `esp32`, `esp32-arduino`,
`esp8266`, and `minimal`. None of the commands connects to a device. Native
checks run with ASan and UBSan; leak detection is disabled like in CI.

The opt-in diagnostics exercise the production component using a fake UART:

- Drop the initial status reply, or establish a good baseline and then time out.
  Return valid temperature data to confirm reconnection. During the next 30
  poll slots, expect the component to request status again and accept a simulated
  size change **only after** receiving the fresh baseline.
- Start with a closed bypass, then return the documented undefined byte `0xFF`.
  The percentage and open/closed state should be unknown, not 255% and open.

The diagnostics print each outcome and exit nonzero if any case fails. They
are separate from `check`, not silent expected failures.

The `ccease` mode models a panel sending `0x35`, an intermediate unit ACK,
and then either reply code `0x36` (the proxy's current expectation) or `0x3C`
(the candidate in `registers.h`). It verifies that the reply reaches the panel,
that the panel's ACK goes back immediately for `0x36` or after a simulated
500 ms transaction timeout for `0x3C`, and that a subsequent fan-status read
is forwarded without an extra ACK or control write. It exits nonzero if those
observations change. The two empty synthetic replies isolate reply-code
matching; a third case checks exact forwarding of ten display-like bytes,
including an escaped `0x07`, in a synthetic `0x3C` frame. See the [hardware capture checklist](../doc/hardware.md#cc-ease-on-comfoair-350-lux-not-yet-verified)
for what would confirm the exchange on a real unit.

The Python tests invoke the real ESPHome CLI in temporary directories. They
cover issue #97 (no implicit size select), explicit name/ID-only selects,
code generation for all optional component entities, fan-number limits,
the units of the fan and bypass sensors without a device class, and rejection
of each invalid UART setting or missing pin.

`protocol.yaml` builds a native host executable using the actual component and
ESPHome classes, not a reimplementation of the parser. A fake UART captures TX
and supplies RX. Checks stay enabled with `NDEBUG`. It exits successfully only
after the checks run; it does not need or contact a ventilation unit.

Protocol coverage:

- Independently specified checksum and wire bytes, including escaped `0x07`.
- Valid/invalid checksums and raw/escaped checksum `0x07`.
- Incomplete frames, length mismatch, oversized payloads, and resynchronization.
- Maximum escaped payload/checksum (69 wire bytes in the 70-byte buffer).
- Repeated buffer wraps, index bounds, and guard bytes around the RX buffer.
- Incoming ACKs, ACK transmission for valid messages, and no ACK for invalid
  or incomplete messages or incoming ACKs.
- Every byte following an escaped prefix, including escaped STOP/START/ACK
  sequences, and every shorter-than-required payload length for each decoder.

Decoder fixtures exercise every response dispatch branch: version data, fans
(including zero-period RPM), valves, bypass control, both temperature formats,
ventilation levels/numbers, faults, status bits, hours, preheating and delays.
They check presence masks and unknown binary/text values as well as climate
fan commands for all five modes and the encoded target temperature. These
are synthetic fixtures from `registers.h`, not captured device traffic.

Fault fixtures decode A, E, EA and high-A bits (including A9, A15 and A0) with
and without the optional bytes. A valid frame with a short fault payload goes
through the receive loop and must not change any state. The tests also check
the two reset-button payloads and that `error_status` alone polls the faults.

Proxy tests use a second fake UART for the display. They cover forwarding of
display commands and unit replies, which side sends each ACK, poll slots that
advance or wait, recovery from a truncated unit frame after the timeout, and
the control-command queue: order, replacement, the size limit, the timeout,
the quiet window after a display frame, and priority over a display that polls
again at once after its ACK. The config tests reject a proxy
UART with wrong settings or the same UART as the unit.

Read requests retain ownership across intermediate ACKs until their matching
reply. Control tests cover a climate without optional temperature sensors,
fan edits before/after a complete baseline with only one number exposed,
device-confirmed unit size, communication timeout/recovery, and motor-current-only
polling. Invalid numeric commands are rejected before encoding.

The host harness targets ESPHome 2026.10.0's UART C++ API. Configuration and
firmware CI separately target 2026.8.1, 2026.10.0, and 2026.11.0, covering ESP32-S3/ESP-IDF,
ESP32/ESP-IDF, ESP32/Arduino, ESP8266, and an entity-minimal configuration.
All fixtures use local component sources, so CI tests the PR rather than master.
The build job fails on a deprecated `check_uart_settings` warning and retains
build logs. Version pins are deliberate: update them when testing new releases.

These are build and software tests, not a physical UART/timing or Home Assistant
integration test. They do not prove every decoded sensor value or climate control
command against real hardware. A passive OTA smoke test must use the actual
installation YAML and secrets, not these fixtures. Before uploading, verify the
board, flash/PSRAM settings, UART pins, live Wi-Fi SSID and target address;
record entity identities and sensor readings, then compare after reboot without
operating reset/installer controls.
