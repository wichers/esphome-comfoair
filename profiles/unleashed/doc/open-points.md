# Open points

What the unit may still be able to do, how sure that is, and how to find out.
Collected for a ComfoAir 160 (v1.40) with a ComfoSense 67. The manuals of the ComfoAir 160 and
of the ComfoSense were read in full, those of other units only in part. Commands are explained in
[protocol](protocol.md).

## Not built, but possible with known commands

| Function | How | How sure |
| --- | --- | --- |
| Level for a set time, then back; not if somebody changed the level meanwhile | `99` and a timer in the ESP | the command works; two other projects do it |
| Boost for a set time | `boost_ventilation` on, wait, off. P27 stays the longest time | on and off work |
| Single fan for a set time | `balance_select` and a timer | `balance_select` works |
| Release a locked panel after a time | `rs232_mode_select`: PC master, wait, Panel | both work on the tested unit. Not known: whether key presses of the ESP work meanwhile |
| End the boost faster than in 9 seconds | short fan key at once, while the display shows a boost | the user manual with a CC-Ease describes it: pressed once on, pressed twice off. Ended a boost of the ESP within 0.8 s, one test. With a boost of the party timer the key works too, but was only tried after the level |
| Show ice in the heat exchanger or a full filter | compare the rpm of a fan with its usual rpm at this percentage | on one ComfoAir 160, 90 % of 541 steady hours were within -3.5 and +2.8 %, and 10 hours above +7 %, all of them after [frost protection](protocol.md#frost-protection). Not shown yet for a filter |
| Warn when a fan stands still although it should run | the percentages in `CE` and the rpm in `0C` | only warn: in frost the unit stops its supply fan on purpose |
| Keep a copy of all settings and show changes | the replies `CA` `CE` `D2` `D6` `E2` `9E` | reading works; do not write whole blocks back untested |
| Cooling on summer nights | lower the comfort temperature `D3` so the unit opens the bypass | the manuals name [the conditions](protocol.md#when-the-bypass-opens); reports of owners contradict each other. Try it in summer mode |

Built, but not tried on a unit that has these parts: the [accessories](accessories.md)
(analog inputs, radio input, ground heat exchanger, post-heating, kitchen hood, enthalpy
exchanger, cooling unit), the values heard from a wall panel or a radio remote control, or sent to a
Combiflow, and most of the [keys](controls.md#keys-init-and-panel-lock). A first test that changes little: on a unit whose analog
input 2 is off, change `analog_input_2_setpoint` by 1 % and back, and look at the reply `9E`. In this project `proxy_uart` and
`tap_uart` have only run in the software tests, never on a real unit.

## Keys

`37` has six keys. The [buttons for them](controls.md#keys-init-and-panel-lock) and `press_key`
hold a key for up to 4.08 seconds, `press_keys` several at once.

| Keys | Function at a CC-Ease | State |
| --- | --- | --- |
| Mode, short | next fan selection | works |
| Fan, short or long | boost | both start it. The short one also ended a running boost, as the manual says, one test |
| Mode, at least 4 s (`FF`) | clear the filter warning, reset faults | works on other units, some only while the warning is on. May set the filter hours to 0 |
| Clock, short | AUTO or MANUAL of the unit, not of the ComfoSense | works on a G90-380, but did not last with a ComfoSense |
| Clock, long | set day and time | not tried |
| Temperature, short | show the comfort temperature for 30 s | not tried. Changes nothing, so it is the best first test of the remaining keys |
| Plus, minus | level up and down, value in a menu | not tried |
| Fan and clock, more than 2 s | weekly program | `weekly_program_keys`, not tried |
| Mode and plus, then plus and minus, more than 2 s | user and installer menus | no button, only `press_keys`: all parameters have commands of their own. Not tried |
| Fan and mode, at least 3 s | INIT on and off | `init_mode`, works on the ComfoAir 160 beside a ComfoSense. Shown in its installer manual with a CC-Ease. If another unit takes them for two single presses, it starts a boost and may set the filter hours to 0 |

Do not guess a key pair: the unit may take a wrong one for two long presses.
Inside the menu P75, holding the clock key for 5 seconds resets all settings.

## Questions and how to settle them

1. **Does the ComfoSense press keys, too?** Log all frames and start the party
   timer, FAN and INIT at the panel. An `ACK x2` that no write of the ESP explains
   is a write command, see [recording](recording.md#log-the-traffic). If there is
   none in three tries, the panel used its usual place for key presses. FAN steps
   in the same order as the mode key, which speaks for keys.
2. **What exactly does it send?** Hear it with
   [`tap_uart`](recording.md#hear-the-wall-panel). This would also show
   what the ComfoSense sends for INIT.
3. **Which commands of the ESP make the panel go to temporary manual?** A boost
   or another fan selection leaves the level in `CE` as it is, so the panel may
   stay in its mode. Watch the arrow at MAN.
4. **Is there a radio in the panel?** The manuals say that a ComfoSense has one
   and that P893 (1 on, 0 off) switches it. `E6` reports none on the tested unit, but
   may only mean a module on the unit's own board.
   If there is one, try the harmless query first: `39` with command `0D`.
   Setting a level with minutes by `39` is only a guess so far.
5. **What do the bytes without description mean?** The frame log "Changes" shows
   when one of them changes: `CE` 13 and 14, `98` 7, `E0` 3 and 5.
6. **Does `E2` report frost protection while the unit slows the supply fan down?**
   Record `frost_protection_active`, `p95_active` and `frost_symbol_active` with both fan
   percentages in a night below -5 °C, and look at STATE at a ComfoSense. If they
   stay off, compare the two percentages instead: with both fans
   selected and the same percentages set for a level, supply far below exhaust for
   more than half an hour means that
   [frost protection](protocol.md#frost-protection) is at work.
7. **How fast does the unit report new delays?** If it still shows the old ones at the next
   read, the component takes them for current, and the first of two changes of P20 to P27 within
   24 seconds gets lost (up to 38 with accessories). The fan percentages
   are protected against that, the delays are not yet. Change P21, then P22 two seconds later, and
   look at both after a minute.
8. **Do running fans follow a new percentage without a change of the level?** So far only seen
   from standing to 15 % at Absent. Change the percentage of the level that runs by 10 and watch
   the rpm for a minute.

Without a ComfoSense or CC-Ease the unit may not start:
[one owner](https://community.home-assistant.io/t/173243/853) of a ComfoAir 160
reports a fault. Do not unplug the panel to try it.

## Not worth the risk

- **Trying unknown command numbers.** About 75 are left. `83` stopped the fans of
  another unit until the power was cut.
- **Bootloader and test mode**, see [never send
  these](protocol.md#never-send-these).
- **Asking `33` or sending `35` all the time next to a panel.** The unit hands out
  its answers in turn, so the panel would probably miss some.
- **Writing `D7` or `ED` for parts that are not there.** The unit stores them, and
  cutting the power does not undo it.
