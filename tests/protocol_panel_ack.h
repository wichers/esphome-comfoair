#pragma once

#include "panel_ack_captures.h"
#include "protocol_support.h"

inline std::vector<uint8_t> panel_ack_then(const std::vector<uint8_t> &frame)
{
  auto result = wire_ack;
  result.insert(result.end(), frame.begin(), frame.end());
  return result;
}

inline const std::vector<uint8_t> panel_display_frame{7, 0xF0, 0, 0x3C, 10, 0x82, 0x0E, 0xE6, 0x66, 7,
                                                      7, 0x5B, 0, 0,    0,  0xE0, 0x11, 7,    0x0F};

inline void finish_panel_transaction(TestComfoAir &comp, TestUART &unit, TestUART &panel)
{
  unit.output.clear();
  panel.output.clear();
  receive(comp, unit, wire_ack);
  CHECK(panel.output == wire_ack && comp.bus_owner_ == TestComfoAir::BusOwner::PROXY);
  panel.output.clear();
  receive(comp, unit, panel_display_frame);
  CHECK(panel.output == panel_display_frame && comp.bus_owner_ == TestComfoAir::BusOwner::IDLE);
  receive(comp, panel, wire_ack);
  CHECK(unit.output == wire_ack);
  unit.output.clear();
  panel.output.clear();
}

inline void panel_nested_real_captures_forward_both_events()
{
  unsigned replayed = 0;
  for (const auto &sample : captures)
  {
    // Both buffering patterns, with and without a synthetic preceding display.
    // Only the bytes/order and elapsed intra-frame times are real evidence.
    for (bool timed : {false, true})
    {
      for (bool preceding_display : {false, true})
      {
        TestUART unit, panel;
        TestComfoAir comp;
        comp.set_uart_parent(&unit);
        comp.set_proxy_uart_component(&panel);
        comp.setup();
        if (preceding_display)
        {
          receive(comp, unit, panel_display_frame);
          CHECK(unit.output.empty() && panel.output == panel_display_frame);
          panel.output.clear();
        }
        if (timed)
        {
          const uint64_t start = test_clock::now_ms + 5;
          for (size_t i = 0; i < sample.raw.size(); ++i)
          {
            test_clock::now_ms = start + sample.t_us[i] / 1000;
            receive(comp, panel, {sample.raw[i]});
            // A possibly escaped marker is not an ACK until the entire
            // uniquely reconstructed 0x37 passes its checksum.
            if (i + 1 < sample.raw.size())
              CHECK(unit.output.empty());
          }
        }
        else
          receive(comp, panel, sample.raw);
        if (unit.output != panel_ack_then(sample.frame))
          std::fprintf(stderr, "capture #%u timed=%d preceding=%d output length=%zu\n", sample.number, timed,
                       preceding_display, unit.output.size());
        CHECK(unit.output == panel_ack_then(sample.frame));
        CHECK(comp.bus_owner_ == TestComfoAir::BusOwner::PROXY && panel.output.empty());
        finish_panel_transaction(comp, unit, panel);
        // Next clean frame still forwards exactly with no extra ACK.
        receive(comp, panel, sample.frame);
        CHECK(unit.output == sample.frame);
        ++replayed;
      }
    }
  }
  CHECK(replayed == 340);
}

inline void panel_nested_invalid_and_clean_recovery()
{
  for (const auto &sample : captures)
  {
    TestUART unit, panel;
    TestComfoAir comp;
    comp.set_uart_parent(&unit);
    comp.set_proxy_uart_component(&panel);
    comp.setup();
    auto corrupt = sample.raw;
    corrupt[5 + (sample.ack_at <= 5 ? 2 : 0)] ^= 0x40; // Alter data, preserve the original checksum.
    receive(comp, panel, corrupt);
    if (!unit.output.empty())
      std::fprintf(stderr, "corrupt capture #%u sent %zu bytes\n", sample.number, unit.output.size());
    CHECK(unit.output.empty());
    receive(comp, panel, sample.frame);
    if (unit.output != sample.frame)
      std::fprintf(stderr, "clean recovery after capture #%u output length=%zu\n", sample.number, unit.output.size());
    CHECK(unit.output == sample.frame && comp.bus_owner_ == TestComfoAir::BusOwner::PROXY);
  }
}

inline void panel_keep_escaped_data_and_resume_partial()
{
  // Legitimate escaped 07 07 F3 and length byte 07 immediately followed by F3.
  for (const auto &payload :
       {std::vector<uint8_t>{0xF3, 7, 0xF3, 0x0F, 0, 0, 2}, std::vector<uint8_t>{7, 0xF3, 0x0F, 7, 0xF3, 0, 3}})
  {
    TestUART unit, panel;
    TestComfoAir comp;
    comp.set_uart_parent(&unit);
    comp.set_proxy_uart_component(&panel);
    comp.setup();
    const auto frame = wire_frame(CMD_CCEASE_BUTTON_STATUS, payload);
    receive(comp, panel, frame);
    CHECK(unit.output == frame);
  }
  // Ordinary partial panel frames keep their previous behavior: do not
  // invent a time-based discard in this targeted parser change. A sustained
  // partial frame itself sends nothing and the next valid START recovers.
  TestUART unit, panel;
  TestComfoAir comp;
  comp.set_uart_parent(&unit);
  comp.set_proxy_uart_component(&panel);
  comp.setup();
  const auto &frame = captures.front().frame;
  receive(comp, panel, {7, 0xF0, 0, 0x37});
  test_clock::advance(1000);
  comp.loop();
  CHECK(unit.output.empty());
  receive(comp, panel, frame);
  CHECK(unit.output == frame);
  // Candidate parser intentionally does not recover nested ACKs in other
  // command families, unobserved positions, or multiple ACKs in one frame.
  auto other_command = wire_frame(0x35, {4, 14, 5, 0x54, 0x12});
  other_command.insert(other_command.begin() + 4, wire_ack.begin(), wire_ack.end());
  auto unobserved_position = frame;
  unobserved_position.insert(unobserved_position.begin() + 6, wire_ack.begin(), wire_ack.end());
  auto multiple = frame;
  multiple.insert(multiple.begin() + 12, wire_ack.begin(), wire_ack.end());
  multiple.insert(multiple.begin() + 4, wire_ack.begin(), wire_ack.end());
  for (const auto &unrelated : {other_command, unobserved_position, multiple})
  {
    finish_panel_transaction(comp, unit, panel);
    receive(comp, panel, unrelated);
    CHECK(unit.output.empty());
    receive(comp, panel, frame);
    CHECK(unit.output == frame);
  }
}

inline void panel_nested_waits_for_current_owner()
{
  TestUART unit, panel;
  TestComfoAir comp;
  comp.set_uart_parent(&unit);
  comp.set_proxy_uart_component(&panel);
  comp.setup();
  const auto &capture = captures.front();
  // An unrelated ESP poll already owns the unit UART. The recovered panel
  // ACK and frame must be retained, and never injected mid-transaction.
  comp.update_counter_ = -4;
  comp.update();
  CHECK(unit.output == wire_frame(CMD_GET_BOOTLOADER_VERSION, {}));
  unit.output.clear();
  receive(comp, panel, capture.raw);
  CHECK(unit.output.empty() && comp.bus_owner_ == TestComfoAir::BusOwner::ESP);
  receive(comp, unit, wire_ack);
  CHECK(unit.output.empty() && panel.output.empty());
  receive(comp, unit, wire_frame(RES_GET_BOOTLOADER_VERSION, {1, 40, 32}));
  // One ordinary ACK for the completed ESP read, then the received panel
  // ACK, then the recovered panel frame: no duplicate or premature event.
  CHECK(unit.output == panel_ack_then(panel_ack_then(capture.frame)));
  CHECK(comp.bus_owner_ == TestComfoAir::BusOwner::PROXY && panel.output.empty());
  finish_panel_transaction(comp, unit, panel);
}

inline void panel_framing_keeps_ordinary_prefixes_and_bounds()
{
  using namespace esphome::comfoair;
  struct
  {
    uint8_t before{0xA5};
    uint8_t data[MAX_MESSAGE_SIZE]{};
    uint8_t after{0x5A};
  } guarded;
  uint8_t size = 0;
  auto feed = [&](const std::vector<uint8_t> &wire, panel_rx::Event expected)
  {
    unsigned completed = 0;
    for (auto byte : wire)
    {
      const auto event = panel_rx::feed<MAX_MESSAGE_SIZE>(guarded.data, size, byte, MAX_PROTOCOL_DATA_SIZE);
      CHECK(size <= MAX_MESSAGE_SIZE && guarded.before == 0xA5 && guarded.after == 0x5A);
      if (event != panel_rx::Event::NONE && event != panel_rx::Event::INVALID)
      {
        CHECK(event == expected);
        ++completed;
      }
    }
    CHECK(completed == 1 && size == 0);
  };
  for (unsigned suffix = 0; suffix <= 255; ++suffix)
  {
    const std::vector<uint8_t> payload{7, static_cast<uint8_t>(suffix), 7, 7, 0, 0, 3};
    feed(wire_frame(CMD_CCEASE_BUTTON_STATUS, payload), panel_rx::Event::FRAME);
    CHECK(std::equal(payload.begin(), payload.end(), guarded.data + 3));
  }
  // Ordinary raw and doubled checksum 07; maximum fully escaped payload.
  feed({7, 0xF0, 0, 0x5A, 0, 7, 7, 0x0F}, panel_rx::Event::FRAME);
  feed({7, 0xF0, 0, 0x5A, 0, 7, 7, 7, 0x0F}, panel_rx::Event::FRAME);
  const std::vector<uint8_t> maximum(30, 7);
  feed(wire_frame(0x6A, maximum), panel_rx::Event::FRAME);
  CHECK(std::equal(maximum.begin(), maximum.end(), guarded.data + 3));
  // Noise, standalone ACK, then the ordinary frame; no false embedded ACK.
  feed({0x55, 7, 0xF3}, panel_rx::Event::ACK);
  feed(captures.front().frame, panel_rx::Event::FRAME);
}

inline void panel_nested_ack_precedes_queued_control_without_losing_frame()
{
  TestUART unit, panel;
  TestComfoAir comp;
  comp.set_uart_parent(&unit);
  comp.set_proxy_uart_component(&panel);
  comp.setup();
  comp.update_counter_ = -4;
  comp.update();
  unit.output.clear();
  comp.set_level(2); // Existing user control, not generated by the observer/parser.
  CHECK(comp.queued_command_count_ == 1 && unit.output.empty());
  const auto &capture = captures.front();
  receive(comp, panel, capture.raw);
  CHECK(unit.output.empty());
  receive(comp, unit, wire_frame(RES_GET_BOOTLOADER_VERSION, {1, 40, 32}));
  // ACK the ESP reply, forward the panel ACK, then the previously queued
  // ordinary control. Its ACK completes that write; the panel frame follows.
  const auto control = wire_frame(CMD_SET_LEVEL, {2});
  CHECK(unit.output == panel_ack_then(panel_ack_then(control)));
  CHECK(comp.bus_owner_ == TestComfoAir::BusOwner::ESP && comp.queued_command_count_ == 0);
  unit.output.clear();
  receive(comp, unit, wire_ack);
  CHECK(unit.output == capture.frame && comp.bus_owner_ == TestComfoAir::BusOwner::PROXY);
  finish_panel_transaction(comp, unit, panel);
}
