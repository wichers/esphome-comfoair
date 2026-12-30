# Integration option inventory

Generated from the two component registrations. This records names and policy, **not** device support or identical semantics.
The climate entity and its level/temperature controls are separate from these optional entities.
See the [device and release gates](integration-unleashed.md) and the [fork option reference](../profiles/unleashed/doc/entities.md).

- Main driver on this branch: 112 optional entity keys, including 2 experimental temperature-ratio candidates.
- Imported profile: 245 optional entity keys; 110 names shared.

| YAML entity key | Main driver on this branch | Imported profile | Imported profile gate |
| --- | --- | --- | --- |
| `analog_input_1` | — | sensor | Observation; model evidence required |
| `analog_input_1_direction` | — | select | Full write behavior in fake UART only |
| `analog_input_1_enabled` | — | switch | Full write behavior in fake UART only |
| `analog_input_1_exhaust_demand` | — | sensor | Observation; model evidence required |
| `analog_input_1_maximum` | — | number | Full write behavior in fake UART only |
| `analog_input_1_minimum` | — | number | Full write behavior in fake UART only |
| `analog_input_1_mode` | — | select | Full write behavior in fake UART only |
| `analog_input_1_setpoint` | — | number | Full write behavior in fake UART only |
| `analog_input_1_supply_demand` | — | sensor | Observation; model evidence required |
| `analog_input_1_voltage` | — | sensor | Observation; model evidence required |
| `analog_input_2` | — | sensor | Observation; model evidence required |
| `analog_input_2_direction` | — | select | Full write behavior in fake UART only |
| `analog_input_2_enabled` | — | switch | Full write behavior in fake UART only |
| `analog_input_2_exhaust_demand` | — | sensor | Observation; model evidence required |
| `analog_input_2_maximum` | — | number | Full write behavior in fake UART only |
| `analog_input_2_minimum` | — | number | Full write behavior in fake UART only |
| `analog_input_2_mode` | — | select | Full write behavior in fake UART only |
| `analog_input_2_setpoint` | — | number | Full write behavior in fake UART only |
| `analog_input_2_supply_demand` | — | sensor | Observation; model evidence required |
| `analog_input_2_voltage` | — | sensor | Observation; model evidence required |
| `analog_input_3` | — | sensor | Observation; model evidence required |
| `analog_input_3_direction` | — | select | Full write behavior in fake UART only |
| `analog_input_3_enabled` | — | switch | Full write behavior in fake UART only |
| `analog_input_3_exhaust_demand` | — | sensor | Observation; model evidence required |
| `analog_input_3_maximum` | — | number | Full write behavior in fake UART only |
| `analog_input_3_minimum` | — | number | Full write behavior in fake UART only |
| `analog_input_3_mode` | — | select | Full write behavior in fake UART only |
| `analog_input_3_setpoint` | — | number | Full write behavior in fake UART only |
| `analog_input_3_supply_demand` | — | sensor | Observation; model evidence required |
| `analog_input_3_voltage` | — | sensor | Observation; model evidence required |
| `analog_input_4` | — | sensor | Observation; model evidence required |
| `analog_input_4_direction` | — | select | Full write behavior in fake UART only |
| `analog_input_4_enabled` | — | switch | Full write behavior in fake UART only |
| `analog_input_4_exhaust_demand` | — | sensor | Observation; model evidence required |
| `analog_input_4_maximum` | — | number | Full write behavior in fake UART only |
| `analog_input_4_minimum` | — | number | Full write behavior in fake UART only |
| `analog_input_4_mode` | — | select | Full write behavior in fake UART only |
| `analog_input_4_setpoint` | — | number | Full write behavior in fake UART only |
| `analog_input_4_supply_demand` | — | sensor | Observation; model evidence required |
| `analog_input_4_voltage` | — | sensor | Observation; model evidence required |
| `auto_mode_active` | — | binary_sensor | Observation; model evidence required |
| `balance_select` | — | select | Full write behavior in fake UART only |
| `bathroom_switch_2_input` | binary_sensor | binary_sensor | Observation; model evidence required |
| `bathroom_switch_input` | binary_sensor | binary_sensor | Observation; model evidence required |
| `bathroom_switch_off_delay` | — | number | Full write behavior in fake UART only |
| `bathroom_switch_off_delay_minutes` | sensor | sensor | Observation; model evidence required |
| `bathroom_switch_on_delay` | — | number | Full write behavior in fake UART only |
| `bathroom_switch_on_delay_minutes` | sensor | sensor | Observation; model evidence required |
| `boost_ventilation` | — | switch | Full write behavior in fake UART only |
| `boost_ventilation_active` | — | binary_sensor | Observation; model evidence required |
| `boost_ventilation_minutes` | sensor | sensor | Observation; model evidence required |
| `boost_ventilation_time` | — | number | Full write behavior in fake UART only |
| `bootloader_version` | text_sensor | text_sensor | Observation; model evidence required |
| `bypass_correction` | sensor | sensor | Observation; model evidence required |
| `bypass_factor` | sensor | sensor | Observation; model evidence required |
| `bypass_installed` | — | switch | Full write behavior in fake UART only |
| `bypass_open_hours` | sensor | sensor | Observation; model evidence required |
| `bypass_present` | binary_sensor | binary_sensor | Observation; model evidence required |
| `bypass_step` | sensor | sensor | Observation; model evidence required |
| `bypass_valve` | sensor | sensor | Observation; model evidence required |
| `bypass_valve_open` | binary_sensor | binary_sensor | Observation; model evidence required |
| `cc_ease_display` | text_sensor | — | — |
| `cc_ease_display_raw` | text_sensor | — | — |
| `cc_ease_version` | text_sensor | text_sensor | Observation; model evidence required |
| `cc_luxe_version` | text_sensor | text_sensor | Observation; model evidence required |
| `changed_frame` | — | text_sensor | Raw diagnostics opt-in; read-all actively polls |
| `clock_key` | — | button | Full write behavior in fake UART only |
| `combiflow_exhaust_level` | — | sensor | Observation; model evidence required |
| `combiflow_filter_full` | — | binary_sensor | Observation; model evidence required |
| `comfort_temperature_number` | — | number | Basic write opt-in (12–29 °C) |
| `component_version` | text_sensor | text_sensor | Observation; model evidence required |
| `connected` | binary_sensor | binary_sensor | Observation; model evidence required |
| `connector_board_version` | text_sensor | text_sensor | Observation; model evidence required |
| `cooling_condenser_temperature` | — | sensor | Observation; model evidence required |
| `cooling_evaporator_temperature` | — | sensor | Observation; model evidence required |
| `cooling_fan_speed_up` | — | sensor | Observation; model evidence required |
| `cooling_faults` | — | text_sensor | Observation; model evidence required |
| `cooling_outlet_temperature` | — | sensor | Observation; model evidence required |
| `cooling_status` | — | sensor | Observation; model evidence required |
| `cooling_version` | — | text_sensor | Observation; model evidence required |
| `enthalpy_coefficient` | — | sensor | Observation; model evidence required |
| `enthalpy_humidity` | — | sensor | Observation; model evidence required |
| `enthalpy_present` | binary_sensor | binary_sensor | Observation; model evidence required |
| `enthalpy_select` | — | select | Full write behavior in fake UART only |
| `enthalpy_temperature` | sensor | sensor | Observation; model evidence required |
| `enthalpy_timer` | — | sensor | Observation; model evidence required |
| `error_active` | — | binary_sensor | Observation; model evidence required |
| `error_reset` | button | button | Full write behavior in fake UART only |
| `error_status` | text_sensor | text_sensor | Observation; model evidence required |
| `ewt_high_temperature` | — | number | Full write behavior in fake UART only |
| `ewt_low_temperature` | — | number | Full write behavior in fake UART only |
| `ewt_present` | binary_sensor | binary_sensor | Observation; model evidence required |
| `ewt_select` | — | select | Full write behavior in fake UART only |
| `ewt_sensor_present` | — | binary_sensor | Observation; model evidence required |
| `ewt_speed_up` | — | number | Full write behavior in fake UART only |
| `ewt_temperature` | sensor | sensor | Observation; model evidence required |
| `exhaust_air_sensor_present` | — | binary_sensor | Observation; model evidence required |
| `exhaust_air_temperature` | sensor | sensor | Observation; model evidence required |
| `exhaust_fan_speed` | sensor | sensor | Observation; model evidence required |
| `exhaust_fan_speed_rpm` | sensor | sensor | Observation; model evidence required |
| `external_filter_full` | — | binary_sensor | Observation; model evidence required |
| `external_filter_input` | binary_sensor | binary_sensor | Observation; model evidence required |
| `extractor_hood_switch_off_delay` | — | number | Full write behavior in fake UART only |
| `extractor_hood_switch_off_delay_minutes` | sensor | sensor | Observation; model evidence required |
| `fan_key` | — | button | Full write behavior in fake UART only |
| `filter_hours` | sensor | sensor | Observation; model evidence required |
| `filter_reset` | button | button | Full write behavior in fake UART only |
| `filter_status` | text_sensor | text_sensor | Observation; model evidence required |
| `filter_status_full` | binary_sensor | binary_sensor | Observation; model evidence required |
| `filter_warning_interval` | — | number | Full write behavior in fake UART only |
| `filter_warning_weeks` | sensor | sensor | Observation; model evidence required |
| `filter_weeks_remaining` | — | sensor | Observation; model evidence required |
| `fireplace_installed` | — | switch | Full write behavior in fake UART only |
| `fireplace_present` | binary_sensor | binary_sensor | Observation; model evidence required |
| `firmware_version` | text_sensor | text_sensor | Observation; model evidence required |
| `frame_catalogue` | — | button | Raw diagnostics opt-in; read-all actively polls |
| `frame_log` | — | select | Raw diagnostics opt-in; read-all actively polls |
| `frost_protection_active` | binary_sensor | binary_sensor | Observation; model evidence required |
| `frost_protection_hours` | sensor | sensor | Observation; model evidence required |
| `frost_protection_level` | text_sensor | text_sensor | Observation; model evidence required |
| `frost_protection_minutes` | sensor | sensor | Observation; model evidence required |
| `frost_protection_select` | — | select | Full write behavior in fake UART only |
| `frost_symbol_active` | — | binary_sensor | Observation; model evidence required |
| `heat_recovery_efficiency` | sensor (experimental only) | sensor | Observation; model evidence required |
| `heat_recovery_input` | binary_sensor | binary_sensor | Observation; model evidence required |
| `init_mode` | — | switch | Full write behavior in fake UART only |
| `init_mode_active` | — | binary_sensor | Observation; model evidence required |
| `intake_fan_speed` | sensor | sensor | Observation; model evidence required |
| `intake_fan_speed_rpm` | sensor | sensor | Observation; model evidence required |
| `internal_filter_full` | — | binary_sensor | Observation; model evidence required |
| `key_status` | — | text_sensor | Observation; model evidence required |
| `kitchen_hood_installed` | — | switch | Full write behavior in fake UART only |
| `kitchen_hood_present` | binary_sensor | binary_sensor | Observation; model evidence required |
| `kitchen_hood_sensor_present` | — | binary_sensor | Observation; model evidence required |
| `kitchen_hood_speed_up` | — | number | Full write behavior in fake UART only |
| `kitchen_hood_switch_input` | binary_sensor | binary_sensor | Observation; model evidence required |
| `kitchen_hood_temperature` | sensor | sensor | Observation; model evidence required |
| `l1_switch_input` | binary_sensor | binary_sensor | Observation; model evidence required |
| `l1_switch_off_delay` | — | number | Full write behavior in fake UART only |
| `l1_switch_off_delay_minutes` | sensor | sensor | Observation; model evidence required |
| `l2_switch_input` | binary_sensor | binary_sensor | Observation; model evidence required |
| `last_error` | text_sensor | text_sensor | Observation; model evidence required |
| `level0_hours` | sensor | sensor | Observation; model evidence required |
| `level1_hours` | sensor | sensor | Observation; model evidence required |
| `level2_hours` | sensor | sensor | Observation; model evidence required |
| `level3_hours` | sensor | sensor | Observation; model evidence required |
| `minus_key` | — | button | Full write behavior in fake UART only |
| `mode_key` | — | button | Full write behavior in fake UART only |
| `motor_current_bypass` | sensor | sensor | Observation; model evidence required |
| `motor_current_preheating` | sensor | sensor | Observation; model evidence required |
| `options_present` | binary_sensor | binary_sensor | Observation; model evidence required |
| `outside_air_sensor_present` | — | binary_sensor | Observation; model evidence required |
| `outside_air_temperature` | sensor | sensor | Observation; model evidence required |
| `p10_active` | binary_sensor | binary_sensor | Observation; model evidence required |
| `p11_active` | binary_sensor | binary_sensor | Observation; model evidence required |
| `p12_active` | binary_sensor | binary_sensor | Observation; model evidence required |
| `p13_active` | binary_sensor | binary_sensor | Observation; model evidence required |
| `p14_active` | binary_sensor | binary_sensor | Observation; model evidence required |
| `p15_active` | binary_sensor | binary_sensor | Observation; model evidence required |
| `p16_active` | binary_sensor | binary_sensor | Observation; model evidence required |
| `p17_active` | binary_sensor | binary_sensor | Observation; model evidence required |
| `p18_active` | binary_sensor | binary_sensor | Observation; model evidence required |
| `p19_active` | binary_sensor | binary_sensor | Observation; model evidence required |
| `p90_active` | binary_sensor | binary_sensor | Observation; model evidence required |
| `p91_active` | binary_sensor | binary_sensor | Observation; model evidence required |
| `p92_active` | binary_sensor | binary_sensor | Observation; model evidence required |
| `p93_active` | binary_sensor | binary_sensor | Observation; model evidence required |
| `p94_active` | binary_sensor | binary_sensor | Observation; model evidence required |
| `p95_active` | binary_sensor | binary_sensor | Observation; model evidence required |
| `p96_active` | binary_sensor | binary_sensor | Observation; model evidence required |
| `p97_active` | binary_sensor | binary_sensor | Observation; model evidence required |
| `panel_clock` | — | text_sensor | Observation; model evidence required |
| `panel_display` | — | text_sensor | Observation; model evidence required |
| `panel_key` | — | text_sensor | Observation; model evidence required |
| `panel_room_temperature` | — | sensor | Observation; model evidence required |
| `panel_version` | — | text_sensor | Observation; model evidence required |
| `plus_key` | — | button | Full write behavior in fake UART only |
| `postheating_installed` | — | switch | Full write behavior in fake UART only |
| `postheating_power` | — | sensor | Observation; model evidence required |
| `postheating_power_i` | — | sensor | Observation; model evidence required |
| `postheating_present` | binary_sensor | binary_sensor | Observation; model evidence required |
| `postheating_pwm_mode` | — | switch | Full write behavior in fake UART only |
| `postheating_pwm_mode_present` | binary_sensor | binary_sensor | Observation; model evidence required |
| `postheating_speed_up` | — | switch | Full write behavior in fake UART only |
| `postheating_speed_up_present` | — | binary_sensor | Observation; model evidence required |
| `postheating_target_temperature` | — | number | Full write behavior in fake UART only |
| `preheating_active` | binary_sensor | binary_sensor | Observation; model evidence required |
| `preheating_history` | — | text_sensor | Observation; model evidence required |
| `preheating_hours` | sensor | sensor | Observation; model evidence required |
| `preheating_installed` | — | switch | Full write behavior in fake UART only |
| `preheating_present` | binary_sensor | binary_sensor | Observation; model evidence required |
| `preheating_state` | binary_sensor | binary_sensor | Observation; model evidence required |
| `preheating_valve` | text_sensor | text_sensor | Observation; model evidence required |
| `priority_select` | — | select | Full write behavior in fake UART only |
| `read_all_data` | — | button | Raw diagnostics opt-in; read-all actively polls |
| `reheating_sensor_present` | — | binary_sensor | Observation; model evidence required |
| `reheating_temperature` | sensor | sensor | Observation; model evidence required |
| `response_age` | sensor | sensor | Observation; model evidence required |
| `return_air_level` | sensor | sensor | Observation; model evidence required |
| `return_air_level_absent` | number | number | Full write behavior in fake UART only |
| `return_air_level_high` | number | number | Full write behavior in fake UART only |
| `return_air_level_low` | number | number | Full write behavior in fake UART only |
| `return_air_level_medium` | number | number | Full write behavior in fake UART only |
| `return_air_sensor_present` | — | binary_sensor | Observation; model evidence required |
| `return_air_temperature` | sensor | sensor | Observation; model evidence required |
| `rf_address` | — | text_sensor | Raw diagnostics opt-in; read-all actively polls |
| `rf_device_id` | — | text_sensor | Raw diagnostics opt-in; read-all actively polls |
| `rf_high_time_long` | — | number | Full write behavior in fake UART only |
| `rf_high_time_long_minutes` | sensor | sensor | Observation; model evidence required |
| `rf_high_time_short` | — | number | Full write behavior in fake UART only |
| `rf_high_time_short_minutes` | sensor | sensor | Observation; model evidence required |
| `rf_input_direction` | — | select | Full write behavior in fake UART only |
| `rf_input_enabled` | — | switch | Full write behavior in fake UART only |
| `rf_input_maximum` | — | number | Full write behavior in fake UART only |
| `rf_input_minimum` | — | number | Full write behavior in fake UART only |
| `rf_input_mode` | — | select | Full write behavior in fake UART only |
| `rf_input_setpoint` | — | number | Full write behavior in fake UART only |
| `rf_learning_mode` | — | binary_sensor | Observation; model evidence required |
| `rf_module_present` | — | binary_sensor | Observation; model evidence required |
| `rf_telegram` | — | text_sensor | Raw diagnostics opt-in; read-all actively polls |
| `rs232_mode_select` | — | select | Full write behavior in fake UART only |
| `running_level` | — | sensor | Observation; model evidence required |
| `second_last_error` | text_sensor | text_sensor | Observation; model evidence required |
| `self_test` | — | button | Full write behavior in fake UART only |
| `sensor_demand_active` | — | binary_sensor | Observation; model evidence required |
| `settings_reset` | — | button | Full write behavior in fake UART only |
| `settings_reset_password` | — | text | Full write behavior in fake UART only |
| `size` | text_sensor | text_sensor | Observation; model evidence required |
| `size_select` | select | select | Full write behavior in fake UART only |
| `summer_mode` | binary_sensor | binary_sensor | Observation; model evidence required |
| `supply_air_efficiency` | sensor (experimental only) | sensor | Observation; model evidence required |
| `supply_air_level` | sensor | sensor | Observation; model evidence required |
| `supply_air_level_absent` | number | number | Full write behavior in fake UART only |
| `supply_air_level_high` | number | number | Full write behavior in fake UART only |
| `supply_air_level_low` | number | number | Full write behavior in fake UART only |
| `supply_air_level_medium` | number | number | Full write behavior in fake UART only |
| `supply_air_sensor_present` | — | binary_sensor | Observation; model evidence required |
| `supply_air_temperature` | sensor | sensor | Observation; model evidence required |
| `supply_fan_active` | binary_sensor | binary_sensor | Observation; model evidence required |
| `sync_fan_levels` | button | button | Full write behavior in fake UART only |
| `temperature_key` | — | button | Full write behavior in fake UART only |
| `third_last_error` | text_sensor | text_sensor | Observation; model evidence required |
| `time_delay_active` | — | binary_sensor | Observation; model evidence required |
| `type` | text_sensor | text_sensor | Observation; model evidence required |
| `type_select` | — | select | Full write behavior in fake UART only |
| `ventilation_level` | sensor | sensor | Observation; model evidence required |
| `weekly_program_keys` | — | button | Full write behavior in fake UART only |
