#pragma once

#include "protocol_proxy.h"

// sikkek's WHR950 readings in #109: off = 0/0, 10 min = 1/0, 30 and
// 60 min = 0/1. Only those two bits were reported: other D6 bytes, frame
// wrapping and timing are synthetic, NOT hardware captures.
inline std::vector<uint8_t> rf_status(uint8_t bits) { return wire_frame(0xD6, {0, 0, 1, 1, 0, 0, bits, 0, 0, 0, 0}); }

inline void rf_timer_observes_bits_not_airflow()
{
  DecoderFixture f;
  esphome::binary_sensor::BinarySensor timer;
  esphome::sensor::Sensor level, supply;
  f.component.set_rf_timer_active(&timer);
  f.component.set_ventilation_level(&level);
  f.component.set_supply_air_level(&supply);
  // Real WHR950 0xCE payloads from BathroomTimer10min.txt, 17:11:51 and
  // 17:13:09 (#109). Base level is 1 both times, supply rises 35 -> 100.
  receive(f.component, f.uart, wire_frame(0xCE, {15, 38, 65, 15, 35, 65, 38, 35, 2, 1, 100, 100, 0, 0}));
  CHECK(!timer.has_state() && level.state == 1 && supply.state == 35);
  receive(f.component, f.uart, rf_status(0));
  CHECK(timer.has_state() && !timer.state);
  receive(f.component, f.uart, wire_frame(0xCE, {15, 38, 65, 15, 35, 65, 100, 100, 2, 1, 100, 100, 0, 0}));
  CHECK(!timer.state && level.state == 1 && supply.state == 100);
  for (uint8_t flags : {0x20, 0x00, 0x40, 0x00, 0x40, 0x00, 0x60, 0x80})
  {
    receive(f.component, f.uart, rf_status(flags));
    CHECK(timer.has_state() && timer.state == ((flags & 0x60) != 0));
    CHECK(level.state == 1 && supply.state == 100);
  }
  receive(f.component, f.uart, wire_frame(0xD6, {0, 0, 1, 1, 0, 0, 0x20}));
  CHECK(!timer.state);
}

inline void rf_timer_optional_due_poll()
{
  for (bool enabled : {false, true})
  {
    // Cross uint32_t millis wrap; a complete panel/unit read also resets the deadline.
    test_clock::now_ms = UINT32_MAX - 10000u;
    DecoderFixture f;
    esphome::binary_sensor::BinarySensor timer, p15;
    f.component.set_p15_active(&p15); // Existing flag alone retains the old schedule.
    if (enabled)
      f.component.set_rf_timer_active(&timer);
    receive(f.component, f.uart, rf_status(0));
    auto tick = [&]()
    {
      f.uart.output.clear();
      f.component.update();
      return f.uart.output;
    };
    f.component.update_counter_ = 3;
    test_clock::advance(29999);
    CHECK(tick() == wire_frame(0xCD, {}));
    f.component.update_counter_ = 3;
    test_clock::advance(1);
    CHECK(tick() == wire_frame(enabled ? 0xD5 : 0xCD, {}));
    if (enabled)
    {
      CHECK(f.component.update_counter_ == 3);
      // Even if only one tick per interval is serviced, telemetry gets its turn.
      test_clock::advance(30001);
      CHECK(tick() == wire_frame(0xCD, {}));
      CHECK(f.component.update_counter_ == 4);
    }
  }
}

inline void rf_timer_unknown_on_status_loss()
{
  DecoderFixture f;
  esphome::binary_sensor::BinarySensor timer;
  f.component.set_rf_timer_active(&timer);
  receive(f.component, f.uart, rf_status(0x20));
  CHECK(timer.has_state() && timer.state);
  test_clock::advance(89000);
  receive(f.component, f.uart, wire_frame(0xE2, {0, 0, 0, 0, 0, 0}));
  test_clock::advance(1000);
  f.component.loop();
  CHECK(timer.has_state() && timer.state);
  test_clock::advance(1);
  f.component.loop();
  CHECK(!timer.has_state()); // Other valid traffic cannot extend the D6 lifetime.
  receive(f.component, f.uart, rf_status(0x40));
  CHECK(timer.has_state() && timer.state);
  f.component.set_communication_timeout(1000);
  test_clock::advance(1001);
  f.component.loop();
  CHECK(!timer.has_state()); // Complete outage honours the configured, shorter timeout.
  receive(f.component, f.uart, rf_status(0));
  CHECK(timer.has_state() && !timer.state);
}

inline void rf_timer_yields_to_panel()
{
  for (bool partial : {false, true})
  {
    ProxyFixture f;
    esphome::binary_sensor::BinarySensor timer;
    f.component.set_rf_timer_active(&timer);
    f.from_unit(rf_status(0));
    f.from_panel(wire_ack);
    CHECK(timer.has_state() && !timer.state);
    f.component.update_counter_ = 3;
    test_clock::advance(30001);
    f.unit.output.clear();
    f.display.output.clear();
    const auto status_poll = wire_frame(0xD5, {});
    // The due ESP poll must not get in front of buffered or partially read panel traffic.
    f.display.input.push_back(7);
    if (partial)
      f.component.loop(); // Parser has already consumed the first byte.
    f.component.update();
    CHECK(f.unit.output.empty());
    if (!partial)
      f.component.loop();
    f.from_panel(std::vector<uint8_t>(status_poll.begin() + 1, status_poll.end()));
    CHECK(f.unit.output == status_poll);
    f.component.update();
    CHECK(f.unit.output == status_poll);
    f.from_unit(rf_status(0x40));
    CHECK(f.display.output == rf_status(0x40) && !timer.state); // Forward first, no extra ACK.
    f.component.update();
    CHECK(f.unit.output == status_poll);
    f.from_panel(wire_ack);
    CHECK(f.unit.output == both(status_poll, wire_ack) && timer.state);
    f.unit.output.clear();
    f.component.update();
    CHECK(f.unit.output == wire_frame(0xCD, {})); // Resume regular telemetry.
  }
}

inline void rf_timer_partial_input_cannot_starve_recovery()
{
  DecoderFixture f;
  esphome::binary_sensor::BinarySensor timer;
  f.component.set_rf_timer_active(&timer);
  receive(f.component, f.uart, rf_status(0));
  test_clock::advance(30001);
  receive(f.component, f.uart, {7, 0xF0, 0}); // Truncated on a direct connection.
  f.uart.output.clear();
  f.component.update_counter_ = 3;
  f.component.update();
  CHECK(f.uart.output.empty() && f.component.update_counter_ == 3);
  test_clock::advance(2000);
  f.component.update();
  CHECK(f.uart.output == wire_frame(0xCD, {}) && f.component.update_counter_ == 4);
}
