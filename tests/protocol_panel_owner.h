#pragma once

#include "protocol_support.h"

// The set of CA200 reply codes comes from thk29's physical PR #123 report.
// This chronology is synthetic: the attached captures are panel-only 0x37.
// 0x39/0x40 follows the documented protocol and the fork, not a physical pairing.
inline void panel_owner_known_replies_and_own_poll()
{
  const auto display =
      std::vector<uint8_t>{7, 0xF0, 0, 0x3C, 10, 0x82, 0x0E, 0xE6, 0x66, 7, 7, 0x5B, 0, 0, 0, 0xE0, 0x11, 7, 0x0F};
  const auto button_status = std::vector<uint8_t>{7, 0xF0, 0, 0x37, 7, 0, 0, 0, 0, 0, 0, 3, 0xEE, 7, 0x0F};
  const auto poll = wire_frame(CMD_GET_BOOTLOADER_VERSION, {});
  struct Exchange
  {
    std::vector<uint8_t> request, reply;
  };
  const Exchange exchanges[] = {{wire_frame(CMD_GET_DATA, {}), display},
                                {wire_frame(CMD_GET_DATA, {}), wire_frame(RES_SET_RS232_MODE, {4})},
                                {wire_frame(CMD_GET_DATA, {}), wire_frame(RES_GET_DATA_2, {0x12, 0x34, 0x56, 0x78})},
                                {wire_frame(CMD_GET_CC_EASE_PARAMETERS, {4, 14, 5, 0x54, 0x12}), display},
                                {button_status, display},
                                {wire_frame(CMD_GET_RF_COMMAND, std::vector<uint8_t>(16, 0)),
                                 wire_frame(RES_GET_RF_COMMAND, std::vector<uint8_t>(21, 0))}};
  TestUART unit, panel;
  TestComfoAir comp;
  comp.set_uart_parent(&unit);
  comp.set_proxy_uart_component(&panel);
  comp.setup();
  for (const auto &exchange : exchanges)
  {
    receive(comp, panel, exchange.request);
    CHECK(unit.output == exchange.request && comp.bus_owner_ == TestComfoAir::BusOwner::PROXY);
    unit.output.clear();
    test_clock::advance(5);
    receive(comp, unit, wire_ack);
    CHECK(panel.output == wire_ack && comp.bus_owner_ == TestComfoAir::BusOwner::PROXY);
    comp.update_counter_ = -4;
    comp.update();
    CHECK(unit.output.empty() && comp.update_counter_ == -4);
    panel.output.clear();
    test_clock::advance(15);
    receive(comp, unit, exchange.reply);
    CHECK(panel.output == exchange.reply && comp.bus_owner_ == TestComfoAir::BusOwner::IDLE);
    comp.update(); // Quiet window must remain closed until the panel ACK.
    CHECK(unit.output.empty() && comp.update_counter_ == -4);
    panel.output.clear();
    test_clock::advance(3);
    receive(comp, panel, wire_ack);
    auto expected = wire_ack;
    expected.insert(expected.end(), poll.begin(), poll.end());
    CHECK(unit.output == expected && comp.bus_owner_ == TestComfoAir::BusOwner::ESP && comp.update_counter_ == -3);
    unit.output.clear();
    test_clock::advance(10);
    comp.loop();
    CHECK(unit.output.empty() && comp.update_counter_ == -3);
    unit.output.clear();
    receive(comp, unit, wire_ack);
    CHECK(unit.output.empty() && panel.output.empty() && comp.bus_owner_ == TestComfoAir::BusOwner::ESP);
    receive(comp, unit, wire_frame(RES_GET_BOOTLOADER_VERSION, {1, 40, 32}));
    CHECK(unit.output == wire_ack && panel.output.empty() && comp.bus_owner_ == TestComfoAir::BusOwner::IDLE);
    unit.output.clear();
  }
}

inline void panel_owner_unrelated_reply_does_not_finish()
{
  for (auto command : {CMD_GET_DATA, CMD_GET_CC_EASE_PARAMETERS, CMD_CCEASE_BUTTON_STATUS, CMD_GET_RF_COMMAND})
  {
    TestUART unit, panel;
    TestComfoAir comp;
    comp.set_uart_parent(&unit);
    comp.set_proxy_uart_component(&panel);
    comp.setup();
    const auto request = wire_frame(command, command == CMD_GET_DATA                 ? std::vector<uint8_t>{}
                                             : command == CMD_GET_CC_EASE_PARAMETERS ? std::vector<uint8_t>(5, 0)
                                             : command == CMD_CCEASE_BUTTON_STATUS   ? std::vector<uint8_t>(7, 0)
                                                                                     : std::vector<uint8_t>(16, 0));
    receive(comp, panel, request);
    unit.output.clear();
    receive(comp, unit, wire_ack);
    CHECK(comp.bus_owner_ == TestComfoAir::BusOwner::PROXY);
    panel.output.clear();
    // Wrong code, too-short display, and valid checksum but wrong extended byte.
    auto extended = wire_frame(RES_GET_CC_EASE_PARAMETERS, std::vector<uint8_t>(10, 0));
    extended[2] = 1;
    extended[extended.size() - 3]++;
    for (const auto &unrelated :
         {wire_frame(0x0C, {1, 1, 0, 1, 0, 1}), wire_frame(RES_GET_CC_EASE_PARAMETERS, {1}), extended})
    {
      receive(comp, unit, unrelated);
      CHECK(panel.output == unrelated && comp.bus_owner_ == TestComfoAir::BusOwner::PROXY);
      CHECK(unit.output.empty());
      panel.output.clear();
    }
    // A broken CA350-shaped frame cannot end any pending panel read.
    // The exported 0x98 records declare zero despite containing 16 bytes.
    auto malformed = wire_frame(0x98, std::vector<uint8_t>(16, 0));
    malformed[4] = 0;
    receive(comp, unit, malformed);
    CHECK(unit.output.empty() && panel.output.empty() && comp.bus_owner_ == TestComfoAir::BusOwner::PROXY);
    receive(comp, panel, wire_ack);
    CHECK(unit.output.empty() && comp.bus_owner_ == TestComfoAir::BusOwner::PROXY);
    test_clock::advance(500);
    comp.loop();
    CHECK(unit.output.empty());
    test_clock::advance(1);
    comp.loop();
    CHECK(unit.output == wire_ack && comp.bus_owner_ == TestComfoAir::BusOwner::IDLE);
  }
}

// Synthetic chronologies; the separate CA350 RX/TX exports have no shared
// clock. Fixture payloads contain no device identity or radio address.
struct PanelReplyShape
{
  uint8_t code, length;
};
inline constexpr PanelReplyShape ca350_panel_reply_shapes[] = {{0x98, 17}, {0x9C, 1}, {0xAA, 8}, {0xCE, 14}, {0xD2, 9},
                                                               {0xE0, 7},  {0xE2, 6}, {0xEC, 7}, {0x3E, 4}};

inline void ca350_panel_data_rotation()
{
  TestUART unit, panel;
  TestComfoAir comp;
  comp.set_uart_parent(&unit);
  comp.set_proxy_uart_component(&panel);
  comp.setup();
  for (const auto &shape : ca350_panel_reply_shapes)
  {
    const auto request = wire_frame(0x33, {});
    receive(comp, panel, request);
    CHECK(unit.output == request && comp.bus_owner_ == TestComfoAir::BusOwner::PROXY);
    unit.output.clear();
    receive(comp, unit, wire_ack);
    CHECK(panel.output == wire_ack && comp.bus_owner_ == TestComfoAir::BusOwner::PROXY);
    panel.output.clear();
    auto invalid_shape = [&](const std::vector<uint8_t> &wire)
    {
      receive(comp, unit, wire);
      CHECK(panel.output == wire && unit.output.empty() && comp.bus_owner_ == TestComfoAir::BusOwner::PROXY);
      panel.output.clear();
    };
    for (const auto n : {shape.length - 1, shape.length + 1})
      invalid_shape(wire_frame(shape.code, std::vector<uint8_t>(n, 0)));
    if (shape.code == 0x98)
      for (const auto n : {0, 16, 20})
        invalid_shape(wire_frame(shape.code, std::vector<uint8_t>(n, 0)));
    for (auto code : {0x38, 0x40})
      invalid_shape(wire_frame(code, std::vector<uint8_t>(code == 0x38 ? 5 : 21, 0)));
    const auto good = wire_frame(shape.code, std::vector<uint8_t>(shape.length, 0));
    auto extended = good;
    extended[2] = 1;
    ++extended[extended.size() - 3]; // All zero-payload fixture checksums here are unescaped.
    invalid_shape(extended);
    auto damaged = good;
    damaged[damaged.size() - 3] ^= 0x40;
    receive(comp, unit, damaged);
    CHECK(unit.output.empty() && panel.output.empty() && comp.bus_owner_ == TestComfoAir::BusOwner::PROXY);
    receive(comp, unit, {good.begin(), good.end() - 1});
    CHECK(unit.output.empty() && panel.output.empty() && comp.bus_owner_ == TestComfoAir::BusOwner::PROXY);
    receive(comp, unit, {good.back()});
    CHECK(panel.output == good && unit.output.empty() && comp.bus_owner_ == TestComfoAir::BusOwner::IDLE);
    panel.output.clear();
    receive(comp, panel, wire_ack);
    CHECK(unit.output == wire_ack);
    unit.output.clear();
  }
}

inline void ca350_panel_wrong_owner()
{
  auto extended_poll = wire_frame(0x33, {});
  extended_poll[2] = 1;
  ++extended_poll[extended_poll.size() - 3];
  // Other pending panel transactions, an unknown poll shape, and our own
  // firmware-version read must not be completed by any of the nine replies.
  for (const auto &request :
       {wire_frame(0x35, std::vector<uint8_t>(5, 0)), wire_frame(0x37, std::vector<uint8_t>(7, 0)),
        wire_frame(0x39, std::vector<uint8_t>(16, 0)), wire_frame(0x33, {1}), extended_poll,
        wire_frame(CMD_GET_FIRMWARE_VERSION, {})})
  {
    const bool own = request[3] == CMD_GET_FIRMWARE_VERSION;
    TestUART unit, panel;
    TestComfoAir comp;
    comp.set_uart_parent(&unit);
    comp.set_proxy_uart_component(&panel);
    comp.setup();
    if (own)
      CHECK(comp.write_command_(CMD_GET_FIRMWARE_VERSION, nullptr, 0));
    else
      receive(comp, panel, request);
    CHECK(unit.output == request);
    unit.output.clear();
    for (const auto &shape : ca350_panel_reply_shapes)
    {
      auto frame = wire_frame(shape.code, std::vector<uint8_t>(shape.length, 0));
      receive(comp, unit, frame);
      CHECK(comp.bus_owner_ == (own ? TestComfoAir::BusOwner::ESP : TestComfoAir::BusOwner::PROXY));
      if (own)
        CHECK(unit.output == wire_ack && panel.output.empty());
      else
        CHECK(unit.output.empty() && panel.output == frame);
      unit.output.clear();
      panel.output.clear();
    }
  }
}
