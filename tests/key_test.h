#pragma once

// Tests of the key presses (0x37) and of what the component reads from the
// unit's display (0x3C). Included by protocol_test.h.

// A component with the entities that use the display, and a clock to turn on.
struct KeyRig
{
  TestUART uart;
  TestComfoAir component;
  esphome::comfoair::ComfoAirOptionSwitch boost;
  esphome::comfoair::ComfoAirSettingSelect balance, frost;
  esphome::binary_sensor::BinarySensor boost_active, init_active;

  explicit KeyRig(bool entities = true)
  {
    component.set_uart_parent(&uart);
    balance.traits.set_options({"Supply and exhaust", "Supply only", "Exhaust only"});
    frost.traits.set_options({"Guaranteed", "High", "Nominal", "Economy"});
    if (entities)
    {
      component.set_boost_ventilation(&boost);
      component.set_boost_ventilation_active(&boost_active);
      component.set_init_mode_active(&init_active);
      component.set_balance_select(&balance);
      component.set_frost_protection_select(&frost);
    }
    component.setup();
  }

  // Let time pass: everything the component remembers gets older.
  void elapse(uint32_t ms)
  {
    component.started_at_ -= ms;
    component.display_at_ -= ms;
    component.display_asked_at_ -= ms;
    component.display_changed_at_ -= ms;
    component.boost_goal_.since -= ms;
    component.fans_goal_.since -= ms;
    component.init_wanted_at_ -= ms;
    component.init_pressed_at_ -= ms;
    component.key_hold_at_ -= ms;
    for (uint32_t *seen_at : {&component.internal_filter_at_, &component.external_filter_at_,
                              &component.frost_symbol_at_})
      if (*seen_at != 0)
        *seen_at -= ms;
    component.last_control_write_ -= ms;
    component.last_write_at_ -= ms;
    component.level_written_at_ -= ms;
    component.level_polled_at_ -= ms;
    component.level_at_ -= ms;
    if (component.panel_reply_at_ != 0)
      component.panel_reply_at_ -= ms;
  }

  // What the component has sent since the last call, after a few more rounds of
  // its loop. Requests of the level are only counted.
  int level_polls{0};
  std::vector<uint8_t> sent()
  {
    for (int i = 0; i < 8; i++)
      component.loop();
    auto out = std::exchange(uart.output, {});
    const auto poll = expected_frame(CMD_GET_VENTILATION_LEVEL, {});
    for (auto it = out.begin(); (it = std::search(it, out.end(), poll.begin(), poll.end())) != out.end(); level_polls++)
      it = out.erase(it, it + poll.size());
    return out;
  }

  void decode(uint8_t command, std::vector<uint8_t> payload)
  {
    std::vector<uint8_t> message{0, command, uint8_t(payload.size())};
    message.insert(message.end(), payload.begin(), payload.end());
    component.parseRxMessage_(message.data());
  }

  // A display with a level (segments of digit 5), digit 8 and the fan symbols.
  void show(uint8_t level, uint8_t last = 0, uint8_t fans = 0xC0)
  {
    decode(CMD_SET_DISPLAY, {0x81, 0x10, 0xBF, 0x3F, 0x3F, level, 0, 0, last, uint8_t(0x20 | fans)});
  }
  void show_boost() { show(0x4F, 0x78); }
  void level(uint8_t level) { decode(RES_GET_VENTILATION_LEVEL, {15, 35, 50, 15, 35, 50, 35, 35, level, 1, 70, 70}); }

  void show_digits(uint8_t a, uint8_t b, uint8_t c, uint8_t d, uint8_t fans = 0xC0)
  {
    decode(CMD_SET_DISPLAY, {0x81, 0x10, 0xBF, 0x3F, 0x3F, a, b, c, d, uint8_t(0x20 | fans)});
  }

  // Past the start of the ESP: the releases are sent and the display is known.
  void start()
  {
    elapse(2000);
    CHECK(sent() == releases());
    show(0x06);
    level(2);
    CHECK(sent().empty());
  }

  // After a wish the component asks for the display and the level. What follows
  // here is what the unit shows then.
  void asked()
  {
    elapse(10);
    level_polls = 0;
    CHECK(sent() == release() && level_polls == 1);
  }
  void choose_fans(size_t index)
  {
    balance.make_call().set_index(index).perform();
    asked();
  }
  void boost_on()
  {
    boost.turn_on();
    asked();
  }
  void boost_off()
  {
    boost.turn_off();
    asked();
  }

  static std::vector<uint8_t> join(std::vector<uint8_t> a, const std::vector<uint8_t> &b)
  {
    a.insert(a.end(), b.begin(), b.end());
    return a;
  }
  static std::vector<uint8_t> release() { return expected_frame(0x37, {0, 0, 0, 0, 0, 0, 3}); }
  static std::vector<uint8_t> releases() { return join(join(release(), release()), release()); }
  static std::vector<uint8_t> press(uint8_t fan, uint8_t mode)
  {
    return join(expected_frame(0x37, {fan, mode, 0, 0, 0, 0, 3}), releases());
  }
};

inline void run_key_tests()
{
  using namespace esphome;
  const auto boost_on = KeyRig::press(0xC0, 0), fan_short = KeyRig::press(0x06, 0), mode_short = KeyRig::press(0, 0x06);

  {
    // The wire bytes, written out once.
    CHECK(expected_frame(0x37, {0xC0, 0, 0, 0, 0, 0, 3}) ==
          std::vector<uint8_t>({7, 0xF0, 0, 0x37, 7, 0xC0, 0, 0, 0, 0, 0, 3, 0xAE, 7, 0x0F}));
  }

  {
    // Without entities that use it nothing is ever asked or pressed, and the
    // display stays a message the component does not handle.
    KeyRig rig(false);
    rig.elapse(5000);
    CHECK(rig.sent().empty());
    std::vector<uint8_t> display{0, CMD_SET_DISPLAY, 10, 0x81, 0x10, 0xBF, 0x3F, 0x3F, 0x4F, 0, 0, 0x78, 0xE0};
    CHECK(!rig.component.parseRxMessage_(display.data()));
    rig.elapse(60000);
    CHECK(rig.sent().empty());
  }

  {
    // One frame with the hold time, then three without a key. No second press
    // before the release is out.
    KeyRig rig(false);
    rig.elapse(1000);
    CHECK(!rig.component.press_key(KEY_COUNT, 6) && !rig.component.press_key(KEY_FAN, 0));
    CHECK(rig.component.press_key(KEY_MODE, 6) && !rig.component.press_key(KEY_FAN, 6));
    CHECK(rig.sent() == mode_short);
    CHECK(rig.sent().empty());
    CHECK(rig.component.press_key(KEY_MINUS, 7));
    CHECK(rig.sent() == KeyRig::join(expected_frame(0x37, {0, 0, 0, 0, 0, 7, 3}), KeyRig::releases()));
  }

  {
    // With the pause after a control command: press, pause, release, reply or
    // timeout, release.
    KeyRig rig(false);
    rig.component.control_gap_ms_ = 500;
    rig.elapse(1000);
    CHECK(rig.component.press_key(KEY_FAN, 0xC0));
    CHECK(rig.sent() == expected_frame(0x37, {0xC0, 0, 0, 0, 0, 0, 3}));
    CHECK(rig.sent().empty() && !rig.component.press_key(KEY_FAN, 6));
    for (int i = 0; i < 3; i++)
    {
      rig.elapse(500);
      CHECK(rig.sent() == KeyRig::release());
      CHECK(rig.sent().empty());
    }
    rig.elapse(500);
    CHECK(rig.sent().empty());
    // The pause counts from the press, also when the unit answers at once.
    CHECK(rig.component.press_key(KEY_FAN, 0xC0));
    CHECK(rig.sent() == expected_frame(0x37, {0xC0, 0, 0, 0, 0, 0, 3}));
    const auto reply = KeyRig::join({7, 0xF3}, expected_frame(0x3C, {0x81, 0x10, 0xBF, 0x3F, 0x3F, 6, 0, 0, 0, 0xE0}));
    rig.uart.input.assign(reply.begin(), reply.end());
    CHECK(rig.sent() == std::vector<uint8_t>({7, 0xF3}));
    rig.elapse(300);
    CHECK(rig.sent().empty());
    rig.elapse(200);
    CHECK(rig.sent() == KeyRig::release());
  }

  {
    // Beside a panel, press and release each wait for a pause of the panel.
    KeyRig rig(false);
    rig.elapse(1000);
    rig.component.panel_reply_at_ = millis() - 100; // The pause is over.
    CHECK(rig.component.press_key(KEY_MODE, 6));
    CHECK(rig.sent().empty());
    rig.component.panel_reply_at_ = millis() - 20;
    CHECK(rig.sent() == expected_frame(0x37, {0, 6, 0, 0, 0, 0, 3}));
    for (int i = 0; i < 3; i++)
    {
      rig.component.panel_reply_at_ = millis() - 20;
      rig.component.panel_pause_used_ = false;
      CHECK(rig.sent() == KeyRig::release());
    }
  }

  {
    // After a restart: release the keys, but not in the first second. Then ask
    // for the display only while no panel does.
    KeyRig rig;
    CHECK(rig.sent().empty());
    rig.start();
    rig.elapse(2900);
    CHECK(rig.sent().empty());
    rig.show(0x06);
    rig.elapse(2900);
    CHECK(rig.sent().empty());
    rig.elapse(200);
    CHECK(rig.sent() == KeyRig::release());
    CHECK(rig.sent().empty());
    // Unanswered: ask again, and after 30 s take the display as unknown.
    rig.elapse(3000);
    CHECK(rig.sent() == KeyRig::release());
    CHECK(rig.boost_active.has_state() && rig.init_active.has_state());
    rig.elapse(23000);
    rig.sent();
    CHECK(rig.boost_active.has_state() && rig.init_active.has_state());
    rig.elapse(1000);
    rig.sent();
    CHECK(!rig.boost_active.has_state() && !rig.init_active.has_state());
    rig.elapse(5000);
    CHECK(rig.sent().empty());
    rig.elapse(5000);
    CHECK(rig.sent() == KeyRig::release());
  }

  {
    // A sensor alone asks for the display, but there is no key to release.
    TestUART uart;
    TestComfoAir component;
    binary_sensor::BinarySensor active;
    component.set_uart_parent(&uart);
    component.set_boost_ventilation_active(&active);
    component.setup();
    component.started_at_ -= 2000;
    component.loop();
    CHECK(uart.output.empty());
    component.display_asked_at_ -= 10000;
    component.loop();
    CHECK(uart.output == KeyRig::release());
  }

  // One entity alone. Only those that press keys release them after a start.
  for (int i = 0; i < 3; i++)
  {
    KeyRig rig(false);
    if (i == 0)
      rig.component.set_boost_ventilation(&rig.boost);
    if (i == 1)
      rig.component.set_balance_select(&rig.balance);
    if (i == 2)
      rig.component.set_init_mode_active(&rig.init_active);
    rig.component.setup();
    rig.elapse(1000);
    CHECK(rig.sent() == (i < 2 ? KeyRig::releases() : std::vector<uint8_t>{}));
    rig.elapse(10000);
    CHECK(rig.sent() == KeyRig::release());
  }

  {
    // What the display shows. The upper bits of the digits are symbols.
    KeyRig rig;
    rig.show(0x06);
    CHECK(rig.boost_active.has_state() && !rig.boost_active.state && !rig.boost.state && !rig.init_active.state);
    CHECK(rig.balance.current_option() == "Supply and exhaust");
    rig.decode(CMD_SET_DISPLAY, {0x81, 0x10, 0xBF, 0x3F, 0x3F, 0xCF, 0x80, 0x80, 0xF8, 0x60});
    CHECK(rig.boost_active.state && rig.boost.state && !rig.init_active.state);
    CHECK(rig.balance.current_option() == "Supply only");
    // Level 3 alone, a temperature, or another text with a t is no boost.
    for (std::vector<uint8_t> digits :
         {std::vector<uint8_t>{0x4F, 0, 0, 0}, {0x4F, 0x5B, 0x5B, 0xED}, {0x71, 0x38, 0x78, 0x50}, {0x06, 0, 0, 0x78}})
    {
      rig.show_boost();
      CHECK(rig.boost_active.state && rig.boost.state);
      rig.decode(CMD_SET_DISPLAY, {0x81, 0x10, 0xBF, 0x3F, 0x3F, digits[0], digits[1], digits[2], digits[3], 0xA0});
      CHECK(!rig.boost_active.state && !rig.boost.state && !rig.init_active.state);
      CHECK(rig.balance.current_option() == "Exhaust only");
    }
    // The options can have other names.
    rig.balance.traits.set_options({"Zu-/Abluft", "Nur Zuluft", "Nur Abluft"});
    CHECK(rig.balance.current_option() == "Nur Abluft");
    rig.show(0x06);
    CHECK(rig.balance.current_option() == "Zu-/Abluft");
    rig.balance.traits.set_options({"Supply and exhaust", "Supply only", "Exhaust only"});
    rig.decode(CMD_SET_DISPLAY, {0x81, 0x10, 0xBF, 0x3F, 0x3F, 0x06, 0, 0, 0, 0xA0});
    // INIT, as recorded from a ComfoAir 160. No fan symbol keeps the last selection.
    rig.decode(CMD_SET_DISPLAY, {0x81, 0x10, 0xBF, 0x3F, 0x3F, 0x06, 0x54, 0x50, 0x00, 0x20});
    CHECK(rig.init_active.state && !rig.boost_active.state);
    CHECK(rig.balance.current_option() == "Exhaust only");
    rig.show(0x77);
    CHECK(!rig.init_active.state);
    // From another address, or too short: ignored.
    std::vector<uint8_t> other{1, CMD_SET_DISPLAY, 10, 0x81, 0x10, 0xBF, 0x3F, 0x3F, 0x4F, 0, 0, 0x78, 0xE0};
    rig.component.parseRxMessage_(other.data());
    CHECK(!rig.boost_active.state);
    rig.decode(CMD_SET_DISPLAY, {0x81, 0x10, 0xBF, 0x3F, 0x3F, 0x4F, 0, 0, 0x78});
    CHECK(!rig.boost_active.state);
  }

  {
    // Boost on: one long press of the fan key. The switch follows the display.
    KeyRig rig;
    rig.start();
    rig.boost_on();
    CHECK(rig.sent().empty()); // Not before the answer.
    rig.show(0x06);
    CHECK(rig.sent() == boost_on);
    CHECK(!rig.boost.state);
    rig.show(0x06); // Still the old state.
    CHECK(rig.sent().empty());
    rig.elapse(1500);
    rig.show_boost();
    CHECK(rig.boost.state && rig.boost_active.state);
    CHECK(rig.sent().empty() && !rig.component.boost_goal_.active && rig.component.refresh_level_);
    rig.boost_on(); // Runs already.
    rig.show_boost();
    CHECK(rig.sent().empty() && !rig.component.boost_goal_.active);
  }

  {
    // Not taken: never pressed twice, given up after 6 s. Asking again in the
    // meantime does not press again either.
    KeyRig rig;
    rig.start();
    rig.boost_on();
    rig.show(0x06);
    CHECK(rig.sent() == boost_on);
    for (int i = 0; i < 3; i++)
    {
      rig.elapse(1500);
      rig.show(0x06);
      rig.boost.turn_on();
      CHECK(rig.sent().empty() && rig.component.boost_goal_.active);
    }
    rig.elapse(1600);
    rig.show(0x06);
    CHECK(rig.sent().empty());
    CHECK(!rig.component.boost_goal_.active && !rig.boost.state);
  }

  {
    // On, off and on again while the display still shows the state before the
    // press: one press only.
    KeyRig rig;
    rig.start();
    rig.boost_on();
    rig.show(0x06);
    CHECK(rig.sent() == boost_on);
    rig.boost.turn_off();
    rig.boost.turn_on();
    rig.asked();
    for (int i = 0; i < 3; i++)
    {
      rig.elapse(1500);
      rig.show(0x06);
      CHECK(rig.sent().empty() && rig.component.boost_goal_.active);
    }
    rig.show_boost();
    CHECK(rig.sent().empty() && !rig.component.boost_goal_.active);
  }

  {
    // On, a level that ends the boost, on again: pressed again.
    KeyRig rig;
    rig.start();
    rig.boost_on();
    rig.show(0x06);
    CHECK(rig.sent() == boost_on);
    rig.elapse(500);
    rig.show_boost();
    rig.component.set_level(3);
    CHECK(rig.sent() == expected_frame(CMD_SET_LEVEL, {3}));
    rig.level(3);
    rig.elapse(10);
    rig.boost_on();
    rig.elapse(6100);
    rig.show(0x5B);
    CHECK(rig.sent() == boost_on);
  }

  // Boost off: choose the level the unit has anyway. That ends it.
  for (uint8_t level : {1, 2, 3})
  {
    KeyRig rig;
    rig.start();
    rig.show_boost();
    rig.boost_off();
    rig.show_boost();
    CHECK(rig.sent().empty()); // The level could have changed.
    rig.level(level);
    CHECK(rig.sent() == expected_frame(CMD_SET_LEVEL, {level}));
    rig.show_boost();
    rig.level(level);
    CHECK(rig.sent().empty() && rig.component.boost_goal_.active);
    rig.elapse(1600);
    rig.show(0x06);
    CHECK(rig.sent().empty() && !rig.component.boost_goal_.active && !rig.boost.state);
  }

  {
    // The level did not end it: one short press of the fan key, only while the
    // display still shows the boost.
    KeyRig rig;
    rig.start();
    rig.show_boost();
    rig.boost_off();
    rig.show_boost();
    rig.level(2);
    CHECK(rig.sent() == expected_frame(CMD_SET_LEVEL, {2}));
    rig.level(2);
    rig.elapse(5900);
    rig.show_boost();
    CHECK(rig.sent().empty());
    rig.elapse(200);
    rig.show_boost();
    CHECK(rig.sent() == fan_short);
    rig.elapse(3000);
    rig.show_boost();
    CHECK(rig.sent().empty() && rig.component.boost_goal_.active);
    rig.elapse(3100);
    rig.show_boost();
    CHECK(rig.sent().empty() && !rig.component.boost_goal_.active && rig.boost.state);
  }

  {
    // Off again and again: neither the level nor the key is sent once more, also
    // when sending takes time.
    KeyRig rig;
    rig.start();
    rig.uart.flush_ms = 3;
    rig.show_boost();
    rig.boost_off();
    rig.show_boost();
    rig.level(2);
    CHECK(rig.sent() == expected_frame(CMD_SET_LEVEL, {2}));
    for (int i = 0; i < 3; i++)
    {
      rig.elapse(1900);
      rig.show_boost();
      rig.boost.turn_off();
      CHECK(rig.sent().empty());
    }
    // Six seconds later only a new display counts, not the last one.
    rig.elapse(500);
    CHECK(rig.sent().empty());
    rig.show_boost();
    CHECK(rig.sent() == fan_short);
    rig.boost.turn_off();
    rig.elapse(2000);
    rig.show_boost();
    CHECK(rig.sent().empty());
  }

  {
    // The level that ends the boost is not sent again when another one is chosen
    // at the panel right after it.
    KeyRig rig;
    rig.start();
    rig.show_boost();
    rig.boost_off();
    rig.show_boost();
    rig.level(2);
    CHECK(rig.sent() == expected_frame(CMD_SET_LEVEL, {2}));
    rig.elapse(1600);
    rig.level(4);
    rig.show(0x4F);
    CHECK(rig.sent().empty() && !rig.component.boost_goal_.active);
  }

  {
    // A level command between a press and its release waits for the release.
    KeyRig rig;
    rig.start();
    rig.component.control_gap_ms_ = 500;
    rig.elapse(500);
    CHECK(rig.component.press_key(KEY_FAN, 6));
    CHECK(rig.sent() == expected_frame(0x37, {6, 0, 0, 0, 0, 0, 3}));
    rig.elapse(500);
    rig.component.set_level(0);
    CHECK(rig.uart.output.empty());
    for (int i = 0; i < 3; i++)
    {
      CHECK(rig.sent() == KeyRig::release());
      rig.elapse(500);
    }
    CHECK(rig.sent() == expected_frame(CMD_SET_LEVEL, {0}));
  }

  // The key at once where choosing a level would change something: Auto, a high
  // level that can come from the boost itself, and an unknown level.
  for (int i = 0; i < 3; i++)
  {
    KeyRig rig;
    rig.start();
    rig.show_boost();
    rig.boost_off();
    rig.decode(CMD_SET_DISPLAY, {0x81, uint8_t(i == 0 ? 0x08 : 0x10), 0xBF, 0x3F, 0x3F, 0x4F, 0, 0, 0x78, 0xE0});
    if (i == 2)
    {
      // No reply. Then the last known level would do, but there is none.
      rig.component.reported_level_ = 0;
      rig.elapse(5900);
      rig.show_boost();
      CHECK(rig.sent().empty());
      rig.elapse(200);
      rig.show_boost();
    }
    else
    {
      rig.level(i == 1 ? 4 : 2);
    }
    CHECK(rig.sent() == fan_short);
  }

  {
    // The boost ended just before: no key, whatever the last display said.
    KeyRig rig;
    rig.start();
    rig.level(4);
    rig.show_boost();
    rig.boost_off();
    rig.level(4);
    CHECK(rig.sent().empty());
    rig.show(0x4F);
    CHECK(rig.sent().empty() && !rig.component.boost_goal_.active);
    // Beside a panel, a key that cannot go out now does not wait for the pause:
    // the display can change until then.
    rig.show_boost();
    rig.boost_off();
    rig.component.panel_reply_at_ = millis() - 100;
    rig.show_boost();
    rig.level(4);
    CHECK(rig.sent().empty() && rig.component.key_hold_ == 0);
    rig.show(0x4F);
    rig.component.panel_reply_at_ = millis() - 20;
    rig.component.panel_pause_used_ = false;
    CHECK(rig.sent().empty() && !rig.component.boost_goal_.active);
  }

  // A level chosen together with a boost, in either order, goes first, and only
  // a display from after it counts. Off: the level ends the boost, also Auto
  // and High, so no other level and no key follows.
  for (int level : {0, 3, 4})
  {
    for (int order = 0; order < 2; order++)
    {
      KeyRig rig;
      rig.start();
      rig.show_boost();
      if (order == 0)
        rig.component.set_level(level);
      rig.boost.turn_off();
      if (order == 1)
        rig.component.set_level(level);
      const auto out = rig.sent();
      const auto wanted = expected_frame(CMD_SET_LEVEL, {uint8_t(level)});
      CHECK(std::search(out.begin(), out.end(), wanted.begin(), wanted.end()) != out.end());
      if (level != 0)
        rig.level(level);
      rig.elapse(1400);
      rig.show_boost(); // Still the old state.
      CHECK(rig.sent().empty() && rig.component.boost_goal_.active);
      rig.elapse(200);
      rig.show(0x77);
      CHECK(rig.sent().empty() && !rig.component.boost_goal_.active);
    }
  }

  {
    // A new level ends a running boost, so a boost wanted with it starts again.
    KeyRig rig;
    rig.start();
    rig.show_boost();
    rig.component.set_level(3);
    rig.boost.turn_on();
    rig.sent();
    rig.elapse(1400);
    rig.show_boost();
    rig.level(3);
    CHECK(rig.sent().empty() && rig.component.boost_goal_.active);
    rig.elapse(1600);
    rig.show(0x5B);
    CHECK(rig.sent() == boost_on);
  }

  {
    // Auto is not confirmed. Its level is not known before the unit reports it,
    // and a reply just after the command still shows the old one.
    KeyRig rig;
    rig.start();
    rig.show_boost();
    rig.component.set_level(0);
    rig.sent();
    rig.level(2);
    CHECK(rig.component.reported_level_ == 0);
    rig.elapse(1600);
    rig.level(2);
    CHECK(rig.component.reported_level_ == 2);
  }

  {
    // Changed one's mind: a display from before the press proves nothing.
    KeyRig rig;
    rig.start();
    rig.boost_on();
    rig.show(0x06);
    CHECK(rig.sent() == boost_on);
    rig.boost_off();
    for (int i = 0; i < 3; i++)
    {
      rig.elapse(1500);
      rig.show(0x06);
      CHECK(rig.sent().empty() && rig.component.boost_goal_.active);
    }
    rig.level(2);
    rig.show_boost();
    CHECK(rig.sent() == expected_frame(CMD_SET_LEVEL, {2}));
    // Back to on: the display still shows the boost that just ends.
    rig.level(2);
    rig.boost_on();
    rig.elapse(200);
    rig.show_boost();
    CHECK(rig.sent().empty() && rig.component.boost_goal_.active);
    rig.elapse(1500);
    rig.show(0x06);
    CHECK(rig.sent() == boost_on);
    // Before the press is sent, the new wish replaces it.
    KeyRig early;
    early.start();
    early.boost_on();
    early.component.panel_reply_at_ = millis() - 100;
    early.show(0x06);
    CHECK(early.sent().empty());
    early.boost.turn_off();
    early.elapse(1000);
    CHECK(early.sent() == KeyRig::release());
    early.show(0x06);
    CHECK(early.sent().empty() && !early.component.boost_goal_.active);
  }

  {
    // Fans: press the mode key until the display shows the selection.
    KeyRig rig;
    rig.start();
    rig.choose_fans(1); // Supply only.
    rig.show(0x06);
    CHECK(rig.sent() == mode_short);
    CHECK(rig.balance.current_option() == "Supply and exhaust");
    rig.elapse(1500);
    rig.show(0x06); // Nothing changed yet: wait.
    CHECK(rig.sent().empty());
    rig.show(0x06, 0, 0x80);
    CHECK(rig.balance.current_option() == "Exhaust only");
    CHECK(rig.sent() == mode_short);
    rig.elapse(1500);
    rig.show(0x06, 0, 0x40);
    CHECK(rig.balance.current_option() == "Supply only");
    CHECK(rig.sent().empty() && !rig.component.fans_goal_.active);
    rig.choose_fans(0);
    rig.show(0x06, 0, 0x40);
    CHECK(rig.sent() == mode_short);
    rig.elapse(1500);
    rig.show(0x06);
    CHECK(rig.sent().empty() && !rig.component.fans_goal_.active);
    // Lost presses: again after 6 s with the same display, three times at most.
    rig.choose_fans(2);
    rig.show(0x06);
    int presses = 0;
    for (int i = 0; i < 10; i++)
    {
      presses += rig.sent() == mode_short;
      CHECK(presses == std::min(3, 1 + i / 3) && rig.component.fans_goal_.active == (i < 9));
      rig.elapse(2100);
      rig.show(0x06);
    }
    // Once the key has worked, more lost presses do not matter that much.
    rig.choose_fans(1);
    rig.show(0x06);
    CHECK(rig.sent() == mode_short);
    presses = 1;
    for (int i = 0; i < 18; i++)
    {
      rig.elapse(2100);
      rig.show(0x06, 0, 0x80);
      presses += rig.sent() == mode_short;
    }
    CHECK(presses == 6 && !rig.component.fans_goal_.active);
    rig.show(0x06);
    // A key that works but never leads there: six times at most.
    rig.choose_fans(2);
    rig.show(0x06);
    presses = 0;
    const uint8_t wrong[] = {0x40, 0xC0};
    for (int i = 0; i < 12; i++)
    {
      presses += rig.sent() == mode_short;
      rig.elapse(1500);
      rig.show(0x06, 0, wrong[i % 2]);
    }
    CHECK(presses == 6 && !rig.component.fans_goal_.active);
  }

  {
    // Given up while the display shows a menu: no press when it is back.
    KeyRig rig;
    rig.start();
    rig.choose_fans(1);
    rig.show(0x06);
    CHECK(rig.sent() == mode_short);
    rig.elapse(9900);
    rig.show_digits(0x77, 0, 0x5B, 0xED);
    CHECK(rig.sent().empty() && rig.component.fans_goal_.active);
    rig.elapse(200);
    rig.show_digits(0x77, 0, 0x5B, 0xED);
    CHECK(rig.sent().empty() && !rig.component.fans_goal_.active);
  }

  // An "A" behind the level (a sensor changes it) is still a normal display.
  for (const uint8_t level : {0x06, 0x5B, 0x4F})
  {
    KeyRig rig;
    rig.start();
    rig.choose_fans(1);
    rig.show_digits(level, 0, 0x5B, 0x77);
    CHECK(rig.sent().empty());
    rig.show_digits(0x77, 0, 0, 0x77);
    CHECK(rig.sent().empty());
    rig.show_digits(level, 0, 0, 0x77);
    CHECK(rig.sent() == mode_short && !rig.boost_active.state);
  }

  // No press while the display is missing or shows something else than a level,
  // or while no fan symbol tells what runs.
  for (int i = 0; i < 8; i++)
  {
    KeyRig rig;
    rig.start();
    auto show = [&]
    {
      if (i == 0)
        rig.show_digits(0x06, 0x54, 0x50, 0); // InR
      if (i == 1)
        rig.show_digits(0x77, 0, 0x5B, 0xED); // A 2.5
      if (i == 2)
        rig.show_digits(0, 0, 0, 0);
      if (i == 3)
        rig.show_digits(0x06, 0x3F, 0, 0);
      if (i == 4)
        rig.show_digits(0x06, 0, 0x3F, 0);
      if (i == 5)
        rig.show_digits(0x06, 0, 0, 0x3F);
      if (i == 6)
        rig.show(0x06, 0, 0);
    };
    rig.balance.make_call().set_index(1).perform();
    if (i < 6)
      rig.boost.turn_on();
    rig.asked();
    for (int s = 0; s < 7; s++)
    {
      show();
      const auto out = rig.sent();
      CHECK(out.empty() || out == KeyRig::release());
      rig.elapse(2950);
    }
    show();
    rig.sent();
    if (i < 6)
    {
      // The fans had to wait for the boost, so their time starts now.
      CHECK(!rig.component.boost_goal_.active && rig.component.fans_goal_.active);
      rig.elapse(20100);
      show();
      rig.sent();
    }
    CHECK(!rig.component.boost_goal_.active && !rig.component.fans_goal_.active);
  }

  {
    // An old display proves nothing.
    KeyRig rig;
    rig.start();
    rig.level(4);
    rig.show_boost();
    rig.boost_off();
    rig.level(4);
    rig.show_boost();
    rig.component.panel_reply_at_ = millis() - 100;
    CHECK(rig.sent().empty());
    rig.component.panel_reply_at_ = 0;
    rig.elapse(4100);
    CHECK(rig.sent() == KeyRig::release());
    rig.show(0x06); // Ended at the panel in the meantime.
    CHECK(rig.sent().empty() && !rig.component.boost_goal_.active);
    // Without a panel the display is asked for every 3 s. The reply takes a
    // moment, and until then the last one still counts.
    rig.show_boost();
    rig.boost_off();
    rig.show_boost();
    rig.elapse(3500);
    rig.level(4);
    CHECK(rig.sent() == KeyRig::join(KeyRig::release(), fan_short));
  }

  {
    // A level that waits for its confirmation goes first.
    KeyRig rig;
    rig.start();
    rig.component.set_level(3);
    rig.boost.turn_on();
    rig.sent();
    rig.elapse(1600);
    rig.show(0x06);
    CHECK(rig.sent().empty());
    rig.level(3);
    CHECK(rig.sent() == boost_on);
  }

  {
    // Both wishes at once: the boost first, then the fans. The order in which
    // they were made does not matter.
    for (int order = 0; order < 2; order++)
    {
      KeyRig rig;
      rig.start();
      if (order == 0)
        rig.boost.turn_on();
      rig.balance.make_call().set_index(2).perform();
      if (order == 1)
        rig.boost.turn_on();
      rig.asked();
      rig.show(0x06);
      CHECK(rig.sent() == boost_on);
      rig.elapse(1600);
      rig.show(0x06); // The boost is not there yet: the fans wait.
      CHECK(rig.sent().empty() && rig.component.boost_goal_.active);
      rig.elapse(3000);
      rig.show_boost();
      CHECK(rig.sent().empty() && !rig.component.boost_goal_.active);
      rig.elapse(10);
      rig.show_boost();
      CHECK(rig.sent() == mode_short);
      rig.elapse(1500);
      rig.show(0x4F, 0x78, 0x80);
      CHECK(rig.sent().empty());
      CHECK(rig.boost.state && rig.balance.current_option() == "Exhaust only");
      CHECK(!rig.component.boost_goal_.active && !rig.component.fans_goal_.active);
    }
  }

  {
    // The fans also wait while a level is to end the boost.
    KeyRig rig;
    rig.start();
    rig.show_boost();
    rig.boost.turn_off();
    rig.balance.make_call().set_index(2).perform();
    rig.asked();
    rig.show_boost();
    rig.level(2);
    CHECK(rig.sent() == expected_frame(CMD_SET_LEVEL, {2}));
    rig.level(2);
    rig.elapse(2000);
    rig.show_boost();
    CHECK(rig.sent().empty() && rig.component.boost_goal_.active);
    rig.show(0x06);
    CHECK(rig.sent().empty() && !rig.component.boost_goal_.active);
    rig.elapse(10);
    rig.show(0x06);
    CHECK(rig.sent() == mode_short);
  }

  {
    // The pause after another control command also holds for a wish.
    KeyRig rig;
    rig.start();
    rig.boost_on();
    rig.elapse(500); // Without a reply.
    rig.component.control_gap_ms_ = 500;
    rig.component.set_comfort_temperature(21);
    CHECK(rig.sent() == expected_frame(CMD_SET_COMFORT_TEMPERATURE, {82}));
    rig.show(0x06);
    CHECK(rig.sent().empty() && rig.component.boost_goal_.active);
    rig.elapse(500);
    rig.show(0x06);
    CHECK(rig.sent() == expected_frame(0x37, {0xC0, 0, 0, 0, 0, 0, 3}));
  }

  {
    // Frost protection level: sent only when known, shown when reported back.
    KeyRig rig;
    rig.start();
    auto choose = [&](size_t index) { rig.frost.make_call().set_index(index).perform(); };
    choose(1);
    CHECK(rig.sent().empty() && !rig.component.refresh_frost_);
    rig.decode(RES_GET_PREHEATING_STATUS, {0, 0, 0, 0, 0, 0}); // Not a level.
    CHECK(!rig.frost.has_state());
    rig.decode(RES_GET_PREHEATING_STATUS, {0, 0, 0, 0, 0, 3});
    CHECK(rig.frost.current_option() == "Nominal");
    rig.uart.output.clear();
    choose(1);
    CHECK(rig.uart.output == std::vector<uint8_t>({7, 0xF0, 0, 0xE3, 2, 0, 2, 0x94, 7, 0x0F}));
    CHECK(rig.frost.current_option() == "Nominal" && rig.component.refresh_frost_);
    rig.uart.output.clear();
    rig.component.update();
    CHECK(rig.uart.output == expected_frame(CMD_GET_PREHEATING_STATUS, {}));
    CHECK(!rig.component.refresh_frost_);
    rig.decode(RES_GET_PREHEATING_STATUS, {0, 0, 0, 0, 0, 2});
    CHECK(rig.frost.current_option() == "High");
    const char *const names[] = {"Guaranteed", "High", "Nominal", "Economy"};
    for (uint8_t level = 1; level <= 4; level++)
    {
      rig.decode(RES_GET_PREHEATING_STATUS, {0, 0, 0, 0, 0, level});
      CHECK(rig.frost.current_option() == names[level - 1]);
      rig.uart.output.clear();
      choose(level - 1);
      CHECK(rig.uart.output == expected_frame(CMD_SET_FROST_PROTECTION, {0, level}));
    }
    for (uint8_t level : {0, 5}) // Not levels.
    {
      rig.decode(RES_GET_PREHEATING_STATUS, {0, 0, 0, 0, 0, level});
      CHECK(rig.component.frost_level_ == 4 && rig.frost.current_option() == "Economy");
    }
  }

  {
    // Lost connection: nothing is pressed later, and the states are unknown.
    KeyRig rig;
    rig.start();
    rig.decode(RES_GET_PREHEATING_STATUS, {0, 0, 0, 0, 0, 3});
    rig.component.panel_reply_at_ = millis() - 100;
    rig.boost.turn_on();
    rig.balance.make_call().set_index(1).perform();
    CHECK(rig.component.key_releases_ == 1);
    rig.component.key_releases_ = 0;
    CHECK(rig.component.press_key(KEY_MODE, 6) && rig.sent().empty() && rig.component.key_hold_ != 0);
    rig.component.last_valid_response_ -= 90001;
    rig.component.last_health_check_ -= 1000;
    rig.component.check_communication_();
    CHECK(rig.component.key_hold_ == 0 && !rig.component.boost_goal_.active && !rig.component.fans_goal_.active);
    CHECK(!rig.boost_active.has_state() && rig.component.frost_level_ == 0 && rig.component.reported_level_ == 0);
    rig.elapse(1000);
    CHECK(rig.sent().empty());
  }

  {
    // The fans as presets of the climate, with and without the select.
    using esphome::climate::CLIMATE_FAN_HIGH;
    for (bool with_select : {true, false})
    {
      KeyRig rig(false);
      auto &component = rig.component;
      component.set_climate_fan_presets("Beide", "Nur Zuluft", "Nur Abluft");
      if (with_select)
        component.set_balance_select(&rig.balance);
      int published = 0;
      std::string last; // The preset that was published, "" for none.
      component.add_on_state_callback(
          [&](esphome::climate::Climate &c)
          {
            published++;
            last = c.has_custom_preset() ? c.get_custom_preset().str() : "";
          });
      component.setup();
      auto preset = [&] { return component.has_custom_preset() ? component.get_custom_preset().str() : ""; };
      auto choose = [&](const char *name) { component.make_call().set_preset(name).perform(); };
      CHECK(component.get_traits().get_supported_custom_presets().size() == 3);
      // The display can be there before the first level: not published alone.
      rig.elapse(2000);
      CHECK(rig.sent() == KeyRig::releases());
      rig.show(0x06);
      CHECK(preset() == "Beide" && published == 0);
      rig.level(2);
      CHECK(last == "Beide" && published == 1 && rig.sent().empty());

      choose("Nur Zuluft");
      CHECK(preset() == "Beide"); // Only what the unit shows.
      rig.asked();
      rig.show(0x06);
      CHECK(rig.sent() == mode_short);
      rig.elapse(1600);
      published = 0;
      rig.show(0x06, 0, 0x80);
      CHECK(rig.sent() == mode_short && last == "Nur Abluft" && published == 1);
      rig.elapse(1600);
      rig.show(0x06, 0, 0x40);
      CHECK(rig.sent().empty() && last == "Nur Zuluft" && published == 2);
      CHECK(!component.fans_goal_.active);
      if (with_select)
        CHECK(rig.balance.current_option() == "Supply only");
      rig.show(0x06, 0, 0x40);
      CHECK(published == 2);
      // A choice at the panel, also while a level is chosen.
      rig.show(0x06);
      CHECK(last == "Beide" && published == 3);
      // The one that runs, and what is not a preset of the fans: no press.
      choose("Beide");
      choose("Nur Umluft");
      component.make_call().set_preset(esphome::climate::CLIMATE_PRESET_BOOST).perform();
      rig.asked();
      rig.show(0x06);
      CHECK(rig.sent().empty() && !component.fans_goal_.active);

      // With a level in the same call the level goes first.
      component.make_call().set_fan_mode(CLIMATE_FAN_HIGH).set_preset("Nur Abluft").perform();
      auto out = rig.sent();
      const auto high = expected_frame(CMD_SET_LEVEL, {4});
      CHECK(std::search(out.begin(), out.end(), high.begin(), high.end()) != out.end());
      rig.elapse(1600);
      rig.show(0x4F);
      CHECK(rig.sent().empty());
      rig.level(4);
      rig.show(0x4F);
      CHECK(rig.sent() == mode_short);
      rig.elapse(1600);
      rig.show(0x4F, 0, 0x80);
      CHECK(rig.sent().empty() && preset() == "Nur Abluft" && component.fan_mode == CLIMATE_FAN_HIGH);

      // Unknown when only the display stays away, and back with the next one.
      published = 0;
      rig.elapse(30000);
      rig.sent();
      CHECK(preset().empty() && last.empty() && published == 1);
      CHECK(component.preset == esphome::climate::CLIMATE_PRESET_NONE);
      rig.sent();
      CHECK(published == 1);
      rig.show(0x4F, 0, 0x80);
      CHECK(last == "Nur Abluft" && published == 2 && !component.preset.has_value());
      // The same without a connection.
      published = 0;
      component.last_valid_response_ -= 90001;
      component.last_health_check_ -= 1000;
      component.check_communication_();
      CHECK(preset().empty() && last.empty() && published == 1);
      CHECK(component.preset == esphome::climate::CLIMATE_PRESET_NONE);
      rig.show(0x4F, 0, 0x80);
      CHECK(last == "Nur Abluft" && published == 2 && !component.preset.has_value());
    }
    // Without the option there are no presets, also after a lost display.
    KeyRig rig;
    rig.start();
    CHECK(!rig.component.has_custom_preset());
    CHECK(rig.component.get_traits().get_supported_custom_presets().empty());
    rig.elapse(30000);
    rig.sent();
    CHECK(!rig.component.display_seen_ && !rig.component.preset.has_value());
  }

  {
    // Display proxy: a press takes the unit bus and ends with the display.
    TestUART uart, display;
    TestComfoAir component;
    component.set_uart_parent(&uart);
    component.set_proxy_uart_component(&display);
    component.setup();
    component.started_at_ -= 1000;
    CHECK(component.press_key(KEY_FAN, 0xC0));
    component.loop();
    CHECK(uart.output == expected_frame(0x37, {0xC0, 0, 0, 0, 0, 0, 3}));
    CHECK(component.bus_owner_ == TestComfoAir::BusOwner::ESP);
    component.loop();
    CHECK(uart.output == expected_frame(0x37, {0xC0, 0, 0, 0, 0, 0, 3}));
    const auto reply = KeyRig::join({7, 0xF3}, expected_frame(0x3C, {0x81, 0x10, 0xBF, 0x3F, 0x3F, 6, 0, 0, 0, 0xE0}));
    uart.output.clear();
    uart.input.assign(reply.begin(), reply.end());
    component.loop();
    CHECK(uart.output == std::vector<uint8_t>({7, 0xF3}));
    uart.output.clear();
    component.loop();
    CHECK(uart.output == KeyRig::release());
    CHECK(display.output.empty()); // The panel did not ask.
  }

  {
    // Display proxy: no key between a mirrored reply and the panel's ACK, but
    // before the next poll of a panel that polls without a pause.
    TestUART uart, display;
    TestComfoAir component;
    component.set_uart_parent(&uart);
    component.set_proxy_uart_component(&display);
    component.setup();
    component.started_at_ -= 1000;
    CHECK(component.press_key(KEY_MODE, 6));
    component.last_display_frame_ = millis();
    component.loop();
    CHECK(uart.output.empty());
    component.last_display_frame_ = millis();
    const auto poll = KeyRig::join({7, 0xF3}, expected_frame(CMD_GET_VENTILATION_LEVEL, {}));
    display.input.assign(poll.begin(), poll.end());
    component.loop();
    CHECK(uart.output == KeyRig::join({7, 0xF3}, expected_frame(0x37, {0, 6, 0, 0, 0, 0, 3})));
  }

  {
    // Display proxy: while the bus is busy nothing is tried, so nothing is logged.
    TestUART uart, display;
    TestComfoAir component;
    component.set_uart_parent(&uart);
    component.set_proxy_uart_component(&display);
    component.setup();
    component.started_at_ -= 1000;
    component.release_keys();
    component.bus_owner_ = TestComfoAir::BusOwner::PROXY;
    component.bus_busy_since_ = millis();
    CHECK(!component.can_send_keys_());
    component.bus_owner_ = TestComfoAir::BusOwner::IDLE;
    component.caRxIdx_u8 = 1;
    CHECK(!component.can_send_keys_());
    component.caRxIdx_u8 = 0;
    CHECK(component.can_send_keys_());
  }
}
