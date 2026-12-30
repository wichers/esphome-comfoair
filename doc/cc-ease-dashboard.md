# CC Ease panel in Home Assistant

This optional, read-only card shows the **last display frame**, not an independent measurement. You get the panel clock, level, mode/filter, display value and lit icons together. Nothing here sends commands to the unit, changes its polling, or creates new sensors.

![Home Assistant CC Ease panel with a 17:17 clock, manual level 1, 22.0 °C and both air arrows](cc-ease-card-preview.png)

1. Find the entity for [`cc_ease_display_raw`](../README.md#cc-ease-display-optional-unreleased) in **Developer tools → States**. The state should look like `8876870607065B5BBFF7` (20 hexadecimal characters). You need the **raw** sensor, not the human-readable text sensor. If your firmware does not expose it yet, the card alone cannot supply it.
2. On the dashboard choose **Edit → Add card → Manual**. Copy the complete [card YAML](../examples/home-assistant/cc-ease-card.yaml), replace `sensor.cc_ease_display_bytes` with that entity ID in the list at the top, then save. No HACS, JavaScript, helper entities, image files, or HA restart.
3. Watch a normal panel clock change, then compare the clock, level and lit arrows against the physical panel. For example, the real frame above shows **Tue 17:17**, **Level 1**, **MANUAL**, **FILTER I**, **22.0 °C**, fan, bypass, house and both airflow arrows.

A missing, unavailable or malformed sensor shows “No valid display frame available”. An unknown digit or unit stays a question mark rather than guessing; the original payload is printed beneath the panel. A valid but unchanged frame can be old. The colon is shown steadily for readability; the bypass icon follows the last observed blink, **not** a confirmed damper position. This card does not provide fan or boost controls.

**Evidence.** [ChristianGue's CA350 Lux capture and HA prototype](https://github.com/wichers/esphome-comfoair/issues/113#issuecomment-8192042951) and [thk29's photographed ComfoAir 200 display states](https://github.com/wichers/esphome-comfoair/issues/113#issuecomment-8212415983) informed the example; it also follows [Juxi98's segment map](https://github.com/wichers/esphome-comfoair/issues/113#issuecomment-8149931368). The ComfoAir 200 report used a **different firmware**. Celsius and the small boost `t` were observed; Fahrenheit is tested with a constructed payload. Hood, EWT, post-heat, frost and preheat symbols follow the reported map, not physical validation on that 200. This is a readable panel view, not an exact skin for every controller.
