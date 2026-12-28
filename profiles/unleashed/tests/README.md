# Tests

Run from `profiles/unleashed` in the repository with ESPHome installed:

```sh
python -m unittest discover -s tests -v
esphome config tests/esp32-s3.yaml
esphome compile tests/esp32-s3.yaml
esphome compile tests/protocol.yaml
tests/.esphome/build/comfoair-protocol/.pioenvs/comfoair-protocol/program
```

The test harness, most of the older tests and the CI come from
[the original](https://github.com/wichers/esphome-comfoair).

The Python tests invoke the real ESPHome CLI in temporary directories.

`protocol.yaml` builds a native host executable using the actual component and
ESPHome classes, not a reimplementation of the parser. A fake UART captures TX
and supplies RX. Checks stay enabled with `NDEBUG`. It exits successfully only
after the checks run; it does not need or contact a ventilation unit.

| File | What it covers |
| --- | --- |
| `protocol_test.h` | frames on the wire, decoders, a wall panel through the proxy, control commands and their queue, settings and their limits |
| `key_test.h` | key presses and what is read from the display |
| `panel_test.h` | key buttons, INIT, RS232 modes, symbols of the display, values heard from a panel or a radio part |
| `recorder_test.h` | frame parser, also with damaged and random data, message texts, log modes, catalogue, tap, full readout |
| `accessories_test.h` | analog inputs and the other accessories |
| `values_test.h` | each value of the replies on its own, the numbers of the messages |
| `test_config.py` | validation, generated code, and `doc/entities.md` against the options |
| `test_examples.py` | the four levels, loaded through the pinned source references in the original feature guide from a local copy of this repository |
| `test_release.py` | one release owner and no source references that bypass the integration gates |

The captured frames in `recorder_test.h` are real: they come with their checksum from public posts named beside
them. Six more messages were logged in such posts without it, and a few come from the tested ComfoAir 160. All
others are made up from `doc/protocol.md`; no unit with accessories was at hand.

The native host/fake-UART harness targets ESPHome 2026.10.0's UART C++ API.
Configuration CI targets 2026.10.0, 2026.11.0 and 2026.12.1. Firmware compile
CI uses 2026.12.1 across ESP32-S3/ESP-IDF, ESP32/ESP-IDF, ESP32/Arduino,
ESP8266 and an entity-minimal configuration.
All fixtures use local component sources, so CI tests the PR rather than a published version.
Version pins are deliberate: update them when testing new releases.

These tests run on a computer. They do not show how a real unit or Home
Assistant reacts. The original efficiency estimates and recorder callbacks
remain experimental; see the [physical-release gates](../../../doc/integration-unleashed.md)
before proposing a model-specific field test. Do not deploy this profile merely
because its tests pass.
