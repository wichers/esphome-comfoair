#pragma once

#include "protocol_support.h"

inline void bind_probe_flags(TestComfoAir &c, esphome::binary_sensor::BinarySensor (&s)[7])
{
  c.set_outside_air_sensor_present(&s[0]);
  c.set_supply_air_sensor_present(&s[1]);
  c.set_return_air_sensor_present(&s[2]);
  c.set_exhaust_air_sensor_present(&s[3]);
  c.set_ewt_sensor_present(&s[4]);
  c.set_reheating_sensor_present(&s[5]);
  c.set_kitchen_hood_sensor_present(&s[6]);
}

inline void probe_flags_capture_and_expiry()
{
  TestUART uart;
  TestComfoAir c;
  esphome::binary_sensor::BinarySensor s[7];
  bind_probe_flags(c, s);
  c.set_uart_parent(&uart);
  c.set_communication_timeout(2000);
  c.setup();
  for (auto &flag : s)
    CHECK(!flag.has_state());
  auto check_mask = [&](uint8_t mask)
  {
    for (uint8_t i = 0; i < 7; ++i)
      CHECK(s[i].has_state() && s[i].state == bool(mask & (1u << i)));
  };

  // Checksum-bearing CA350 / CC Ease frame from #113, preserved verbatim
  // in profiles/unleashed/tests/recorder_test.h, CAPTURED_FRAMES.
  std::vector<uint8_t> real{0x07, 0xF0, 0x00, 0xD2, 0x09, 0x58, 0x3E, 0x4E, 0x52,
                            0x43, 0x0F, 0x28, 0x28, 0x28, 0x88, 0x07, 0x0F};
  receive(c, uart, real);
  CHECK(uart.output == wire_ack);
  check_mask(0x0F);

  // Independent synthetic masks isolate swapped bits and ignore reserved bit 7.
  for (uint8_t i = 0; i < 8; ++i)
  {
    const auto bit = static_cast<uint8_t>(1u << i);
    receive(c, uart, wire_frame(0xD2, {88, 62, 78, 82, 67, bit, 40, 40, 40}));
    check_mask(bit);
  }
  test_clock::advance(1200);
  // A short D2 with a mask-looking byte, bad checksum, an ordinary 0x10,
  // and a valid unrelated reply must neither update nor refresh presence.
  receive(c, uart, wire_frame(0xD2, {88, 62, 78, 82, 67, 0x7F}));
  auto corrupt = real;
  corrupt[14] ^= 1;
  receive(c, uart, corrupt);
  receive(c, uart, wire_frame(0x10, {62, 78, 82, 67}));
  check_mask(0);
  test_clock::advance(1000);
  receive(c, uart, wire_frame(0x0C, {12, 13, 0, 9, 0, 8}));
  for (auto &flag : s)
    CHECK(!flag.has_state());
  receive(c, uart, real);
  check_mask(0x0F);
}

inline void probe_flags_no_additional_polls()
{
  TestUART a, b;
  TestComfoAir ordinary, observed;
  esphome::binary_sensor::BinarySensor flags[7];
  bind_probe_flags(observed, flags);
  observed.set_uart_parent(&a);
  ordinary.set_uart_parent(&b);
  observed.setup();
  ordinary.setup();
  for (uint8_t i = 0; i < 50; ++i)
  {
    observed.update();
    ordinary.update();
    CHECK(a.output == b.output);
  }
}

inline void probe_flags_after_panel_ack()
{
  TestUART unit, panel;
  TestComfoAir c;
  esphome::binary_sensor::BinarySensor flag;
  c.set_uart_parent(&unit);
  c.set_proxy_uart_component(&panel);
  c.set_outside_air_sensor_present(&flag);
  c.setup();
  const auto request = wire_frame(0xD1, {});
  const auto reply = wire_frame(0xD2, {88, 62, 78, 82, 67, 15, 40, 40, 40});
  receive(c, panel, request);
  CHECK(unit.output == request);
  unit.output.clear();
  receive(c, unit, wire_ack);
  CHECK(panel.output == wire_ack);
  panel.output.clear();
  int callbacks = 0;
  flag.set_trigger_on_initial_state(true);
  flag.add_on_state_callback(
      [&](bool state)
      {
        ++callbacks;
        CHECK(state && panel.output == reply && unit.output == wire_ack);
        test_clock::advance(650);
        c.set_level(2); // Simulate a user automation, never a component-initiated control.
      });
  receive(c, unit, reply);
  CHECK(panel.output == reply && unit.output.empty() && !flag.has_state());
  test_clock::advance(100);
  c.loop();
  CHECK(!flag.has_state() && unit.output.empty());
  receive(c, panel, wire_ack);
  auto expected = wire_ack;
  const auto control = wire_frame(CMD_SET_LEVEL, {2});
  expected.insert(expected.end(), control.begin(), control.end());
  CHECK(callbacks == 1 && flag.has_state() && flag.state && unit.output == expected);
}

inline void probe_flags_drop_stale_pending_snapshot()
{
  TestUART unit, panel;
  TestComfoAir c;
  esphome::binary_sensor::BinarySensor flag;
  c.set_uart_parent(&unit);
  c.set_proxy_uart_component(&panel);
  c.set_communication_timeout(2000);
  c.set_outside_air_sensor_present(&flag);
  c.setup();
  const auto request = wire_frame(0xD1, {});
  const auto reply = wire_frame(0xD2, {88, 62, 78, 82, 67, 15, 40, 40, 40});
  receive(c, panel, {request.begin(), request.begin() + 3});
  receive(c, unit, reply);
  CHECK(panel.output == reply && !flag.has_state());
  test_clock::advance(2100);
  c.loop();
  CHECK(!flag.has_state());
  receive(c, panel, {request.begin() + 3, request.end()});
  CHECK(unit.output == request && !flag.has_state());
  // An unrelated completed transaction (or a quiet bus) cannot resurrect the old D2.
  test_clock::advance(2100);
  c.loop();
  CHECK(!flag.has_state());
  receive(c, unit, reply);
  CHECK(!flag.has_state());
  receive(c, panel, wire_ack);
  CHECK(flag.has_state() && flag.state);
}
