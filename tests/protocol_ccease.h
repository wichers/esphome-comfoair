#pragma once

#include "protocol_support.h"

inline void check_ccease_reply(const std::vector<uint8_t> &reply, bool immediate_ack)
{
  TestUART unit, display;
  TestComfoAir component;
  component.set_uart_parent(&unit);
  component.set_proxy_uart_component(&display);
  const auto idle = TestComfoAir::BusOwner::IDLE;
  const auto proxy = TestComfoAir::BusOwner::PROXY;
  const std::vector<uint8_t> ack{0x07, 0xF3};
  // Synthetic 0x35 request using the fields in registers.h: Monday, 14:07,
  // 20 °C, v1.2. The minute 0x07 is escaped on the wire.
  const std::vector<uint8_t> request{0x07, 0xF0, 0, 0x35, 5, 2, 14, 7, 7, 80, 0x12, 0x60, 7, 0x0F};
  const unsigned code = reply[3];
  const unsigned payload_size = reply[4];
  auto expect = [code, payload_size](bool condition, const char *description)
  {
    if (!condition)
    {
      std::fprintf(stderr, "FAIL synthetic 0x35 -> 0x%02X (%u payload bytes): %s\n", code, payload_size, description);
      std::abort();
    }
  };
  auto receive = [&](TestUART &source, const std::vector<uint8_t> &wire)
  {
    expect(source.input.empty(), "previous input not drained");
    source.input.assign(wire.begin(), wire.end());
    component.loop();
  };

  receive(display, request);
  expect(unit.output == request && display.output.empty() && component.bus_owner_ == proxy,
         "request not forwarded cleanly");
  unit.output.clear();
  receive(unit, ack);
  expect(unit.output.empty() && display.output == ack && component.bus_owner_ == proxy,
         "intermediate unit ACK not forwarded cleanly");
  display.output.clear();
  receive(unit, reply);
  expect(unit.output.empty() && display.output == reply, "reply not mirrored without extra writes");
  expect(component.bus_owner_ == (immediate_ack ? idle : proxy), "unexpected transaction ownership after reply");
  display.output.clear();
  receive(display, ack);
  expect(unit.output == (immediate_ack ? ack : std::vector<uint8_t>{}) && display.output.empty(),
         "unexpected panel ACK timing");

  // Drive the real timeout/drain path without a 500 ms wall-clock sleep.
  test_clock::advance(500);
  component.loop();
  expect(unit.output == (immediate_ack ? ack : std::vector<uint8_t>{}),
         "panel ACK arrived before the transaction timeout elapsed");
  test_clock::advance(1);
  component.loop();
  component.loop();
  expect(unit.output == ack && display.output.empty() && component.bus_owner_ == idle,
         "timeout/drain did not leave exactly one forwarded panel ACK");
  expect(unit.input.empty() && display.input.empty() && component.queued_command_count_ == 0,
         "leftover RX data or control writes");
  unit.output.clear();

  // A subsequent read-only fan status poll still gets through, with no
  // delayed control command or duplicate ACK ahead of it.
  const std::vector<uint8_t> fan_poll{7, 0xF0, 0, 0x0B, 0, 0xB8, 7, 0x0F};
  receive(display, fan_poll);
  expect(unit.output == fan_poll && display.output.empty() && component.bus_owner_ == proxy,
         "next fan-status read not forwarded cleanly");
  std::printf("PASS synthetic 0x35 -> 0x%02X (%u payload bytes): reply forwarded; panel ACK %s; "
              "next fan read forwarded; no extra TX\n",
              code, payload_size, immediate_ack ? "immediate" : "forwarded after simulated timeout/drain");
}

inline void run_ccease_characterization()
{
  // Same empty payload: isolate command matching without assuming a real payload.
  check_ccease_reply({7, 0xF0, 0, 0x36, 0, 0xE3, 7, 0x0F}, true);
  check_ccease_reply({7, 0xF0, 0, 0x3C, 0, 0xE9, 7, 0x0F}, false);
  // Ten synthetic display bytes based on CMD_SET_DISPLAY's field layout in
  // registers.h. Length excludes the second 0x07 inserted on the wire. This
  // exercises payload forwarding, not a confirmed 0x35/0x3C hardware pairing.
  check_ccease_reply({7, 0xF0, 0, 0x3C, 10, 0x84, 0x08, 0x80, 7, 7, 0, 0x3F, 0x06, 0x5B, 0x4F, 0x20, 0x15, 7, 0x0F},
                     false);
}
