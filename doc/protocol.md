# ComfoAir serial protocol

Every message known on the serial line of the legacy ComfoAir units, put
together from the descriptions and captures listed under [Sources](#sources).
The recorder of this component names and explains the same messages, see
[recording](recording.md).

Commands are hexadecimal and written without the leading `00`. Bytes are listed
in the order they are sent. `(2)` or `(3)` is a number of that many bytes, high
byte first. °C* is a temperature sent as (°C + 20) x 2.

Most rows are confirmed by captures or by this component reading a real unit.
Not confirmed, because no capture of them was found: `33`, `35`, `38`, `39`,
`9F`, `ED`, Combiflow, test mode and bootloader. `12`, `14`, `98` and
`AA` were only seen filled with zeros. Users of other projects report that `ED` works.

## Line and frames

RS232, 9600 baud, 8 data bits, no parity, 1 stop bit. The
[start page](../README.md#1-hardware) lists the pins of all three connections: the terminals are
from the wiring diagram of the ComfoAir 160, the 9-pin socket from
[an owner](https://community.home-assistant.io/t/173243/747) and
[comfoair-esp32](https://github.com/hpralfi/comfoair-esp32). The RJ45 socket
has a supply output on pin 1, RS232 into the unit on pin 2, RS232 out of the
unit on pin 3 and ground on pin 8. Leave pins 4 to 7 open: the German description
shows them wired straight to the processor.

Measure pin 1 before using it: the German description says 12 V, but
[16.6](https://community.home-assistant.io/t/173243/877),
[20](https://community.home-assistant.io/t/173243/434) and
[38 V](https://community.home-assistant.io/t/173243/292) were measured. Some
units reported the bypass fault A5 while they powered the serial adapter.

| Start | Command | Length | Data | Checksum | End |
| --- | --- | --- | --- | --- | --- |
| `07 F0` | `00`, command | 1 byte | 0 to 67 bytes | 1 byte | `07 0F` |

- The checksum is the low byte of 173 + command bytes + length + data.
- A `07` in the data is sent twice and counts once for length and checksum. A
  length of `07` is not doubled. How a unit sends a checksum of `07` is not
  known; this component sends it doubled and accepts both.
- The receiver answers every valid frame with the acknowledge `07 F3`.
- The unit answers a request with the next command number, except for the
  messages of the [wall panel](#wall-panel) and of a [Combiflow](#combiflow).
- The unit drops a command that arrives while it still works on the last one.
- On a ComfoAir 160, about one reply in a thousand arrived with one extra `00`
  at any place, for example between `07` and `0F`; all other bytes were right.
  The cause is not known. A [ComfoAir 350](https://github.com/coolchip/node-comfoair) with
  other software does the same. Such a frame is invalid, the next reply replaces it.

Asking for the firmware version:

    request      07 F0 00 69 00 16 07 0F
    acknowledge  07 F3
    reply        07 F0 00 6A 0D 03 46 20 43 41 33 35 30 20 6C 75 78 65 87 07 0F
    acknowledge  07 F3

## Reading

These requests carry no data and change nothing. The full readout of the
recorder sends all of them. `13`, `9D`, `A9`, `E5`, `E9` and `EB` are for the
[accessories](accessories.md): the component sends them only when one of these options is
in the YAML, and `11` only for `key_status`. `0F` it does not use otherwise.

| Request | Reply | Length | Data of the reply |
| --- | --- | --- | --- |
| `03` | `04` | 2 | step switch (01 L1, 02 L2); inputs (01 bathroom switch, 02 kitchen hood switch, 04 external filter, 08 heat recovery, 10 bathroom switch 2) |
| `0B` | `0C` | 6 | supply %, exhaust %, supply period (2), exhaust period (2); rpm = 1 875 000 / period |
| `0D` | `0E` | 4 | bypass % (FF unknown); preheating valve (0 closed, 1 open, else unknown); motor current of the bypass and of the valve (raw ADC values) |
| `0F` | `10` | 4 | T1 outside, T2 supply, T3 return, T4 exhaust (°C*) |
| `11` | `12` | 1 | keys: 00 none pressed, FF error |
| `13` | `14` | 4 | analog inputs 1 to 4, 0 to 255 for 0 to 10 V |
| `67` | `68` | 13 | bootloader version: major, minor, beta, name (10 characters) |
| `69` | `6A` | 13 | firmware version: the same. Beta is `20` in all replies known so far, probably a space for "none"; the recorder and `firmware_version` show it as b32 |
| `97` | `98` | 17 | enthalpy sensor °C* and humidity %; analog inputs 1 and 2 %; enthalpy coefficient 0 to 70 %; enthalpy timer (x 12 min); 00; supply and exhaust % wanted by input 1, by input 2; analog inputs 3 and 4 %; supply and exhaust % wanted by input 3, by input 4. A ComfoAir 160, a ComfoAir 350 and a unit with the firmware WHR 960 v3.60 send 20 bytes |
| `9D` | `9E` | 19 | one bit each for analog inputs 1 to 4 (01 to 08) and RF (10): present, regulate (else control), negative; then minimum, maximum and setpoint % of inputs 1 to 4 and RF; priority (P58). The installer manual of the ComfoAir 160: the highest demand counts, 0 with and 1 without the analog inputs. The German description: 0 analog inputs, 1 weekly program |
| `A1` | `A2` | 14 | connector board version: major, minor, name (10 characters); versions of a CC-Ease and of a CC-Luxe (major in the high, minor in the low half of the byte) |
| `A9` | `AA` | 8 | cooling unit "Artic": status 0 to 40; evaporator, condenser and outlet temperature (encoding not documented, the recorder assumes °C*); fan speed-up %; faults (01 condenser, 02 evaporator, 04 outlet sensor, 08 difference between evaporator and condenser, 10 no communication); version (2) |
| `C9` | `CA` | 8 | bathroom switch on delay, off delay, L1 off delay, boost time (min); filter warning (weeks); RF high time short, long, kitchen hood off delay (min) |
| `CD` | `CE` | 14 | exhaust % absent, low, medium; supply % absent, low, medium; exhaust and supply % now; level as in `99`; supply fan on; exhaust and supply % high; two bytes without description |
| `D1` | `D2` | 9 | comfort, T1, T2, T3, T4 (°C*); sensors present (01 T1, 02 T2, 04 T3, 08 T4, 10 EWT, 20 post-heating, 40 kitchen hood); EWT, post-heating, kitchen hood (°C*) |
| `D5` | `D6` | 11 | preheating present; bypass present; type (1 left, 2 right); size (1 large, 2 small; the manuals call P56 the air volume, HL high or nL normal); options (01 fireplace, 02 kitchen hood, 04 post-heating, 40 post-heating PWM, 80 more air while post-heating); 00; active functions P10 to P17, P18 and P19, P90 to P97, one bit each (see below); enthalpy exchanger (1 present, 2 without sensor); EWT (1 regulated, 2 or 3 unregulated) |
| `D9` | `DA` | 17 | faults now A, E; last A, E; second last A, E; third last A, E; filter (0 ok, 1 full, 2 "H2O" on a Duett); EA now, last, second last, third last; high A bits in the same order (01 A9 to 40 A15, 80 A0) |
| `DD` | `DE` | 20 | hours: absent (3), low (3), medium (3), frost protection (2), preheating (2), bypass open (2), filter (2), high (3) |
| `DF` | `E0` | 7 | 00, 00, bypass factor, bypass position (0 closed, 100 seen when open, 1 on a ComfoAir 160; the German description calls it a step), correction, 00, summer mode. Factor and correction were 5 in all captures of a ComfoAir 350 and 0 on the ComfoAir 160; what they mean is not known |
| `E1` | `E2` | 6 | preheating valve as in `0E`; frost protection active; preheating active; frost minutes (2); frost protection level (1 guaranteed, 2 high, 3 nominal, 4 economy) |
| `E5` | `E6` | 7 | RF network address (4, high byte first on a ComfoAir 160, where `3E` has the same bytes in reverse; the German description says low byte first), device ID, RF module present, learning mode on |
| `E9` | `EA` | 8 | a temperature (°C) for each of the last eight times the preheating ran, oldest first |
| `EB` | `EC` | 7 | EWT low and high limit (°C), EWT speed-up %, kitchen hood speed-up %, post-heating power, its I parameter, post-heating target (°C). A ComfoAir 160 sends 8 bytes: `07 17 00 0A 00 00 00 05`, [a ComfoAir 350](https://github.com/coolchip/node-comfoair) `07 17 00 0A 00 00 12 05`, so with a target of 18 °C. What the last byte means is not known; without a post-heater the target is 0 on the 160 |

The active functions, as openHAB names them: P10 to P17 belong to the settings
P20 to P27 (off delay of the kitchen hood, on and off delay of the bathroom
switch, off delay of L1, filter warning, RF short, RF long, boost), P90 is the
fireplace, P91 the bypass, P92 the EWT, P93 the post-heating, P94 the control by
analog inputs, P95 the frost protection, P96 the kitchen hood and P97 the
enthalpy exchanger. On a Wernig G90-380, P12 was active while the bathroom
switch kept the fans on high, but not during a boost started at the panel or over
RS232. On the ComfoAir 160, P17 stayed 0 during two boosts started by the fan key
from the ESP and during two started with the party timer. The manual of the ComfoAir 160 names
no P17, so P17 may mean something else there, perhaps the summer mode.

### When the bypass opens

The manuals of the ComfoAir 160 name three conditions: the return air is warmer
than the comfort temperature, the outside air is not colder than 12 °C, and the
unit is in summer mode. The bypass then stays open for at least half an hour.
The unit chooses summer mode by itself; the manuals read here do not say when.

### Frost protection

Observed on a ComfoAir 160 with firmware v1.40, without a preheater and with frost
protection nominal (`E2` 3, P52 2).

| T1 | What the unit did |
| --- | --- |
| Below about 0 °C | the frost protection hours in `DE` count. Both fans mostly ran as usual, so the counter alone does not show that the supply fan is slowed down |
| -3 to -5 °C | mostly both fans at the same percentage, at times the supply fan more than 5 points below the exhaust fan |
| Below -5 °C | the supply fan always more than 5 points lower |

- Only the supply fan is slowed down or stopped. The exhaust fan keeps the
  percentage of its level, so the house gets less air than it loses. The
  percentages now in `CE` show the difference.
- The supply fan can also stand still at times. T1 sits in the unit and rises to
  about 0 °C meanwhile, so it reads too warm then.
- The supply percentage also takes values that belong to no level.
- No fixed limit was found, and no manual names one. At -10 to -15 °C outside it began
  when the exhaust air leaving the house (T4) had fallen to about 2 °C.
- How much: hourly means of 35 % exhaust and 10 % supply, 50 and 14 %, 70 and 19 %, 52 and 8 %.
- After such frost the exhaust fan turned faster at the same percentage for some hours:
  1783 rpm at 35 %, where 1620 was usual, and 1340 to 1370 at 15 % instead of 1230. Later
  it was back to normal. Ice in the heat exchanger would explain this. The pressure was not
  measured, so it is a strong hint and no proof.
- After a change to a higher level in the cold the supply fan can need 20 minutes
  to follow, the exhaust fan follows at once.
- The frost minutes in `E2` stayed 0 all the time. Whether "frost protection
  active" in `E2` is set is not known: it was not recorded. The manual lists the
  state as P95 and the ComfoSense shows it in its menu STATE.
- The data sheet says that the unit switches the fans off below a limit that
  depends on the frost protection mode (probably P52) and on the type of unit. It
  gives no number. The user manuals speak only of less or no outside air, as
  observed here.

## Writing

The unit answers with the acknowledge only. It takes most of these as a whole
block, so read the block first and change one value in it.

| Command | Length | Data |
| --- | --- | --- |
| `99` | 1 | level: 0 auto, 1 absent, 2 low, 3 medium, 4 high |
| `9B` | 1 | RS232 mode: 0 end, 1 PC only, 3 PC master, 4 PC log mode. Answered by `9C` with the mode now: 1, 3, 4 as above, 0 no connection, 2 panel only. According to hass-comfoair the unit forgets the mode when it loses power, and a CC-Ease sets its own when it starts |
| `9F` | 19 | analog settings as in `9E` |
| `CB` | 8 | delays as in `CA` |
| `CF` | 9 | exhaust % absent, low, medium; supply % absent, low, medium; exhaust and supply % high; 00. On a ComfoAir 160 standing fans at Absent started with a new percentage, without a change of the level. On another unit running fans followed only [after a change of the level](https://github.com/dbroda/esphome-comfoair) |
| `D3` | 1 | comfort temperature (°C*) |
| `D7` | 8 | preheating, bypass, type, size, options, 00, enthalpy exchanger, EWT as in `D6` |
| `DB` | 4 | 1 = do it: reset faults, reset all settings, start the self-test (both fans at full speed, then the flaps open and close), reset the filter hours (had no effect on one unit while the filter was ok) |
| `E3` | 2 | a byte the source does not describe (this component sends 00), frost protection level as in `E2`. A ComfoAir 160 took 2 instead of 3 and back, and `E2` reported each |
| `ED` | 5 | EWT low and high limit (°C), EWT speed-up %, kitchen hood speed-up %, post-heating target (°C). The target is byte 5 here and byte 7 in `EC`. The unit does not seem to check the values |

The descriptions do not say what the modes change. With a CC-Ease, others report
that 1 and 3 switch the panel off, that it keeps working in 4, and that the unit
starts in 2 after a power cut. One
[ComfoAir 160 with a ComfoSense](https://community.home-assistant.io/t/173243/853)
stays in mode 2 when it is asked for 0, 1 or 4. The ComfoAir 160 this component
is tested on (firmware v1.40, ComfoSense 67) takes 3 and 0: it answers 3 until
it is sent 0, also after a restart of the ESP, and the
panel cannot change the level meanwhile. Asked for 1 it keeps the mode it had,
2 or 3, so the panel goes on setting the level. The RS232 mode is not the test
mode (`01`), see [below](#never-send-these).

## Wall panel

A CC-Ease or ComfoSense uses the same line. The unit chooses the answer to
`33`, going round its list. `38` and `3E` only ever come this way, `40` also as
the answer to `39`.

A ComfoSense also sends the [read requests](#reading) itself, one message every
200 ms. [Another project](https://github.com/ingvaras/esphome-comfoair) saw them
with one data byte `00`. Going by the answers, one on a ComfoAir 160 repeats these
seven every 1.4 s:

1. one answer to `33`, in the order `98` `9C` `AA` `CE` `D2` `E0` `E2` `EC` `3E`
   (no `38` and no `40` in 20 minutes, on a unit without an RF module)
2. one of `97` `9D` `A9` `C9` `CD` `D5` `DD` `DF` `E1` `EB` and, in turn, `69`
   or `A1`
3. `D1`, `D9`, `03`, `35` or `37`, and `E5`

It does not ask for `0B`, `0D`, `0F`, `11`, `13`, `67` and `E9`.

A CC-Ease sends `37` with zeros while no key is pressed.

| From the panel | Length | Data | Answer of the unit |
| --- | --- | --- | --- |
| `33` get data | 0 | | one of `38` `3E` `40` `98` `9C` `AA` `CE` `D2` `E0` `E2` `EC` |
| `35` clock | 5 | weekday (0 Saturday to 6 Friday), hour, minute, room temperature (°C*), panel version | `3C` |
| `37` keys | 7 | how long each key is held, in 16 ms: fan, mode, clock, temperature, plus, minus; status (01 blinking on) | `3C` |
| `39` radio | 16 | a [radio telegram](#radio) the panel received | `40` |

| From the unit | Length | Data |
| --- | --- | --- |
| `38` | 5 | weekday, hour, minute, backlight time (always 30, probably seconds), backlight (100 %) |
| `3C` | 10 | the display of a CC-Ease, see below |
| `3E` | 4 | RF network address, low byte first |
| `40` | 21 | a [radio telegram](#radio) to send (16), its network address (4, low byte first), control bits (01 repeat the last one first, 02 wait 250 ms, 04 also listen on that address) |

### Display (`3C`)

The unit controls every segment of a CC-Ease. The digits have the usual
segments A to G (01 to 40). Digits 1 to 4 are the clock, 5 is the level, 6 to 8
are a value with a point before digit 8.

| Byte | 01 to 40 | 80 |
| --- | --- | --- |
| 1 | weekdays, 01 Saturday to 40 Friday | colon of the clock |
| 2 | digit 1 (01 segments A, D, E and G, 02 B, 04 C), 08 AUTO, 10 MANUAL, 20 FILTER, 40 I (internal filter) | E (external filter) |
| 3 | digit 2 | fan |
| 4 | digit 3 | kitchen hood |
| 5 | digit 4 | preheating |
| 6 | digit 5: level 1, 2, 3 or A (absent) | frost |
| 7 | digit 6 | EWT |
| 8 | digit 7 | post-heating |
| 9 | digit 8: `78` "t" = a time delay runs; "A" (would be `77`) = a sensor changes the level, says the manual, not seen yet. Key presses are sent then as well | point |
| 10 | 01 degree sign, 02 bypass, 04 X1, 08 X2, 10 X3, 20 house, 40 supply air | exhaust air |

A ComfoSense draws its own display and keeps its own clock and mode. The unit
still sends `3C`, but with MANUAL in every mode and the clock at Saturday 0:00
(ComfoAir 160 and Wernig G90-380, both with a ComfoSense 67).

Recorded on the ComfoAir 160 (v1.40) while the ComfoSense 67 was used:

| At the ComfoSense | Digits 5 to 8 in `3C` | Also |
| --- | --- | --- |
| Party timer | `4F 00 00 78`, "3  t" | `CE` keeps the level chosen before, both fans go to the percentage of High. Choosing level A at the panel ended it at once |
| INIT (commissioning) | `06 54 50 00`, "InR" | the unit goes to Absent. Started with the two keys of a CC-Ease (`37`) instead, it kept its level. It ends INIT by itself after 30 minutes, says the manual |
| FAN menu | unchanged | byte 10 goes from both (`E0`) to exhaust only (`A0`), supply only (`60`) and back to both. `CE` keeps the stored percentages, only the present one of the stopped fan is 0. The selection stays when the level changes |

### Key presses (`37`)

A CC-Ease has no commands for most of its functions. It reports how long a key
is held, and the unit works out what that means. The
[ca350-mqtt-bridge](https://github.com/pepo83/ha-app-ca350-mqtt-bridge) sends
these pairs to a ComfoAir 350:

| Function | First frame | Second frame |
| --- | --- | --- |
| Mode key, short: next fan selection | `00 06 00 00 00 00 02` | `00 0C 00 00 00 00 03` |
| Mode key, long: reset the filter warning (on some units only while it is on) | `00 80 00 00 00 00 02` | `00 C0 00 00 00 00 03` |
| Fan key, short: boost off (on a ComfoAir 160 on and off in turn) | `06 00 00 00 00 00 02` | `0C 00 00 00 00 00 03` |
| Fan key, long: boost on | `80 00 00 00 00 00 02` | `C0 00 00 00 00 00 03` |
| Clock key, short: AUTO or MANUAL | `00 00 06 00 00 00 02` | `00 00 0C 00 00 00 03` |

On the G90-380 with a ComfoSense 67 the bridge can switch a boost on and off
too. It cannot end a boost that the ComfoSense's party timer or the bathroom
switch started, and the ComfoSense soon goes back from AUTO to MANUAL. On a
ComfoAir 160 the component ended a boost of the party timer both times it was tried,
after 8 to 9 seconds, so by the key and not by the level.

[hass-comfoair](https://github.com/devsnek/hass-comfoair) presses the mode key
with a single frame (value `01`, status `00`) and sends zeros 3 seconds later.
[zehnder-comfoair-ha](https://github.com/gunzebe/zehnder-comfoair-ha) resets the
filter warning with a single `00 82 00 00 00 00 00`.

This component sends one frame per press for [boost ventilation and the fan
selection](controls.md#boost-ventilation-and-single-fans), `06` for a short and
`C0` for a long press, and then three frames of zeros in case some get lost, all
with status `03`. Keys nobody has tried and key pairs are listed under [open
points](open-points.md#keys).

Measured on a ComfoAir 160 (v1.40) with a ComfoSense 67, sent from the RS232
port in the mode "panel only" (`9C 02`):

| Sent | What the unit did |
| --- | --- |
| No key (zeros, `03`) | `3C` after about 40 ms, 3 of 3 times |
| Mode key, `06` | one step per press: both, exhaust only, supply only, both. The display followed after 0.7 to 0.9 s, the level stayed |
| `balance_select`: exhaust only, supply only, both | each reached with the display. At Absent the supply fan went from 1600 to below 100 rpm within 27 s. A level chosen meanwhile changed the speed of the running fan only. The ComfoSense showed the selection correctly |
| Fan key, `C0` | boost on, in the display after 0.4 s, both fans at the percentage of High. `CE` kept the level Absent |
| Fan key, `06`, without a boost | boost on as well, after 0.7 s. So the short press switches between on and off, as the user manual with a CC-Ease says: pressed once on, pressed twice off |
| `boost_ventilation` switched off | boost off after 8.6 s. The level (`99 01`, the one the unit had) had no effect for 7.4 s; whether the unit received it was not recorded. Then the fan key (`06`) ended the boost after 0.8 s. One test |

## Radio

Zehnder remotes, CO2 sensors and fans talk over an nRF905 radio on 868.4 MHz.
The wall panel receives and sends, the unit handles the telegrams. Two messages
carry them over the serial line: `39` from the panel to the unit and `40` from
the unit to the panel. `E6` says whether the unit has an RF module, perhaps meaning
only one on its own board.

A telegram has 16 bytes: receiver type and ID, sender type and ID, lifetime,
command, number of data bytes, 9 data bytes. "?" marks guesses of the
[radio project](https://github.com/eelcohn/ZehnderComfoair).

- Types: `00` all, `01` fan, `03` remote, `12` ComfoAir (seen in `40`),
  `16` timer remote, `18` CO2 sensor.
- Commands: `01` set voltage, `02` set speed, `03` set timer (speed, minutes),
  `04` join the network with this address (?), `05` reply to `02` or `03` (?),
  `06` main unit open for linking (its network address), `07` settings now
  (speed, voltage, timer), `0B` linked, `0C` remote wants to link, `0D` and
  `10` query, `1D` reply to `01` (?).

Devices are linked on the address A55A5AA5. In the air a telegram is GFSK at
100 000 symbols per second, Manchester coded, with the 4 address bytes in front
and a CRC-16 behind.

## Combiflow

| Command | Length | Data |
| --- | --- | --- |
| `4B` Combiflow to unit, answered by `4A` | 3 | slow down by %, speed up by %, faults (01 F1, 02 F2, ...) |
| `4C` unit to Combiflow | 2 | exhaust % without the Combiflow's correction, 01 filter full |

## Never send these

The recorder knows these messages by name. The component never sends them.

- **Test mode** (`01`, ended by `19`) lets the PC drive the unit directly. `05`
  switches the relays (byte 1: 01 preheater, 02 triac of the preheater, 04 EWT supply,
  08 EWT direction, 10 kitchen hood, 20 fault) and the filter LED (byte 2: 01), `07` sets
  supply %, exhaust % and post-heating % (+80 for PWM), `09` moves the bypass and the
  preheating valve (1 open, 0 closed; never send the valve value 3, stop). These three
  work only in test mode. It is neither INIT, which the unit runs by itself, nor an
  RS232 mode (`9B`).
- **Bootloader** (`65`, ended by `73`): `6F` writes 64 bytes of the program memory
  (then the address, 3 bytes, high byte first), answered by `70` (01 written, 02 error,
  04 address out of range, 08 incomplete block), `71` with the address reads 64 bytes
  (`72`). A failed write can leave the unit without working firmware.

## Where the sources disagree

| Topic | |
| --- | --- |
| Fan speed (`0C`) | German description, FHEM and this component: 1 875 000 / period. Dutch list: 937 500 / period, half as fast |
| EWT unregulated (`D6`, `D7`) | German description: 2. Dutch list and the manuals of the ComfoAir 180 (P60): 3. `ewt_select` has an option for each |
| Frost protection level (`E2`) | All sources count from 1, but the panel's P52 counts from 0: the value on the line is P52 + 1 |
| Frost minutes (`E2`) | German description: minutes. Dutch list: "freezing degrees". On the tested ComfoAir 160 the value stayed 0, even while [frost protection](#frost-protection) had stopped the supply fan. So it is of no use there |
| Heat recovery input (`04`) | German description: heat recovery. Dutch list: switch the heat recovery off |
| Temperatures in `EC`, `ED`, `EA` | The two descriptions do not say °C*. hass-comfoair, openHAB and [hacomfoairmqtt](https://github.com/adorobis/hacomfoairmqtt) read and write `EC` and `ED` as °C*. Two ComfoAir 350 and a ComfoAir 160 report 7 and 23 as the limits in `EC`, which fits plain °C (read as °C*, the 7 would be -16.5 °C), so the component uses plain °C. A unit set by one of these programs can hold values such as 40 and 60 |

Some units (G90-300, WHR 950, ComfoAir 350 Luxe) use the same frames on RS485
with other messages, `82` to `8B`, each request answered by the number before
(`85` by `84`). Never send `83`:
[on one unit](https://community.home-assistant.io/t/18473/60) it stopped the fans
until the power was cut.

## Sources

- `registers.h` of [the original](https://github.com/wichers/esphome-comfoair), mostly by Sven Arends: the
  messages with their bytes
- *Protokollbeschreibung Zehnder ComfoAir* (German, 25 December 2012),
  <http://www.see-solutions.de/sonstiges/Protokollbeschreibung_ComfoAir.pdf>
- Message list "CA350 Luxe V3.23" (Dutch) and captures of a ComfoAir 350 with a
  CC-Ease in
  [wichers/esphome-comfoair#113](https://github.com/wichers/esphome-comfoair/issues/113)
- Home Assistant community: captures of a
  [WHR 930](https://community.home-assistant.io/t/18473/57), a
  [ComfoAir 550](https://community.home-assistant.io/t/173243/689), a
  [ComfoAir 350 with a CC-Ease](https://community.home-assistant.io/t/173243/855)
  and a
  [Wernig G90-380 with a ComfoSense 67](https://community.home-assistant.io/t/173243/893)
- FHEM module `98_ComfoAir.pm`,
  [hass-comfoair](https://github.com/devsnek/hass-comfoair) (names of the frost
  protection levels),
  [openHAB](https://www.openhab.org/addons/bindings/comfoair/) (names of the
  active functions),
  [ca350-mqtt-bridge](https://github.com/pepo83/ha-app-ca350-mqtt-bridge) (key
  presses), [ZehnderComfoair](https://github.com/eelcohn/ZehnderComfoair)
  (radio)
- Zehnder manuals of the ComfoAir 550 and the ComfoControl Luxe (P52), and the page
  [ComfoAir 350 EASE Bedieneinheit](https://zehnder-systems-de.zendesk.com/hc/de/articles/10067939144989-ComfoAir-350-EASE-Bedieneinheit)
  (German: P20, P29, P53 to P64 with their limits)
- Zehnder manuals of the ComfoAir 160 for users and installers, with a CC-Ease and
  with a ComfoSense, its data sheet, and the manual of the ComfoSense
