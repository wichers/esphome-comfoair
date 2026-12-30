#pragma once

#include "protocol_support.h"

// Fixed wire traffic is independent of the production encoder/decoder.
struct ProxyFixture
{
  TestUART unit, display;
  TestComfoAir component;
  const std::vector<uint8_t> poll_level{7, 0xF0, 0, 0xCD, 0, 0x7A, 7, 0x0F};
  const std::vector<uint8_t> display_poll = poll_level;
  const std::vector<uint8_t> unit_reply = wire_frame(0xCE, {15, 35, 50, 15, 35, 50, 35, 35, 2, 1, 70, 70});
  ProxyFixture()
  {
    component.set_uart_parent(&unit);
    component.set_proxy_uart_component(&display);
    component.setup();
  }
  void from_unit(const std::vector<uint8_t> &wire) { receive(component, unit, wire); }
  void from_panel(const std::vector<uint8_t> &wire) { receive(component, display, wire); }
};

inline std::vector<uint8_t> both(const std::vector<uint8_t> &first, const std::vector<uint8_t> &second)
{
  auto bytes = first;
  bytes.insert(bytes.end(), second.begin(), second.end());
  return bytes;
}

inline void proxy_poll_retries_partial_frame()
{
  using namespace esphome;
  ProxyFixture bus;
  auto &component = bus.component;
  auto &unit = bus.unit;
  const auto &poll_level = bus.poll_level;
  // A poll that cannot be sent keeps its slot. A slot without entities still
  // advances, also after an earlier failed send.
  bus.from_unit({7, 0xF0, 0}); // The unit started sending a frame.
  component.update_counter_ = 3;
  component.update();
  CHECK(unit.output.empty() && component.update_counter_ == 3);
  test_clock::advance(501);
  component.loop(); // Drain the partial frame, then service the one owed slot.
  CHECK(unit.output == poll_level && component.update_counter_ == 4);
  CHECK(component.bus_owner_ == TestComfoAir::BusOwner::ESP);
  unit.output.clear();
  bus.from_unit(bus.unit_reply);
  CHECK(unit.output == wire_ack && component.bus_owner_ == TestComfoAir::BusOwner::IDLE);
  unit.output.clear();
  component.update_counter_ = 0; // Fan status, but no fan entities.
  component.update();
  CHECK(unit.output.empty() && component.update_counter_ == 1);
  component.update_counter_ = 3;
  component.update();
  CHECK(unit.output == poll_level && component.update_counter_ == 4);
  CHECK(component.bus_owner_ == TestComfoAir::BusOwner::ESP);
}

inline void proxy_timed_out_frame_does_not_block_next_command(bool poll_in_flight)
{
  using namespace esphome;
  ProxyFixture bus;
  auto &component = bus.component;
  auto &unit = bus.unit;
  auto &display = bus.display;
  const auto &poll_level = bus.poll_level;
  // Check both a partial reply to an ESP poll and partial unsolicited traffic.
  if (poll_in_flight)
  {
    component.update_counter_ = 3;
    component.update();
    CHECK(unit.output == poll_level);
  }
  bus.from_unit({7, 0xF0, 0});
  CHECK(component.caRxIdx_u8 != 0);
  test_clock::advance(500);
  component.loop();
  CHECK(component.caRxIdx_u8 != 0);
  test_clock::advance(1);
  component.loop();
  CHECK(component.bus_owner_ == TestComfoAir::BusOwner::IDLE && component.caRxIdx_u8 == 0);
  unit.output.clear();
  component.set_level(2);
  CHECK(unit.output == wire_frame(0x99, {2}));
  bus.from_unit(wire_ack);
  CHECK(component.bus_owner_ == TestComfoAir::BusOwner::IDLE && display.output.empty());
}

inline void proxy_display_acks_its_own_reply()
{
  using namespace esphome;
  ProxyFixture bus;
  auto &component = bus.component;
  auto &unit = bus.unit;
  auto &display = bus.display;
  const auto &display_poll = bus.display_poll;
  const auto &unit_reply = bus.unit_reply;
  bus.from_panel(display_poll);
  CHECK(unit.output == display_poll && component.bus_owner_ == TestComfoAir::BusOwner::PROXY);
  unit.output.clear();
  bus.from_unit(unit_reply);
  CHECK(unit.output.empty() && display.output == unit_reply);
  CHECK(component.bus_owner_ == TestComfoAir::BusOwner::IDLE);
  bus.from_panel(wire_ack);
  CHECK(unit.output == wire_ack);
}

inline void proxy_quiet_window_waits_for_panel_ack()
{
  using namespace esphome;
  ProxyFixture bus;
  auto &component = bus.component;
  auto &unit = bus.unit;
  const auto &display_poll = bus.display_poll;
  const auto &unit_reply = bus.unit_reply;
  bus.from_panel(display_poll);
  unit.output.clear();
  component.set_level(2);
  bus.from_unit(unit_reply);
  test_clock::advance(249);
  component.loop();
  CHECK(unit.output.empty());
  test_clock::advance(1);
  component.loop();
  CHECK(unit.output == wire_frame(0x99, {2}));
}

inline void proxy_prioritizes_queued_control_over_panel_poll()
{
  using namespace esphome;
  ProxyFixture bus;
  auto &component = bus.component;
  auto &unit = bus.unit;
  auto &display = bus.display;
  const auto &display_poll = bus.display_poll;
  const auto &unit_reply = bus.unit_reply;
  // A climate request while the display owns the bus is queued, not dropped.
  bus.from_panel(display_poll);
  CHECK(component.bus_owner_ == TestComfoAir::BusOwner::PROXY);
  unit.output.clear();
  auto high = component.make_call();
  high.set_fan_mode(climate::CLIMATE_FAN_HIGH);
  component.control(high);
  CHECK(unit.output.empty() && component.queued_command_count_ == 1);
  // The command waits for the unit's reply and the display's ACK. Polls wait
  // for queued commands.
  bus.from_unit(unit_reply);
  component.loop();
  component.update_counter_ = 3;
  component.update();
  CHECK(unit.output.empty() && component.update_counter_ == 3);
  // A display that polls again at once must not starve the queue: the ESP
  // command goes first, and the display poll waits for its ACK.
  display.output.clear();
  bus.from_panel(both(wire_ack, display_poll));
  CHECK(unit.output == both(wire_ack, wire_frame(0x99, {4})));
  CHECK(component.queued_command_count_ == 0 && component.bus_owner_ == TestComfoAir::BusOwner::ESP);
  unit.output.clear();
  bus.from_unit(wire_ack);
  CHECK(display.output.empty()); // The ACK to the ESP is not mirrored.
  CHECK(unit.output == display_poll && component.bus_owner_ == TestComfoAir::BusOwner::PROXY);
  unit.output.clear();
  bus.from_unit(unit_reply);
  CHECK(unit.output.empty() && component.update_counter_ == 3);
  bus.from_panel(wire_ack);
  // The due update first performs the existing refresh after the queued
  // level write; it consumes one tick without advancing the ordinary slot.
  CHECK(unit.output == both(wire_ack, display_poll) && component.update_counter_ == 3);
  CHECK(component.bus_owner_ == TestComfoAir::BusOwner::ESP);
  unit.output.clear();
  bus.from_unit(unit_reply);
  CHECK(unit.output == wire_ack && component.bus_owner_ == TestComfoAir::BusOwner::IDLE);
  unit.output.clear();
  component.loop();
  CHECK(unit.output.empty() && component.update_counter_ == 3);
}

inline void proxy_queue_is_ordered_deduplicated_and_bounded()
{
  using namespace esphome;
  ProxyFixture bus;
  auto &component = bus.component;
  auto &unit = bus.unit;
  const auto &display_poll = bus.display_poll;
  const auto &unit_reply = bus.unit_reply;
  // Queued commands go out in order, one per transaction. A newer level
  // replaces a queued level. The two resets stay separate, and the queue is bounded.
  bus.from_panel(display_poll);
  component.set_level(1);
  component.set_level(2);
  component.set_comfort_temperature(21.5f);
  component.reset_filters();
  component.reset_errors();
  component.reset_errors();
  CHECK(component.queued_command_count_ == 4);
  const uint8_t extra[] = {0};
  CHECK(!component.send_control_command_(0x9F, extra, sizeof(extra)));
  unit.output.clear();
  bus.from_unit(unit_reply);
  bus.from_panel(wire_ack);
  CHECK(unit.output == wire_ack);
  const std::vector<std::vector<uint8_t>> expected = {
      wire_frame(0x99, {2}),
      wire_frame(CMD_SET_COMFORT_TEMPERATURE, {83}),
      wire_frame(CMD_RESET_AND_SELF_TEST, {0, 0, 0, 1}),
      wire_frame(CMD_RESET_AND_SELF_TEST, {1, 0, 0, 0}),
  };
  for (const auto &frame : expected)
  {
    unit.output.clear();
    component.loop();
    CHECK(unit.output == frame);
    component.loop();
    CHECK(unit.output == frame); // Nothing more until the ACK.
    bus.from_unit(wire_ack);
  }
  unit.output.clear();
  component.loop();
  CHECK(component.queued_command_count_ == 0 && unit.output.empty());
}

inline void proxy_drops_expired_commands_and_recovers()
{
  using namespace esphome;
  ProxyFixture bus;
  auto &component = bus.component;
  auto &unit = bus.unit;
  auto &display = bus.display;
  const auto &display_poll = bus.display_poll;
  const auto &unit_reply = bus.unit_reply;
  bus.from_panel(display_poll);
  unit.output.clear();
  component.set_level(0);
  CHECK(component.queued_command_count_ == 1);
  // More than five seconds of silence expires both the bus transaction and
  // the queued command, without writing the obsolete control.
  test_clock::advance(5001);
  component.loop();
  CHECK(unit.output.empty() && component.queued_command_count_ == 0);
  bus.from_panel(display_poll);
  CHECK(unit.output == display_poll);
  unit.output.clear();
  bus.from_unit(unit_reply);
  bus.from_panel(wire_ack);
  CHECK(unit.output == wire_ack && display.output == unit_reply);
}

inline void proxy_intermediate_ack_preserves_read_owner()
{
  using namespace esphome;
  ProxyFixture bus;
  auto &component = bus.component;
  auto &unit = bus.unit;
  auto &display = bus.display;
  const auto &display_poll = bus.display_poll;
  const auto &unit_reply = bus.unit_reply;
  // An intermediate ACK must not hand an ESP poll's reply to a waiting display.
  unit.output.clear();
  display.output.clear();
  component.update_counter_ = 3;
  component.update();
  CHECK(component.bus_owner_ == TestComfoAir::BusOwner::ESP);
  bus.from_panel(display_poll);
  unit.output.clear();
  bus.from_unit(wire_ack);
  CHECK(component.bus_owner_ == TestComfoAir::BusOwner::ESP);
  CHECK(unit.output.empty() && display.output.empty());
  bus.from_unit(unit_reply);
  CHECK(unit.output == both(wire_ack, display_poll) && display.output.empty());
  CHECK(component.bus_owner_ == TestComfoAir::BusOwner::PROXY);
  // The same ACK/reply sequence keeps the display's ownership until its reply.
  bus.from_unit(wire_ack);
  CHECK(component.bus_owner_ == TestComfoAir::BusOwner::PROXY);
  bus.from_unit(unit_reply);
  CHECK(component.bus_owner_ == TestComfoAir::BusOwner::IDLE);
  CHECK(display.output == both(wire_ack, unit_reply));
  bus.from_panel(wire_ack);
}
