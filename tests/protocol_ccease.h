#pragma once

#include "protocol_support.h"

inline void check_ccease_reply(const std::vector<uint8_t> &reply, bool immediate_ack)
{
  TestUART unit, display;
  TestComfoAir component;
  component.set_uart_parent(&unit);
  component.set_proxy_uart_component(&display);
  esphome::text_sensor::TextSensor raw;
  component.set_cc_ease_display_raw(&raw);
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
  CHECK(!raw.has_state()); // Publication waits for the panel ACK path.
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
  CHECK(raw.has_state() == (code == 0x3C && payload_size == 10));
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
  check_ccease_reply({7, 0xF0, 0, 0x36, 0, 0xE3, 7, 0x0F}, false);
  check_ccease_reply({7, 0xF0, 0, 0x3C, 0, 0xE9, 7, 0x0F}, false);
  // Ten synthetic display bytes based on CMD_SET_DISPLAY's field layout in
  // registers.h. Length excludes the second 0x07 inserted on the wire. This
  // exercises payload forwarding and the candidate reply-owner mapping, not
  // a physical CA350 0x35/0x3C hardware pairing.
  check_ccease_reply({7, 0xF0, 0, 0x3C, 10, 0x84, 0x08, 0x80, 7, 7, 0, 0x3F, 0x06, 0x5B, 0x4F, 0x20, 0x15, 7, 0x0F},
                     true);
}

// Christian's CA350 Lux capture in #113 anchors the data and its decoded
// meaning. The independent encoder supplies the framing; variants are synthetic.
inline void check_passive_ccease()
{
  using namespace esphome;
  for (bool proxy : {false, true})
  {
    TestUART unit, panel;
    TestComfoAir component;
    component.set_uart_parent(&unit);
    if (proxy)
      component.set_proxy_uart_component(&panel);
    text_sensor::TextSensor raw, decoded;
    component.set_cc_ease_display_raw(&raw);
    component.set_cc_ease_display(&decoded);
    int raw_calls = 0, text_calls = 0;
    raw.add_on_state_callback([&](const std::string &) { ++raw_calls; });
    decoded.add_on_state_callback([&](const std::string &) { ++text_calls; });
    component.setup();
    CHECK(unit.output.empty() && panel.output.empty());
    const std::string symbols = ", level 2, AUTO, fan, house, supply air, exhaust air";
    std::vector<uint8_t> data{0x82, 0x0E, 0xE6, 0x66, 0x07, 0x5B, 0, 0, 0, 0xE0};
    auto frame = wire_frame(0x3C, data);
    if (proxy)
    {
      // The exact same frame received FROM the panel must never publish.
      receive(component, panel, frame);
      CHECK(unit.output == frame && !raw.has_state() && !decoded.has_state());
      unit.output.clear();
      test_clock::advance(501); // Clear the synthetic panel transaction.
      component.loop();
    }
    // A corrupt frame produces neither state nor a new write. A subsequent
    // valid packet must still be decoded, including the escaped 07 in byte 5.
    auto bad = frame;
    bad[bad.size() - 3] ^= 0x40;
    receive(component, unit, bad);
    CHECK(unit.output.empty() && panel.output.empty());
    CHECK(!raw.has_state() && !decoded.has_state());
    for (unsigned len = 0; len <= 11; ++len)
    {
      if (len == 10)
        continue;
      receive(component, unit, wire_frame(0x3C, std::vector<uint8_t>(len, 0)));
      if (proxy)
        receive(component, panel, wire_ack);
      CHECK(!raw.has_state() && !decoded.has_state());
    }
    // A nonzero high command byte is a different command, even when the low
    // byte and length look right. Keep the checksum valid for this variant.
    auto other = frame;
    other[2] = 1;
    ++other[other.size() - 3];
    receive(component, unit, other);
    if (proxy)
      receive(component, panel, wire_ack);
    CHECK(!raw.has_state() && !decoded.has_state());
    receive(component, unit, wire_frame(0x36, data));
    CHECK(!raw.has_state() && !decoded.has_state());
    if (proxy)
      receive(component, panel, wire_ack);
    CHECK(!raw.has_state() && !decoded.has_state());
    unit.output.clear();
    panel.output.clear();
    receive(component, unit, frame);
    CHECK(proxy ? (unit.output.empty() && panel.output == frame) : (unit.output == wire_ack && panel.output.empty()));
    if (proxy)
    {
      CHECK(!raw.has_state() && !decoded.has_state());
      receive(component, panel, wire_ack);
      CHECK(unit.output == wire_ack);
    }
    auto observe = [&](const std::vector<uint8_t> &wire)
    {
      receive(component, unit, wire);
      if (proxy)
        receive(component, panel, wire_ack);
    };
    CHECK(raw.state == "820EE666075B000000E0" && decoded.state == "Sun 14:47" + symbols);
    observe(frame);
    CHECK(raw_calls == 1 && text_calls == 1);
    data[0] = 0x02; // Colon blink changes raw but not the decoded state.
    observe(wire_frame(0x3C, data));
    CHECK(raw_calls == 2 && text_calls == 1 && raw.state == "020EE666075B000000E0");
    data[4] = 0x7F;
    observe(wire_frame(0x3C, data));
    CHECK(raw_calls == 3 && text_calls == 2 && decoded.state == "Sun 14:48" + symbols);
    data = {0, 0, 0, 0, 0, 0x06, 0x54, 0x50, 0, 0};
    observe(wire_frame(0x3C, data));
    CHECK(decoded.state == "InR");
    data = {0, 0, 0, 0, 0, 0x01, 0, 0, 0, 0};
    observe(wire_frame(0x3C, data));
    CHECK(decoded.state == "level ?" && raw.state == "00000000000100000000");
    // All-off is a valid observation, distinct from never receiving a frame.
    observe(wire_frame(0x3C, std::vector<uint8_t>(10, 0)));
    CHECK(raw.state == "00000000000000000000" && decoded.has_state() && decoded.state.empty());

    // Burst traffic forwards every frame, but the entity exposes the latest
    // observation only. Do not execute user callbacks halfway through RX.
    auto burst = frame;
    auto last = wire_frame(0x3C, {0x82, 0x0E, 0xE6, 0x66, 0x7F, 0x5B, 0, 0, 0, 0xE0});
    burst.insert(burst.end(), last.begin(), last.end());
    unit.output.clear();
    panel.output.clear();
    int before = raw_calls;
    receive(component, unit, burst);
    if (proxy)
    {
      CHECK(panel.output == burst && unit.output.empty() && raw_calls == before);
      receive(component, panel, wire_ack);
      CHECK(unit.output == wire_ack);
    }
    else
      CHECK((unit.output == std::vector<uint8_t>{7, 0xF3, 7, 0xF3}) && panel.output.empty());
    CHECK(raw_calls == before + 1 && decoded.state == "Sun 14:48" + symbols);
  }
}

// ESPHome on_value callbacks run synchronously. An unsolicited display frame
// can arrive while the proxy is idle; a normal control callback must not take
// ownership before the frame has been forwarded to the panel.
inline void check_ccease_callback_mirror()
{
  using namespace esphome;
  using namespace esphome::comfoair;
  for (bool raw : {false, true})
  {
    TestUART unit, panel;
    TestComfoAir component;
    component.set_uart_parent(&unit);
    component.set_proxy_uart_component(&panel);
    text_sensor::TextSensor text;
    if (raw)
      component.set_cc_ease_display_raw(&text);
    else
      component.set_cc_ease_display(&text);
    component.setup();

    const auto frame = wire_frame(0x3C, {0x82, 0x0E, 0xE6, 0x66, 0x07, 0x5B, 0, 0, 0, 0xE0});
    int callbacks = 0;
    text.add_on_state_callback([&](const std::string &)
    {
      CHECK(panel.output == frame && unit.output == wire_ack);
      ++callbacks;
      test_clock::advance(650);
      component.set_level(2);
    });
    receive(component, unit, frame);
    CHECK(callbacks == 0 && panel.output == frame && unit.output.empty());

    // A split ACK may finish after the quiet window. The incomplete panel
    // frame must keep publication deferred even when no bytes are available.
    receive(component, panel, {0x07});
    test_clock::advance(251);
    component.loop();
    CHECK(callbacks == 0 && unit.output.empty());
    receive(component, panel, {0xF3});
    CHECK(callbacks == 1 && text.has_state());
    auto expected = wire_ack;
    const auto command = wire_frame(CMD_SET_LEVEL, {2});
    expected.insert(expected.end(), command.begin(), command.end());
    CHECK(unit.output == expected && component.queued_command_count_ == 0);
  }
}

// Optional entities must never add a poll. Compare complete on-wire traffic
// with/without either sensor across startup and multiple regular poll rounds.
inline void check_ccease_poll_parity()
{
  TestUART plain_uart, observed_uart;
  TestComfoAir plain, observed;
  esphome::text_sensor::TextSensor raw, decoded;
  observed.set_cc_ease_display_raw(&raw);
  observed.set_cc_ease_display(&decoded);
  plain.set_uart_parent(&plain_uart);
  observed.set_uart_parent(&observed_uart);
  plain.setup();
  observed.setup();
  for (unsigned i = 0; i < 60; ++i)
  {
    plain.update();
    observed.update();
    CHECK(plain_uart.output == observed_uart.output);
  }
  CHECK(!plain_uart.output.empty() && !raw.has_state() && !decoded.has_state());
}

// Actual ten-byte payloads posted by thk29 in issue #113. Framing is
// synthesized by the independent encoder, not claimed as a full wire capture.
inline void check_ccease_comfoair_200_captures()
{
  using namespace esphome;
  struct Capture {
    const char *hex;
    const char *text;
  };
  const Capture captures[] = {
      {"887687066D06000000E0", "Tue 17:15, level 1, MANUAL, FILTER, I, fan, house, supply air, exhaust air"},
      {"8876870607065B5BBFF7", "Tue 17:17, level 1, shows 22.0 C, MANUAL, FILTER, I, fan, bypass, house, supply air, exhaust air"},
      // Observed blink states differ only in the bypass bit.
      {"8876870607065B5BBFF5", "Tue 17:17, level 1, shows 22.0 C, MANUAL, FILTER, I, fan, house, supply air, exhaust air"},
      {"8816875B0606000000A0", "Tue 17:21, level 1, MANUAL, fan, house, exhaust air"},
      {"8816875B060600000060", "Tue 17:21, level 1, MANUAL, fan, house, supply air"},
      {"8816875B0606000000E0", "Tue 17:21, level 1, MANUAL, fan, house, supply air, exhaust air"},
      {"880E875B7D5B000000E0", "Tue 17:26, level 2, AUTO, fan, house, supply air, exhaust air"},
      {"887687067D06000000E0", "Tue 17:16, level 1, MANUAL, FILTER, I, fan, house, supply air, exhaust air"},
      {"8813CF6D6F4F000000E0", "Tue 23:59, level 3, MANUAL, fan, house, supply air, exhaust air"},
      {"9010BF3F3F4F000000E0", "Wed 0:00, level 3, MANUAL, fan, house, supply air, exhaust air"},
      {"880EFF665B4F000078E0", "Tue 18:42, level 3, boost timer, AUTO, fan, house, supply air, exhaust air"},
      // Synthetic Fahrenheit counterpart of the Celsius capture; not observed hardware.
      {"8876870607065B5BBFEF", "Tue 17:17, level 1, shows 22.0 F, MANUAL, FILTER, I, fan, bypass, house, supply air, exhaust air"},
  };
  for (bool proxy : {false, true}) {
    TestUART unit, panel;
    TestComfoAir comp;
    comp.set_uart_parent(&unit);
    if (proxy) comp.set_proxy_uart_component(&panel);
    text_sensor::TextSensor raw, decoded;
    comp.set_cc_ease_display_raw(&raw);
    comp.set_cc_ease_display(&decoded);
    comp.setup();
    for (const auto &capture : captures) {
      std::vector<uint8_t> payload;
      for (size_t i = 0; i < 20; i += 2) {
        char pair[]{capture.hex[i], capture.hex[i + 1], 0};
        payload.push_back(static_cast<uint8_t>(std::strtoul(pair, nullptr, 16)));
      }
      auto wire = wire_frame(0x3C, payload);
      unit.output.clear(); panel.output.clear();
      receive(comp, unit, wire);
      if (proxy) {
        CHECK(panel.output == wire && unit.output.empty());
        receive(comp, panel, wire_ack);
      }
      CHECK(unit.output == wire_ack);
      CHECK(raw.state == capture.hex);
      if (decoded.state != capture.text) std::fprintf(stderr, "capture %s decoded as %s\n", capture.hex, decoded.state.c_str());
      CHECK(decoded.state == capture.text);
    }
  }
}

// thk29 reported an ACK nested in a frame, but only a partial wire snippet
// is available. Model two synthetic interruptions, retaining the current
// fail-closed behavior until complete direction/timing/checksum captures are
// available. In particular 07 07 F3 may be escaped payload, not an ACK.
inline void check_ccease_interrupted_frame_recovery()
{
  using namespace esphome;
  const auto valid = wire_frame(0x3C, {0x88, 0x76, 0x87, 0x06, 0x6D, 0x06, 0, 0, 0, 0xE0});
  for (size_t insert_at : {size_t(6), valid.size() - 1}) {
    TestUART unit;
    TestComfoAir comp;
    comp.set_uart_parent(&unit);
    text_sensor::TextSensor raw, decoded;
    comp.set_cc_ease_display_raw(&raw);
    comp.set_cc_ease_display(&decoded);
    comp.setup();
    auto interrupted = valid;
    interrupted.insert(interrupted.begin() + insert_at, wire_ack.begin(), wire_ack.end());
    receive(comp, unit, interrupted);
    CHECK(!raw.has_state() && !decoded.has_state() && unit.output.empty());
    receive(comp, unit, valid);
    CHECK(raw.state == "887687066D06000000E0" && unit.output == wire_ack);
  }
}
