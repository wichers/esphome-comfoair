#pragma once

// Tests of what a CC-Ease can do and show: keys for buttons, INIT, the symbols of its
// display, the lock of a panel (0x9B) and the values a panel tells by itself.
// Included by protocol_test.h. The messages are made up from doc/protocol.md.

#include "key_test.h"

inline void run_key_button_tests()
{
  using namespace esphome;
  auto pressed = [](std::vector<uint8_t> keys)
  {
    keys.push_back(3);
    return KeyRig::join(expected_frame(0x37, keys), KeyRig::releases());
  };

  KeyRig rig(false);
  ComfoAirKeyButton clock, program;
  rig.component.add_key_button(&clock, 1 << KEY_CLOCK, 6);
  rig.component.add_key_button(&program, 1 << KEY_FAN | 1 << KEY_CLOCK, 188);
  rig.component.setup();
  // A button alone is enough to release the keys at the start and to ask for the display.
  rig.elapse(2000);
  CHECK(rig.sent() == KeyRig::releases());
  clock.press();
  CHECK(rig.sent() == pressed({0, 0, 6, 0, 0, 0}));
  program.press();
  CHECK(rig.sent() == pressed({188, 0, 188, 0, 0, 0}));
  // Also in a menu, where the display shows no level.
  rig.show_digits(0, 0x73, 0, 0x5B);
  clock.press();
  clock.press(); // Too fast: only the first one counts.
  CHECK(rig.sent() == pressed({0, 0, 6, 0, 0, 0}));
  CHECK(rig.sent().empty());

  // Never no key, a key that does not exist, or no time.
  CHECK(!rig.component.press_keys(0, 6) && !rig.component.press_keys(1 << KEY_COUNT, 6));
  CHECK(!rig.component.press_keys(1, 0) && !rig.component.press_key(KEY_COUNT, 6));
  CHECK(rig.sent().empty());

  // While the component itself presses keys, a button could confuse it.
  KeyRig busy;
  busy.component.add_key_button(&clock, 1 << KEY_CLOCK, 6);
  busy.start();
  busy.boost_on();
  clock.press();
  CHECK(busy.component.key_hold_ == 0 && busy.sent().empty());
}

inline void run_init_tests()
{
  using namespace esphome;
  const auto keys = KeyRig::press(0xE0, 0xE0);
  struct InitRig : KeyRig
  {
    ComfoAirOptionSwitch init;
    InitRig()
    {
      component.set_init_mode(&init);
      start();
    }
    // The wish alone only asks for the display.
    void wish(bool state)
    {
      state ? init.turn_on() : init.turn_off();
      CHECK(sent() == release());
      elapse(10);
    }
    void show_init() { show_digits(0x06, 0x54, 0x50, 0); }
    void begin()
    {
      wish(true);
      show(0x06);
      CHECK(sent() == press(0xE0, 0xE0));
      elapse(6100);
      show_init();
      CHECK(sent().empty() && init.state && init_active.state && component.init_wanted_ == -1);
    }
  };

  {
    // On and off, each with one press of both keys.
    InitRig rig;
    CHECK(!rig.init.state);
    rig.wish(true);
    rig.show(0x06);
    CHECK(rig.sent() == keys);
    rig.init.turn_on(); // Not a second time.
    CHECK(rig.sent().empty());
    rig.elapse(1600);
    rig.show(0x06); // The unit needs a while.
    CHECK(rig.sent().empty() && !rig.init.state);
    rig.elapse(5000);
    rig.show_init();
    CHECK(rig.sent().empty() && rig.init.state && rig.init_active.state && rig.component.init_wanted_ == -1);
    rig.wish(true); // Reached already.
    rig.show_init();
    CHECK(rig.sent().empty() && rig.component.init_wanted_ == -1);
    rig.wish(false);
    rig.show_init();
    CHECK(rig.sent() == keys);
    rig.elapse(1600);
    rig.show(0x5B);
    CHECK(rig.sent().empty() && !rig.init.state && rig.component.init_wanted_ == -1);
  }

  {
    // The unit has ended INIT by itself meanwhile: off must not start it again.
    InitRig rig;
    rig.begin();
    rig.elapse(1000);
    rig.wish(false);
    rig.show(0x06);
    CHECK(rig.sent().empty() && !rig.init.state && rig.component.init_wanted_ == -1);
  }

  {
    // Off while it starts: wait until it runs, then end it.
    InitRig rig;
    rig.wish(true);
    rig.show(0x06);
    CHECK(rig.sent() == keys);
    rig.elapse(1000);
    rig.wish(false);
    rig.show(0x06);
    CHECK(rig.sent().empty() && rig.component.init_wanted_ == 0);
    rig.elapse(2000);
    rig.show_init();
    CHECK(rig.sent().empty()); // The display could still change.
    rig.elapse(4000);
    rig.show_init();
    CHECK(rig.sent() == keys);
    rig.elapse(1600);
    rig.show(0x06);
    CHECK(rig.sent().empty() && !rig.init.state && rig.component.init_wanted_ == -1);
  }

  {
    // The unit does not follow: no second press, and the switch shows what is.
    InitRig rig;
    rig.wish(true);
    rig.show(0x06);
    CHECK(rig.sent() == keys);
    for (int i = 0; i < 9; i++)
    {
      rig.elapse(2500);
      rig.show(0x06);
      CHECK(rig.sent().empty());
    }
    CHECK(!rig.init.state && rig.component.init_wanted_ == -1);
  }

  {
    // Off before the press: nothing happens at all.
    InitRig rig;
    rig.wish(true);
    rig.init.turn_off();
    CHECK(rig.sent() == KeyRig::release());
    rig.elapse(10);
    rig.show(0x06);
    CHECK(rig.sent().empty() && rig.component.init_wanted_ == -1);
  }

  for (int blocked = 0; blocked < 3; blocked++)
  {
    // Not from a menu, during a boost or without a display.
    InitRig rig;
    rig.wish(true);
    if (blocked == 0)
      rig.show_digits(0, 0x73, 0, 0x5B);
    else if (blocked == 1)
      rig.show_boost();
    else
      rig.elapse(20000);
    CHECK(rig.component.key_hold_ == 0);
    const auto out = rig.sent();
    CHECK(out.empty() || out == KeyRig::release());
    CHECK(rig.component.init_wanted_ == -1 && !rig.init.state);
  }

  {
    // Not while the fans are being chosen. The other way round the choice waits.
    InitRig rig;
    rig.choose_fans(1);
    rig.init.turn_on();
    CHECK(rig.component.init_wanted_ == -1 && !rig.init.state);
    InitRig other;
    other.wish(true);
    other.balance.make_call().set_index(1).perform();
    CHECK(other.sent() == KeyRig::release());
    other.elapse(10);
    other.show(0x06);
    CHECK(other.sent() == keys);
  }

  {
    // A level that is not confirmed yet would be repeated into the commissioning.
    InitRig rig;
    rig.component.set_level(4);
    CHECK(rig.sent() == expected_frame(CMD_SET_LEVEL, {4}));
    rig.elapse(2000);
    rig.show(0x4F);
    rig.wish(true);
    rig.show(0x4F);
    CHECK(rig.sent().empty() && rig.component.init_wanted_ == 1);
    rig.level(4);
    CHECK(rig.sent() == keys);
  }

  {
    // Lost connection: the wish is forgotten.
    InitRig rig;
    rig.decode(RES_GET_PREHEATING_STATUS, {0, 0, 0, 0, 0, 3});
    rig.wish(true);
    rig.component.last_valid_response_ -= 90001;
    rig.component.last_health_check_ -= 1000;
    rig.component.check_communication_();
    CHECK(rig.component.key_hold_ == 0 && rig.component.init_wanted_ == -1);
  }

  {
    // A key that cannot be sent is not pressed much later, in another menu.
    KeyRig rig(false);
    ComfoAirKeyButton clock;
    rig.component.add_key_button(&clock, 1 << KEY_CLOCK, 6);
    rig.component.setup();
    rig.elapse(2000);
    CHECK(rig.sent() == KeyRig::releases());
    clock.press();
    CHECK(rig.component.key_hold_ == 6);
    rig.component.key_hold_at_ -= 5001;
    CHECK(rig.sent().empty() && rig.component.key_hold_ == 0);
  }
}

inline void run_display_symbol_tests()
{
  using namespace esphome;
  KeyRig rig(false);
  binary_sensor::BinarySensor automatic, demand, delay, internal, external, frost;
  sensor::Sensor level;
  rig.component.set_auto_mode_active(&automatic);
  rig.component.set_sensor_demand_active(&demand);
  rig.component.set_time_delay_active(&delay);
  rig.component.set_internal_filter_full(&internal);
  rig.component.set_external_filter_full(&external);
  rig.component.set_frost_symbol_active(&frost);
  rig.component.set_running_level(&level);
  auto symbols = [&](uint8_t value, uint8_t last = 0)
  { rig.decode(CMD_SET_DISPLAY, {0x81, value, 0xBF, 0x3F, 0x3F, 0x5B, 0, 0, last, 0xE0}); };
  symbols(0x10);
  CHECK(!automatic.state && !demand.state && !delay.state && !internal.state && !external.state);
  symbols(0x08, 0x77);
  CHECK(automatic.state && demand.state && !delay.state);
  symbols(0x10, 0x78);
  CHECK(!automatic.state && !demand.state && delay.state);
  symbols(0x20 | 0x40);
  CHECK(internal.state && !external.state);
  symbols(0x20 | 0x80);
  CHECK(internal.state && external.state); // A symbol that blinks stays on.
  symbols(0x40 | 0x80);                    // Without FILTER the letters mean nothing.
  CHECK(internal.state && external.state);
  rig.elapse(10001);
  symbols(0x20 | 0x80);
  CHECK(!internal.state && external.state);
  rig.elapse(10001);
  symbols(0x10);
  CHECK(!internal.state && !external.state);
  // The snowflake shares a byte with the digit of the level.
  rig.show(0x4F | 0x80);
  CHECK(frost.state && level.state == 3);
  rig.elapse(10001);
  const std::pair<uint8_t, int> levels[] = {{0x77, 0}, {0x06, 1}, {0x5B, 2}, {0x4F, 3}};
  for (const auto &entry : levels)
    for (uint8_t last : {0, 0x77, 0x78})
    {
      rig.show(entry.first, last);
      CHECK(!frost.state && level.state == entry.second);
    }
  rig.show_digits(0x06, 0x54, 0x50, 0); // InR
  CHECK(std::isnan(level.state));
  rig.show_digits(0, 0x73, 0, 0x5B); // P 2
  CHECK(std::isnan(level.state));
  rig.show_digits(0x78, 0x79, 0x6D, 0x78); // A text that ends in t
  CHECK(!delay.state);
  rig.show(0x06);
  symbols(0x20 | 0x80);
  // Without a panel the component asks for the display itself.
  rig.elapse(31000);
  CHECK(rig.sent() == KeyRig::release());
  CHECK(!automatic.has_state() && !demand.has_state() && !delay.has_state() && !external.has_state());
  CHECK(!frost.has_state() && std::isnan(level.state));
}

inline void run_rs232_mode_tests()
{
  using namespace esphome;
  TestUART uart;
  TestComfoAir component;
  component.set_uart_parent(&uart);
  ComfoAirSettingSelect mode;
  mode.traits.set_options({"Panel", "PC only", "PC master", "PC log mode"});
  component.set_rs232_mode_select(&mode);
  component.setup();
  auto sent = [&] { return std::exchange(uart.output, {}); };
  auto reply = [&](uint8_t value)
  {
    std::vector<uint8_t> message{0, RES_SET_RS232_MODE, 1, value};
    component.parseRxMessage_(message.data());
    return static_cast<int>(mode.active_index().value_or(9));
  };
  sent();
  CHECK(component.rs232_mode() == -1);
  const std::pair<uint8_t, int> modes[] = {{2, 0}, {3, 2}, {4, 3}, {1, 1}, {0, 0}};
  for (const auto &entry : modes)
  {
    CHECK(reply(entry.first) == entry.second);
  }
  // The state follows the unit, not the wish.
  mode.make_call().set_index(2).perform();
  CHECK(sent() == expected_frame(CMD_SET_RS232_MODE, {3}));
  CHECK(mode.active_index().value_or(9) == 0);
  CHECK(reply(3) == 2);
  const uint8_t values[] = {0, 1, 3, 4};
  for (size_t i = 0; i < 4; i++)
  {
    mode.make_call().set_index(i).perform();
    CHECK(sent() == expected_frame(CMD_SET_RS232_MODE, {values[i]}));
  }
  // The unit forgets the mode when it loses power.
  CHECK(reply(3) == 2);
  component.last_valid_response_ -= 90001;
  component.started_at_ -= 90001;
  component.last_health_check_ -= 1000;
  component.check_communication_();
  CHECK(component.rs232_mode() == -1 && mode.active_index().value_or(9) == 0);

  // Only two of the modes offered.
  mode.traits.set_options({"Panel", "PC master"});
  component.set_rs232_modes({0, 3});
  CHECK(reply(3) == 1);
  mode.make_call().set_index(0).perform();
  CHECK(sent() == expected_frame(CMD_SET_RS232_MODE, {0}));
  CHECK(reply(2) == 0);
  mode.make_call().set_index(1).perform();
  CHECK(sent() == expected_frame(CMD_SET_RS232_MODE, {3}));
  CHECK(reply(3) == 1);
  // A mode that is not offered leaves the select as it was.
  CHECK(reply(4) == 1 && component.rs232_mode() == 4);
  CHECK(reply(0) == 0);
}

inline void run_heard_tests()
{
  using namespace esphome;
  TestUART uart, tap;
  TestComfoAir component;
  component.set_uart_parent(&uart);
  component.set_tap_uart_component(&tap);
  sensor::Sensor room, exhaust;
  text_sensor::TextSensor version, clock, telegram, key;
  binary_sensor::BinarySensor filter;
  component.set_panel_room_temperature(&room);
  component.set_panel_version(&version);
  component.set_panel_clock(&clock);
  component.set_panel_key(&key);
  component.set_rf_telegram(&telegram);
  component.set_combiflow_exhaust_level(&exhaust);
  component.set_combiflow_filter_full(&filter);
  component.setup();
  auto hear = [&](TestUART &line, const std::vector<uint8_t> &frame)
  {
    line.input.assign(frame.begin(), frame.end());
    component.loop();
  };
  const auto parameters = expected_frame(0x35, {2, 9, 5, 83, 0x12});
  hear(uart, parameters); // Only a panel sends it.
  CHECK(!room.has_state() && !version.has_state());
  hear(tap, parameters);
  CHECK(room.state == 21.5f && version.state == "v1.02" && clock.state == "Mon 9:05");
  // A key is reported when it is released, with its whole time.
  hear(tap, expected_frame(0x37, {0, 0, 0, 0, 0, 0, 3}));
  hear(tap, expected_frame(0x37, {0, 0, 0, 0, 0, 0, 3}));
  CHECK(!key.has_state());
  hear(tap, expected_frame(0x37, {0, 6, 0, 0, 0, 0, 2}));
  hear(tap, expected_frame(0x37, {60, 125, 0, 0, 0, 0, 3}));
  CHECK(!key.has_state());
  hear(tap, expected_frame(0x37, {0, 0, 0, 0, 0, 0, 3}));
  CHECK(key.state == "fan 1.0 s, mode 2.0 s");
  hear(uart, expected_frame(0x4C, {63, 1}));
  CHECK(exhaust.state == 63 && filter.state);
  hear(uart, expected_frame(0x4C, {40, 2}));
  CHECK(exhaust.state == 40 && !filter.state);
  std::vector<uint8_t> payload = {1, 9, 3, 8, 250, 2, 1, 3, 0, 0, 0, 0, 0, 0, 0, 0};
  hear(tap, expected_frame(0x39, payload));
  CHECK(telegram.state.find("set speed (0x02) from remote 0x03/08 to fan 0x01/09") == 0);
  // The unit adds five bytes, among them the address of the network, which are left out.
  payload[5] = 3;
  payload.insert(payload.end(), {0xAA, 0xBB, 0xCC, 0xDD, 0});
  hear(uart, expected_frame(0x40, payload));
  CHECK(telegram.state.find("set timer (0x03)") == 0 && telegram.state.find("AA") == std::string::npos);
}

inline void run_status_poll_tests()
{
  using namespace esphome;
  // Somebody can change the options at the panel, and a change here is written with all
  // others: they are asked for in every round.
  {
    TestUART uart;
    TestComfoAir component;
    component.set_uart_parent(&uart);
    component.setup();
    component.status_payload_valid_ = true;
    component.update_counter_ = 0;
    int count = 0;
    for (int i = 0; i < 30; i++)
    {
      component.expected_reply_ = 0;
      component.update();
      count += std::exchange(uart.output, {}) == expected_frame(CMD_GET_STATUS, {});
    }
    CHECK(count == 2);
  }

  // Its reply does not undo an option that still waits to be sent.
  AccessoryRig rig;
  ComfoAirOptionSwitch fireplace, hood;
  rig.component.set_fireplace_installed(&fireplace);
  rig.component.set_kitchen_hood_installed(&hood);
  const std::vector<uint8_t> status{0, 1, 2, 2, 0, 0, 0, 0, 0, 0, 0};
  rig.decode(RES_GET_STATUS, status);
  rig.component.last_display_frame_ = 0;
  rig.component.panel_reply_at_ = millis() - 100; // Not in the pause of a panel: it waits.
  fireplace.turn_on();
  CHECK(rig.sent().empty() && rig.component.queued_command_count_ == 1);
  rig.decode(RES_GET_STATUS, status);
  CHECK(fireplace.state);
  rig.component.panel_reply_at_ = 0;
  hood.turn_on();
  rig.component.loop();
  CHECK(rig.sent() == expected_frame(CMD_SET_STATUS, {0, 1, 2, 2, 3, 0, 0, 0}));

  // Nor does one that comes too early after it was sent. The component asks again.
  rig.component.refresh_status_ = false;
  rig.decode(RES_GET_STATUS, status);
  CHECK(fireplace.state && hood.state && rig.component.refresh_status_);
  rig.component.refresh_status_ = false;
  rig.component.status_written_at_ -= 1500;
  rig.decode(RES_GET_STATUS, status); // The unit did not take it.
  CHECK(!fireplace.state && !hood.state && !rig.component.refresh_status_);

  // The size and another option right after it.
  rig.component.set_unit_size(1);
  fireplace.turn_on();
  CHECK(rig.sent() == KeyRig::join(expected_frame(CMD_SET_STATUS, {0, 1, 2, 1, 0, 0, 0, 0}),
                                   expected_frame(CMD_SET_STATUS, {0, 1, 2, 1, 1, 0, 0, 0})));
}

inline void run_filter_and_version_tests()
{
  using namespace esphome;
  AccessoryRig rig;
  sensor::Sensor weeks;
  rig.component.set_filter_weeks_remaining(&weeks);
  auto hours = [&](uint16_t filter)
  {
    std::vector<uint8_t> reply(20, 0);
    reply[15] = filter >> 8;
    reply[16] = filter & 0xFF;
    rig.decode(RES_GET_OPERATION_HOURS, reply);
  };
  hours(336);
  CHECK(!weeks.has_state()); // The interval is not known yet.
  rig.decode(RES_GET_TIME_DELAY, {0, 0, 0, 30, 26, 5, 60, 0});
  hours(336);
  CHECK(weeks.state == 24);
  hours(26 * 168 + 500);
  CHECK(weeks.state == 0);

  // A version that got lost is asked for again, one that nobody wants is not.
  auto asked = [](bool wanted, bool answered)
  {
    AccessoryRig unit;
    text_sensor::TextSensor version;
    if (wanted)
      unit.component.set_cc_ease_version(&version);
    unit.decode(RES_GET_STATUS, {0, 1, 2, 2, 0, 0, 0, 0, 0, 0, 0});
    if (answered)
      unit.decode(RES_GET_CONNECTOR_BOARD_VERSION, std::vector<uint8_t>(14, 0));
    unit.component.update_counter_ = 0;
    int count = 0;
    for (int i = 0; i < 100; i++)
    {
      unit.component.expected_reply_ = 0;
      unit.component.update();
      count += unit.sent() == expected_frame(CMD_GET_CONNECTOR_BOARD_VERSION, {});
    }
    return count;
  };
  CHECK(asked(true, false) == 3 && asked(true, true) == 0 && asked(false, false) == 0);
}

inline void run_panel_tests()
{
  run_filter_and_version_tests();
  run_key_button_tests();
  run_init_tests();
  run_display_symbol_tests();
  run_rs232_mode_tests();
  run_heard_tests();
  run_status_poll_tests();
}
