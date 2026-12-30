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

The normal native run also checks a captured CA350 Lux display payload
and a synthetic minute change, a blinking colon, unknown and blank segments,
invalid lengths and checksum, wrong UART direction, and unchanged forwarding.
The separately reported ComfoAir 200 D R VV payloads from thk29 (#113) cover
clock rollover, independent fan arrows, modes, filter, Celsius, blinking bypass
and the boost `t`. A Fahrenheit counterpart and interrupted ACK frames are
explicitly synthetic. Direct and proxy tests check exact raw/decoded text,
unchanged frame forwarding and ACKs; interrupted frames are rejected and a
subsequent valid frame recovers. No change to parser/ACK policy without full
wire captures.
Both optional entities are checked through generated ESPHome registration;
config tests keep the minimal and single-sensor cases separate. Multiple frames
in one loop produce the latest display state, not a frame-by-frame recording.
The synchronous `on_value` callback test waits for a complete panel ACK,
including a split ACK that crosses the quiet-window timeout. Even a slow
650 ms automation from either sensor cannot send a control ahead of the ACK.

## What runs and what it proves

| Tests | Contract |
| --- | --- |
| `test_config.py` | Real ESPHome validation for all public YAML entities, omitted and explicit size selects, named and internal climates, metadata and fan limits, and valid/invalid primary and proxy UART settings. The public entity list is an independent fixture; registration itself is checked in the native executable. |
| `test_examples.py` | Shipped examples validate against this checkout with deterministic dummy credentials. The optional proxy instructions are actually enabled and verified separately. |
| `test_release.py` | Release tag selection, CLI rejection of invalid versions, and errors when any versioned artifact drifts, without writing tags or contacting GitHub. |
| `protocol_frames.h` | Independent wire/checksum fixtures; all 256 byte pairs after an escape; raw/escaped checksums; bounds, malformed frames, resynchronization, and ACK behavior. Guard bytes and sanitizers protect the parser exercises. |
| `protocol_decoders.h` | Every decoded reply type, every shorter-than-required payload length, representative units/flags, option and presence masks, fault formats, and undefined bypass recovery. |
| `protocol_proxy.h` | Who sends and receives each ACK, exact partial-frame and quiet-window cutoffs, queue ordering/limits/expiry, and ownership through intermediate ACKs and immediate panel polling. |
| `protocol_controls.h` | Current/target temperature and fan modes, readback-confirmed size and calibration, invalid inputs, loss/recovery of telemetry, and preservation of confirmed or pending calibration across concurrent writes. |
| `protocol_efficiencies.h` | Experimental temperature ratios: independent observations/expiry, presence, operating-state and range checks, clock wrap, unchanged poll schedule, callback/ACK ordering and bounded one-time buffered-read grace after slow callbacks. These remain fake-UART tests, not physical thermal or UART buffer validation. |

`protocol.yaml` runs the real component and ESPHome entities with fake UARTs.
The host-only build redirects ESPHome's POSIX clock call to a deterministic
clock. Each named native test starts with fresh state, and timing cases advance
that clock to a boundary rather than sleep or modify production timestamps.
Wire fixtures are synthetic and use an independent test encoder; literal byte
sequences anchor it to known examples. Failed native assertions show the case
name, file, line, and condition, even with `NDEBUG`.

The host harness runs against the ESPHome version pinned in `requirements-dev.txt`
(2026.12.1). Configuration and firmware CI cover 2026.10.0, 2026.11.0, and
2026.12.1 on ESP32-S3/ESP-IDF,
ESP32/ESP-IDF, ESP32/Arduino, ESP8266, and an entity-minimal configuration.
All fixtures use local component sources, so CI tests the PR rather than master.
The build job fails on a deprecated `check_uart_settings` warning and retains
build logs. Version pins are deliberate: update them when testing new releases.

### CA200 proxy candidate evidence

`panel_ack_captures.h` contains all 85 literal, source-marked `0x37` captures
from thk29's PR #123 follow-up, including relative byte starts and source
file SHA256. `protocol_panel_ack.h` drives the actual component proxy loop
and checks exact ACK-before-frame TX, captured checksums, incomplete and
malformed recovery, escaped ordinary data, and busy-owner/queued-control
ordering. The preceding unit display and chronology of the full owner
exchanges are synthetic; the captures are panel-side only. This is not a
physical bus timing or control test. See [hardware evidence](../doc/hardware.md#nested-panel-acks-separate-candidate-not-physically-verified).

`protocol_deferred_poll.h` adds separate synthetic scheduling regression
coverage: 750 completed panel exchanges over 60 seconds with 30 due ticks
aligned in either busy-owner or ACK-quiet phases. The preceding driver
skipped every own poll in those phase-locked simulations; the deferred
candidate consumes every due slot with no new polling cadence or TX between
buffered/partial frames. Coalescing, queued controls, nested-frame composition
and lost-reply/ACK recovery are tested independently. The simulation's elapsed
times are chosen for the test, not captured paired UART timing.

These are build and software tests, not a physical UART/timing or Home Assistant
integration test. They do not prove every decoded sensor value or climate control
command against real hardware. A passive OTA smoke test must use the actual
installation YAML and secrets, not these fixtures. Before uploading, verify the
board, flash/PSRAM settings, UART pins, live Wi-Fi SSID and target address;
record entity identities and sensor readings, then compare after reboot without
operating reset/installer controls.
