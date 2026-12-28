# ComfoAir Unleashed 1.0.0

Read and control an older Zehnder ComfoAir ventilation unit from Home Assistant, with an ESP32 on its RS232 port. This is the first published version.

**Tested on a ComfoAir 160 only. Do you have another model? [Please tell us what works](https://github.com/Juxi98/comfoair-unleashed/issues/new?template=unit.yml).** The number 1.0.0 means that the names of the options stay as they are. It does not mean that every model was tested.

Built on [wichers/esphome-comfoair](https://github.com/wichers/esphome-comfoair) by [wichers](https://github.com/wichers) and the contributors there.

- [How to install it](https://github.com/Juxi98/comfoair-unleashed#installation), with [four levels](https://github.com/Juxi98/comfoair-unleashed#3-choose-a-level) from easy to developer. There is no ready-made firmware: ESPHome builds it with your own board, pins and secrets.
- [What is new compared with the original](https://github.com/Juxi98/comfoair-unleashed#what-is-new-compared-with-the-original)
- [All values and settings](https://github.com/Juxi98/comfoair-unleashed/blob/main/doc/entities.md)

## Tested

On a Zehnder ComfoAir 160 (firmware v1.40) with a ComfoSense 67 and an ESP32 on the RS232 port, in December 2026. Used there: level, fan speeds, single fans, boost and its duration, Off, comfort temperature, filter interval, frost protection level, unit size, bypass installed, self-test, INIT, panel lock and the recorder. Only checked in software tests: the fan speeds right after a change of the unit size, and a single fan at 0 % together with `climate_off_mode`.

Not tested on hardware: the four levels as a whole, every other model, all accessories, the keys of a CC-Ease except fan and mode, some values of the display such as `time_delay_active`, `filter_weeks_remaining`, `key_status`, `proxy_uart`, `tap_uart`, writing the installer options (except the unit size, the frost protection level and the bypass) and the priority (P58), and the resets of the filter hours, of the faults and of all settings. Read [controls](https://github.com/Juxi98/comfoair-unleashed/blob/main/doc/controls.md) before you use boost ventilation or a single fan, above all in a house with a stove or open fireplace.

Known: the tested unit ignores a change of the left or right type (`type_select`) and the RS232 mode "PC only".

If you change two of the delays (P20 to P27) shortly after one another, the first change can get lost. Wait two minutes between them.
