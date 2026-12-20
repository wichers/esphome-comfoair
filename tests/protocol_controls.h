#pragma once

#include "protocol_support.h"

inline void control_climate_temperature_source()
{
  using namespace esphome;
  DecoderFixture fixture;
  auto &component = fixture.component;
  auto &uart = fixture.uart;
  // Fan only is the sole advertised mode, and it is published from the start.
  const auto traits = component.get_traits();
  CHECK(traits.supports_mode(climate::CLIMATE_MODE_FAN_ONLY));
  CHECK(!traits.supports_mode(climate::CLIMATE_MODE_OFF));
  CHECK(traits.supports_fan_mode(climate::CLIMATE_FAN_QUIET));
  CHECK(!traits.supports_fan_mode(climate::CLIMATE_FAN_OFF));
  CHECK(component.mode == climate::CLIMATE_MODE_FAN_ONLY);
  // The target is unknown until the unit reports it, not uninitialised memory.
  CHECK(std::isnan(component.target_temperature));

  // A climate-only configuration gets temperature in its first publication.
  // One captured reference keeps the callback in inline storage (no leak).
  struct
  {
    float current_temperature{NAN};
    climate::ClimateMode mode{climate::CLIMATE_MODE_OFF};
  } published;
  component.add_on_state_callback(
      [&published](climate::Climate &state)
      {
        published.current_temperature = state.current_temperature;
        published.mode = state.mode;
      });
  fixture.decode(RES_GET_TEMPERATURES, {82, 42, 62, 84, 86, 0x04, 88, 90, 92});
  CHECK(component.current_temperature == 22 && published.current_temperature == 22);
  CHECK(published.mode == climate::CLIMATE_MODE_FAN_ONLY);
  fixture.decode(RES_GET_TEMPERATURES, {82, 42, 62, 84, 86, 0x02, 88, 90, 92});
  CHECK(std::isnan(published.current_temperature));

  component.set_climate_use_supply_air(true);
  fixture.decode(RES_GET_TEMPERATURES, {82, 42, 62, 84, 86, 0x06, 88, 90, 92});
  CHECK(published.current_temperature == 11 && component.target_temperature == 21);
  fixture.decode(RES_GET_TEMPERATURES, {82, 42, 62, 84, 86, 0x04, 88, 90, 92});
  CHECK(std::isnan(published.current_temperature) && component.target_temperature == 21);
  fixture.decode(RES_GET_TEMPERATURES, {82, 42, 64, 84, 86, 0x02, 88, 90, 92});
  CHECK(published.current_temperature == 12);
  component.set_comfort_temperature(NAN);
  CHECK(uart.output.empty());
}

inline void control_single_fan_number_requires_confirmation()
{
  using namespace esphome;
  DecoderFixture fixture;
  auto &component = fixture.component;
  auto &uart = fixture.uart;
  // One exposed tuning control preserves all seven other device settings.
  comfoair::ComfoAirNumber low;
  low.traits.set_min_value(15);
  low.traits.set_max_value(95);
  low.traits.set_step(1);
  component.set_return_air_level_low(&low);
  low.make_call().set_value(40).perform();
  CHECK(uart.output.empty()); // No write before the baseline arrives.
  fixture.decode(RES_GET_VENTILATION_LEVEL, {16, 36, 51, 17, 37, 52, 36, 37, 2, 1, 71, 72});
  low.make_call().set_value(40).perform();
  CHECK(low.state == 36); // Only device readback changes the displayed state.
  const std::vector<uint8_t> tuning = {7,    0xF0, 0,   CMD_SET_VENTILATION_LEVEL, 9, 16, 40, 51, 17, 37, 52, 71, 72, 0,
                                       0xE9, 7,    0x0F};
  CHECK(uart.output == tuning);
  uart.output.clear();
  component.update(); // Read back promptly, rather than waiting a complete cycle.
  CHECK(uart.output == std::vector<uint8_t>({7, 0xF0, 0, CMD_GET_VENTILATION_LEVEL, 0, 0x7A, 7, 0x0F}));
  fixture.decode(RES_GET_VENTILATION_LEVEL, {16, 40, 51, 17, 37, 52, 40, 37, 2, 1, 71, 72});
  CHECK(low.state == 40);
}

inline void control_size_select_requires_readback()
{
  using namespace esphome;
  DecoderFixture fixture;
  auto &component = fixture.component;
  auto &uart = fixture.uart;
  // Unit size is confirmed by status, never by the act of queuing a write.
  text_sensor::TextSensor size;
  component.size = &size;
  fixture.decode(RES_GET_STATUS, {1, 1, 1, 1, 0x47, 0, 0, 0, 0, 0, 0});
  CHECK(size.state == "Large");
  CHECK(component.set_unit_size(2));
  CHECK(size.state == "Large");
  uart.output.clear();
  component.update();
  CHECK(uart.output == std::vector<uint8_t>({7, 0xF0, 0, CMD_GET_STATUS, 0, 0x82, 7, 0x0F}));
  fixture.decode(RES_GET_STATUS, {1, 1, 1, 2, 0x47, 0, 0, 0, 0, 0, 0});
  CHECK(size.state == "Small");

  // The select writes by index (SelectCall's path); unknown options never reach it.
  comfoair::ComfoAirSizeSelect size_select;
  size_select.traits.set_options({"Large", "Small"});
  component.set_size_select(&size_select);
  CHECK(size_select.active_index().value_or(9) == 1);
  uart.output.clear();
  size_select.make_call().set_option("Large").perform();
  CHECK(uart.output == std::vector<uint8_t>({7, 0xF0, 0, CMD_SET_STATUS, 8, 1, 1, 1, 1, 0x47, 0, 0, 0,
                                             uint8_t(0xAD + CMD_SET_STATUS + 8 + 1 + 1 + 1 + 1 + 0x47), 7, 0x0F}));
  CHECK(size_select.active_index().value_or(9) == 1); // shown as changed only after readback
  uart.output.clear();
  size_select.make_call().set_option("Medium").perform();
  CHECK(uart.output.empty());
}

inline void control_outage_clears_live_state_and_blocks_writes()
{
  using namespace esphome;
  DecoderFixture fixture;
  auto &component = fixture.component;
  auto &uart = fixture.uart;
  // Establish known size and fan calibration so that the later rejects prove invalidation.
  comfoair::ComfoAirNumber low;
  low.traits.set_min_value(15);
  low.traits.set_max_value(95);
  low.traits.set_step(1);
  component.set_return_air_level_low(&low);
  fixture.decode(RES_GET_VENTILATION_LEVEL, {16, 36, 51, 17, 37, 52, 36, 37, 2, 1, 71, 72});
  fixture.decode(RES_GET_STATUS, {1, 1, 1, 1, 0x47, 0, 0, 0, 0, 0, 0});
  component.set_climate_use_supply_air(true);
  // Silence invalidates live numeric data and blocks installer writes.
  sensor::Sensor temperature, supply, age;
  binary_sensor::BinarySensor connected;
  component.return_air_temperature = &temperature;
  component.supply_air_temperature = &supply;
  component.set_response_age(&age);
  component.set_connected(&connected);
  temperature.publish_state(22);
  component.set_communication_timeout(1000);
  test_clock::advance(1000);
  component.loop();
  CHECK(connected.state && age.state == 1);
  test_clock::advance(1000);
  component.loop();
  CHECK(!connected.state && std::isnan(temperature.state));
  CHECK(std::isnan(component.current_temperature) && age.state == 2);
  uart.output.clear();
  CHECK(!component.set_unit_size(1));
  low.make_call().set_value(45).perform();
  CHECK(uart.output.empty());
  // Noise or a short response cannot turn connectivity back on.
  receive(component, uart, wire_frame(0xD6, {}));
  CHECK(uart.output == wire_ack);
  test_clock::advance(1000);
  component.loop();
  CHECK(!connected.state);
  fixture.decode(RES_GET_TEMPERATURES, {82, 42, 62, 84, 86, 0x06, 88, 90, 92});
  test_clock::advance(1000);
  component.loop();
  CHECK(connected.state && component.current_temperature == 11);
  CHECK(temperature.state == 22 && supply.state == 11);
}

inline void control_motor_reading_enables_valve_poll()
{
  using namespace esphome;
  // A motor-current sensor alone must request its source response.
  TestUART motor_uart;
  TestComfoAir motor;
  sensor::Sensor current;
  motor.set_uart_parent(&motor_uart);
  motor.motor_current_bypass = &current;
  motor.update_counter_ = 1;
  motor.update();
  CHECK(motor_uart.output == std::vector<uint8_t>({7, 0xF0, 0, CMD_GET_VALVE_STATUS, 0, 0xBA, 7, 0x0F}));
}

inline void status_recovery_restores_baseline(bool reconnect)
{
  using namespace esphome;
  TestUART uart;
  TestComfoAir component;
  sensor::Sensor enthalpy;
  component.set_uart_parent(&uart);
  component.set_enthalpy_temperature(&enthalpy);
  component.set_communication_timeout(1000);
  component.setup();
  auto poll = [&]()
  {
    uart.output.clear();
    component.update();
    return uart.output.size() >= 4 ? int(uart.output[3]) : -1;
  };
  auto feed = [&](uint8_t command, const std::vector<uint8_t> &payload)
  {
    uart.output.clear();
    receive(component, uart, wire_frame(command, payload));
    CHECK(uart.output == wire_ack);
  };
  auto status = [&]() { feed(0xD6, {1, 1, 1, 1, 0x47, 0, 0, 0, 0, 1, 0}); };

  bool initial_request = false;
  for (int i = 0; i < 20 && !initial_request; ++i)
    initial_request = poll() == 0xD5;
  CHECK(initial_request);
  if (reconnect)
  {
    status();
    feed(RES_GET_SENSOR_DATA, {80});
    CHECK(enthalpy.state == 20);
    test_clock::advance(2000);
    component.loop();
    CHECK(std::isnan(enthalpy.state));
  }

  // A user command still gets its immediate readback while status is missing.
  component.set_comfort_temperature(21.5f);
  CHECK(poll() == CMD_GET_TEMPERATURES);

  // Keep dropping status replies for two sweeps; regular telemetry must continue.
  int status_reads = 0;
  int temperature_reads = 0;
  for (int i = 0; i < 22; ++i)
  {
    const int command = poll();
    if (command == CMD_GET_STATUS)
      ++status_reads;
    if (command == CMD_GET_TEMPERATURES)
    {
      ++temperature_reads;
      feed(RES_GET_TEMPERATURES, {82, 42, 62, 84, 86, 0x0F, 88, 90, 92});
    }
    if (command == CMD_GET_SENSOR_DATA)
      feed(RES_GET_SENSOR_DATA, {80});
  }
  CHECK(status_reads == 2 && temperature_reads == 2);
  CHECK(std::isnan(enthalpy.state) && !component.set_unit_size(2));

  // The next status reply restores both enthalpy and the unit-size baseline.
  bool recovered = false;
  for (int i = 0; i < 22; ++i)
  {
    const int command = poll();
    if (command == CMD_GET_STATUS)
    {
      CHECK(!recovered);
      status();
      recovered = true;
    }
    if (command == CMD_GET_SENSOR_DATA)
      feed(RES_GET_SENSOR_DATA, {80});
  }
  CHECK(recovered && enthalpy.state == 20 && component.set_unit_size(2));
}

struct FanCalibrationFixture : DecoderFixture
{
  TestUART display;
  esphome::comfoair::ComfoAirNumber return_low, supply_low;
  esphome::comfoair::ComfoAirSyncButton sync;
  FanCalibrationFixture()
  {
    for (auto *number : {&return_low, &supply_low})
    {
      number->traits.set_min_value(15);
      number->traits.set_max_value(95);
      number->traits.set_step(1);
    }
    component.set_return_air_level_low(&return_low);
    component.set_supply_air_level_low(&supply_low);
    component.set_sync_fan_levels(&sync);
  }
  void readback(uint8_t returning, uint8_t supply, uint8_t medium = 52)
  {
    decode(0xCE, {16, returning, 51, 17, supply, medium, returning, supply, 2, 1, 71, 72});
  }
  void expect_tuning(uint8_t returning, uint8_t supply, uint8_t medium = 52)
  {
    CHECK(uart.output == wire_frame(0xCF, {16, returning, 51, 17, supply, medium, 71, 72, 0}));
    uart.output.clear();
  }
  void request_readback()
  {
    component.update();
    CHECK(uart.output == wire_frame(0xCD, {}));
    uart.output.clear();
  }
  // Hold a synthetic proxy transaction while a client issues simultaneous edits.
  // ProxyFixture separately tests UART acquisition, ACK ownership, and teardown.
  void hold_display_bus()
  {
    component.set_proxy_uart_component(&display);
    component.bus_owner_ = TestComfoAir::BusOwner::PROXY;
    component.bus_busy_since_ = esphome::millis();
  }
  void release_display_bus()
  {
    component.bus_owner_ = TestComfoAir::BusOwner::IDLE;
    component.loop();
  }
};

inline void control_fan_calibration_requires_device_readback()
{
  using namespace esphome;
  FanCalibrationFixture fan;
  auto &unit = fan.uart;
  auto &component = fan.component;
  auto &return_low = fan.return_low;
  auto &supply_low = fan.supply_low;
  auto &sync = fan.sync;
  // A was transmitted, but not applied. Until device readback, neither an
  // independent edit nor the sync button may replay A or undo an applied A.
  fan.readback(36, 37);
  component.update_counter_ = 3;
  fan.request_readback();
  return_low.make_call().set_value(40).perform();
  CHECK(unit.output.empty()); // No calibration write over an in-flight read.
  fan.readback(36, 37);
  return_low.make_call().set_value(40).perform();
  fan.expect_tuning(40, 37);
  supply_low.make_call().set_value(45).perform();
  sync.press();
  CHECK(unit.output.empty() && return_low.state == 36 && supply_low.state == 37);
  fan.readback(36, 37); // An earlier response is not a solicited readback of A.
  supply_low.make_call().set_value(45).perform();
  CHECK(unit.output.empty());
  fan.request_readback();
  fan.readback(36, 37);
  supply_low.make_call().set_value(45).perform();
  fan.expect_tuning(36, 45);

  // B was applied. A later manual edit must preserve the newly confirmed B.
  fan.request_readback();
  fan.readback(36, 45);
  return_low.make_call().set_value(40).perform();
  fan.expect_tuning(40, 45);
  fan.request_readback();
  fan.readback(40, 45);
  sync.press();
  fan.expect_tuning(40, 45); // Sync can resend exactly the latest confirmed settings.
  fan.request_readback();
  fan.readback(40, 45);
}

inline void control_fan_calibration_combines_unsent_edits()
{
  using namespace esphome;
  FanCalibrationFixture fan;
  auto &unit = fan.uart;
  auto &component = fan.component;
  auto &return_low = fan.return_low;
  auto &supply_low = fan.supply_low;
  auto &sync = fan.sync;
  fan.readback(40, 45);
  // With the proxy busy, two unsent edits combine. Preserve any untouched
  // values changed by the unit since queueing, and still wait after transmission.
  fan.hold_display_bus();
  return_low.make_call().set_value(41).perform();
  supply_low.make_call().set_value(46).perform();
  sync.press(); // Resending confirmed settings must not clobber queued user edits.
  CHECK(unit.output.empty() && component.queued_command_count_ == 1);
  fan.readback(40, 45, 54);
  fan.release_display_bus();
  fan.expect_tuning(41, 46, 54);
  CHECK(component.queued_command_count_ == 0);
  return_low.make_call().set_value(44).perform();
  CHECK(unit.output.empty() && component.queued_command_count_ == 0);
  receive(component, unit, wire_ack); // Write ACK, not readback.
  supply_low.make_call().set_value(47).perform();
  CHECK(unit.output.empty() && component.queued_command_count_ == 0);
  fan.request_readback();
  fan.readback(41, 46, 54);
}

inline void control_expired_fan_edit_cannot_ride_new_edit()
{
  using namespace esphome;
  FanCalibrationFixture fan;
  auto &unit = fan.uart;
  auto &component = fan.component;
  auto &return_low = fan.return_low;
  auto &supply_low = fan.supply_low;
  fan.readback(41, 46, 54);
  // Updating an old queued item may not revive expired edits in other fields.
  fan.hold_display_bus();
  return_low.make_call().set_value(44).perform();
  CHECK(component.queued_command_count_ == 1);
  test_clock::advance(5001);
  supply_low.make_call().set_value(47).perform();
  CHECK(unit.output.empty() && component.queued_command_count_ == 1);
  fan.release_display_bus();
  fan.expect_tuning(41, 47, 54);
  receive(component, unit, wire_ack);
  fan.request_readback();
  fan.readback(41, 47, 54);
}

inline void control_fan_calibration_drops_queued_edits_at_timeout()
{
  using namespace esphome;
  FanCalibrationFixture fan;
  auto &unit = fan.uart;
  auto &component = fan.component;
  auto &return_low = fan.return_low;
  fan.readback(41, 47, 54);
  // With a short health timeout, an unsent calibration edit behind a regular
  // queued command must not survive the outage and apply after recovery.
  fan.hold_display_bus();
  auto high = component.make_call();
  high.set_fan_mode(climate::CLIMATE_FAN_HIGH).perform();
  return_low.make_call().set_value(44).perform();
  CHECK(component.queued_command_count_ == 2);
  component.set_communication_timeout(1000);
  test_clock::advance(2000);
  component.check_communication_();
  CHECK(component.queued_command_count_ == 1 && component.queued_commands_[0].command == CMD_SET_LEVEL);
  fan.readback(41, 47, 54);
  fan.release_display_bus();
  CHECK(unit.output == wire_frame(0x99, {4}));
  unit.output.clear();
  receive(component, unit, wire_ack);
  CHECK(unit.output.empty() && component.queued_command_count_ == 0);
}
