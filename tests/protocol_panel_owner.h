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
