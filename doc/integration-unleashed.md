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

## Passive digital inputs

The seven digital-input flags from Juxi98's fork are now available as optional
receive-only observations. The literal checksummed WHR 930 reply
`07 F0 00 04 02 00 00 B3 07 0F`, traced to the [owner's serial capture][inputs],
records all inputs inactive. Byte 0 bits 0–1 are L1/L2; byte 1 bits 0–4 are
bathroom, kitchen hood, external filter, heat recovery and bathroom 2 (Luxe).
The layout matches the imported protocol reference and the original driver
register descriptions. Active flags, malformed frames, independent expiry and
forwarding/ACK timing are exercised synthetically, rather than claimed as
field verification. Zero is an observed input bit, **not evidence of an
accessory installed**.

The observer uses only already checksummed `0x04` frames from the unit UART.
It must not issue `0x03`, treat `0x04` as a health response, or modify any ACK,
write, or proxy transaction. It is consequently useful only on installations
where this register is already observed. The ordinary direct polling schedule
is unchanged, and the entities remain unavailable without traffic. Before
advertising support, obtain a physically exercised active and inactive edge
for each installed switch, identify the model/firmware and topology, and
confirm real timestamps and paired directions. Bathroom 2 needs separate Luxe
hardware evidence. A display or inactive capture is not sufficient. No new
poll is part of this promotion.

[inputs]: https://community.home-assistant.io/t/18473/57

### Remaining passive migration gates

- Analog/enthalpy: #113's real 17-byte `0x98` response is entirely zero; that
  does not establish an installed sensor. Need independently verified
  accessory presence plus nonzero/absent captures (and the matching analog
  config and voltage replies) before exposing percentages, humidity or volts.
- EWT/post-heating: #113 provides `0xEC` with zero heating power, but no
  installed/active heater evidence. Require model-specific `0xD6` presence
  versus `0xEC` power and `0xD2` probe presence, and a normal existing poll.
- Cooling/Combiflow/preheating history: require exact valid `0xAA`, `0x4A/4C`
  or `0xEA` payloads tied to model and actual accessory state. No new requests
  or controls are inferred from simulator messages.
- Filter weeks remaining/current aggregate faults: need matched `0xCA`, `0xDE`
  and `0xDA` real captures (length variants, nonzero active faults vs history,
  reset behavior and freshness of both timer and hours). Unknown fields must
  not be interpreted as clear or zero.
- Panel and RF/raw recorder: independently validate direction, timing and
  freshness; redact addresses/device identifiers and keep raw capture opt-in.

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
