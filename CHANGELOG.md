# Changelog

Published versions use immutable Git tags and GitHub Releases. This file records
component changes; ESPHome itself has a separate version.

## [Unreleased]

### Added

- Two optional CC Ease diagnostic text sensors: `cc_ease_display_raw` (ten bytes
  in hex) and `cc_ease_display` (readable display). Adapted from Juxi98's GPL-3.0
  decoder, using ChristianGue's recorded CA350 Lux payload (#113). No change to
  the default firmware's polling, display proxy or Home Assistant entities.

### Fixed

- CC Ease optional display text recognizes the Celsius/Fahrenheit glyph and
  the small boost timer `t`. Replay tests for real ComfoAir 200 D R VV payloads
  from #113 preserve individual fan arrows, minute/day rollover and bypass
  blinking. The subsequent CA200 physical trial identified an ownership and
  nested ACK transport issue; the two fixes below are still candidates.

### Fixed (proxy candidate, hardware retest required)

- Match the specific CA200 and CA350 CC Ease reply shapes, not request+1.
  Retain panel read ownership through intermediate ACKs and damaged replies;
  preserve panel ACK forwarding and own polls. See [capture evidence and
  limits](doc/hardware.md#cc-ease-on-comfoair-200-d-r-vv-payload-mapping-confirmed-owner-candidate-unverified).
  Thanks thk29, ChristianGue and Juxi98.
- Separately recover the five captured panel-side `0x37` nested ACK
  positions after length/checksum validation. Preserve the observed ACK as
  its own pending event before the recovered frame. No unit-side parser
  change or unverified control request. Paired physical timing retest required.

- Coalesce one blocked own polling slot while proxy traffic is busy, then
  service it only after normal RX and ACKs at a truly idle opportunity.
  Preserve queued controls, partial frames, normal readback and timeout
  behavior; no retry burst or direct-UART schedule change. Thanks thk29 for
  identifying the separate phase-aligned polling issue. Physical retest required.

## [1.2.1]

### Added

- Optional `component_version` diagnostic text sensor reports the compiled
  component version. The [Home Assistant update guide](doc/update-notifications.md)
  shows how to compare it with GitHub releases without installing updates.

## [1.2.0]

### Added

- Optional `climate_temperature_source: supply_air` to display supply-air
  temperature (T2) on the climate entity. Return-air temperature (T3) remains
  the default. The comfort setpoint is unchanged (#108).
- A reproducible software test runner for configurations, firmware compilation
  and native checks. The expanded native suite uses fake UARTs, a deterministic
  clock, and address and undefined-behavior sanitizers.

### Fixed

- Retry missing unit status after startup or serial reconnect without stopping
  normal polling. Size changes still require a confirmed status response.
- Treat the unit's undefined bypass position (`0xFF`) as unknown: no 255%
  reading and no false open state.
- Preserve the latest confirmed fan calibration when applying edits. After
  transmission, another edit or Sync is blocked until fresh readback; queued
  proxy edits can merge without overwriting untouched settings.

### Validation

- Configuration and firmware CI covers ESPHome 2026.10.0, 2026.11.0 and
  2026.12.1. The native protocol suite and the development environment use
  2026.12.1.
- CC Ease reply and ACK timing are characterized with synthetic traffic in
  the lab only. There is no change to proxy reply matching or new hardware
  verification for this release.

## [1.1.0]

### Added

- Automatic releases on master when VERSION changes, gated on metadata validation
  and the existing CI/firmware builds. Release PRs record hardware evidence and limits.

### Fixed

- The climate entity no longer reports mode Off, which it did not advertise as
  supported. The mode is always Fan only, including before the first readback.
- Absent is now the Quiet fan mode instead of Off: the fans keep running at the
  absent percentages. Migrate fan mode `off` to `quiet`; normal ESPHome climate
  calls do not forward the unsupported `off` fan mode to the component.
- `filter_warning_weeks` uses Home Assistant's week unit `w` instead of `weeks`.
- The climate target temperature is unknown until the unit reports it. It was
  uninitialised memory (usually 0°C) in the first publication after boot.
- A comfort temperature is rounded to the nearest 0.5°C step before sending
  instead of being truncated (21.49 now sends 21.5, not 21.0).
- Unit versions are logged when they arrive. At boot the configuration dump ran
  before the replies and printed zeros.

### Changed

- The climate `name` uses ESPHome's standard entity-name validation and is no
  longer required. `name: None` now uses the device's friendly name instead of
  creating an entity called "None"; names containing `/` get ESPHome's warning.
  Existing names register the same entity, so Home Assistant entity IDs stay.
- Removed the unused `set_name()` overrides and `name` member.
- The unit-size select implements ESPHome's preferred index-based `control()`
  instead of the string overload, avoiding a string lookup per change.
- Entities have default icons, and HA device classes where one fits: `duration`
  for the hour and minute values and `response_age`; `opening` for
  `bypass_valve_open`; `problem` for `filter_status_full`; `running` for
  `supply_fan_active`; `cold` for `frost_protection_active`; `heat` for
  `preheating_state` and `preheating_active`. Icons, device classes and
  categories set in YAML still take precedence.
- Operating-hour counters use state class `total_increasing` instead of
  `measurement`, because they only count up.
- `frost_protection_minutes` and `filter_warning_weeks` are diagnostic entities.

### User actions

- Automations and dashboards that check or set climate fan mode `off` or HVAC
  mode `off` for Absent must use fan mode `quiet` and HVAC mode `fan_only`.
- After the `filter_warning_weeks` unit change, Home Assistant pauses that
  sensor's long-term statistics and raises a Repairs issue. Choose to update the
  unit of the historic values to keep the history (1 `weeks` = 1 `w`).
- Binary sensors with a new device class show HA's matching state names, for
  example Open/Closed for `bypass_valve_open` and Problem/OK for
  `filter_status_full`. Automations compare the unchanged `on`/`off` states.
- The operating-hour counters' long-term statistics are kept as running totals
  from the update on; earlier statistics keep their min/max/mean values.
- `frost_protection_minutes` and `filter_warning_weeks` move to the device's
  Diagnostic section in Home Assistant.

## [1.0.0]

First tagged release, prepared from the existing component and its review fixes.
It is not published until the release workflow succeeds on merged `master`.

### Fixed

- Escaped payloads containing marker bytes and command-specific short responses.
- Proxy ownership across an intermediate ACK and its matching read response.
- Climate current temperature without an optional temperature sensor.
- Preservation of device fan calibration when only one tuning number is exposed.
- Installer writes before device settings arrive or after communication is lost.
- Displayed controls now use device-confirmed values with prompt readback.
- Polling when only motor-current sensors are configured.
- Fan/bypass units and device classes, including the previously merged PR #100.
- Motor-current values are identified as raw ADC counts, not amperes.
- An absent enthalpy temperature sensor reports unavailable instead of -20°C.
  Presence value 2 (exchanger without sensor) is also handled.

### Added

- Optional serial `connected` and `response_age` diagnostics, a 90-second default
  communication timeout, and invalidation of numeric readings on timeout.
- Regression coverage for escaped markers, every short decoder payload,
  ACK/reply timing, confirmed controls, partial tuning configurations and timeout
  recovery. The native CI harness runs with address/undefined-behavior sanitizers.
- Local-source validation of public examples, a scheduled latest-stable ESPHome
  check, dependency/build caches, and a manual release workflow gated on CI.
- Authenticated examples using secrets, pinned component sources, contribution
  and issue templates, and a documented hardware smoke-test/release procedure.

### User actions

Development tooling: Pylint is pinned to 4.0.9, which fixes the stats-cache pickle
deserialization advisory reported by Dependabot. Reinstall `requirements-dev.txt`
when linting locally; this dependency is not included in device firmware.

- Move installation sources to `ref: v1.0.0` after publication; use `refresh: never`
  for immutable tags. Updating source does not flash a device automatically.
- Replace placeholders in `secrets.example.yaml` with unique credentials. Web
  examples now require authentication; native API examples require encryption.
- Omit obsolete fan-number `initial_value`: settings come from the device.
  Exposed tuning numbers and the installer-size select are disabled by default
  in Home Assistant. Enable them deliberately when needed.
- Fan levels formerly labelled m³ now use %. Home Assistant may require updating
  or deleting their old long-term statistics. Raw motor-current sensors also
  lose the A unit; review their statistics and any automations using that unit.
- Climate Off means Absent, whose fans can still run. Gate binary/text-based
  automations on serial `connected`; those entities retain their last values
  during a communication outage.

### Compatibility evidence

For v1.0.0, baseline CI targeted ESPHome 2026.8.1 and 2026.10.0 on ESP32-S3/ESP-IDF,
ESP32/ESP-IDF, ESP32/Arduino and ESP8266. The native host harness targeted
2026.10.0. Builds and synthetic fixtures do not establish physical timing or
model-specific behavior; hardware evidence must be recorded before publication.
