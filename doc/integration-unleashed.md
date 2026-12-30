# Unleashed integration: one repository, one support record

Juxi98 developed [ComfoAir Unleashed](https://github.com/Juxi98/comfoair-unleashed/tree/c681600136d811dbb25ab12f34dffe9f07569f42)
from shared commit `5522c475`. This branch merges the complete fork through
`c6816001` with the upstream tree at `61655548`. Both parents are retained,
including the contributor's original commits and GPL attribution. Thank you,
Juxi98, for publishing the implementation, captures, documentation and tests.

**One repository does not yet mean one production driver.** A direct replacement
would discard more recent calibration-preservation, status-recovery and proxy
work, and change default entities and climate behavior. Existing YAML still loads
`components/comfoair`. The [isolated profile](../profiles/unleashed/README.md)
is a temporary migration/test bench, not a second supported release. Never load
both on the same unit or use a simulator success as evidence for field support.

## Feature coverage

The [generated per-entity inventory](integration-options.md) covers every optional
entity in both implementations. Equal names do not prove equal values, timing or
service semantics. In particular:

| Feature family | What is present | What remains to promote |
| --- | --- | --- |
| Stable direct UART, climate and proxy | Existing defaults and regression suite remain active | Preserve entity IDs, queue/ACK ordering, disconnect recovery and fan calibration as features move |
| CC Ease display | Two individually optional observations of valid unit-to-panel `0x3C` frames in the stable driver; latest snapshot published after safe serial idle | CA350 Lux/CC Ease paired-direction capture; display decoding is not proof of boost or proxy hardware behavior |
| Versions, past faults | Stable optional decoder for version/history, including shortened replies; no extra queries for these sensors | Keep publication after forwarding without delaying a panel ACK |
| Temperature probe presence | Seven opt-in read-only flags on the existing `D2` reply, independent of temperature values. Replays a checksum-bearing CA350 / CC Ease frame from #113 | Firmware not tested on a physical unit. EWT/reheater/hood *present* only exercised with synthetic masks; no new accessory polling or controls |
| Temperatures, presence, heat recovery, analog/accessory and hour data | Fork decoders and fake-unit tests; the merged source includes two opt-in, experimental guarded temperature-ratio observations in the main driver | Physical-release blockers: per-model length/presence handling, independently fresh fan/bypass/frost/temperature evidence, invalidation on disconnect and proper callback ordering; no promotion without the dedicated gates below |
| Panel, RF, Combiflow, recorder | Full parser, capture fixtures, tap and catalogue in the profile; recorder callbacks remain experimental | Physical-release blockers: privacy-by-default, feature-specific captures, bounded memory and callbacks outside critical receive paths. Test slow observers during partial frames and pending panel ACKs. Never publish raw IDs as evidence |
| Read-all | Actual active sweep, isolated from normal monitoring; raw diagnostics explicitly required | Budget and deduplicate requests, report missing registers, and compare bus timing on each supported topology |
| Ordinary ventilation/temperature control | Stable production path unchanged; opt-in narrowly scoped levels 1–4 and comfort 12–29 °C in the integration profile | Verify exact reply, accepted payload and operator priority on each device/panel |
| Boost, Auto, fan balance, simulated keys, panel lock/INIT and installer/reset modes | Complete fork implementation available in the fake UART lab; no physical write path through the integration profile | Current and fresh panel state, never blind retries, reversible safe stops. Do not infer restored fan settings or apply defaults after reboot |
| Timing, retries, bus arbitration | Both implementations and fixtures available for comparison | Reconcile `0x35/0x37` reply matching, panel timeouts/callback ordering and queued calibration against captures before replacing any stable transport |
| Build/release | Original release process, examples and supported ESPHome lines unchanged | One stable release/version only. The independent fork release workflows were intentionally not adopted; see the original Git parent |

## Model evidence

| Unit / bus | Evidence | What is **not** established |
| --- | --- | --- |
| CA160 v1.40 + ComfoSense 67 (legacy RS232) | Juxi98 reports real observations on the source fork; see [their hardware/limitations](../profiles/unleashed/RELEASE_NOTES.md) | This combined build, CC Ease, tap/proxy and accessories absent from that installation have not been tested there |
| CA350 direct RS232 (historical reported label) | [Upstream captures](hardware.md) confirm direct measurements, calibration readback and absent enthalpy handling; see subsequent WHR 930 model clarification | Independently identified CA350 hardware, exact unit firmware, installer/reset, proxy, combined firmware |
| CA350 Lux with CC Ease | Captured display payload plus synthetic proxy fixtures; see [CC Ease evidence](hardware.md#cc-ease-on-comfoair-350-lux-not-yet-verified) | Paired bus timing/ACK, hardware control, and model-wide panel compatibility |
| WHR 930 (owner-confirmed), direct UART | [Live observation and model clarification](hardware.md#whr-930-direct-uart--28-december-2026) on merged main driver with unchanged original configuration: successful OTA, normal status/readback and unchanged calibration | Exact ventilation-unit firmware/model suffix, physical control/installer writes, CC Ease/proxy, isolated Unleashed profile and experimental temperature ratios |
| CA200/500/550, ComfoD 300/350/450/550, WHR 950 and other WHR 930 revisions | Supported protocol families in upstream README; short replies vary across revisions | No blanket validation of imported functions. Report model, firmware, panel and direction; do not pad a short response with zeros |
| G90-300 on RS485/Avignon, E300/E400 on Modbus, Q350/Q450/Q600 on CAN | Different bus or protocol | Not made compatible by this merge |

### What the temperature-probe fixtures actually establish

| Evidence | Covered | Not covered |
| --- | --- | --- |
| CA350 + CC Ease: [Unleashed captured frames](../profiles/unleashed/tests/recorder_test.h), cited to [#113](https://github.com/wichers/esphome-comfoair/issues/113) | Replayed the complete `0xD2` wire frame, including checksum `88`: mask `0F` means four air probes reported present and three accessory probes absent | Live timing of this build; no installed accessory was observed |
| Native fake UART, direct and proxy | Each presence bit, reserved bit, malformed/short frames, expiry/recovery, unchanged polling, and no new observation callback before forwarding the panel ACK | Live HA, every model, other firmware lengths and physical accessories |
| WHR 930, CA160, CA200, WHR 950 | Related earlier evidence is described in the matrix above | No field test of these seven entities on those units |

**Next read-only migration groups:** accessory telemetry (analog, enthalpy,
cooling, post-heating) needs an anonymised reply from a unit **with** the
accessory, including its presence semantics, before making additional polls.
Panel symbols/inputs need a known panel model, direction, semantics and a
paired ACK trace; RF and raw diagnostics also need privacy checks. Aggregate
faults / remaining filter time need representative active, empty, stale and
short replies (remaining time combines distinct registers). Do not advertise
new control support on the basis of these observation tests. Keep installer /
reset, simulated keys and writes behind the existing release gates below.

## Experimental temperature ratios

The merged source includes two optional, experimental candidate sensors
(`heat_recovery_efficiency`, `supply_air_efficiency`). They have not been
promoted to stable field use. They estimate temperature ratios from T1–T4,
not thermal efficiency or an energy balance. The WHR 930 main-driver
readback test kept both unconfigured; their behavior and opt-in timing are still
unverified on live hardware. See the [usage and timing caveats](../README.md#experimental-heat-recovery-temperature-ratios-not-yet-verified-on-hardware).

Before promoting either sensor or its opt-in callback/timeout changes to a
physical release:

1. Capture anonymised real unit replies for the target model and firmware:
   D2 temperature presence and values, 0C fan duties/tachometer periods,
   0E bypass position, E2 frost/preheater status and newer CE fan status.
   Check absent, unknown and short replies without filling in missing values.
2. With no control automations, compare the pre/post TX schedule and
   temperature ratios against the reported raw temperatures. Confirm no
   additional polls, no value during invalid/unknown operating states, and
   expiry/recovery for each independently missing input.
3. For each topology (direct, CC Ease, ComfoSense or other proxy in scope),
   obtain paired-direction timing captures around an ordinary reply, its
   ACK, partial/corrupt replies, missing replies, and slow observer callbacks.
   Verify the UART has room for replies received during callback execution,
   the one-time buffered-read grace cannot conceal a genuinely lost reply,
   and queued controls never preempt a panel ACK or an unfinished response.
4. Retest disconnect/reconnect, bounded expiry and queued-control timeout on
   the actual supported targets before advertising a release. Home Assistant
   connectivity and fake-UART success do not prove physical UART timing or
   thermal performance. Do not publish or
   enable these candidate sensors on an inferred rather than verified model.

## Promotion and removal of the temporary profile

1. Establish golden, anonymised real captures (board/model/firmware, panel,
   topology, version and directions). Link reports via the [unit issue form](https://github.com/wichers/esphome-comfoair/issues/new?template=unit.yml).
2. Move pure bounded decoders from the fork to the stable source once, with
   captured and malformed fixtures. After parity land the one implementation
   for both test suites; do not separately maintain two copies.
3. For each observer, prove no new TX or changed forwarding/ACK timing. Test
   partial frames, slow callbacks, missing fields, stale data and reconnects.
   Validate existing YAML and entity identities on 2026.10, .11 and .12.
4. Only then consider separately gated actions. Verify fresh state, conflict
   with a physical operator, timeouts, rollback and power loss. Never
   manufacture missing calibration. Publish supported model/topology evidence
   before enabling a field write, not afterward.
5. Once remaining functions have one implementation or are explicitly kept as
   simulator-only references with documented reasons, remove the duplicate
   profile driver. Preserve captures, tests, authorship, and the historical Git
   parent throughout. Until then this is an integration branch, not a release.

Please link proposed model support as **PRs against this repository**, with
the relevant issue and evidence. A device report alone is welcome too; there
is no requirement to run reset, factory or installer commands.
