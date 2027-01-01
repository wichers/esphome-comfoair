#pragma once

#include "panel_ack_captures.h"
#include "protocol_support.h"

inline const std::vector<uint8_t> deferred_panel_request = wire_frame(CMD_GET_DATA, {});
inline const std::vector<uint8_t> deferred_panel_reply{7, 0xF0, 0, 0x3C, 10, 0x82, 0x0E, 0xE6, 0x66, 7,
                                                       7, 0x5B, 0, 0,    0,  0xE0, 0x11, 7,    0x0F};
inline const std::vector<uint8_t> deferred_temperature_reply =
    wire_frame(RES_GET_TEMPERATURES, {88, 62, 78, 82, 67, 15, 40, 40, 40});
inline const std::vector<uint8_t> deferred_temperature_poll = wire_frame(CMD_GET_TEMPERATURES, {});

inline std::vector<uint8_t> deferred_ack_and(const std::vector<uint8_t> &wire)
{
  auto bytes = wire_ack;
  bytes.insert(bytes.end(), wire.begin(), wire.end());
  return bytes;
}

struct DeferredPollFixture
{
  TestUART unit, panel;
  TestComfoAir comp;
  DeferredPollFixture()
  {
    comp.set_uart_parent(&unit);
    comp.set_proxy_uart_component(&panel);
    comp.setup();
    comp.update_counter_ = 4;
  }
  void from_panel(const std::vector<uint8_t> &wire) { receive(comp, panel, wire); }
  void from_unit(const std::vector<uint8_t> &wire) { receive(comp, unit, wire); }
  void start_panel_poll()
  {
    const auto request = deferred_panel_request;
    from_panel(request);
    CHECK(unit.output == request && comp.bus_owner_ == TestComfoAir::BusOwner::PROXY);
    unit.output.clear();
  }
  void reply_to_panel()
  {
    from_unit(wire_ack);
    CHECK(panel.output == wire_ack && unit.output.empty() && comp.bus_owner_ == TestComfoAir::BusOwner::PROXY);
    panel.output.clear();
    from_unit(deferred_panel_reply);
    CHECK(panel.output == deferred_panel_reply && unit.output.empty() &&
          comp.bus_owner_ == TestComfoAir::BusOwner::IDLE);
    panel.output.clear();
  }
  void finish_own_temperature()
  {
    CHECK(comp.bus_owner_ == TestComfoAir::BusOwner::ESP && comp.update_counter_ == 5);
    unit.output.clear();
    from_unit(wire_ack);
    CHECK(unit.output.empty() && panel.output.empty() && comp.bus_owner_ == TestComfoAir::BusOwner::ESP);
    from_unit(deferred_temperature_reply);
    CHECK(unit.output == wire_ack && panel.output.empty() && comp.bus_owner_ == TestComfoAir::BusOwner::IDLE);
    unit.output.clear();
  }
};

// thk29's report identifies a phase-locked periodic poll which never sees an
// idle bus. These complete bidirectional chronologies are synthetic, not a
// paired physical capture. 80 ms cycles include a normal 0x33 reply + ACK;
// alternating 2 s ticks arrive at +5 ms (owner) or +36 ms (quiet window).
inline void deferred_poll_sustained_panel(bool in_quiet)
{
  using namespace esphome;
  const uint64_t base = test_clock::now_ms;
  DeferredPollFixture bus;
  sensor::Sensor outside, fan, bypass, enthalpy, factor, hours;
  text_sensor::TextSensor filter;
  bus.comp.set_outside_air_temperature(&outside);
  bus.comp.set_intake_fan_speed(&fan);
  bus.comp.set_bypass_valve(&bypass);
  bus.comp.set_enthalpy_temperature(&enthalpy);
  bus.comp.set_bypass_factor(&factor);
  bus.comp.set_level1_hours(&hours);
  bus.comp.set_filter_status(&filter);
  // Slot order from update(); each configured slot should be transmitted
  // exactly once when due, including the status retry in the first sweep.
  const uint8_t expected[] = {CMD_GET_FAN_STATUS,
                              CMD_GET_VALVE_STATUS,
                              CMD_GET_SENSOR_DATA,
                              CMD_GET_VENTILATION_LEVEL,
                              CMD_GET_TEMPERATURES,
                              CMD_GET_FAULTS,
                              CMD_GET_BYPASS_CONTROL_STATUS,
                              CMD_GET_OPERATION_HOURS,
                              CMD_GET_PREHEATING_STATUS,
                              CMD_GET_TIME_DELAY,
                              CMD_GET_STATUS};
  auto normal_reply = [](uint8_t command) -> std::vector<uint8_t>
  {
    switch (command)
    {
    case CMD_GET_FAN_STATUS:
      return {25, 28, 0, 10, 0, 10};
    case CMD_GET_VALVE_STATUS:
      return {0, 0, 0, 0};
    case CMD_GET_SENSOR_DATA:
      return std::vector<uint8_t>(17, 0);
    case CMD_GET_VENTILATION_LEVEL:
      return {15, 25, 55, 15, 25, 55, 25, 25, 2, 1, 90, 90};
    case CMD_GET_TEMPERATURES:
      return {88, 62, 78, 82, 67, 15, 40, 40, 40};
    case CMD_GET_FAULTS:
      return std::vector<uint8_t>(17, 0);
    case CMD_GET_BYPASS_CONTROL_STATUS:
      return {0, 0, 5, 0, 5, 0, 0};
    case CMD_GET_OPERATION_HOURS:
      return std::vector<uint8_t>(20, 0);
    case CMD_GET_PREHEATING_STATUS:
      return {0, 0, 0, 0, 0, 3};
    case CMD_GET_TIME_DELAY:
      return std::vector<uint8_t>(8, 0);
    case CMD_GET_STATUS:
      return {0, 1, 1, 2, 0, 0, 0, 0, 0, 0, 0};
    default:
      CHECK(false);
      return {};
    }
  };
  unsigned polls = 0;
  int expected_slot = 4;
  bool status_seen = false;
  for (unsigned i = 0; i < 750; ++i)
  {
    const uint64_t start = base + 80 * i;
    test_clock::now_ms = start;
    CHECK(bus.comp.update_counter_ == expected_slot);
    bus.start_panel_poll();
    const bool due = i % 25 == 0; // 30 ticks over 60 s.
    auto attempt = [&]()
    {
      bus.comp.update();
      CHECK(bus.unit.output.empty() && bus.comp.update_counter_ == expected_slot);
    };
    if (due && !in_quiet)
    {
      test_clock::now_ms = start + 5;
      attempt();
    }
    test_clock::now_ms = start + 10;
    bus.from_unit(wire_ack);
    CHECK(bus.panel.output == wire_ack && bus.unit.output.empty());
    bus.panel.output.clear();
    test_clock::now_ms = start + 32;
    bus.from_unit(deferred_panel_reply);
    CHECK(bus.panel.output == deferred_panel_reply && bus.unit.output.empty());
    bus.panel.output.clear();
    if (due && in_quiet)
    {
      test_clock::now_ms = start + 36;
      attempt();
    }
    const uint8_t request = expected[expected_slot];
    test_clock::now_ms = start + 42;
    bus.from_panel(wire_ack);
    auto expected_tx = due ? deferred_ack_and(wire_frame(request, {})) : wire_ack;
    CHECK(bus.unit.output == expected_tx && bus.panel.output.empty());
    bus.unit.output.clear();
    if (due)
    {
      CHECK(bus.comp.bus_owner_ == TestComfoAir::BusOwner::ESP);
      if (request == CMD_GET_STATUS)
        status_seen = true;
      expected_slot++;
      if (expected_slot > 10 || (expected_slot == 10 && status_seen))
        expected_slot = 0;
      CHECK(bus.comp.update_counter_ == expected_slot);
      test_clock::now_ms = start + 52;
      bus.from_unit(wire_ack);
      CHECK(bus.unit.output.empty() && bus.panel.output.empty());
      test_clock::now_ms = start + 79;
      bus.from_unit(wire_frame(request + 1, normal_reply(request)));
      CHECK(bus.unit.output == wire_ack && bus.panel.output.empty());
      bus.unit.output.clear();
      ++polls;
    }
    CHECK(bus.comp.bus_owner_ == TestComfoAir::BusOwner::IDLE);
    bus.comp.loop();
    CHECK(bus.unit.output.empty() && bus.panel.output.empty() && bus.comp.update_counter_ == expected_slot);
  }
  CHECK(polls == 30 && outside.has_state() && outside.state == 11.0f && fan.has_state() && filter.has_state() &&
        hours.has_state());
  std::printf("PASS 750 panel exchanges, %u/30 due slots sent (%s phase), no extra polls\n", polls,
              in_quiet ? "quiet" : "owner");
}

inline void deferred_poll_waits_for_buffered_and_partial_frames()
{
  for (bool panel_partial : {false, true})
  {
    DeferredPollFixture bus;
    // Merely looping idle without a due tick must not introduce traffic.
    for (unsigned i = 0; i < 30; ++i)
      bus.comp.loop();
    CHECK(bus.unit.output.empty() && bus.comp.update_counter_ == 4);
    const auto frame = panel_partial ? deferred_panel_request : deferred_panel_reply;
    auto &source = panel_partial ? bus.panel : bus.unit;
    source.input.assign(frame.begin(), frame.begin() + 3); // Buffered but not yet processed.
    bus.comp.update();
    CHECK(bus.unit.output.empty() && bus.comp.update_counter_ == 4);
    bus.comp.loop();
    CHECK(bus.unit.output.empty() && bus.panel.output.empty());
    bus.comp.update(); // Parsed partial frame is still not an idle opportunity.
    CHECK(bus.unit.output.empty() && bus.comp.update_counter_ == 4);
    receive(bus.comp, source, {frame.begin() + 3, frame.end()});
    if (panel_partial)
    {
      CHECK(bus.unit.output == frame && bus.comp.bus_owner_ == TestComfoAir::BusOwner::PROXY);
      bus.unit.output.clear();
      bus.reply_to_panel();
    }
    else
    {
      CHECK(bus.unit.output.empty() && bus.panel.output == frame);
      bus.panel.output.clear();
    }
    CHECK(bus.unit.output.empty() && bus.comp.update_counter_ == 4);
    // Buffered ACK followed immediately by another panel request: no own TX
    // is allowed between them. The pending request completes first.
    bus.from_panel(deferred_ack_and(deferred_panel_request));
    CHECK(bus.unit.output == deferred_ack_and(deferred_panel_request));
    CHECK(bus.comp.bus_owner_ == TestComfoAir::BusOwner::PROXY && bus.comp.update_counter_ == 4);
    bus.unit.output.clear();
    bus.reply_to_panel();
    bus.from_panel(wire_ack);
    CHECK(bus.unit.output == deferred_ack_and(deferred_temperature_poll));
    bus.finish_own_temperature();
    bus.comp.loop();
    CHECK(bus.unit.output.empty());
  }
}

inline void deferred_poll_coalesces_many_ticks()
{
  DeferredPollFixture bus;
  const auto request = deferred_panel_request;
  bus.from_panel({request.begin(), request.begin() + 3});
  // The existing partial-panel contract deliberately has no timeout. Ten
  // due ticks remain one slot, not ten writes waiting for its completion.
  for (unsigned i = 0; i < 10; ++i)
  {
    test_clock::advance(2000);
    bus.comp.update();
    bus.comp.loop();
    CHECK(bus.unit.output.empty() && bus.comp.update_counter_ == 4);
  }
  bus.from_panel({request.begin() + 3, request.end()});
  CHECK(bus.unit.output == request);
  bus.unit.output.clear();
  bus.reply_to_panel();
  bus.from_panel(wire_ack);
  CHECK(bus.unit.output == deferred_ack_and(deferred_temperature_poll));
  bus.finish_own_temperature();
  for (unsigned i = 0; i < 100; ++i)
    bus.comp.loop();
  CHECK(bus.unit.output.empty() && bus.comp.update_counter_ == 5);
  // The next due tick is an empty filter slot. It consumes one tick rather
  // than sticking a deferred latch or sending a catch-up burst.
  bus.start_panel_poll();
  bus.comp.update();
  bus.reply_to_panel();
  bus.from_panel(wire_ack);
  CHECK(bus.unit.output == wire_ack && bus.comp.update_counter_ == 6);
  bus.unit.output.clear();
  bus.comp.loop();
  CHECK(bus.unit.output.empty() && bus.comp.update_counter_ == 6);
}

inline void deferred_poll_timeout_and_lost_ack_recovery()
{
  for (bool lost_reply : {false, true})
  {
    DeferredPollFixture bus;
    bus.start_panel_poll();
    if (!lost_reply)
      bus.reply_to_panel(); // Lost panel ACK: existing quiet window is 250 ms.
    bus.comp.update();
    CHECK(bus.unit.output.empty() && bus.comp.update_counter_ == 4);
    test_clock::advance(lost_reply ? 500 : 249);
    bus.comp.loop();
    CHECK(bus.unit.output.empty() && bus.comp.update_counter_ == 4);
    test_clock::advance(1);
    bus.comp.loop();
    CHECK(bus.unit.output == deferred_temperature_poll && bus.comp.update_counter_ == 5);
    // This own poll also gets lost. Its slot was already sent, so a timeout
    // releases the owner but must not synthesize a retry or advance again.
    bus.unit.output.clear();
    test_clock::advance(501);
    bus.comp.loop();
    CHECK(bus.unit.output.empty() && bus.comp.bus_owner_ == TestComfoAir::BusOwner::IDLE &&
          bus.comp.update_counter_ == 5);
    bus.comp.loop();
    CHECK(bus.unit.output.empty() && bus.comp.update_counter_ == 5);
    bus.comp.update(); // Next periodic empty slot, as usual.
    CHECK(bus.unit.output.empty() && bus.comp.update_counter_ == 6);
  }
}

inline void deferred_poll_direct_uart_has_no_implicit_ticks()
{
  TestUART unit;
  TestComfoAir comp;
  comp.set_uart_parent(&unit);
  comp.setup();
  comp.update_counter_ = 4;
  for (unsigned i = 0; i < 50; ++i)
    comp.loop();
  CHECK(unit.output.empty() && comp.update_counter_ == 4);
  comp.update();
  CHECK(unit.output == deferred_temperature_poll && comp.update_counter_ == 5);
  unit.output.clear();
  receive(comp, unit, deferred_temperature_reply);
  CHECK(unit.output == wire_ack);
  unit.output.clear();
  comp.loop();
  CHECK(unit.output.empty() && comp.update_counter_ == 5);
}

inline void deferred_poll_finishes_before_next_nested_panel_request()
{
  // Re-use the exact original captured 0x37 bytes from #130. This paired
  // chronology is still synthetic; it checks composition of the two fixes.
  DeferredPollFixture bus;
  const auto &sample = captures.front();
  bus.start_panel_poll();
  bus.comp.update();
  bus.reply_to_panel();
  bus.from_panel(wire_ack);
  CHECK(bus.unit.output == deferred_ack_and(deferred_temperature_poll));
  bus.unit.output.clear();
  // A new panel message arrives while the deferred ESP read owns the bus.
  // Its observed nested ACK and frame remain pending, not interleaved.
  bus.from_panel(sample.raw);
  CHECK(bus.unit.output.empty() && bus.comp.bus_owner_ == TestComfoAir::BusOwner::ESP);
  bus.from_unit(wire_ack);
  CHECK(bus.unit.output.empty() && bus.panel.output.empty());
  bus.from_unit(deferred_temperature_reply);
  CHECK(bus.unit.output == deferred_ack_and(deferred_ack_and(sample.frame)));
  CHECK(bus.comp.bus_owner_ == TestComfoAir::BusOwner::PROXY && bus.comp.update_counter_ == 5);
  bus.unit.output.clear();
  bus.reply_to_panel();
  bus.from_panel(wire_ack);
  CHECK(bus.unit.output == wire_ack && bus.comp.update_counter_ == 5);
  bus.unit.output.clear();
  bus.comp.loop();
  CHECK(bus.unit.output.empty());
}
