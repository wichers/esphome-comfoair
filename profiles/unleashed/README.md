# Unleashed integration profile (development only)

This is the complete implementation and protocol test bench contributed by
[Juxi98](https://github.com/Juxi98/comfoair-unleashed/tree/c681600136d811dbb25ab12f34dffe9f07569f42),
with **different write and diagnostic defaults** in this repository. The normal
external-component path still selects the production driver. Do not switch a
working installation to this profile just to get the CC Ease text sensor.

For a reproducible **configuration check**, work in a pinned checkout and run:

```sh
python -m esphome config profiles/unleashed/tests/minimal.yaml
```

Local configs point to `profiles/unleashed/components` rather than `components`.
The domain is still `comfoair`: select **one source**, never load both on the
same bus. The same domain does not guarantee identical entity IDs: preserve the
node, name and object IDs, and compare the generated entities before migrating.
There is no installer or field migration in this change.

| Setting | Deliberate limit |
| --- | --- |
| `integration_writes: none` (default) | The ESP may poll known read commands and acknowledge responses. It cannot originate any setting write, press/release a panel key or change fan calibration. This is **not** a passive wire tap. |
| `integration_writes: level_and_temperature` | Adds only ordinary levels 1–4 (not Auto/0) and comfort setpoints 12–29 °C, without automatically replaying a conflicting level. Rejected if an inline proxy is configured. These were tested on the fake UART, not on a physical installation of this branch. |
| `integration_raw_diagnostics: false` (default) | No raw frame catalogue, changed-frame export, radio identifiers or full read sweep. Normal decoded non-radio telemetry is still available. |
| `integration_raw_diagnostics: true` | Allows the configured recorder features, including RF IDs and damaged raw bytes. The manual read-all action can poll up to 23 registers twice each; don’t describe it as a passive capture. Redact logs before sharing. |
| `tap_uart` / `proxy_uart` | Different wiring. A tap listens to an extra line; a proxy **forwards real panel traffic**, including the operator’s commands. The ESP write guard does not and must not filter a real wall panel. Keep existing proxy installations on the stable driver pending capture. |

Some configs in the [original feature guide](REFERENCE.md) describe controls
that the lab can exercise, but **embedded builds intentionally refuse those
writes**, even if the Home Assistant control is visible. There is no “allow
everything” YAML option. The tests exercise every family with an in-memory
UART. The original heat-recovery and supply-air efficiency estimates still
need freshness and invalidation validation; they are not measured efficiencies.
Recorder callbacks also need forwarding/ACK timing validation, including a
slow callback. These are physical-release blockers even with a green lab.
See the [integration matrix and exit gates](../../doc/integration-unleashed.md)
before proposing that a family become a supported upstream feature.
