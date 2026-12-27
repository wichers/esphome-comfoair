#pragma once

// Tests of the accessories (accessories.h): what is asked for, how replies are
// read, and how the two groups of settings are written. Included by
// protocol_test.h. The messages are made up from doc/protocol.md.

#include "recorder_test.h" // test_log()

namespace acc = esphome::comfoair;

struct AccessoryRig
{
  TestUART uart;
  TestComfoAir component;

  AccessoryRig() { component.set_uart_parent(&uart); }

  void decode(uint8_t command, std::vector<uint8_t> payload)
  {
    payload.insert(payload.begin(), {0, command, uint8_t(payload.size())});
    CHECK(component.parseRxMessage_(payload.data()));
  }

  std::vector<uint8_t> sent() { return std::exchange(uart.output, {}); }
};

// The analog settings of a ComfoAir 160 with the values of the installer manual.
inline std::vector<uint8_t> analog_settings()
{
  return {0, 0, 0, 0, 100, 50, 0, 100, 50, 0, 100, 50, 0, 100, 50, 0, 100, 50, 0};
}

inline void run_accessory_sensor_tests()
{
  using namespace esphome;
  AccessoryRig rig;
  sensor::Sensor sensors[static_cast<uint8_t>(acc::AccessorySensor::COUNT)];
  auto value = [&](acc::AccessorySensor id) { return sensors[static_cast<uint8_t>(id)].state; };
  auto close = [](float a, float b) { return std::fabs(a - b) < 0.001f; };
  for (uint8_t i = 0; i < static_cast<uint8_t>(acc::AccessorySensor::COUNT); i++)
    rig.component.set_accessory(static_cast<acc::AccessorySensor>(i), &sensors[i]);
  binary_sensor::BinarySensor module, learning;
  rig.component.set_accessory(acc::AccessoryBinarySensor::RF_MODULE_PRESENT, &module);
  rig.component.set_accessory(acc::AccessoryBinarySensor::RF_LEARNING_MODE, &learning);
  text_sensor::TextSensor history, faults, version;
  rig.component.set_accessory(acc::AccessoryTextSensor::PREHEATING_HISTORY, &history);
  rig.component.set_accessory(acc::AccessoryTextSensor::COOLING_FAULTS, &faults);
  rig.component.set_accessory(acc::AccessoryTextSensor::COOLING_VERSION, &version);
  text_sensor::TextSensor luxe, key, address, device;
  rig.component.set_accessory(acc::AccessoryTextSensor::CC_LUXE_VERSION, &luxe);
  rig.component.set_accessory(acc::AccessoryTextSensor::KEY_STATUS, &key);
  rig.component.set_accessory(acc::AccessoryTextSensor::RF_ADDRESS, &address);
  rig.component.set_accessory(acc::AccessoryTextSensor::RF_DEVICE_ID, &device);
  // One bit of the temperature reply for each sensor, in the order of the options.
  const uint8_t first = static_cast<uint8_t>(acc::AccessoryBinarySensor::OUTSIDE_AIR_SENSOR_PRESENT);
  binary_sensor::BinarySensor present[7], heating_speed, error;
  for (uint8_t i = 0; i < 7; i++)
    rig.component.set_accessory(static_cast<acc::AccessoryBinarySensor>(first + i), &present[i]);
  rig.component.set_accessory(acc::AccessoryBinarySensor::POSTHEATING_SPEED_UP_PRESENT, &heating_speed);
  rig.component.set_accessory(acc::AccessoryBinarySensor::ERROR_ACTIVE, &error);
  for (uint8_t i = 0; i < 7; i++)
  {
    rig.decode(RES_GET_TEMPERATURES, {82, 40, 60, 62, 44, uint8_t(1 << i), 0, 0, 0});
    for (uint8_t j = 0; j < 7; j++)
      CHECK(present[j].state == (i == j));
  }
  rig.decode(RES_GET_STATUS, {0, 1, 2, 2, 0x84, 0, 0, 0, 0, 0, 0});
  CHECK(heating_speed.state);
  rig.decode(RES_GET_STATUS, {0, 1, 2, 2, 0x44, 0, 0, 0, 0, 0, 0});
  CHECK(!heating_speed.state);
  // Faults now, not those of the past.
  for (uint8_t i = 0; i < 17; i++)
  {
    std::vector<uint8_t> one(17, 0);
    one[i] = 1;
    rig.decode(RES_GET_FAULTS, one);
    CHECK(error.state == (i == 0 || i == 1 || i == 9 || i == 13));
  }
  rig.decode(RES_GET_FAULTS, {0, 0, 1, 1, 1, 1, 1, 1, 1});
  CHECK(!error.state);
  rig.decode(RES_GET_CONNECTOR_BOARD_VERSION, std::vector<uint8_t>(14, 0));
  CHECK(!luxe.has_state());
  rig.decode(RES_GET_CONNECTOR_BOARD_VERSION, {1, 0, 'L', 'u', 'x', 'e', 0, 0, 0, 0, 0, 0, 0x11, 0x23});
  CHECK(luxe.state == "v2.03");
  rig.decode(RES_GET_BUTTON_STATUS, {0});
  CHECK(key.state == "None");
  rig.decode(RES_GET_BUTTON_STATUS, {0xFF});
  CHECK(key.state == "Error");
  rig.decode(RES_GET_BUTTON_STATUS, {4});
  CHECK(key.state == "Key 4");

  rig.decode(RES_GET_ANALOG_INPUTS, {153, 51, 102, 255});
  CHECK(close(value(acc::AccessorySensor::ANALOG_INPUT_1_VOLTAGE), 6));
  CHECK(close(value(acc::AccessorySensor::ANALOG_INPUT_2_VOLTAGE), 2));
  CHECK(close(value(acc::AccessorySensor::ANALOG_INPUT_3_VOLTAGE), 4));
  CHECK(close(value(acc::AccessorySensor::ANALOG_INPUT_4_VOLTAGE), 10));

  // Every byte has another value, so a mixed-up position shows.
  const std::vector<uint8_t> sensor_data = {82,  101, 102, 103, 104, 20,  0,   107, 108,
                                            109, 110, 111, 112, 113, 114, 115, 116};
  rig.decode(RES_GET_SENSOR_DATA, sensor_data);
  const std::pair<acc::AccessorySensor, float> expected[] = {
      {acc::AccessorySensor::ANALOG_INPUT_1, 102},
      {acc::AccessorySensor::ANALOG_INPUT_2, 103},
      {acc::AccessorySensor::ANALOG_INPUT_3, 111},
      {acc::AccessorySensor::ANALOG_INPUT_4, 112},
      {acc::AccessorySensor::ANALOG_INPUT_1_SUPPLY_DEMAND, 107},
      {acc::AccessorySensor::ANALOG_INPUT_1_EXHAUST_DEMAND, 108},
      {acc::AccessorySensor::ANALOG_INPUT_2_SUPPLY_DEMAND, 109},
      {acc::AccessorySensor::ANALOG_INPUT_2_EXHAUST_DEMAND, 110},
      {acc::AccessorySensor::ANALOG_INPUT_3_SUPPLY_DEMAND, 113},
      {acc::AccessorySensor::ANALOG_INPUT_3_EXHAUST_DEMAND, 114},
      {acc::AccessorySensor::ANALOG_INPUT_4_SUPPLY_DEMAND, 115},
      {acc::AccessorySensor::ANALOG_INPUT_4_EXHAUST_DEMAND, 116},
  };
  for (const auto &entry : expected)
    CHECK(value(entry.first) == entry.second);
  // The enthalpy values wait for a unit that reports the sensor.
  CHECK(std::isnan(value(acc::AccessorySensor::ENTHALPY_HUMIDITY)));
  rig.decode(RES_GET_STATUS, {0, 1, 2, 2, 0, 0, 0, 0, 0, 1, 0});
  rig.decode(RES_GET_SENSOR_DATA, sensor_data);
  CHECK(value(acc::AccessorySensor::ENTHALPY_HUMIDITY) == 101);
  CHECK(value(acc::AccessorySensor::ENTHALPY_COEFFICIENT) == 104);
  CHECK(value(acc::AccessorySensor::ENTHALPY_TIMER) == 240);
  // 20 bytes, as a ComfoAir 160 sends them, are read as well. What a short reply lacks is unknown.
  auto longer = sensor_data;
  longer.insert(longer.end(), 3, 0);
  rig.decode(RES_GET_SENSOR_DATA, longer);
  CHECK(value(acc::AccessorySensor::ANALOG_INPUT_4_EXHAUST_DEMAND) == 116);
  rig.decode(RES_GET_SENSOR_DATA, {82, 101, 102});
  CHECK(value(acc::AccessorySensor::ANALOG_INPUT_1) == 102);
  CHECK(std::isnan(value(acc::AccessorySensor::ANALOG_INPUT_2)));

  rig.decode(RES_EWT_POST_HEATING, {7, 23, 0, 10, 60, 5, 18});
  CHECK(value(acc::AccessorySensor::POSTHEATING_POWER) == 60);
  CHECK(value(acc::AccessorySensor::POSTHEATING_POWER_I) == 5);

  // Without a cooling unit all bytes are 0: unknown, not -20 °C.
  rig.decode(RES_GET_COOLING_STATUS, {0, 0, 0, 0, 0, 0, 0, 0});
  CHECK(std::isnan(value(acc::AccessorySensor::COOLING_STATUS)));
  CHECK(std::isnan(value(acc::AccessorySensor::COOLING_OUTLET_TEMPERATURE)));
  CHECK(faults.state == "Not installed" && version.state == "Not installed");
  rig.decode(RES_GET_COOLING_STATUS, {12, 50, 130, 70, 25, 0, 1, 4});
  CHECK(value(acc::AccessorySensor::COOLING_STATUS) == 12);
  CHECK(value(acc::AccessorySensor::COOLING_EVAPORATOR_TEMPERATURE) == 5);
  CHECK(value(acc::AccessorySensor::COOLING_CONDENSER_TEMPERATURE) == 45);
  CHECK(value(acc::AccessorySensor::COOLING_OUTLET_TEMPERATURE) == 15);
  CHECK(value(acc::AccessorySensor::COOLING_FAN_SPEED_UP) == 25);
  CHECK(faults.state == "None" && version.state == "v1.04");
  rig.decode(RES_GET_COOLING_STATUS, {12, 50, 130, 70, 25, 0x12, 1, 4});
  CHECK(faults.state == "Evaporator sensor, No communication");

  rig.decode(RES_GET_RF_STATUS, {1, 2, 3, 4, 5, 0, 1});
  CHECK(!module.state && learning.state);
  rig.decode(RES_GET_RF_STATUS, {1, 2, 3, 4, 5, 1, 0});
  CHECK(module.state && !learning.state);
  CHECK(address.state == "01020304" && device.state == "05");
  rig.decode(RES_GET_LAST_8_TIMES_PREHEATING, {1, 2, 3, 4, 5, 6, 7, 8});
  CHECK(history.state == "1, 2, 3, 4, 5, 6, 7, 8");

  // Replies that are too short are ignored.
  const std::pair<uint8_t, uint8_t> lengths[] = {{RES_GET_ANALOG_INPUTS, 4},  {RES_GET_ANALOG_VALUES, 19},
                                                 {RES_EWT_POST_HEATING, 7},   {RES_GET_RF_STATUS, 7},
                                                 {RES_GET_COOLING_STATUS, 8}, {RES_GET_LAST_8_TIMES_PREHEATING, 8}};
  for (const auto &entry : lengths)
  {
    std::vector<uint8_t> message(3 + entry.second, 0);
    message[1] = entry.first;
    message[2] = entry.second - 1;
    CHECK(!rig.component.parseRxMessage_(message.data()));
    message[2] = entry.second;
    CHECK(rig.component.parseRxMessage_(message.data()));
  }

  // A unit that does not answer any more: nothing is known.
  rig.decode(RES_GET_ANALOG_INPUTS, {0, 51, 102, 255});
  rig.component.last_valid_response_ = millis() - 100000;
  rig.component.last_health_check_ = millis() - 2000;
  rig.component.check_communication_();
  for (const auto &entity : sensors)
    CHECK(std::isnan(entity.state));
}

// Only what a configured entity needs is asked for, each in a slot of its own.
inline void run_accessory_request_tests()
{
  using namespace esphome;
  auto requests = [](AccessoryRig &rig)
  {
    // One full round, without the requests every configuration sends.
    std::vector<uint8_t> found;
    rig.component.update_counter_ = 0;
    int slots = 0;
    do
    {
      rig.sent();
      rig.component.update();
      const auto frame = rig.sent();
      if (!frame.empty() && frame[3] != CMD_GET_STATUS &&
          (frame[3] == CMD_GET_SENSOR_DATA || rig.component.update_counter_ > 12 ||
           rig.component.update_counter_ == 0))
        found.push_back(frame[3]);
      slots++;
    } while (rig.component.update_counter_ != 0 && slots < 40);
    found.push_back(slots);
    return found;
  };
  // Mark the status as known: without it each round also asks for that.
  const std::vector<uint8_t> status = {0, 1, 2, 2, 0, 0, 0, 0, 0, 0, 0};
  {
    AccessoryRig rig;
    rig.decode(RES_GET_STATUS, status);
    CHECK(requests(rig) == std::vector<uint8_t>({12}));
  }
  {
    AccessoryRig rig;
    sensor::Sensor sensor;
    rig.component.set_accessory(acc::AccessorySensor::ANALOG_INPUT_2, &sensor);
    rig.decode(RES_GET_STATUS, status);
    CHECK(requests(rig) == std::vector<uint8_t>({CMD_GET_SENSOR_DATA, 12}));
  }
  {
    AccessoryRig rig;
    comfoair::ComfoAirSettingNumber number;
    rig.component.set_accessory(acc::AccessoryNumber::EWT_LOW_TEMPERATURE, &number);
    rig.decode(RES_GET_STATUS, status);
    CHECK(requests(rig) == std::vector<uint8_t>({CMD_EWT_POST_HEATING, 13}));
  }
  {
    AccessoryRig rig;
    sensor::Sensor voltage, power;
    comfoair::ComfoAirOptionSwitch enabled;
    text_sensor::TextSensor faults, history, key;
    binary_sensor::BinarySensor learning;
    rig.component.set_accessory(acc::AccessorySensor::ANALOG_INPUT_1_VOLTAGE, &voltage);
    rig.component.set_accessory(acc::AccessorySensor::POSTHEATING_POWER, &power);
    rig.component.set_accessory(acc::AccessorySwitch::RF_INPUT_ENABLED, &enabled);
    rig.component.set_accessory(acc::AccessoryTextSensor::COOLING_FAULTS, &faults);
    rig.component.set_accessory(acc::AccessoryTextSensor::PREHEATING_HISTORY, &history);
    rig.component.set_accessory(acc::AccessoryTextSensor::KEY_STATUS, &key);
    rig.component.set_accessory(acc::AccessoryBinarySensor::RF_LEARNING_MODE, &learning);
    rig.decode(RES_GET_STATUS, status);
    CHECK(requests(rig) ==
          std::vector<uint8_t>({CMD_GET_ANALOG_VALUES, CMD_GET_ANALOG_INPUTS, CMD_EWT_POST_HEATING,
                                CMD_GET_COOLING_STATUS, CMD_GET_RF_STATUS, CMD_GET_LAST_8_TIMES_PREHEATING,
                                CMD_GET_BUTTON_STATUS, 19}));
  }
}

inline void run_accessory_setting_tests()
{
  using namespace esphome;
  AccessoryRig rig;
  comfoair::ComfoAirSettingNumber numbers[static_cast<uint8_t>(acc::AccessoryNumber::COUNT)];
  comfoair::ComfoAirOptionSwitch switches[static_cast<uint8_t>(acc::AccessorySwitch::COUNT)];
  comfoair::ComfoAirSettingSelect selects[static_cast<uint8_t>(acc::AccessorySelect::COUNT)];
  for (uint8_t i = 0; i < static_cast<uint8_t>(acc::AccessoryNumber::COUNT); i++)
  {
    // Wider than the unit: the component itself has to refuse what is too much.
    numbers[i].traits.set_min_value(0);
    numbers[i].traits.set_max_value(255);
    numbers[i].traits.set_step(0.5f);
    rig.component.set_accessory(static_cast<acc::AccessoryNumber>(i), &numbers[i]);
  }
  for (uint8_t i = 0; i < static_cast<uint8_t>(acc::AccessorySwitch::COUNT); i++)
    rig.component.set_accessory(static_cast<acc::AccessorySwitch>(i), &switches[i]);
  for (uint8_t i = 0; i < static_cast<uint8_t>(acc::AccessorySelect::COUNT); i++)
  {
    selects[i].traits.set_options({"0", "1"});
    rig.component.set_accessory(static_cast<acc::AccessorySelect>(i), &selects[i]);
  }
  auto number = [&](acc::AccessoryNumber id) -> comfoair::ComfoAirSettingNumber &
  { return numbers[static_cast<uint8_t>(id)]; };
  auto set = [&](acc::AccessoryNumber id, float value)
  {
    number(id).make_call().set_value(value).perform();
    return rig.sent();
  };
  auto choose = [&](acc::AccessorySelect id, size_t index)
  {
    selects[static_cast<uint8_t>(id)].make_call().set_index(index).perform();
    return rig.sent();
  };

  // Nothing is written before the unit has reported its settings.
  CHECK(set(acc::AccessoryNumber::ANALOG_INPUT_1_SETPOINT, 40).empty());
  CHECK(set(acc::AccessoryNumber::EWT_LOW_TEMPERATURE, 5).empty());
  switches[0].turn_on();
  CHECK(rig.sent().empty() && choose(acc::AccessorySelect::ANALOG_INPUT_1_MODE, 1).empty());

  // Each number is one byte of the 19, each switch and select one bit.
  auto unit = analog_settings();
  for (uint8_t i = 0; i < 15; i++)
    unit[3 + i] = i % 3 == 0 ? 10 + i : 60 + i;
  rig.decode(RES_GET_ANALOG_VALUES, unit);
  for (uint8_t i = 0; i < 15; i++)
  {
    CHECK(numbers[i].state == unit[3 + i]);
    unit[3 + i] += 20;
    numbers[i].make_call().set_value(unit[3 + i]).perform();
    CHECK(rig.sent() == expected_frame(CMD_SET_ANALOG_VALUES, unit));
    CHECK(numbers[i].state == unit[3 + i]);
  }
  for (uint8_t i = 0; i < 5; i++)
  {
    CHECK(!switches[i].state);
    switches[i].turn_on();
    unit[0] |= 1 << i;
    CHECK(rig.sent() == expected_frame(CMD_SET_ANALOG_VALUES, unit) && switches[i].state);
  }
  for (uint8_t i = 0; i < 10; i++)
  {
    CHECK(selects[i].active_index().value_or(9) == 0);
    selects[i].make_call().set_index(1).perform();
    unit[1 + i / 5] |= 1 << i % 5;
    CHECK(rig.sent() == expected_frame(CMD_SET_ANALOG_VALUES, unit));
    CHECK(selects[i].active_index().value_or(9) == 1);
  }
  CHECK(unit[0] == 0x1F && unit[1] == 0x1F && unit[2] == 0x1F);
  unit[18] = 1;
  CHECK(choose(acc::AccessorySelect::PRIORITY_SELECT, 1) == expected_frame(CMD_SET_ANALOG_VALUES, unit));
  switches[1].turn_off();
  unit[0] = 0x1D;
  CHECK(rig.sent() == expected_frame(CMD_SET_ANALOG_VALUES, unit));
  unit[2] = 0x1E;
  CHECK(choose(acc::AccessorySelect::ANALOG_INPUT_1_DIRECTION, 0) == expected_frame(CMD_SET_ANALOG_VALUES, unit));
}

inline void run_accessory_limit_tests()
{
  using namespace esphome;
  using Number = acc::AccessoryNumber;
  AccessoryRig rig;
  comfoair::ComfoAirSettingNumber numbers[static_cast<uint8_t>(Number::COUNT)];
  for (uint8_t i = 0; i < static_cast<uint8_t>(Number::COUNT); i++)
  {
    numbers[i].traits.set_min_value(0);
    numbers[i].traits.set_max_value(255);
    numbers[i].traits.set_step(0.5f);
    rig.component.set_accessory(static_cast<Number>(i), &numbers[i]);
  }
  auto set = [&](Number id, float value)
  {
    numbers[static_cast<uint8_t>(id)].make_call().set_value(value).perform();
    return rig.sent();
  };
  auto state = [&](Number id) { return numbers[static_cast<uint8_t>(id)].state; };

  // The write command has five bytes, the reply seven, and the target
  // temperature is at another place. The usual 7 °C must be sent doubled.
  rig.decode(RES_EWT_POST_HEATING, {7, 23, 0, 10, 60, 5, 18});
  CHECK(state(Number::EWT_LOW_TEMPERATURE) == 7 && state(Number::EWT_HIGH_TEMPERATURE) == 23);
  CHECK(state(Number::EWT_SPEED_UP) == 0 && state(Number::KITCHEN_HOOD_SPEED_UP) == 10);
  CHECK(state(Number::POSTHEATING_TARGET_TEMPERATURE) == 18);
  CHECK(set(Number::POSTHEATING_TARGET_TEMPERATURE, 21) == expected_frame(CMD_SET_EWT_POSTHEATING, {7, 23, 0, 10, 21}));
  CHECK(set(Number::KITCHEN_HOOD_SPEED_UP, 15) == expected_frame(CMD_SET_EWT_POSTHEATING, {7, 23, 0, 15, 21}));
  CHECK(set(Number::EWT_SPEED_UP, 7) == expected_frame(CMD_SET_EWT_POSTHEATING, {7, 23, 7, 15, 21}));
  CHECK(set(Number::EWT_LOW_TEMPERATURE, 5) == expected_frame(CMD_SET_EWT_POSTHEATING, {5, 23, 7, 15, 21}));
  CHECK(set(Number::EWT_HIGH_TEMPERATURE, 20) == expected_frame(CMD_SET_EWT_POSTHEATING, {5, 20, 7, 15, 21}));

  // Outside the limits, or not a whole number: refused, and the old value stays.
  rig.decode(RES_GET_ANALOG_VALUES, analog_settings());
  const std::pair<Number, float> refused[] = {{Number::EWT_LOW_TEMPERATURE, 16},
                                              {Number::EWT_HIGH_TEMPERATURE, 9},
                                              {Number::EWT_HIGH_TEMPERATURE, 26},
                                              {Number::EWT_SPEED_UP, 100},
                                              {Number::KITCHEN_HOOD_SPEED_UP, 100},
                                              {Number::POSTHEATING_TARGET_TEMPERATURE, 4},
                                              {Number::POSTHEATING_TARGET_TEMPERATURE, 41},
                                              {Number::POSTHEATING_TARGET_TEMPERATURE, 20.5f},
                                              {Number::ANALOG_INPUT_1_MINIMUM, 100},
                                              {Number::ANALOG_INPUT_1_MAXIMUM, 101},
                                              {Number::RF_INPUT_SETPOINT, 101},
                                              {Number::RF_INPUT_SETPOINT, 0.5f}};
  for (const auto &entry : refused)
  {
    const float before = state(entry.first);
    numbers[static_cast<uint8_t>(entry.first)].state = -1; // What the frontend shows now.
    CHECK(set(entry.first, entry.second).empty());
    CHECK(state(entry.first) == before);
  }

  // The lower limit never gets above the upper one. The same value is possible.
  CHECK(!set(Number::ANALOG_INPUT_2_MAXIMUM, 60).empty());
  CHECK(set(Number::ANALOG_INPUT_2_MINIMUM, 61).empty() && state(Number::ANALOG_INPUT_2_MINIMUM) == 0);
  CHECK(!set(Number::ANALOG_INPUT_2_MINIMUM, 60).empty());
  CHECK(set(Number::ANALOG_INPUT_2_MAXIMUM, 59).empty() && state(Number::ANALOG_INPUT_2_MAXIMUM) == 60);
  CHECK(!set(Number::ANALOG_INPUT_2_SETPOINT, 5).empty()); // Not tied to the limits.
  CHECK(!set(Number::EWT_HIGH_TEMPERATURE, 12).empty());
  CHECK(set(Number::EWT_LOW_TEMPERATURE, 13).empty() && state(Number::EWT_LOW_TEMPERATURE) == 5);

  // A value of a unit without post-heating (0) does not block its neighbours.
  AccessoryRig other;
  comfoair::ComfoAirSettingNumber low;
  low.traits.set_max_value(15);
  low.traits.set_min_value(0);
  low.traits.set_step(1);
  other.component.set_accessory(Number::EWT_LOW_TEMPERATURE, &low);
  other.decode(RES_EWT_POST_HEATING, {7, 23, 0, 10, 0, 0, 0, 5}); // 8 bytes, seen on a ComfoAir 160.
  low.make_call().set_value(6).perform();
  CHECK(other.sent() == expected_frame(CMD_SET_EWT_POSTHEATING, {6, 23, 0, 10, 0}));
}

// A write is read back, and an old reply does not undo it.
inline void run_accessory_confirmation_tests()
{
  using namespace esphome;
  AccessoryRig rig;
  comfoair::ComfoAirSettingNumber setpoint;
  setpoint.traits.set_min_value(0);
  setpoint.traits.set_max_value(100);
  setpoint.traits.set_step(1);
  rig.component.set_accessory(acc::AccessoryNumber::ANALOG_INPUT_1_SETPOINT, &setpoint);
  comfoair::ComfoAirOptionSwitch enabled;
  rig.component.set_accessory(acc::AccessorySwitch::ANALOG_INPUT_1_ENABLED, &enabled);
  rig.component.update_counter_ = 0;
  const auto old = analog_settings();
  rig.decode(RES_GET_ANALOG_VALUES, old);
  const auto poll = expected_frame(CMD_GET_ANALOG_VALUES, {});

  setpoint.make_call().set_value(40).perform();
  auto changed = old;
  changed[5] = 40;
  CHECK(rig.sent() == expected_frame(CMD_SET_ANALOG_VALUES, changed));
  // The panel may have asked before: its reply shows the old value and is too early.
  rig.decode(RES_GET_ANALOG_VALUES, old);
  CHECK(setpoint.state == 40);
  rig.component.update();
  CHECK(rig.sent() != poll);
  // A second change keeps the first one.
  enabled.turn_on();
  changed[0] = 1;
  CHECK(rig.sent() == expected_frame(CMD_SET_ANALOG_VALUES, changed));
  delay(1550);
  rig.component.update();
  CHECK(rig.sent() == poll);
  rig.component.update();
  CHECK(rig.sent() != poll); // Asked once.
  // The unit has taken only the first change: show that.
  auto taken = old;
  taken[5] = 40;
  test_log().clear();
  rig.decode(RES_GET_ANALOG_VALUES, taken);
  CHECK(setpoint.state == 40 && !enabled.state);
  CHECK(std::any_of(test_log().begin(), test_log().end(),
                    [](const std::string &line) { return line.find("other settings") != std::string::npos; }));
  test_log().clear();
  rig.decode(RES_GET_ANALOG_VALUES, old); // Changed at a panel.
  CHECK(setpoint.state == 50 && test_log().empty());

  // While a write waits in the queue, a reply does not undo it either, and the
  // next change of the same settings takes its place.
  rig.component.last_write_at_ -= 600; // The last request is over.
  rig.component.control_gap_ms_ = 500;
  rig.component.set_level(2); // Starts the pause after a control command.
  rig.sent();
  setpoint.make_call().set_value(41).perform();
  CHECK(rig.sent().empty() && rig.component.queued_command_count_ == 1);
  rig.decode(RES_GET_ANALOG_VALUES, old);
  CHECK(setpoint.state == 41);
  enabled.turn_on();
  CHECK(rig.component.queued_command_count_ == 1);
  rig.component.last_control_write_ -= 600;
  rig.component.last_write_at_ -= 600;
  rig.component.loop();
  changed = old;
  changed[0] = 1;
  changed[5] = 41;
  CHECK(rig.sent() == expected_frame(CMD_SET_ANALOG_VALUES, changed));

  // After a reset of all settings both groups are read again.
  AccessoryRig reset;
  comfoair::ComfoAirSettingNumber speed_up;
  reset.component.set_accessory(acc::AccessoryNumber::EWT_SPEED_UP, &speed_up);
  reset.component.set_accessory(acc::AccessoryNumber::ANALOG_INPUT_1_SETPOINT, &setpoint);
  comfoair::ComfoAirActionButton button;
  reset.component.set_settings_reset(&button);
  button.press();
  std::vector<uint8_t> asked;
  for (int i = 0; i < 12; i++)
  {
    reset.sent();
    reset.component.update();
    const auto frame = reset.sent();
    if (!frame.empty())
      asked.push_back(frame[3]);
  }
  CHECK(std::count(asked.begin(), asked.end(), CMD_GET_ANALOG_VALUES) == 1);
  CHECK(std::count(asked.begin(), asked.end(), CMD_EWT_POST_HEATING) == 1);

  // Lost connection: the settings are not known any more.
  reset.decode(RES_EWT_POST_HEATING, {7, 23, 0, 10, 60, 5, 18});
  reset.component.last_valid_response_ = millis() - 100000;
  reset.component.last_health_check_ = millis() - 2000;
  reset.component.check_communication_();
  speed_up.traits.set_max_value(99);
  speed_up.traits.set_min_value(0);
  speed_up.traits.set_step(1);
  speed_up.make_call().set_value(5).perform();
  CHECK(reset.sent().empty());
}

inline void run_accessory_tests()
{
  run_accessory_sensor_tests();
  run_accessory_request_tests();
  run_accessory_setting_tests();
  run_accessory_limit_tests();
  run_accessory_confirmation_tests();
}
