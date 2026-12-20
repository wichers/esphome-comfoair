# v1.2.1

Adds one optional diagnostic text sensor, `component_version`, which reports the
compiled ComfoAir external component version. Existing configurations do not
need to change, and the sensor does not alter ventilation or serial polling.

## Show the installed version

Add the sensor under your existing `comfoair:` block:

```yaml
comfoair:
  component_version:
    name: ComfoAir Component Version
```

Set the existing external component source to `ref: v1.2.1`, then rebuild and
install using your own ESPHome board, UART pins and secrets. No universal
firmware binary is provided. The sensor reports the ComfoAir component version,
not the ESPHome version, a Git commit or the ventilation unit's firmware.

The [Home Assistant update notification guide](https://github.com/wichers/esphome-comfoair/blob/v1.2.1/doc/update-notifications.md)
shows how to compare this sensor with published GitHub releases. The update
indicator does not build, install or flash firmware. If you stay on v1.2.0 or
older, the guide also explains the manual version helper.

## Validation

Software checks cover the option's configuration and the version reported when
the component starts. The release workflow checks ESPHome 2026.10.0, 2026.11.0
and 2026.12.1. No new physical hardware or Home Assistant validation is claimed.
