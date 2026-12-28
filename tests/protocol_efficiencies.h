#pragma once

#include "protocol_support.h"

// Synthetic replies based on the documented fields. No additional polling is
// necessary, and no existing source entity pointer is needed for decoding.
struct EfficiencyFixture : DecoderFixture
{
  esphome::sensor::Sensor exhaust, supply;
  esphome::binary_sensor::BinarySensor connected;
  EfficiencyFixture()
  {
    component.set_heat_recovery_efficiency(&exhaust);
    component.set_supply_air_efficiency(&supply);
    component.set_connected(&connected);
  }
  void send(uint8_t command, const std::vector<uint8_t> &data)
  {
    uart.output.clear();
    receive(component, uart, wire_frame(command, data));
    CHECK(uart.output == wire_ack);
  }
  void input(uint8_t index)
  {
    switch (index)
    {
    case 0:
      send(RES_GET_FAN_STATUS, {35, 40, 0x03, 0xE8, 0x07, 0xD0});
      break;
    case 1:
      send(RES_GET_VALVE_STATUS, {0, 0, 0, 0});
      break;
    case 2:
      send(RES_GET_PREHEATING_STATUS, {0, 0, 0, 0, 0, 0});
      break;
    case 3:
      // T1 = 10 C, T2 = 18.5 C, T3 = 20 C, T4 = 12 C
      send(RES_GET_TEMPERATURES, {80, 60, 77, 80, 64, 0x0F, 0, 0, 0});
      break;
    }
  }
  void all_inputs()
  {
    for (uint8_t i = 0; i < 4; i++)
      input(i);
  }
  void valid() { CHECK(exhaust.state == 80 && supply.state == 85); }
  void invalid() { CHECK(std::isnan(exhaust.state) && std::isnan(supply.state)); }
};

inline void efficiencies_requires_all_inputs()
{
  // Each required input is missing independently (rather than only testing
  // one order of arrival). Finite state appears only after it arrives.
  for (uint8_t missing = 0; missing < 4; missing++)
  {
    EfficiencyFixture fixture;
    for (uint8_t i = 0; i < 4; i++)
      if (i != missing)
        fixture.input(i);
    fixture.invalid();
    fixture.input(missing);
    fixture.valid();
  }
}

inline void efficiencies_rejects_bad_inputs()
{
  EfficiencyFixture fixture;
  fixture.all_inputs();
  fixture.valid();

  // A stopped fan, a missing tachometer value, invalid/out-of-range duty or
  // a newer contradictory ventilation-level status invalidates the estimates.
  for (const auto &data : std::initializer_list<std::vector<uint8_t>>{{0, 40, 0x03, 0xE8, 0x07, 0xD0},
                                                                      {35, 0, 0x03, 0xE8, 0x07, 0xD0},
                                                                      {0xFF, 40, 0x03, 0xE8, 0x07, 0xD0},
                                                                      {35, 40, 0, 0, 0x07, 0xD0},
                                                                      {35, 40, 0x03, 0xE8, 0xFF, 0xFF}})
  {
    fixture.send(RES_GET_FAN_STATUS, data);
    fixture.invalid();
    fixture.input(0);
    fixture.valid();
  }
  fixture.send(RES_GET_VENTILATION_LEVEL, {15, 30, 60, 15, 30, 60, 35, 40, 2, 0, 95, 95});
  fixture.invalid();
  fixture.input(0);
  fixture.valid();

  for (uint8_t value : {1, 100, 101, 0xFF})
  {
    fixture.send(RES_GET_VALVE_STATUS, {value, 0, 0, 0});
    fixture.invalid();
    fixture.input(1);
    fixture.valid();
  }
  for (const auto &data : std::initializer_list<std::vector<uint8_t>>{
           {0, 1, 0, 0, 0, 0}, {0, 0xFF, 0, 0, 0, 0}, {0, 0, 1, 0, 0, 0}, {0, 0, 2, 0, 0, 0}})
  {
    fixture.send(RES_GET_PREHEATING_STATUS, data);
    fixture.invalid();
    fixture.input(2);
    fixture.valid();
  }

  for (uint8_t mask : {0, 0x0A, 0x0E, 0x0B})
  {
    fixture.send(RES_GET_TEMPERATURES, {80, 60, 77, 80, 64, mask, 0, 0, 0});
    fixture.invalid();
  }
  fixture.send(RES_GET_TEMPERATURES, {80, 60, 77, 80, 64, 0x0D, 0, 0, 0});
  CHECK(fixture.exhaust.state == 80 && std::isnan(fixture.supply.state));
  fixture.send(RES_GET_TEMPERATURES, {80, 60, 77, 80, 64, 0x07, 0, 0, 0});
  CHECK(std::isnan(fixture.exhaust.state) && fixture.supply.state == 85);
  fixture.send(RES_GET_TEMPERATURES, {80, 60, 0xFF, 80, 64, 0x0F, 0, 0, 0});
  CHECK(fixture.exhaust.state == 80 && std::isnan(fixture.supply.state));

  // 0x10 has no presence information. It must not restore a missing T2.
  fixture.send(RES_GET_TEMPERATURE_STATUS, {60, 77, 80, 64});
  CHECK(fixture.exhaust.state == 80 && std::isnan(fixture.supply.state));
  fixture.send(RES_GET_TEMPERATURES, {80, 60, 69, 70, 62, 0x0F, 0, 0, 0});
  CHECK(fixture.exhaust.state == 80 && fixture.supply.state == 90); // exactly 5 C
  fixture.send(RES_GET_TEMPERATURES, {80, 60, 68, 69, 62, 0x0F, 0, 0, 0});
  fixture.invalid(); // 4.5 C is too small
  fixture.send(RES_GET_TEMPERATURES, {80, 80, 77, 60, 64, 0x0F, 0, 0, 0});
  fixture.invalid(); // reversed gradient
  fixture.send(RES_GET_TEMPERATURES, {80, 60, 81, 80, 64, 0x0F, 0, 0, 0});
  CHECK(fixture.exhaust.state == 80 && std::isnan(fixture.supply.state)); // >100%
  fixture.send(RES_GET_TEMPERATURES, {80, 60, 77, 80, 81, 0x0F, 0, 0, 0});
  CHECK(std::isnan(fixture.exhaust.state) && fixture.supply.state == 85); // <0%
  fixture.input(3);
  fixture.valid();

  // Too-short data, even with a valid wire checksum, is not a new reading.
  fixture.send(RES_GET_VALVE_STATUS, {0xFF, 0, 0});
  fixture.valid();
  fixture.send(RES_GET_TEMPERATURES, {80, 60, 77, 80, 64, 0, 0, 0});
  fixture.valid();
}

inline void efficiencies_expires_each_input()
{
  // Each input expires independently, even while the other three are fresh
  // and connectivity remains established. No arbitrary timeout refresh.
  for (uint8_t stale = 0; stale < 4; stale++)
  {
    EfficiencyFixture fixture;
    fixture.all_inputs();
    fixture.valid();
    test_clock::advance(29000);
    for (uint8_t i = 0; i < 4; i++)
      if (i != stale)
        fixture.input(i);
    test_clock::advance(1000);
    fixture.component.loop();
    fixture.valid(); // exactly 30 seconds
    test_clock::advance(1000);
    fixture.component.loop();
    fixture.invalid();
    CHECK(fixture.connected.state);
    fixture.input(stale);
    fixture.valid();
  }
  // An ordinary disconnect clears confidence even with a communication
  // timeout shorter than a sweep. On reconnect one new temperature frame
  // cannot reuse the old fan/frost/bypass values.
  EfficiencyFixture fixture;
  fixture.component.set_communication_timeout(1500);
  fixture.all_inputs();
  test_clock::advance(1000);
  fixture.component.loop();
  fixture.valid();
  test_clock::advance(1000);
  fixture.component.loop();
  fixture.invalid();
  CHECK(!fixture.connected.state);
  fixture.input(3);
  fixture.invalid();
  for (uint8_t i = 0; i < 3; i++)
    fixture.input(i);
  fixture.valid();
}

inline void efficiencies_clock_wrap_and_poll_schedule()
{
  test_clock::now_ms = (1ULL << 32) - 1000;
  EfficiencyFixture wrapped;
  wrapped.all_inputs();
  test_clock::advance(1500);
  wrapped.component.loop();
  wrapped.valid();
  test_clock::advance(30000);
  wrapped.component.loop();
  wrapped.invalid();

  // Both passive-only and normal full-telemetry configurations use exactly
  // the existing update slots, independently of the calculated entities.
  for (bool existing_telemetry : {false, true})
  {
    DecoderFixture baseline;
    EfficiencyFixture observed;
    esphome::sensor::Sensor fans[2], valves[2];
    if (existing_telemetry)
    {
      baseline.component.set_intake_fan_speed(&fans[0]);
      observed.component.set_intake_fan_speed(&fans[1]);
      baseline.component.set_bypass_valve(&valves[0]);
      observed.component.set_bypass_valve(&valves[1]);
    }
    for (uint8_t i = 0; i < 40; i++)
    {
      baseline.uart.output.clear();
      observed.uart.output.clear();
      baseline.component.update();
      observed.component.update();
      CHECK(baseline.uart.output == observed.uart.output);
    }
  }
}

inline void efficiencies_proxy_callbacks_preserve_ack()
{
  // Both idle unsolicited and panel-owned D2 frames must be forwarded before
  // a new calculated reading can run a callback. Even a slow user callback
  // may only queue its normal control command until the display ACK.
  for (bool owned : {false, true})
  {
    EfficiencyFixture fixture;
    for (uint8_t i = 0; i < 3; i++)
      fixture.input(i);
    TestUART panel;
    fixture.component.set_proxy_uart_component(&panel);
    fixture.uart.output.clear();

    if (owned)
    {
      const auto request = wire_frame(CMD_GET_TEMPERATURES, {});
      receive(fixture.component, panel, request);
      CHECK(fixture.uart.output == request);
      fixture.uart.output.clear();
    }
    const auto frame = wire_frame(RES_GET_TEMPERATURES, {80, 60, 77, 80, 64, 0x0F, 0, 0, 0});
    int callbacks = 0;
    fixture.exhaust.add_on_state_callback(
        [&](float value)
        {
          ++callbacks;
          CHECK(value == 80 && panel.output == frame && fixture.uart.output.empty());
          test_clock::advance(650);
          fixture.component.set_level(2);
          CHECK(fixture.uart.output.empty());
        });
    receive(fixture.component, fixture.uart, frame);
    CHECK(callbacks == 1 && panel.output == frame && fixture.uart.output.empty());
    CHECK(fixture.component.queued_command_count_ == 1);
    // The original quiet window would already have expired during the callback.
    receive(fixture.component, panel, wire_ack);
    CHECK(fixture.uart.output == wire_ack);
    fixture.component.loop();
    auto expected = wire_ack;
    const auto command = wire_frame(CMD_SET_LEVEL, {2});
    expected.insert(expected.end(), command.begin(), command.end());
    CHECK(fixture.uart.output == expected && fixture.component.queued_command_count_ == 0);
  }
}

inline void efficiencies_expire_during_busy_proxy()
{
  EfficiencyFixture fixture;
  fixture.all_inputs();
  fixture.valid();
  TestUART panel;
  fixture.component.set_proxy_uart_component(&panel);
  fixture.uart.output.clear();
  test_clock::advance(31000);
  const auto request = wire_frame(CMD_GET_TEMPERATURES, {});
  int callbacks = 0;
  fixture.exhaust.add_on_state_callback(
      [&](float value)
      {
        ++callbacks;
        CHECK(std::isnan(value));
        CHECK(fixture.uart.output == request);
        fixture.component.set_level(2);
        CHECK(fixture.uart.output == request); // queue only, despite synchronous callback
      });

  // Even if the display keeps ownership and no new valid telemetry arrives,
  // stale values become unknown instead of being postponed with snapshots.
  receive(fixture.component, panel, request);
  fixture.invalid();
  CHECK(callbacks == 1 && fixture.component.queued_command_count_ == 1);
  CHECK(fixture.uart.output == request && panel.output.empty());
}

inline void efficiencies_slow_busy_callback_never_loses_buffered_reply()
{
  // Exercise an actual response arriving during the slow NaN callback, a
  // genuinely missing response, plus malformed and partial buffered data.
  enum Reply
  {
    MISSING,
    VALID,
    DAMAGED,
    PARTIAL
  };
  for (auto response : {MISSING, VALID, DAMAGED, PARTIAL})
  {
    EfficiencyFixture fixture;
    fixture.all_inputs();
    fixture.valid();
    TestUART panel;
    fixture.component.set_proxy_uart_component(&panel);
    fixture.uart.output.clear();
    test_clock::advance(31000);
    const auto request = wire_frame(CMD_GET_TEMPERATURES, {});
    const auto reply = wire_frame(RES_GET_TEMPERATURES, {80, 60, 77, 80, 64, 0x0F, 0, 0, 0});
    bool called = false;
    fixture.exhaust.add_on_state_callback(
        [&](float value)
        {
          CHECK(std::isnan(value));
          if (called)
            return;
          called = true;
          CHECK(fixture.uart.output == request && panel.output.empty());
          test_clock::advance(650);
          fixture.component.set_level(2);
          CHECK(fixture.uart.output == request);
        });
    receive(fixture.component, panel, request);
    fixture.invalid();
    CHECK(called && fixture.component.queued_command_count_ == 1);

    const auto control = wire_frame(CMD_SET_LEVEL, {2});
    auto expected = request;

    // Data arriving during the 650 ms callback is already in the RX queue
    // when the next loop runs. Preserve ownership until it gets one read.
    if (response == VALID)
    {
      fixture.uart.input.assign(reply.begin(), reply.end());
      fixture.component.loop();
      CHECK(panel.output == reply && fixture.uart.output == request);
      CHECK(fixture.component.queued_command_count_ == 1);
      receive(fixture.component, panel, wire_ack);
      expected.insert(expected.end(), wire_ack.begin(), wire_ack.end());
      CHECK(fixture.uart.output == expected);
      fixture.component.loop();
    }
    else if (response == DAMAGED)
    {
      auto damaged = reply;
      damaged[damaged.size() - 3] ^= 0x40;
      fixture.uart.input.assign(damaged.begin(), damaged.end());
      fixture.component.loop();
      CHECK(panel.output.empty() && fixture.uart.output == request);
      fixture.component.loop();
    }
    else if (response == PARTIAL)
    {
      fixture.uart.input.assign(reply.begin(), reply.begin() + 3);
      fixture.component.loop();
      CHECK(fixture.component.caRxIdx_u8 != 0 && panel.output.empty() && fixture.uart.output == request);
      // One grace read, not indefinite extension of a broken transaction.
      fixture.component.loop();
      CHECK(fixture.component.caRxIdx_u8 == 0);
    }
    else
      fixture.component.loop(); // missing reply: ordinary timeout applies

    expected.insert(expected.end(), control.begin(), control.end());
    CHECK(fixture.uart.output == expected && fixture.component.queued_command_count_ == 0);
  }
  // An unsolicited frame already partially received before the callback
  // likewise gets to complete when its continuation is buffered.
  {
    EfficiencyFixture partial;
    partial.all_inputs();
    TestUART panel;
    partial.component.set_proxy_uart_component(&panel);
    partial.uart.output.clear();
    test_clock::advance(31000);
    const auto reply = wire_frame(RES_GET_TEMPERATURES, {80, 60, 77, 80, 64, 0x0F, 0, 0, 0});
    bool called = false;
    partial.exhaust.add_on_state_callback(
        [&](float value)
        {
          CHECK(std::isnan(value));
          if (called)
            return;
          called = true;
          test_clock::advance(650);
          partial.component.set_level(2);
        });
    receive(partial.component, partial.uart, {reply.begin(), reply.begin() + 3});
    CHECK(called && partial.component.caRxIdx_u8 != 0 && partial.uart.output.empty());
    receive(partial.component, partial.uart, {reply.begin() + 3, reply.end()});
    CHECK(panel.output == reply && partial.uart.output.empty() && partial.component.queued_command_count_ == 1);
    receive(partial.component, panel, wire_ack);
    CHECK(partial.uart.output == wire_ack);
    partial.component.loop();
    auto expected = wire_ack;
    const auto control = wire_frame(CMD_SET_LEVEL, {2});
    expected.insert(expected.end(), control.begin(), control.end());
    CHECK(partial.uart.output == expected);
  }

  // Only one grace read per expired transaction, even if a sequence of
  // unrelated valid frames triggers more slow user callbacks.
  {
    EfficiencyFixture repeated;
    repeated.all_inputs();
    TestUART panel;
    repeated.component.set_proxy_uart_component(&panel);
    repeated.uart.output.clear();
    test_clock::advance(31000);
    repeated.exhaust.add_on_state_callback(
        [&](float value)
        {
          CHECK(std::isnan(value));
          repeated.component.set_level(2);
          test_clock::advance(650);
        });
    const auto request = wire_frame(CMD_GET_VALVE_STATUS, {});
    const auto unrelated = wire_frame(RES_GET_TEMPERATURES, {80, 60, 77, 80, 64, 0x0F, 0, 0, 0});
    receive(repeated.component, panel, request);
    CHECK(repeated.component.bus_owner_ == TestComfoAir::BusOwner::PROXY);
    receive(repeated.component, repeated.uart, unrelated);
    CHECK(repeated.component.bus_owner_ == TestComfoAir::BusOwner::PROXY && panel.output == unrelated);
    receive(repeated.component, repeated.uart, unrelated);
    CHECK(repeated.component.bus_owner_ == TestComfoAir::BusOwner::IDLE);
    CHECK(repeated.uart.output == request); // user control is still waiting for ACK
  }
  // Existing queued-control expiry is unchanged by the observer callback.
  EfficiencyFixture fixture;
  fixture.all_inputs();
  TestUART panel;
  fixture.component.set_proxy_uart_component(&panel);
  fixture.uart.output.clear();
  test_clock::advance(31000);
  const auto request = wire_frame(CMD_GET_TEMPERATURES, {});
  fixture.exhaust.add_on_state_callback(
      [&](float value)
      {
        CHECK(std::isnan(value));
        fixture.component.set_level(2);
        test_clock::advance(5001);
      });
  receive(fixture.component, panel, request);
  CHECK(fixture.component.queued_command_count_ == 1);
  fixture.component.loop();
  CHECK(fixture.uart.output == request && fixture.component.queued_command_count_ == 0);
}
