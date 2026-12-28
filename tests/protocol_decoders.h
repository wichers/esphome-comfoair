#pragma once

#include "protocol_support.h"

// Synthetic payloads based on registers.h. These are not captured unit traffic.
inline void decoder_rejects_all_short_payloads()
{
  using namespace esphome;
  DecoderFixture fixture;
  auto &component = fixture.component;
  // Every supported response rejects each shorter length before reading fields.
  const std::pair<uint8_t, uint8_t> minimums[] = {{RES_GET_BOOTLOADER_VERSION, 3},
                                                  {RES_GET_FIRMWARE_VERSION, 3},
                                                  {RES_GET_CONNECTOR_BOARD_VERSION, 2},
                                                  {RES_GET_FAN_STATUS, 6},
                                                  {RES_GET_VALVE_STATUS, 4},
                                                  {RES_GET_TEMPERATURE_STATUS, 4},
                                                  {RES_GET_BYPASS_CONTROL_STATUS, 7},
                                                  {RES_GET_SENSOR_DATA, 1},
                                                  {RES_GET_VENTILATION_LEVEL, 12},
                                                  {RES_GET_FAULTS, 9},
                                                  {RES_GET_TEMPERATURES, 9},
                                                  {RES_GET_STATUS, 11},
                                                  {RES_GET_OPERATION_HOURS, 20},
                                                  {RES_GET_PREHEATING_STATUS, 6},
                                                  {RES_GET_TIME_DELAY, 8}};
  for (const auto &entry : minimums)
  {
    for (uint8_t length = 0; length < entry.second; length++)
    {
      // Deliberately exact-sized storage: sanitizers catch reads past the payload.
      std::vector<uint8_t> message(3 + length, 0);
      message[1] = entry.first;
      message[2] = length;
      CHECK(!component.parseRxMessage_(message.data()));
    }
  }
}

inline void decoder_reads_versions()
{
  using namespace esphome;
  DecoderFixture fixture;
  auto &component = fixture.component;
  // Versions arrive after dump_config at boot; each is logged once on arrival.
  CHECK(!component.bootloader_version_received_ && !component.firmware_version_received_ &&
        !component.connector_board_version_received_);
  fixture.decode(RES_GET_BOOTLOADER_VERSION, {3, 70, 32});
  fixture.decode(RES_GET_FIRMWARE_VERSION, {3, 71, 33});
  fixture.decode(RES_GET_CONNECTOR_BOARD_VERSION, {2, 12});
  CHECK(component.bootloader_version_[1] == 70);
  CHECK(component.firmware_version_[2] == 33);
  CHECK(component.connector_board_version_[1] == 12);
  CHECK(component.bootloader_version_received_ && component.firmware_version_received_ &&
        component.connector_board_version_received_);

  text_sensor::TextSensor bootloader, firmware, connector, ease, luxe;
  component.set_bootloader_version(&bootloader);
  component.set_firmware_version(&firmware);
  component.set_connector_board_version(&connector);
  component.set_cc_ease_version(&ease);
  component.set_cc_luxe_version(&luxe);
  CHECK(!bootloader.has_state() && !firmware.has_state() && !connector.has_state() && !ease.has_state() &&
        !luxe.has_state());
  auto decode_wire = [&](uint8_t command, const std::vector<uint8_t> &data)
  {
    fixture.uart.output.clear();
    receive(component, fixture.uart, wire_frame(command, data));
    CHECK(fixture.uart.output == wire_ack); // diagnostics add no response or control TX
  };
  decode_wire(RES_GET_BOOTLOADER_VERSION, {3, 70, 32, 'C', 'A', '1', '6', '0', ' ', ' ', ' ', ' ', ' '});
  CHECK(bootloader.state == "CA160 v3.70 b32");
  decode_wire(RES_GET_FIRMWARE_VERSION, {1, 40, 0, 'C', 'A', '1', '6', '0', 0x00, 0xFF, 0x00, 0xFF, 0xFF});
  CHECK(firmware.state == "CA160 v1.40 b0");
  decode_wire(RES_GET_CONNECTOR_BOARD_VERSION, {2, 12, 'C', 'o', 'n', 'n', 'e', 'c', 't', 'o', 'r', ' ', 0x27, 0x10});
  CHECK(connector.state == "Connector v2.12" && ease.state == "v2.07" && luxe.state == "v1.00");

  // Lengths are allowed to shrink or grow. A partial label isn't a known name.
  for (size_t length = 3; length < 13; length++)
  {
    std::vector<uint8_t> truncated_name(length, 'X');
    truncated_name[0] = 4;
    truncated_name[1] = 9;
    truncated_name[2] = 1;
    decode_wire(RES_GET_BOOTLOADER_VERSION, truncated_name);
    CHECK(bootloader.state == "v4.09 b1" && component.bootloader_version_[3] == 0);
    decode_wire(RES_GET_FIRMWARE_VERSION, truncated_name);
    CHECK(firmware.state == "v4.09 b1" && component.firmware_version_[3] == 0);
  }
  for (size_t length = 2; length < 14; length++)
  {
    std::vector<uint8_t> data(length, 'X');
    data[0] = 2;
    data[1] = 25;
    if (length == 13)
      data[12] = 0x31;
    decode_wire(RES_GET_CONNECTOR_BOARD_VERSION, data);
    CHECK(connector.state == (length >= 12 ? "XXXXXXXXXX v2.25" : "v2.25"));
    CHECK(ease.state == (length == 13 ? "v3.01" : "Unknown") && luxe.state == "Unknown");
  }
  decode_wire(RES_GET_CONNECTOR_BOARD_VERSION, {2, 12, 'C', 0, 'X', ' ', ' ', ' ', ' ', ' ', ' ', ' ', 0, 0xFF});
  CHECK(connector.state == "v2.12" && ease.state == "Unknown" && luxe.state == "Unknown");
  decode_wire(RES_GET_FIRMWARE_VERSION, {1, 40, 0, 'C', 0x1B, 'X', ' ', ' ', ' ', ' ', ' ', ' ', ' '});
  CHECK(firmware.state == "v1.40 b0");
  // Unknown revision bytes do not become plausible-looking versions.
  decode_wire(RES_GET_BOOTLOADER_VERSION, {0xFF, 8, 1});
  CHECK(bootloader.state == "Unknown");
  decode_wire(RES_GET_FIRMWARE_VERSION, {1, 0xFF, 0});
  CHECK(firmware.state == "Unknown");
  decode_wire(RES_GET_CONNECTOR_BOARD_VERSION, {0, 0xFF});
  CHECK(connector.state == "Unknown" && ease.state == "Unknown" && luxe.state == "Unknown");

  // All too-short responses still get the pre-existing transport ACK but cannot publish.
  for (const auto &entry : std::initializer_list<std::pair<uint8_t, uint8_t>>{
           {RES_GET_BOOTLOADER_VERSION, 3}, {RES_GET_FIRMWARE_VERSION, 3}, {RES_GET_CONNECTOR_BOARD_VERSION, 2}})
    for (uint8_t length = 0; length < entry.second; length++)
    {
      decode_wire(entry.first, std::vector<uint8_t>(length, 1));
      CHECK(bootloader.state == "Unknown" && firmware.state == "Unknown" && connector.state == "Unknown");
    }

  // A damaged complete wire frame and an incomplete frame are not observations.
  auto damaged = wire_frame(RES_GET_FIRMWARE_VERSION, {9, 1, 1});
  damaged[damaged.size() - 3] ^= 0x40; // checksum
  fixture.uart.output.clear();
  receive(component, fixture.uart, damaged);
  CHECK(fixture.uart.output.empty() && firmware.state == "Unknown");
  auto incomplete = wire_frame(RES_GET_BOOTLOADER_VERSION, {9, 1, 1});
  incomplete.resize(incomplete.size() - 1);
  receive(component, fixture.uart, incomplete);
  CHECK(fixture.uart.output.empty() && bootloader.state == "Unknown");
}

inline void diagnostics_forward_before_callbacks()
{
  using namespace esphome;
  using namespace esphome::comfoair;
  for (uint8_t command :
       {RES_GET_BOOTLOADER_VERSION, RES_GET_FIRMWARE_VERSION, RES_GET_CONNECTOR_BOARD_VERSION, RES_GET_FAULTS})
  {
    for (bool owned : {false, true})
    {
      TestUART unit, panel;
      TestComfoAir component;
      component.set_uart_parent(&unit);
      component.set_proxy_uart_component(&panel);
      text_sensor::TextSensor observation;
      switch (command)
      {
      case RES_GET_BOOTLOADER_VERSION:
        component.set_bootloader_version(&observation);
        break;
      case RES_GET_FIRMWARE_VERSION:
        component.set_firmware_version(&observation);
        break;
      case RES_GET_CONNECTOR_BOARD_VERSION:
        component.set_connector_board_version(&observation);
        break;
      default:
        component.set_last_error(&observation);
        break;
      }
      component.setup();
      const uint8_t requested = command - 1;
      if (owned)
      {
        const auto request = wire_frame(requested, {});
        receive(component, panel, request);
        CHECK(unit.output == request && component.bus_owner_ == TestComfoAir::BusOwner::PROXY);
        unit.output.clear();
        receive(component, unit, wire_ack); // intermediate ACK does not release read ownership
        CHECK(panel.output == wire_ack && component.bus_owner_ == TestComfoAir::BusOwner::PROXY);
        panel.output.clear();
      }
      const auto frame = wire_frame(command, command == RES_GET_FAULTS ? std::vector<uint8_t>{0, 0, 1, 0, 0, 0, 0, 0, 0}
                                                                       : std::vector<uint8_t>{1, 40, 0});
      int callback_calls = 0;
      observation.add_on_state_callback(
          [&](const std::string &state)
          {
            ++callback_calls;
            CHECK(state == (command == RES_GET_FAULTS                    ? "A1"
                            : command == RES_GET_CONNECTOR_BOARD_VERSION ? "v1.40"
                                                                         : "v1.40 b0"));
            CHECK(panel.output == frame);
            CHECK(unit.output == wire_ack); // display ACK already forwarded, no new local command yet
            test_clock::advance(650);       // a slow automation cannot preempt the in-flight response
            component.set_level(2);
          });

      // The response must be mirrored byte-for-byte, including unsolicited
      // frames received while IDLE. No callback or local TX until ACK.
      receive(component, unit, frame);
      CHECK(panel.output == frame && unit.output.empty());
      CHECK(callback_calls == 0 && !observation.has_state());
      test_clock::advance(100);
      component.loop();
      CHECK(callback_calls == 0 && unit.output.empty());

      receive(component, panel, wire_ack);
      auto expected = wire_ack;
      const auto control = wire_frame(CMD_SET_LEVEL, {2});
      expected.insert(expected.end(), control.begin(), control.end());
      CHECK(callback_calls == 1 && observation.has_state());
      CHECK(unit.output == expected && panel.output == frame);
    }
  }
}

inline void diagnostics_waits_for_partial_panel_frame()
{
  using namespace esphome;
  TestUART unit, panel;
  TestComfoAir component;
  component.set_uart_parent(&unit);
  component.set_proxy_uart_component(&panel);
  text_sensor::TextSensor firmware;
  component.set_firmware_version(&firmware);
  component.setup();

  int callbacks = 0;
  firmware.add_on_state_callback(
      [&](const std::string &value)
      {
        ++callbacks;
        CHECK(value == "v1.41 b0"); // latest snapshot, not an earlier one
        CHECK(unit.output == wire_ack);
        component.set_level(2);
      });
  const auto request = wire_frame(CMD_GET_FIRMWARE_VERSION, {});
  const auto first = wire_frame(RES_GET_FIRMWARE_VERSION, {1, 39, 0});
  const auto second = wire_frame(RES_GET_FIRMWARE_VERSION, {1, 40, 0});
  const auto third = wire_frame(RES_GET_FIRMWARE_VERSION, {1, 41, 0});

  // Partial panel request, then an unsolicited complete unit frame. The
  // observer must not run even when the UART queue is empty between bytes.
  receive(component, panel, {request.begin(), request.begin() + 3});
  receive(component, unit, first);
  CHECK(panel.output == first && unit.output.empty() && !firmware.has_state());
  receive(component, unit, second);
  auto mirrored = first;
  mirrored.insert(mirrored.end(), second.begin(), second.end());
  CHECK(panel.output == mirrored && unit.output.empty() && callbacks == 0);
  // Characterize an indefinitely unfinished panel request without inventing
  // a new timeout policy or prematurely running a control callback.
  for (uint8_t i = 0; i < 10; i++)
  {
    test_clock::advance(1000);
    component.loop();
    CHECK(callbacks == 0 && unit.output.empty());
  }
  receive(component, panel, {request.begin() + 3, request.end()});
  CHECK(unit.output == request && callbacks == 0);
  unit.output.clear();
  receive(component, unit, third);
  mirrored.insert(mirrored.end(), third.begin(), third.end());
  CHECK(panel.output == mirrored && callbacks == 0);
  receive(component, panel, wire_ack);
  CHECK(callbacks == 1 && firmware.state == "v1.41 b0");
  auto expected = wire_ack;
  const auto control = wire_frame(CMD_SET_LEVEL, {2});
  expected.insert(expected.end(), control.begin(), control.end());
  CHECK(unit.output == expected);
}

inline void decoder_reads_fans_and_zero_period()
{
  using namespace esphome;
  DecoderFixture fixture;
  auto &component = fixture.component;
  sensor::Sensor intake, exhaust, intake_rpm, exhaust_rpm;
  component.intake_fan_speed = &intake;
  component.exhaust_fan_speed = &exhaust;
  component.intake_fan_speed_rpm = &intake_rpm;
  component.exhaust_fan_speed_rpm = &exhaust_rpm;
  fixture.decode(RES_GET_FAN_STATUS, {35, 45, 0x03, 0xE8, 0x07, 0xD0});
  CHECK(intake.state == 35 && exhaust.state == 45);
  CHECK(intake_rpm.state == 1875 && exhaust_rpm.state == 937);
  fixture.decode(RES_GET_FAN_STATUS, {0, 0, 0, 0, 0, 0});
  CHECK(intake_rpm.state == 0 && exhaust_rpm.state == 0);
}

inline void decoder_restores_bypass_after_undefined()
{
  using namespace esphome;
  DecoderFixture fixture;
  auto &component = fixture.component;
  sensor::Sensor bypass, bypass_current, preheat_current;
  binary_sensor::BinarySensor bypass_open, preheat_open;
  component.bypass_valve = &bypass;
  component.bypass_valve_open = &bypass_open;
  component.preheating_state = &preheat_open;
  component.motor_current_bypass = &bypass_current;
  component.motor_current_preheating = &preheat_current;
  fixture.decode(RES_GET_VALVE_STATUS, {0xFF, 0, 8, 21});
  CHECK(std::isnan(bypass.state) && !bypass_open.has_state());
  CHECK(preheat_open.has_state() && !preheat_open.state);
  CHECK(bypass_current.state == 8 && preheat_current.state == 21);
  fixture.decode(RES_GET_VALVE_STATUS, {100, 1, 12, 34});
  CHECK(bypass.state == 100 && bypass_open.has_state() && bypass_open.state && preheat_open.state);
  CHECK(bypass_current.state == 12 && preheat_current.state == 34);
  fixture.decode(RES_GET_VALVE_STATUS, {0xFF, 2, 10, 13});
  CHECK(std::isnan(bypass.state) && !bypass_open.has_state());
  CHECK(bypass_current.state == 10 && preheat_current.state == 13);
  fixture.decode(RES_GET_VALVE_STATUS, {45, 2, 5, 6});
  CHECK(bypass.state == 45 && bypass_open.has_state() && bypass_open.state);
  fixture.decode(RES_GET_VALVE_STATUS, {0, 2, 0, 0});
  CHECK(bypass.state == 0 && bypass_open.has_state() && !bypass_open.state);
  CHECK(preheat_open.state); // Unknown preheating must not become closed.
}

inline void decoder_reads_bypass_controller()
{
  using namespace esphome;
  DecoderFixture fixture;
  auto &component = fixture.component;
  sensor::Sensor factor, step, correction;
  binary_sensor::BinarySensor summer;
  component.bypass_factor = &factor;
  component.bypass_step = &step;
  component.bypass_correction = &correction;
  component.summer_mode = &summer;
  fixture.decode(RES_GET_BYPASS_CONTROL_STATUS, {0, 0, 10, 20, 30, 0, 1});
  CHECK(factor.state == 10 && step.state == 20 && correction.state == 30);
  CHECK(summer.state);
}

inline void decoder_reads_temperatures_and_presence()
{
  using namespace esphome;
  DecoderFixture fixture;
  auto &component = fixture.component;
  sensor::Sensor outside, supply, returning, exiting, enthalpy, ewt, reheating, hood;
  component.outside_air_temperature = &outside;
  component.supply_air_temperature = &supply;
  component.return_air_temperature = &returning;
  component.exhaust_air_temperature = &exiting;
  component.enthalpy_temperature = &enthalpy;
  component.ewt_temperature = &ewt;
  component.reheating_temperature = &reheating;
  component.kitchen_hood_temperature = &hood;
  fixture.decode(RES_GET_TEMPERATURE_STATUS, {0, 40, 80, 81});
  CHECK(outside.state == -20 && supply.state == 0);
  CHECK(returning.state == 20 && exiting.state == 20.5f);
  fixture.decode(RES_GET_SENSOR_DATA, {90});
  CHECK(std::isnan(enthalpy.state)); // No status baseline yet.
  // Presence is decoded independently of an optional enthalpy_present entity.
  CHECK(component.enthalpy_present == nullptr);
  fixture.decode(RES_GET_STATUS, {0, 0, 1, 1, 0, 0, 0, 0, 0, 0, 0});
  fixture.decode(RES_GET_SENSOR_DATA, {0});
  CHECK(std::isnan(enthalpy.state)); // Absent must not appear as -20 degrees.
  fixture.decode(RES_GET_STATUS, {0, 0, 1, 1, 0, 0, 0, 0, 0, 1, 0});
  fixture.decode(RES_GET_SENSOR_DATA, {0});
  CHECK(enthalpy.state == -20); // Zero is a valid reading when a sensor is present.
  fixture.decode(RES_GET_SENSOR_DATA, {90});
  CHECK(enthalpy.state == 25);
  fixture.decode(RES_GET_STATUS, {0, 0, 1, 1, 0, 0, 0, 0, 0, 2, 0});
  CHECK(std::isnan(enthalpy.state)); // Exchanger without sensor clears the old reading.
  fixture.decode(RES_GET_SENSOR_DATA, {90});
  CHECK(std::isnan(enthalpy.state));
  fixture.decode(RES_GET_STATUS, {0, 0, 1, 1, 0, 0, 0, 0, 0, 1, 0});
  fixture.decode(RES_GET_SENSOR_DATA, {90});
  CHECK(enthalpy.state == 25); // Recovery after a valid presence response.
  fixture.decode(RES_GET_STATUS, {0, 0, 1, 1, 0, 0, 0, 0, 0, 0, 0});
  CHECK(std::isnan(enthalpy.state));
  fixture.decode(RES_GET_TEMPERATURES, {82, 42, 62, 84, 86, 0x7F, 88, 90, 92});
  CHECK(component.target_temperature == 21 && component.current_temperature == 22);
  CHECK(outside.state == 1 && supply.state == 11 && returning.state == 22);
  CHECK(exiting.state == 23 && ewt.state == 24 && reheating.state == 25 && hood.state == 26);
  fixture.decode(RES_GET_TEMPERATURES, {80, 0, 0, 0, 0, 0, 0, 0, 0});
  CHECK(outside.state == 1 && returning.state == 22); // Standalone sensors retain the last reading.
  CHECK(std::isnan(component.current_temperature));   // Climate marks an absent return sensor unknown.
  fixture.decode(RES_GET_TEMPERATURES, {82, 42, 62, 86, 86, 0x04, 88, 90, 92});
  CHECK(returning.state == 23 && component.current_temperature == 23);
}

inline void decoder_reads_and_controls_ventilation_modes()
{
  using namespace esphome;
  DecoderFixture fixture;
  auto &component = fixture.component;
  auto &uart = fixture.uart;
  sensor::Sensor return_level, supply_level, ventilation;
  binary_sensor::BinarySensor supply_active;
  component.return_air_level = &return_level;
  component.supply_air_level = &supply_level;
  component.ventilation_level = &ventilation;
  component.supply_fan_active = &supply_active;
  comfoair::ComfoAirNumber fan_numbers[8];
  component.return_air_level_absent = &fan_numbers[0];
  component.return_air_level_low = &fan_numbers[1];
  component.return_air_level_medium = &fan_numbers[2];
  component.return_air_level_high = &fan_numbers[3];
  component.supply_air_level_absent = &fan_numbers[4];
  component.supply_air_level_low = &fan_numbers[5];
  component.supply_air_level_medium = &fan_numbers[6];
  component.supply_air_level_high = &fan_numbers[7];
  fixture.decode(RES_GET_VENTILATION_LEVEL, {15, 35, 50, 16, 36, 51, 40, 41, 2, 1, 70, 71});
  CHECK(return_level.state == 40 && supply_level.state == 41 && ventilation.state == 1);
  CHECK(supply_active.state && component.fan_mode == climate::CLIMATE_FAN_LOW);
  const int expected_numbers[] = {15, 35, 50, 70, 16, 36, 51, 71};
  for (int i = 0; i < 8; ++i)
    CHECK(fan_numbers[i].state == expected_numbers[i]);
  const climate::ClimateFanMode modes[] = {climate::CLIMATE_FAN_AUTO, climate::CLIMATE_FAN_QUIET,
                                           climate::CLIMATE_FAN_LOW, climate::CLIMATE_FAN_MEDIUM,
                                           climate::CLIMATE_FAN_HIGH};
  for (uint8_t level = 0; level < 5; ++level)
  {
    fixture.decode(RES_GET_VENTILATION_LEVEL, {15, 35, 50, 15, 35, 50, 35, 35, level, 1, 70, 70});
    CHECK(ventilation.state == static_cast<int>(level) - 1);
    CHECK(component.fan_mode == modes[level]);
    CHECK(component.mode == climate::CLIMATE_MODE_FAN_ONLY);
    uart.output.clear();
    auto call = component.make_call();
    call.set_fan_mode(modes[level]);
    component.control(call);
    CHECK(uart.output == std::vector<uint8_t>({7, 0xF0, 0, CMD_SET_LEVEL, 1, level,
                                               uint8_t(0xAD + CMD_SET_LEVEL + 1 + level), 7, 0x0F}));
  }
  // Off, the fan mode used for Absent before Quiet, still selects Absent.
  uart.output.clear();
  auto legacy_off = component.make_call();
  legacy_off.set_fan_mode(climate::CLIMATE_FAN_OFF);
  component.control(legacy_off);
  CHECK(uart.output ==
        std::vector<uint8_t>({7, 0xF0, 0, CMD_SET_LEVEL, 1, 1, uint8_t(0xAD + CMD_SET_LEVEL + 1 + 1), 7, 0x0F}));
  uart.output.clear();
  auto call = component.make_call();
  call.set_target_temperature(21.5f);
  component.control(call);
  CHECK(uart.output == std::vector<uint8_t>({7, 0xF0, 0, CMD_SET_COMFORT_TEMPERATURE, 1, 83,
                                             uint8_t(0xAD + CMD_SET_COMFORT_TEMPERATURE + 1 + 83), 7, 0x0F}));
  // Values just below a half step round to it instead of truncating down.
  uart.output.clear();
  component.set_comfort_temperature(21.49f);
  CHECK(uart.output == std::vector<uint8_t>({7, 0xF0, 0, CMD_SET_COMFORT_TEMPERATURE, 1, 83,
                                             uint8_t(0xAD + CMD_SET_COMFORT_TEMPERATURE + 1 + 83), 7, 0x0F}));
  uart.output.clear();
  component.set_comfort_temperature(21.2f);
  CHECK(uart.output == std::vector<uint8_t>({7, 0xF0, 0, CMD_SET_COMFORT_TEMPERATURE, 1, 82,
                                             uint8_t(0xAD + CMD_SET_COMFORT_TEMPERATURE + 1 + 82), 7, 0x0F}));
  uart.output.clear();
  component.set_level(-1);
  component.set_level(5);
  component.set_comfort_temperature(11.5f);
  component.set_comfort_temperature(29.5f);
  CHECK(uart.output.empty());
}

inline void decoder_reads_faults_and_filter_status()
{
  using namespace esphome;
  DecoderFixture fixture;
  auto &component = fixture.component;
  auto &uart = fixture.uart;
  text_sensor::TextSensor filter;
  binary_sensor::BinarySensor full;
  component.filter_status = &filter;
  component.filter_status_full = &full;
  fixture.decode(RES_GET_FAULTS, {0, 0, 0, 0, 0, 0, 0, 0, 1});
  CHECK(filter.state == "Full" && full.state);
  fixture.decode(RES_GET_FAULTS, {0, 0, 0, 0, 0, 0, 0, 0, 2});
  CHECK(filter.state == "Unknown" && full.state);
  fixture.decode(RES_GET_FAULTS, {0, 0, 0, 0, 0, 0, 0, 0, 0});
  CHECK(filter.state == "Ok" && !full.state);

  // Fault bits: A1-A8 (byte 0), E1-E8 (byte 1), EA1-EA8 (byte 9), A9-A15 and A0 (byte 13).
  // The 0xFF filler after the payload shows reads past the declared length.
  auto decode_in_buffer = [&](uint8_t command, std::initializer_list<uint8_t> payload)
  {
    std::vector<uint8_t> message(comfoair::MAX_MESSAGE_SIZE, 0xFF);
    message[0] = 0;
    message[1] = command;
    message[2] = uint8_t(payload.size());
    std::copy(payload.begin(), payload.end(), message.begin() + 3);
    CHECK(component.parseRxMessage_(message.data()));
  };
  text_sensor::TextSensor errors;
  component.error_status = &errors;
  decode_in_buffer(RES_GET_FAULTS, {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0});
  CHECK(errors.state == "None");
  decode_in_buffer(RES_GET_FAULTS, {0x81, 0x02, 0, 0, 0, 0, 0, 0, 0, 0x04, 0, 0, 0, 0xC1, 0, 0, 0});
  CHECK(errors.state == "A1, A8, E2, EA3, A9, A15, A0");
  decode_in_buffer(RES_GET_FAULTS, {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x01, 0, 0, 0});
  CHECK(errors.state == "A9");
  decode_in_buffer(RES_GET_FAULTS, {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x40, 0, 0, 0});
  CHECK(errors.state == "A15");
  decode_in_buffer(RES_GET_FAULTS, {0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x80, 0, 0, 0});
  CHECK(errors.state == "A0");
  // Without the optional bytes, EA and high A are not read.
  decode_in_buffer(RES_GET_FAULTS, {0, 0x01, 0, 0, 0, 0, 0, 0, 0, 0x01});
  CHECK(errors.state == "E1, EA1");
  decode_in_buffer(RES_GET_FAULTS, {0x01, 0, 0, 0, 0, 0, 0, 0, 0});
  CHECK(errors.state == "A1" && filter.state == "Ok" && !full.state);

  text_sensor::TextSensor last, second, third;
  component.set_last_error(&last);
  component.set_second_last_error(&second);
  component.set_third_last_error(&third);
  CHECK(!last.has_state() && !second.has_state() && !third.has_state());
  // Exercise all optional lengths using exact-sized payloads in the decoder.
  // Each history slot deliberately contains distinct A/E/EA/high-A codes.
  const std::vector<uint8_t> history = {1, 2, 2, 4, 4, 8, 8, 16, 0, 1, 2, 4, 8, 1, 0x80, 0x40, 0x02};
  for (uint8_t length = 17; length >= 9; length--)
  {
    std::vector<uint8_t> message{0, RES_GET_FAULTS, length};
    message.insert(message.end(), history.begin(), history.begin() + length);
    CHECK(component.parseRxMessage_(message.data()));
    component.publish_observed_diagnostics_();
    const auto expected = [length](const std::string &base, uint8_t index, const char *ea, const char *high)
    { return base + (length >= 10 + index ? ea : "") + (length >= 14 + index ? high : ""); };
    CHECK(errors.state == expected("A1, E2", 0, ", EA1", ", A9"));
    CHECK(last.state == expected("A2, E3", 1, ", EA2", ", A0"));
    CHECK(second.state == expected("A3, E4", 2, ", EA3", ", A15"));
    CHECK(third.state == expected("A4, E5", 3, ", EA4", ", A10"));
    CHECK(filter.state == "Ok" && !full.state);
  }
  // An all-zero history snapshot clears the old entries; short replies cannot
  // reuse previous optional bytes. The current fault continues unchanged.
  fixture.decode(RES_GET_FAULTS, {1, 0, 0, 0, 0, 0, 0, 0, 0});
  CHECK(errors.state == "A1" && last.state == "None" && second.state == "None" && third.state == "None");

  // A short fault payload in a valid frame gets an ACK but changes no state.
  for (uint8_t length : {0, 8})
  {
    const std::vector<uint8_t> payload(length, 0x01);
    uart.output.clear();
    receive(component, uart, wire_frame(RES_GET_FAULTS, payload));
    CHECK(uart.output == std::vector<uint8_t>({7, 0xF3}));
    CHECK(errors.state == "A1" && filter.state == "Ok" && !full.state);
    CHECK(last.state == "None" && second.state == "None" && third.state == "None");
  }

  auto full_frame = wire_frame(RES_GET_FAULTS, history);
  uart.output.clear();
  receive(component, uart, full_frame);
  CHECK(uart.output == wire_ack && last.state == "A2, E3, EA2, A0" && third.state == "A4, E5, EA4, A10");
  auto malformed = wire_frame(RES_GET_FAULTS, std::vector<uint8_t>(9, 0));
  malformed[malformed.size() - 3] ^= 0x40;
  uart.output.clear();
  receive(component, uart, malformed);
  CHECK(uart.output.empty() && last.state == "A2, E3, EA2, A0");
  auto incomplete = wire_frame(RES_GET_FAULTS, std::vector<uint8_t>(17, 0));
  incomplete.resize(incomplete.size() - 1);
  receive(component, uart, incomplete);
  CHECK(uart.output.empty() && last.state == "A2, E3, EA2, A0");
}

inline void decoder_resets_and_polls_faults()
{
  using namespace esphome;
  DecoderFixture fixture;
  auto &component = fixture.component;
  auto &uart = fixture.uart;
  // The reset buttons send command 0xDB with different payloads.
  comfoair::ComfoAirFilterResetButton filter_reset;
  comfoair::ComfoAirErrorResetButton error_reset;
  component.set_filter_reset(&filter_reset);
  component.set_error_reset(&error_reset);
  uart.output.clear();
  filter_reset.press();
  CHECK(uart.output == std::vector<uint8_t>({7, 0xF0, 0, CMD_RESET_AND_SELF_TEST, 4, 0, 0, 0, 1,
                                             uint8_t(0xAD + CMD_RESET_AND_SELF_TEST + 4 + 1), 7, 0x0F}));
  uart.output.clear();
  error_reset.press();
  CHECK(uart.output == std::vector<uint8_t>({7, 0xF0, 0, CMD_RESET_AND_SELF_TEST, 4, 1, 0, 0, 0,
                                             uint8_t(0xAD + CMD_RESET_AND_SELF_TEST + 4 + 1), 7, 0x0F}));

  // Update slot 5 polls the faults when only error_status is configured.
  {
    TestUART poll_uart;
    TestComfoAir poller;
    poller.set_uart_parent(&poll_uart);
    poller.update_counter_ = 5;
    poller.update();
    CHECK(poll_uart.output.empty());
    text_sensor::TextSensor only_errors;
    poller.error_status = &only_errors;
    poller.update_counter_ = 5;
    poller.update();
    CHECK(poll_uart.output ==
          std::vector<uint8_t>({7, 0xF0, 0, CMD_GET_FAULTS, 0, uint8_t(0xAD + CMD_GET_FAULTS), 7, 0x0F}));
  }
  // Diagnostic-only configuration is passive. Compare two full schedules, with
  // and without existing fault telemetry. No request is inserted, skipped or repeated.
  for (bool existing_poll : {false, true})
  {
    DecoderFixture baseline, observed;
    text_sensor::TextSensor errors[2], diagnostics[8];
    if (existing_poll)
    {
      baseline.component.set_error_status(&errors[0]);
      observed.component.set_error_status(&errors[1]);
    }
    observed.component.set_bootloader_version(&diagnostics[0]);
    observed.component.set_firmware_version(&diagnostics[1]);
    observed.component.set_connector_board_version(&diagnostics[2]);
    observed.component.set_cc_ease_version(&diagnostics[3]);
    observed.component.set_cc_luxe_version(&diagnostics[4]);
    observed.component.set_last_error(&diagnostics[5]);
    observed.component.set_second_last_error(&diagnostics[6]);
    observed.component.set_third_last_error(&diagnostics[7]);
    for (uint8_t i = 0; i < 40; i++)
    {
      baseline.uart.output.clear();
      observed.uart.output.clear();
      baseline.component.update();
      observed.component.update();
      CHECK(baseline.uart.output == observed.uart.output);
    }
    // Even history-only configs can observe fault frames already on the bus.
    observed.uart.output.clear();
    receive(observed.component, observed.uart, wire_frame(RES_GET_FAULTS, {0, 0, 1, 0, 0, 0, 0, 0, 0}));
    CHECK(observed.uart.output == wire_ack && diagnostics[5].state == "A1");
  }
}

inline void decoder_reads_function_bits()
{
  using namespace esphome;
  DecoderFixture fixture;
  auto &component = fixture.component;
  text_sensor::TextSensor type, size;
  binary_sensor::BinarySensor preheat_present, bypass_present, fireplace, kitchen, postheat, pwm;
  binary_sensor::BinarySensor p10, p17, p18, p90, p97;
  component.type = &type;
  component.size = &size;
  component.preheating_present = &preheat_present;
  component.bypass_present = &bypass_present;
  component.fireplace_present = &fireplace;
  component.kitchen_hood_present = &kitchen;
  component.postheating_present = &postheat;
  component.postheating_pwm_mode_present = &pwm;
  component.p10_active = &p10;
  component.p17_active = &p17;
  component.p18_active = &p18;
  component.p90_active = &p90;
  component.p97_active = &p97;
  fixture.decode(RES_GET_STATUS, {1, 1, 1, 1, 0x47, 0, 0x81, 1, 0x81, 0, 0});
  CHECK(type.state == "Left" && size.state == "Large");
  CHECK(preheat_present.state && bypass_present.state && fireplace.state);
  CHECK(kitchen.state && postheat.state && pwm.state);
  CHECK(p10.state && p17.state && p18.state && p90.state && p97.state);
  fixture.decode(RES_GET_STATUS, {0, 0, 2, 1, 0, 0, 0, 0, 0, 0, 0});
  CHECK(type.state == "Right" && !p10.state && !p97.state && !fireplace.state);
  CHECK(!preheat_present.state && !bypass_present.state && !kitchen.state && !postheat.state && !pwm.state);
}

inline void decoder_reads_hours()
{
  using namespace esphome;
  DecoderFixture fixture;
  auto &component = fixture.component;
  sensor::Sensor hours[8];
  component.level0_hours = &hours[0];
  component.level1_hours = &hours[1];
  component.level2_hours = &hours[2];
  component.level3_hours = &hours[3];
  component.frost_protection_hours = &hours[4];
  component.preheating_hours = &hours[5];
  component.bypass_open_hours = &hours[6];
  component.filter_hours = &hours[7];
  fixture.decode(RES_GET_OPERATION_HOURS, {1, 2, 3, 0, 0, 4, 0, 1, 0, 1, 2, 2, 3, 3, 4, 4, 5, 2, 3, 4});
  const int expected_hours[] = {66051, 4, 256, 131844, 258, 515, 772, 1029};
  for (int i = 0; i < 8; ++i)
    CHECK(hours[i].state == expected_hours[i]);
}

inline void decoder_reads_preheating_and_frost()
{
  using namespace esphome;
  DecoderFixture fixture;
  auto &component = fixture.component;
  text_sensor::TextSensor valve, frost_level;
  binary_sensor::BinarySensor preheat_active, frost_active;
  sensor::Sensor minutes;
  component.preheating_valve = &valve;
  component.preheating_active = &preheat_active;
  component.frost_protection_active = &frost_active;
  component.frost_protection_level = &frost_level;
  component.frost_protection_minutes = &minutes;
  fixture.decode(RES_GET_PREHEATING_STATUS, {1, 1, 1, 1, 2, 2});
  CHECK(valve.state == "Open" && preheat_active.state && frost_active.state);
  CHECK(minutes.state == 258 && frost_level.state == "NominalProtection");
  fixture.decode(RES_GET_PREHEATING_STATUS, {2, 0, 2, 0, 0, 99});
  CHECK(valve.state == "Unknown" && preheat_active.state && !frost_active.state);
  CHECK(frost_level.state == "Unknown");
}

inline void decoder_reads_delays()
{
  using namespace esphome;
  DecoderFixture fixture;
  auto &component = fixture.component;
  sensor::Sensor delays[8];
  component.bathroom_switch_on_delay_minutes = &delays[0];
  component.bathroom_switch_off_delay_minutes = &delays[1];
  component.l1_switch_off_delay_minutes = &delays[2];
  component.boost_ventilation_minutes = &delays[3];
  component.filter_warning_weeks = &delays[4];
  component.rf_high_time_short_minutes = &delays[5];
  component.rf_high_time_long_minutes = &delays[6];
  component.extractor_hood_switch_off_delay_minutes = &delays[7];
  fixture.decode(RES_GET_TIME_DELAY, {1, 2, 3, 4, 5, 6, 7, 8});
  for (int i = 0; i < 8; ++i)
    CHECK(delays[i].state == i + 1);
}
