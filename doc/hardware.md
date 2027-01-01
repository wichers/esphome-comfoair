# Hardware evidence

## Zehnder ComfoAir 350 — 30 October 2026

User-provided logs from an ESP32-S3 running ESPHome 2026.10.1 and component
commit `c41b4673466a1c2abe1a00157f278d8edf2e90ca` cover approximately 81 seconds,
14:31:13–14:32:34 local time. The user identified the unit as a ComfoAir 350;
its own firmware version is unknown. The model was reported at the time;
see the later owner correction in the [WHR 930 observation](#whr-930-direct-uart--28-december-2026).
Initial 0.00 version messages were printed
before version requests and are not firmware identification.

Observed:

- Serial communication remained online after the first valid response.
- Once regular polling started, response age stayed approximately 0–1.5 seconds.
- All ten regular poll types returned data; no serial/parser timeout or error
  messages appeared in the supplied interval.
- Intake/exhaust fans reported 15% and approximately 615–622 RPM.
- Outside/supply/return/exhaust temperatures reported 16/18/20.5/17.5°C.
- Fault status was None and filter status was Ok.
- Device-reported fan calibration was 15/30/50/95% on both sides.
- A level-1 (Absent) command appeared at startup. The user confirmed that Home
  Assistant automation intentionally requested it and that this behavior is
  correct. This was not a wholly passive test.

The log exposed a decoder issue: enthalpy presence was OFF while its temperature
was published as -20°C. The follow-up fix gates the reading on confirmed sensor
presence and is covered by native regression tests. This first capture predates
that fix; the follow-up test below verifies its behavior on the same installation.

Not established by this test: a full 90-second capture, device firmware identity,
serial-disconnect recovery, installer/reset operations, long-term stability, or
wall-controller proxy operation. Do not use this evidence to claim those checks
were completed.

## Follow-up: enthalpy fix — 30 October 2026

The user installed the test YAML pinned to merged commit
`a1ba20362b8fe3a79d9575feff186d0318ce0eae`. Logs from the same installation,
ESP32-S3/ESP-IDF and ESPHome 2026.10.1 cover approximately 73 seconds,
14:47:58–14:49:11 local time, including two complete regular poll cycles.

- `enthalpy_present` was OFF and `enthalpy_temperature` consistently reported
  NaN/unavailable, confirming the fix on hardware.
- Communication stayed ON after initialization; response age was approximately
  0.5–1.9 seconds during regular polling.
- All ten regular poll types returned data. No serial errors, timeouts or unit
  faults appeared in the supplied interval; filter status was Ok.
- Intake/exhaust remained at 15%, approximately 615–623 RPM; recorded tuning
  remained 15/30/50/95% on both sides.
- Temperatures were outside 16.5°C, supply 18.5°C, return 20.5°C and exhaust 18°C.
- The expected Home Assistant automation requested Absent at startup.

The unit firmware remains unknown. This verifies the installed direct-UART
setup and the enthalpy fix, not a 90-second continuous observation,
disconnect recovery, installer/reset commands, display-proxy behavior or
long-term stability. Those limits must remain explicit in release notes.

## WHR 930 direct UART — 28 December 2026

On 28 December 2026 the owner confirmed that the tested unit is a
WHR 930, consistent with the owner's [28 October 2025 report](https://github.com/wichers/esphome-comfoair/issues/68#issuecomment-3455875199).
The October 2026 evidence above retains the ComfoAir 350 model name
reported at the time. The later owner confirmation supersedes that
designation for the current installation; the earlier report is not
independent evidence of a separate CA350 device. The precise WHR 930
subvariant and ventilation-unit firmware were not independently read.
Its ESP32-S3 DevKitC-1 ran ESPHome 2026.12.2 with ESP-IDF and direct UART
(no panel proxy). The unchanged original configuration was built with
the merged main driver at `1d8c8ef54a540faf3b1ea08c275687895a01f695`.
An app-only encrypted OTA succeeded; device information confirmed the
newly compiled firmware and Home Assistant reported the restarted device.

Read-only observation of normal polling after initialization: eleven
snapshots over 192 seconds, including the final complete comparison of
the 99 existing Home Assistant entities.

- Communication and device status were online throughout those sampled
  observations, with response age approximately 0.16–1.94 seconds.
- All 99 existing entity states were retrieved. Seven were already unknown
  before OTA (four temperature fields and three action buttons); none newly
  became unknown or unavailable.
- The selected ventilation mode, both fan percentages, comfort setpoint,
  both fan calibration tables and unit-size setting were unchanged.
- Fault status was None, filter status Ok, bypass closed, and frost
  protection/preheating inactive.

No manual ventilation-setting, installer or reset commands were sent during
the test. The installation retained its existing Home Assistant ventilation
automation, so this is not a receive-only wire capture or a proof that no
ordinary automation controls were issued. Neither the isolated Unleashed
profile nor the new optional display, version, fault-history or experimental
temperature-ratio entities was enabled. This verifies short-term operation
and readback of the **original main-driver configuration** on this one
installation, not the experimental features, physical write behavior,
serial timing, other unit variants, or long-term stability.

## CC Ease on ComfoAir 350 Lux (not yet verified)

`sh tests/lab.sh ccease` models two possible replies to the panel's `0x35`
request. Both codes reach the panel. The historical driver incorrectly
reserved the proxy for `0x36` and held `0x3C` until timeout. The candidate
owner mapping instead expects a checksummed, ten-byte `0x3C`; `0x36` and
short `0x3C` remain unrelated to that expected reply and drain after the
bounded timeout. The tests verify ACK forwarding and a subsequent own poll.
This is not evidence that a CA350 Lux physically pairs `0x35` with either
reply; retain the hardware gate.

To verify the installed proxy path without sending test commands:

1. Record the CA350 Lux firmware, CC Ease model/firmware, ESPHome version,
   component commit and wiring (direct or proxy). With fan settings unchanged,
   observe normal traffic for at least 90 seconds and enough cycles to see
   the sequence. Do not send control, reset or installer writes, or unplug a
   running unit just to trigger recovery.
2. Use a receive-only capture of both UART links on a common timebase. Keep
   relative timestamps (ms), port and direction for each raw wire frame, from
   the `0x35` request through any unit ACK, reply and panel ACK. Record the
   next normal fan-status read/reply (`0x0B`/`0x0C`), fan %/RPM, ventilation
   level and panel display before and after the exchange. Retain checksums
   and escaping; redact unrelated identifiers and credentials.
3. Check that the reply reaches the display and that its ACK and the next
   fan read get through, with no unsolicited writes. If the panel stalls or
   fan behavior changes, stop the test and return to the known-good wiring
   using the manufacturer's shutdown and installation procedure. Verify
   normal panel display and steady fan readings passively. An absent `0x35`
   exchange or incomplete capture leaves the reply code and timing unverified.


## CC Ease on ComfoAir 200 D R VV (payload mapping confirmed; owner candidate unverified)

[thk29's report in #113](https://github.com/wichers/esphome-comfoair/issues/113#issuecomment-8212415983)
compares real CC Ease photos with ten-byte `0x003C` payloads on a ComfoAir 200
D R VV, using an ESP32-S3 proxy and a modified zb87 firmware, not this driver.
The minute/day rollover, separate supply/exhaust arrows, AUTO/MANUAL, filter,
Celsius and boost `t` are covered by replay tests. The bypass symbol blinks
between final bytes `F7` and `F5`; this is not physical bypass-position telemetry.
Fahrenheit is a synthetic counterpart based on ChristianGue's glyph mapping.
Kitchen hood, EWT, post-heating, E, preheating and frost remain unverified on
this installation. Do not send new clock/control writes in response to this report.

The [follow-up real PR #123 trial](https://github.com/wichers/esphome-comfoair/pull/123#issuecomment-8224486050)
ran commit `3d83103` on this CA200 for about eight minutes. thk29 reported
unchanged ventilation/display and independently verified 799/799 payload
decodes, but own polling starved: roughly 1.6 proxy-owner timeouts per
second and only two display-sensor updates in six minutes. This is a
confirmed functional proxy issue, not a finished hardware pass.

The CA200 owner candidate accepts only exact known reply shapes, retains
ownership through the intermediate ACK, and preserves the panel-ACK quiet
window. The RC/clock and key requests `0x35`/`0x37` expect `0x3C/10`; the
documented `0x39` expects `0x40/21` (not a CA200 physical pairing).

**CA350 reply evidence.** [ChristianGue's CA350 report and two exports](https://github.com/wichers/esphome-comfoair/issues/113#issuecomment-8259156430)
identify nine rotating `0x33` reply codes, also listed in
[Juxi98's Unleashed v1.1.0 protocol notes](https://github.com/Juxi98/comfoair-unleashed/blob/v1.1.0/doc/protocol.md).
For a panel `0x0033/0`, code/payload lengths (in bytes) are:

| Evidence | Allowed code/length |
| --- | --- |
| CA350 export: length and checksum valid as published, 11 examples each | `3E/4`, `9C/1`, `D2/9` |
| CA350-reported code and documented register length; synthetic valid frames in the harness | `98/17`, `AA/8`, `CE/14`, `E0/7`, `E2/6`, `EC/7` |
| CA200-reported display variant retained | `3C/10` |

The separate RX/TX files have no shared timestamps. Of 188 TX data frames,
33 validate verbatim and 155 fail length or checksum as published. In
particular, the `98` lines declare zero bytes but contain 16 before the
checksum. Neither these lines nor a zero-length `98` are accepted. Length
17 is protocol-documented, not recovered from these lines; other equipment
can have different lengths. No bytes were “corrected” to manufacture
evidence. The tests use anonymous synthetic data, not a radio address.
There is no assertion of individual request/reply pairing, ordering, timing,
or successful physical testing of this candidate. No new polling or writes.

Wrong-code/length frames are still transparently forwarded; they cannot
release a pending panel read. Damaged frames are neither forwarded nor
acknowledged, and cannot release it either. Synthetic request/reply/ACK
sequences exercise successful completion and the existing 500 ms timeout.

### Nested panel ACKs (separate candidate, not physically verified)

The follow-up provides [85 raw nested ACK samples](https://github.com/user-attachments/files/37015170/nested-ack-captures.txt),
all panel-to-proxy `0x37` traffic, with relative byte timing and valid
checksums. Only two button-status payloads occur, both with six zero key
bytes. The samples are selected, not a representative frequency count. They
lack the causally associated unit frame and a shared timebase with that link.

An independent replay separates decoding from forwarding: the historical
PR #123 receiver recovers 0/85 frames and forwards only 47/85 ACKs; Unleashed
before `e7015c4` recovers 43/85 frames and `e7015c4` recovers 85/85 frames,
but neither fork receiver forwards the nested ACK. Its newer diagnostic
recorder sees both. Credit thk29 for the wire evidence and Juxi98 for the
checksum-constrained ambiguity recovery. A recorder event alone cannot
substitute for a protocol transport event.

This candidate uses a bounded parser on the panel UART only. It prefers a
valid ordinary frame or still-valid prefix, preserves normal escaping and
recovers a **single** ACK at one of the five observed `0x37` positions only
when length, checksum and reconstruction are unique. It stages the recovered
ACK and frame separately, serializes the ACK through the existing panel ACK
path before the normalized frame when the arbiter allows, and retains both
if the unit is already owned. It does not infer a new ACK, discard one just
because the recovered frame is valid, modify the direct/unit UART parser,
change existing partial-panel timeout policy, or extend recovery to other
commands/positions lacking evidence. No new polling or control requests are
introduced by the parser.

The 85 real captures are replayed byte-for-byte, buffered and paced using
their relative start timestamps rounded to milliseconds, with and without
an artificial preceding display frame (340 cases). Both the ACK and the
original checksummed frame forward exactly in these fake-UART tests. The
85 one-bit-corruption controls forward neither and each following clean frame
recovers. Ordinary framing, all 256 escaped-prefix suffix values, escaped and
raw checksums, valid length-7 data with `07 07 F3`, unrelated positions,
multiple interruptions, bounded buffer resynchronization, unfinished frames
and busy-owner/queued-control ordering also have software regression tests.
This does **not** establish the real ACK's association, tolerated delay
(we wait for a complete checksummed frame), actual wire turnaround, other
model behavior or unit-side nested ACK handling.

Before physical promotion, use the existing configuration and passively
record both links on a common timebase across normal and nested replies,
including the preceding unit frame and both transmitted events. Verify normal
panel behavior, own poll progress, reduced owner timeouts, correct display
sensor updates and unchanged ventilation/calibration. Stop on abnormal bus
behavior; keep the prior known-good configuration as the rollback. No reset,
installer, simulated keys, manual controls or experimental feature activation
is necessary. Until that retest, the previous CA200 proxy trial remains a
failed transport test and this firmware is a candidate only.

### Own-poll scheduling (third candidate, not physically verified)

[thk29's follow-up](https://github.com/wichers/esphome-comfoair/issues/113#issuecomment-8230601905)
identifies a separate scheduling problem: even when every panel transaction
completes, periodic own updates can repeatedly land during the panel owner
or ACK quiet window. The unchanged update routine skips that opportunity.
[The Unleashed author confirmed it](https://github.com/wichers/esphome-comfoair/issues/113#issuecomment-8231299130).
The reported hour-long CA200 success used Unleashed plus thk29's own changes,
not this repository's unchanged firmware or any of these three PRs.

Independent synthetic host replay of the exact preceding owner and nested
candidates reproduced it: every two-second own tick aligned with an 80 ms
panel cycle, 750 valid panel exchanges/60 seconds, 30 skipped own ticks and
750 observed idle gaps (both the active-owner and ACK-quiet phases). No
requested temperature arrived, but explicitly calling update in the next
idle gap sent a correct D1 request and returned T1. The earlier 50 ms cycles
reproduced the same failure.

The third candidate coalesces one due slot and services it from `loop()`
after normal RX/ACK and observation/control processing, only when both
UART buffers and partial frames are clear, no proxy frame or control is
pending, the owner is idle, and the existing display quiet window has ended.
Never force an own poll if there is no safe opportunity. An empty configured
slot or successful read consumes that single tick; a failed ready attempt
waits for the next periodic tick. The existing readback priority, timeout
and direct UART behavior remain unchanged; no backlog or burst is added.

In the matching 60-second synthetic tests the candidate forwards all 750
panel exchanges and sends all 30/30 due slots, including temperature, fan,
filter and operating-hour reads, in both phases. Tests also cover buffered
or partial frames, ten missed ticks coalesced to one, nested panel traffic
queued during an ESP read, existing controls/readback priority, empty slots,
missing replies and panel ACKs, and no polling without an actual due tick.
This supports only a software scheduling candidate; actual turnaround,
panel cadence, long-term behavior and quiet-window safety need the same
CA200 paired timing retest. Until then keep the release gate closed.

For a real-driver comparison, capture existing traffic from both links on a
common clock, including complete frames and checksums, timestamps, direction,
escaping and the panel/ventilation readings before and after each exchange.
Compare the passive raw and textual sensors to the display without changing
fan settings; note normal versus nested ACKs and invalid-frame counts. Record
component commit/firmware and hardware. Keep credentials and unrelated device
identifiers out of any shared capture. The existing CA350 Lux procedure above
applies if applicable; this section is not a claim of physical verification
of the repository firmware.
