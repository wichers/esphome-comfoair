# Read the CC Ease display in ESPHome

`cc_ease_display` is an optional text sensor for an existing **receive-only**
RS232 tap on the ComfoAir-to-CC Ease direction. Keep the wall panel connected as
it is. The sensor does not have a transmitter, poll the unit, send ACKs, or
change the unit's serial mode. It is not a replacement for the wall panel and
does not change `proxy_uart` behavior.

Reuse a known working listen-only tap if you have one. On an RS232 connection,
use a suitable RS232-to-3.3 V UART receiver. Never connect RS232 or a connector's
12 V pin directly to an ESP GPIO. Connect the receiver's logic output to an
available ESP RX pin; leave the ESP TX line disconnected. Do not share the UART
with a command sender, the main `comfoair` component, or `proxy_uart`. Verify
the signals in the documentation for your exact device; don't infer them from
the connector. Follow the manufacturer's shutdown and installation instructions
before changing any wiring.

Add the following to your existing ESPHome config. Replace `GPIO18` with your
chosen RX pin and pin `ref` to a commit or release containing this component.
This example disables logger output on a physical UART to leave it to the tap.

```yaml
external_components:
  - source:
      type: git
      url: https://github.com/wichers/esphome-comfoair
      ref: <commit-or-release-containing-cc-ease-display>
    components: [cc_ease_display]

logger:
  baud_rate: 0

uart:
  id: display_tap
  rx_pin: GPIO18
  baud_rate: 9600
  data_bits: 8
  parity: NONE
  stop_bits: 1

text_sensor:
  - platform: cc_ease_display
    name: CC Ease Display Raw
    uart_id: display_tap
```

The sensor reports the ten payload bytes of a complete, checksum-valid
`0x003C` display frame as 20 upper-case hexadecimal characters, in wire order,
with escaping removed. For example, the capture shared in [issue #113](https://github.com/wichers/esphome-comfoair/issues/113#issuecomment-7908374923)
produces `820EE666075B000000E0`. No state is published until a valid frame arrives;
after that only changes are published. It retains the last valid payload rather than
guessing a state when the tap is silent. It does not decode icons, time, or
ventilation level into separate entities.

The software replay uses CA350 Lux traffic; this does not prove that every
firmware or connection exposes these frames, nor does it test inline proxy
timing. If there are no updates, verify that your tap is receiving unit-to-display
data; do not send commands to force new display frames.
