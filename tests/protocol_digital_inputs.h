#pragma once

#include "protocol_support.h"

inline void bind_digital_inputs(TestComfoAir &c, esphome::binary_sensor::BinarySensor (&s)[7])
{
  c.set_l1_switch_input(&s[0]);
  c.set_l2_switch_input(&s[1]);
  c.set_bathroom_switch_input(&s[2]);
  c.set_kitchen_hood_switch_input(&s[3]);
  c.set_external_filter_input(&s[4]);
  c.set_heat_recovery_input(&s[5]);
  c.set_bathroom_switch_2_input(&s[6]);
}

// WHR 930 literal checksummed input response, source:
// https://community.home-assistant.io/t/18473/57
// Also present in profiles/unleashed/tests/recorder_test.h CAPTURED_FRAMES.
inline const std::vector<uint8_t> real_idle_inputs{0x07, 0xF0, 0x00, 0x04, 0x02, 0x00, 0x00, 0xB3, 0x07, 0x0F};

inline void digital_inputs_decode_and_expire()
{
  using namespace esphome;
  TestUART uart;
  TestComfoAir c;
  binary_sensor::BinarySensor s[7], online;
  sensor::Sensor age;
  c.set_uart_parent(&uart);
  bind_digital_inputs(c, s);
  c.set_connected(&online);
  c.set_response_age(&age);
  c.set_communication_timeout(2000);
  c.setup();
  for (auto &flag : s)
    CHECK(!flag.has_state());
  auto check_mask = [&s](uint8_t mask)
  {
    for (uint8_t i = 0; i < 7; ++i)
      CHECK(s[i].has_state() && s[i].state == ((mask & (1U << i)) != 0));
  };
  receive(c, uart, real_idle_inputs);
  CHECK(uart.output == wire_ack); // Exactly the pre-existing transport ACK.
  check_mask(0);
  c.check_communication_();
  CHECK(!online.state && std::isnan(age.state)); // Not evidence of poll health.
  for (uint8_t i = 0; i < 7; ++i)
  {
    const uint8_t expected = 1U << i;
    receive(c, uart, wire_frame(RES_GET_INPUTS, {uint8_t(expected & 3), uint8_t(expected >> 2)}));
    check_mask(expected);
  }
  receive(c, uart, wire_frame(RES_GET_INPUTS, {0xFC, 0xE0})); // Ignore undocumented bits.
  check_mask(0);
  test_clock::advance(1200);
  receive(c, uart, wire_frame(RES_GET_INPUTS, {0x03}));             // Short cannot refresh.
  receive(c, uart, wire_frame(RES_GET_INPUTS, {0x03, 0x1F, 0x00})); // Different layout.
  auto corrupt = wire_frame(RES_GET_INPUTS, {3, 31});
  corrupt[7] ^= 0x80;
  receive(c, uart, corrupt);
  receive(c, uart, wire_frame(RES_GET_TEMPERATURES, {80, 52, 72, 81, 55, 15, 40, 40, 40}));
  check_mask(0);
  test_clock::advance(900);
  receive(c, uart, wire_frame(RES_GET_FAN_STATUS, {12, 14, 0, 9, 0, 8}));
  for (auto &flag : s)
    CHECK(!flag.has_state());
  receive(c, uart, real_idle_inputs);
  check_mask(0);
}

inline void digital_inputs_add_no_polls()
{
  TestUART a, b;
  TestComfoAir ordinary, observed;
  esphome::binary_sensor::BinarySensor flags[7];
  bind_digital_inputs(observed, flags);
  ordinary.set_uart_parent(&a);
  observed.set_uart_parent(&b);
  ordinary.setup();
  observed.setup();
  for (uint8_t i = 0; i < 50; ++i)
  {
    ordinary.update();
    observed.update();
    CHECK(a.output == b.output);
  }
  a.output.clear();
  b.output.clear();
  receive(ordinary, a, real_idle_inputs);
  receive(observed, b, real_idle_inputs);
  CHECK(a.output == b.output && a.output == wire_ack);
}

inline void digital_inputs_wait_for_ack_and_direction()
{
  TestUART unit, panel;
  TestComfoAir c;
  esphome::binary_sensor::BinarySensor flags[7];
  bind_digital_inputs(c, flags);
  c.set_uart_parent(&unit);
  c.set_proxy_uart_component(&panel);
  c.setup();
  const auto query = wire_frame(CMD_GET_INPUTS, {});
  const auto reply = wire_frame(RES_GET_INPUTS, {3, 31});
  // The actual observer only sees unit RX. A response-shaped panel frame must
  // not set the flags. Use an isolated component to exercise that direction.
  {
    TestUART u, p;
    TestComfoAir reverse;
    esphome::binary_sensor::BinarySensor f;
    reverse.set_l1_switch_input(&f);
    reverse.set_uart_parent(&u);
    reverse.set_proxy_uart_component(&p);
    reverse.setup();
    receive(reverse, p, reply);
    CHECK(!f.has_state());
  }
  receive(c, panel, query);
  CHECK(unit.output == query);
  unit.output.clear();
  receive(c, unit, wire_ack);
  CHECK(panel.output == wire_ack);
  panel.output.clear();
  int callbacks = 0;
  flags[0].set_trigger_on_initial_state(true);
  flags[0].add_on_state_callback(
      [&](bool state)
      {
        ++callbacks;
        CHECK(state && panel.output == reply && unit.output == wire_ack);
        test_clock::advance(500);
        c.set_level(2); // User callback only; observer itself never sends a control.
      });
  receive(c, unit, reply);
  CHECK(panel.output == reply && unit.output.empty());
  for (auto &flag : flags)
    CHECK(!flag.has_state());
  test_clock::advance(100);
  c.loop();
  CHECK(callbacks == 0 && unit.output.empty());
  receive(c, panel, wire_ack);
  auto expected = wire_ack;
  const auto control = wire_frame(CMD_SET_LEVEL, {2});
  expected.insert(expected.end(), control.begin(), control.end());
  CHECK(callbacks == 1 && flags[0].has_state() && flags[0].state && unit.output == expected);
  // A later entity must not run while that new transaction is in progress.
  CHECK(!flags[1].has_state());
  receive(c, unit, wire_ack);
  c.loop();
  for (auto &flag : flags)
    CHECK(flag.has_state() && flag.state);
}

inline void digital_inputs_stale_while_panel_partial()
{
  TestUART unit, panel;
  TestComfoAir c;
  esphome::binary_sensor::BinarySensor flag;
  c.set_l1_switch_input(&flag);
  c.set_uart_parent(&unit);
  c.set_proxy_uart_component(&panel);
  c.set_communication_timeout(2000);
  c.setup();
  const auto query = wire_frame(CMD_GET_INPUTS, {});
  const auto reply = wire_frame(RES_GET_INPUTS, {1, 0});
  receive(c, panel, {query.begin(), query.begin() + 3});
  receive(c, unit, reply);
  CHECK(panel.output == reply && !flag.has_state());
  test_clock::advance(2100);
  c.loop();
  CHECK(!flag.has_state());
  receive(c, panel, {query.begin() + 3, query.end()});
  CHECK(unit.output == query && !flag.has_state());
  test_clock::advance(2100);
  c.loop();
  CHECK(!flag.has_state());
  receive(c, unit, reply);
  CHECK(!flag.has_state());
  receive(c, panel, wire_ack);
  CHECK(flag.has_state() && flag.state);
}
