# Recording the serial line

The recorder shows the messages on the line between the unit, the ESP and a wall
panel, says what they mean, and can ask the unit for all of its data once. What
the panel itself sends needs [more wiring](#hear-the-wall-panel). Use it to find
out what a unit supports, to look for unknown messages, or to attach a capture
to an issue. All known messages are listed in [protocol](protocol.md).

The level [developer](../REFERENCE.md#3-choose-a-level) contains the options below, and every level has `read_all_data`. In
a YAML of your own write:

```yaml
logger:
  level: INFO # the recorder needs INFO or a finer level

comfoair:
  id: comfoair_unit
  uart_id: uart_bus
  read_all_data: # button
    name: Read all data
  frame_log: # select
    name: Frame log
  frame_catalogue: # button
    name: Frame catalogue
  changed_frame: # text sensor
    name: Changed frame
  panel_display: # text sensor
    name: Panel display
```

Every option can be left out. The recorder is built only if you use one of them, `tap_uart`,
or one of the values it hears itself: `panel_room_temperature`, `panel_clock`, `panel_version`,
`panel_key`, `rf_telegram`, `combiflow_exhaust_level` and `combiflow_filter_full`. It takes about
5 kB of memory, or 8 kB when it hears the panel as well, and up to about 24 kB while very many changes wait to be sent.
An ESP8266 needs about 5 kB more, because it keeps the texts in RAM.

The recorder only listens; the one exception is the full readout, which sends
requests that change nothing. It keeps its data in memory until the next
restart.

The results are lines in the log of the ESP, with the tag `comfoair.frames`.
Open the log before you press a button, or save it on a computer:

    esphome logs device.yaml --no-states > capture.txt

Before you post a recording, remove the lines of the messages `3E`, `40` and `E6`: they contain
the address of your radio network. Other parts of the log can name your Wi-Fi, so post only the
lines with `comfoair.frames`.

## Read all data

`read_all_data` asks the unit once for everything it is known to report: the 23
read requests in [protocol](protocol.md#reading), each at most twice. It does
not try unknown requests, because one of them could change something.

```
Reading all data from the unit
...
Read 6A firmware version [13] 01 28 20 43 41 31 36 30 20 20 20 20 20 | CA160 v1.40 b32
...
Read AA cooling unit status: no answer
...
Readout finished: 22 of 23 requests answered
```

"No answer" means that the unit does not know the request, or that the request
or the reply got lost both times. Press the button again to find out which. With a wall
panel on the line one request goes into each of its pauses, so the readout takes
some seconds.

`id(comfoair_unit).read_all_data()` starts it from a lambda, if at least one of
the options above is set.

## Log the traffic

`frame_log` chooses what is logged. It is **Disabled** after every restart.

- **Changes**: messages that are new or differ from the last one of the same
  kind.
- **All frames**: everything. A ComfoSense asks every 200 ms, so use this for
  short recordings only.

```
#1 12.345 unit ACK D2 temperatures [9] 58 3E 4E 52 43 0F 28 28 28 | comfort 24.0 C, outside 11.0 C, ...
#2 12.480 esp CD get ventilation levels
#3 12.731 unit damaged, wrong length, 18 bytes, 251 ms after the last request: 07 F0 00 00 D2 ...
```

- The number of the line, from 1 each time you choose a mode. ESPHome drops lines when the connection
  is too slow: then a number is missing.
- Seconds since the start of the ESP. The log viewer's own times are too
  coarse, because lines reach it in batches.
- Who sent it: `unit`, `esp` or `panel`.
- `ACK` (All frames only): the sender acknowledged a message before this one,
  `ACK x2` two of them. The unit answers a write with an acknowledge only. An
  `ACK x2` of the unit that follows neither a write of the ESP nor a damaged
  piece is therefore the trace of a write from the panel; the next messages show
  what it changed.
- The command, its name, the number of data bytes, the data and its meaning.
- Damaged pieces are bytes that form no valid frame. They are logged as
  received, at most the first 40 bytes, with the time since the ESP's last frame
  to the unit. The component ignores them and asks again.

**Changes** does not show what stays the same. Press `frame_catalogue` first to have the values at the start, too.

## Catalogue

`frame_catalogue` logs every message seen since the start, each with its number,
its age, how often it changed and which bytes did, then the last 16 damaged
pieces:

```
Catalogue: 14 messages, 2 damaged pieces
unit 734x, last 0 s ago, 5 changes in bytes 2 4: D2 temperatures [9] 58 3E 4E 52 43 0F 28 28 28 | ...
```

Bytes are counted from 1, like in [protocol](protocol.md). To find out what a
byte means, set the frame log to **Changes**, change exactly one thing at the panel,
see which byte changes, and change it back. The recorder counts
without the frame log too. When the unit sent a reply more often than the ESP
asked for it, the panel asks for it too.

To find messages that come only every few hours, let the ESP run for a few days and press the button then. A rare
message has a low number, but so has what the ESP asks for only once after its start, such as the versions. This needs
no recording and puts no load on the line. A restart of the ESP clears the catalogue.

## Record in Home Assistant

`changed_frame` holds the last message that is new or has changed, for example
`unit D2 58 3E 4E 52 43 0F 28 28 28`. Its history in Home Assistant is a
recording over days. Temperatures and fan speeds change all the time, so disable
the entity when it is not needed. In the level developer it is disabled at first.

It does not show what stays the same. To have the values at the start as well, call
`id(comfoair_unit).start_recording()` (newer than version 1.0.0) from a lambda: it reads all data, and each message is
recorded once more, changed or not.

ESPHome sends an entity's state at most every 100 ms and then only the last one,
so the recorder spaces the messages out by 150 ms. During a full readout the
times in Home Assistant can be some seconds late; those in the frame log are
exact. With an `api:` option `batch_delay` above 150 ms, messages get lost again.

While Home Assistant is not connected, the last 64 changes wait on the ESP and follow afterwards, with the time of their
arrival. A log window opened without `--no-states` and an MQTT broker count as a connection, too, and with
`web_server:` nothing waits. A restart of the ESP loses them; without a connection it restarts after 15 minutes, unless
you write `reboot_timeout: 0s` below `api:`.

`panel_display` shows the display of a CC-Ease as text, for example "Sun 14:47,
level 2, AUTO, fan, house, supply air, exhaust air". With a ComfoSense, the
mode and the clock in it are not those of the panel (see
[protocol](protocol.md#display-3c)). Without a wall panel nobody asks the unit for
it: add `running_level` as well, then the ESP does.

## Hear the wall panel

Without more wiring, the ESP hears what the unit sends and knows what it sends
itself. It does not hear the panel. Its messages (key presses, clock, received
radio telegrams) are recorded in one of two ways:

- With `proxy_uart` the panel is connected through the ESP, which receives
  everything it sends and passes it on. The two data wires of the panel no longer go to the unit, but to
  the second channel of the MAX3232 or to a second adapter, and from there to two more pins of the ESP. Not
  tested here.
- With `tap_uart` the panel stays on the unit's terminals. Connect the RX pin of
  a second UART, through an RS232 level shifter, to the wire on which the panel
  sends. The ESP only listens there, so it cannot disturb the panel. The second
  receiver of a MAX3232 will do; do not connect a second transmitter to that
  wire. Wire it with the unit unplugged, and measure first: the panel's cable and
  pin 1 of the socket carry a supply of 12 V or more, which can destroy the
  receiver.

On some units that wire and pin 2 of the RJ45 socket, on which the ESP sends,
[are the same](https://community.home-assistant.io/t/173243/872), so try the tap
there first. The recorder then leaves out the ESP's own frames, but counts its
acknowledges as the panel's.

If you load a level, leave out the entry `uart_bus`: the
level has it already.

```yaml
uart:
  - id: uart_bus
    rx_pin: GPIO16
    tx_pin: GPIO17
    baud_rate: 9600
  - id: uart_tap
    rx_pin: GPIO18
    baud_rate: 9600

comfoair:
  id: comfoair_unit
  uart_id: uart_bus
  tap_uart: uart_tap
```

For `proxy_uart` write this instead of `uart_tap` and `tap_uart`:

```yaml
uart:
  - id: uart_proxy
    rx_pin: GPIO18
    tx_pin: GPIO19
    baud_rate: 9600

comfoair:
  proxy_uart: uart_proxy
```

These options show the most useful values of a panel as entities. They need one of the two
ways above:

```yaml
comfoair:
  panel_room_temperature:
    name: Panel room temperature
  panel_clock:
    name: Panel clock
  panel_version:
    name: Panel version
  panel_key:
    name: Panel key
```

They are made for a CC-Ease or CC-Luxe, but nobody has tried them yet. What a ComfoSense sends has not been recorded yet.

## Radio

A wall panel with a radio passes the telegrams of Zehnder remotes and sensors on
as `39` and sends what the unit gives it as `40` (see
[protocol](protocol.md#radio)). They can be recorded without a radio receiver:
`40` in any case, `39` only [with a proxy or a tap](#hear-the-wall-panel).
Telegrams that the panel does not pass on stay unheard. `rf_telegram` shows the last one as
text. It names the numbers of the sender and the receiver, but not the address of the radio network.
The reply `E6` of the full readout tells whether the unit has an RF module. That may not count a radio in the panel, see [open points](open-points.md#questions-and-how-to-settle-them).
