#pragma once

// Every value of every reply on its own: one bit or byte differs, and exactly the entities
// named beside it change. Included by protocol_test.h. The numbers of the messages are written
// out here: the other tests take them from registers.h and would not notice a wrong one.

#include "accessories_test.h"

#include <cctype>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <type_traits>

// A component with an entity for each value of its replies, or with only one of them. Those of
// the accessories have their own test.
struct ValueRig : AccessoryRig
{
  std::string only;
  std::map<std::string, std::function<std::string()>> shown;
  std::vector<std::string> measurements;

  explicit ValueRig(const std::string &only = "") : only(only)
  {
#define ADD(name) add(#name, &esphome::comfoair::ComfoAirComponent::set_##name)
    ADD(intake_fan_speed), ADD(exhaust_fan_speed), ADD(intake_fan_speed_rpm), ADD(exhaust_fan_speed_rpm);
    ADD(bypass_valve), ADD(motor_current_bypass), ADD(motor_current_preheating), ADD(bypass_factor), ADD(bypass_step);
    ADD(bypass_correction), ADD(enthalpy_temperature), ADD(ventilation_level), ADD(return_air_level);
    ADD(supply_air_level), ADD(outside_air_temperature), ADD(supply_air_temperature), ADD(return_air_temperature);
    ADD(exhaust_air_temperature), ADD(ewt_temperature), ADD(reheating_temperature), ADD(kitchen_hood_temperature);
    ADD(level0_hours), ADD(level1_hours), ADD(level2_hours), ADD(level3_hours), ADD(frost_protection_hours);
    ADD(preheating_hours), ADD(bypass_open_hours), ADD(filter_hours), ADD(filter_weeks_remaining);
    ADD(frost_protection_minutes), ADD(bathroom_switch_on_delay_minutes), ADD(bathroom_switch_off_delay_minutes);
    ADD(l1_switch_off_delay_minutes), ADD(boost_ventilation_minutes), ADD(filter_warning_weeks);
    ADD(rf_high_time_short_minutes), ADD(rf_high_time_long_minutes), ADD(extractor_hood_switch_off_delay_minutes);
    ADD(heat_recovery_efficiency), ADD(supply_air_efficiency);

    ADD(l1_switch_input), ADD(l2_switch_input), ADD(bathroom_switch_input), ADD(kitchen_hood_switch_input);
    ADD(external_filter_input), ADD(heat_recovery_input), ADD(bathroom_switch_2_input), ADD(bypass_valve_open);
    ADD(preheating_state), ADD(summer_mode), ADD(supply_fan_active), ADD(filter_status_full), ADD(preheating_active);
    ADD(frost_protection_active), ADD(preheating_present), ADD(bypass_present), ADD(options_present);
    ADD(fireplace_present), ADD(kitchen_hood_present), ADD(postheating_present), ADD(postheating_pwm_mode_present);
    ADD(p10_active), ADD(p11_active), ADD(p12_active), ADD(p13_active), ADD(p14_active), ADD(p15_active);
    ADD(p16_active), ADD(p17_active), ADD(p18_active), ADD(p19_active), ADD(p90_active), ADD(p91_active);
    ADD(p92_active), ADD(p93_active), ADD(p94_active), ADD(p95_active), ADD(p96_active), ADD(p97_active);
    ADD(enthalpy_present), ADD(ewt_present);

    ADD(bootloader_version), ADD(firmware_version), ADD(connector_board_version), ADD(cc_ease_version), ADD(type);
    ADD(size), ADD(filter_status), ADD(error_status), ADD(last_error), ADD(second_last_error), ADD(third_last_error);
    ADD(preheating_valve), ADD(frost_protection_level);

    ADD(return_air_level_absent), ADD(return_air_level_low), ADD(return_air_level_medium), ADD(return_air_level_high);
    ADD(supply_air_level_absent), ADD(supply_air_level_low), ADD(supply_air_level_medium), ADD(supply_air_level_high);
    ADD(bathroom_switch_on_delay), ADD(bathroom_switch_off_delay), ADD(l1_switch_off_delay);
    ADD(boost_ventilation_time), ADD(filter_warning_interval), ADD(rf_high_time_short), ADD(rf_high_time_long);
    ADD(extractor_hood_switch_off_delay), ADD(comfort_temperature_number), ADD(preheating_installed);
    ADD(bypass_installed), ADD(fireplace_installed), ADD(kitchen_hood_installed), ADD(postheating_installed);
    ADD(postheating_pwm_mode), ADD(postheating_speed_up), ADD(type_select), ADD(enthalpy_select), ADD(ewt_select);
    ADD(frost_protection_select), ADD(size_select);
#undef ADD
    shown["target_temperature"] = [this] { return text(component.target_temperature); };
    shown["current_temperature"] = [this] { return text(component.current_temperature); };
    shown["fan_mode"] = [this]
    { return LOG_STR_ARG(esphome::climate::climate_fan_mode_to_string(*component.fan_mode)); };
  }

  template <typename Entity> void add(const char *name, void (esphome::comfoair::ComfoAirComponent::*set)(Entity *))
  {
    if (!only.empty() && only != name)
      return;
    auto entity = std::make_shared<Entity>();
    if constexpr (std::is_base_of_v<esphome::select::Select, Entity>)
      entity->traits.set_options({"Large", "Small", "Third", "Fourth"});
    if constexpr (std::is_same_v<Entity, esphome::sensor::Sensor>)
      measurements.push_back(name);
    (component.*set)(entity.get());
    shown[name] = [entity] { return text(*entity); };
  }

  static std::string text(float value)
  {
    char buffer[16];
    snprintf(buffer, sizeof(buffer), "%.7g", value);
    return buffer;
  }
  static std::string text(const esphome::sensor::Sensor &entity) { return text(entity.state); }
  static std::string text(const esphome::number::Number &entity) { return text(entity.state); }
  static std::string text(const esphome::text_sensor::TextSensor &entity) { return entity.state; }
  static std::string text(const esphome::switch_::Switch &entity) { return entity.state ? "on" : "off"; }
  static std::string text(const esphome::select::Select &entity)
  {
    return entity.has_state() ? entity.option_at(*entity.active_index()) : "unknown";
  }
  static std::string text(const esphome::binary_sensor::BinarySensor &entity)
  {
    return !entity.has_state() ? "unknown" : (entity.state ? "on" : "off");
  }

  std::map<std::string, std::string> states() const
  {
    std::map<std::string, std::string> all;
    for (const auto &entry : shown)
      all[entry.first] = entry.second();
    return all;
  }
};

// What the replies hold before one byte is changed. The letters are the names in the versions.
inline const std::map<uint8_t, std::vector<uint8_t>> &replies()
{
  static const std::map<uint8_t, std::vector<uint8_t>> all = {
      {0x04, {0, 0}},
      {0x0C, {0, 0, 0, 0, 0, 0}},
      {0x0E, {0, 0, 0, 0}},
      {0x10, {0, 0, 0, 0}},
      {0x68, {3, 60, 32, 'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J'}},
      {0x6A, {3, 60, 32, 'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J'}},
      {0x98, std::vector<uint8_t>(17, 0)},
      {0xA2, {3, 60, 'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J', 0x12, 0}},
      {0xCA, {0, 0, 0, 0, 16, 0, 0, 0}},
      {0xCE, {15, 35, 50, 15, 35, 50, 35, 35, 2, 0, 70, 70, 0, 0}},
      {0xD2, {80, 40, 70, 80, 60, 0x7F, 40, 40, 40}},
      {0xD6, {0, 0, 1, 1, 0, 0, 0, 0, 0, 1, 0}},
      {0xDA, std::vector<uint8_t>(17, 0)},
      {0xDE, std::vector<uint8_t>(20, 0)},
      {0xE0, std::vector<uint8_t>(7, 0)},
      {0xE2, {0, 0, 0, 0, 0, 1}},
  };
  return all;
}

// Bytes with a yes or no in each bit, 01 first. The bits behind the last name mean nothing.
struct Bits
{
  uint8_t reply, byte;
  const char *names;
};
inline const Bits BITS[] = {
    {0x04, 0, "l1_switch_input l2_switch_input"},
    {0x04, 1,
     "bathroom_switch_input kitchen_hood_switch_input external_filter_input heat_recovery_input "
     "bathroom_switch_2_input"},
    {0x0E, 1, "preheating_state"},
    {0xCE, 9, "supply_fan_active"},
    {0xD6, 6, "p10_active p11_active p12_active p13_active p14_active p15_active p16_active p17_active"},
    {0xD6, 7, "p18_active p19_active"},
    {0xD6, 8, "p90_active p91_active p92_active p93_active p94_active p95_active p96_active p97_active"},
    {0xE2, 2, "preheating_active"},
};

// All other bytes. One that is in neither table means nothing.
struct Value
{
  uint8_t reply, byte, value;
  const char *changes;
};
inline const Value VALUES[] = {
    {0x0C, 0, 35, "intake_fan_speed=35"},
    {0x0C, 1, 36, "exhaust_fan_speed=36"},
    {0x0C, 2, 3, "intake_fan_speed_rpm=2441"},
    {0x0C, 3, 250, "intake_fan_speed_rpm=7500"},
    {0x0C, 4, 3, "exhaust_fan_speed_rpm=2441"},
    {0x0C, 5, 250, "exhaust_fan_speed_rpm=7500"},
    {0x0E, 0, 50, "bypass_valve=50 bypass_valve_open=on"},
    {0x0E, 0, 0xFF, "bypass_valve=nan bypass_valve_open=unknown"},
    {0x0E, 2, 12, "motor_current_bypass=12"},
    {0x0E, 3, 34, "motor_current_preheating=34"},
    {0x68, 0, 1, "bootloader_version=ABCDEFGHIJ v1.60 b32"},
    {0x68, 1, 1, "bootloader_version=ABCDEFGHIJ v3.01 b32"},
    {0x68, 2, 1, "bootloader_version=ABCDEFGHIJ v3.60 b1"},
    {0x68, 3, 'X', "bootloader_version=XBCDEFGHIJ v3.60 b32"},
    {0x68, 12, 'X', "bootloader_version=ABCDEFGHIX v3.60 b32"},
    {0x6A, 0, 1, "firmware_version=ABCDEFGHIJ v1.60 b32"},
    {0x6A, 1, 1, "firmware_version=ABCDEFGHIJ v3.01 b32"},
    {0x6A, 2, 1, "firmware_version=ABCDEFGHIJ v3.60 b1"},
    {0x6A, 3, 'X', "firmware_version=XBCDEFGHIJ v3.60 b32"},
    {0x6A, 12, 'X', "firmware_version=ABCDEFGHIX v3.60 b32"},
    {0x98, 0, 90, "enthalpy_temperature=25"},
    {0xA2, 0, 1, "connector_board_version=ABCDEFGHIJ v1.60"},
    {0xA2, 1, 1, "connector_board_version=ABCDEFGHIJ v3.01"},
    {0xA2, 2, 'X', "connector_board_version=XBCDEFGHIJ v3.60"},
    {0xA2, 11, 'X', "connector_board_version=ABCDEFGHIX v3.60"},
    {0xA2, 12, 0x34, "cc_ease_version=v3.04"},
    {0xCA, 0, 3, "bathroom_switch_on_delay=3 bathroom_switch_on_delay_minutes=3"},
    {0xCA, 1, 3, "bathroom_switch_off_delay=3 bathroom_switch_off_delay_minutes=3"},
    {0xCA, 2, 3, "l1_switch_off_delay=3 l1_switch_off_delay_minutes=3"},
    {0xCA, 3, 3, "boost_ventilation_minutes=3 boost_ventilation_time=3"},
    {0xCA, 4, 20, "filter_warning_interval=20 filter_warning_weeks=20"},
    {0xCA, 5, 3, "rf_high_time_short=3 rf_high_time_short_minutes=3"},
    {0xCA, 6, 3, "rf_high_time_long=3 rf_high_time_long_minutes=3"},
    {0xCA, 7, 3, "extractor_hood_switch_off_delay=3 extractor_hood_switch_off_delay_minutes=3"},
    {0xCE, 0, 20, "return_air_level_absent=20"},
    {0xCE, 1, 20, "return_air_level_low=20"},
    {0xCE, 2, 20, "return_air_level_medium=20"},
    {0xCE, 3, 20, "supply_air_level_absent=20"},
    {0xCE, 4, 20, "supply_air_level_low=20"},
    {0xCE, 5, 20, "supply_air_level_medium=20"},
    {0xCE, 6, 20, "return_air_level=20"},
    {0xCE, 7, 20, "supply_air_level=20"},
    {0xCE, 8, 0, "fan_mode=AUTO ventilation_level=-1"},
    {0xCE, 8, 1, "fan_mode=QUIET ventilation_level=0"},
    {0xCE, 8, 3, "fan_mode=MEDIUM ventilation_level=2"},
    {0xCE, 8, 4, "fan_mode=HIGH ventilation_level=3"},
    {0xCE, 8, 5, "ventilation_level=4"},
    {0xCE, 10, 20, "return_air_level_high=20"},
    {0xCE, 11, 20, "supply_air_level_high=20"},
    {0xD2, 0, 85, "comfort_temperature_number=22.5 target_temperature=22.5"},
    {0xD2, 1, 72, "heat_recovery_efficiency=nan outside_air_temperature=16 supply_air_efficiency=nan"},
    {0xD2, 2, 50, "supply_air_efficiency=25 supply_air_temperature=5"},
    {0xD2, 3, 120,
     "current_temperature=40 heat_recovery_efficiency=75 return_air_temperature=40 supply_air_efficiency=37.5"},
    {0xD2, 4, 50, "exhaust_air_temperature=5 heat_recovery_efficiency=75"},
    {0xD2, 5, 0x7E, "heat_recovery_efficiency=nan outside_air_temperature=nan supply_air_efficiency=nan"},
    {0xD2, 5, 0x7D, "supply_air_efficiency=nan supply_air_temperature=nan"},
    {0xD2, 5, 0x7B,
     "current_temperature=nan heat_recovery_efficiency=nan return_air_temperature=nan supply_air_efficiency=nan"},
    {0xD2, 5, 0x77, "exhaust_air_temperature=nan heat_recovery_efficiency=nan"},
    {0xD2, 5, 0x6F, "ewt_temperature=nan"},
    {0xD2, 5, 0x5F, "reheating_temperature=nan"},
    {0xD2, 5, 0x3F, "kitchen_hood_temperature=nan"},
    {0xD2, 5, 0xFF, ""},
    {0xD2, 6, 85, "ewt_temperature=22.5"},
    {0xD2, 7, 85, "reheating_temperature=22.5"},
    {0xD2, 8, 85, "kitchen_hood_temperature=22.5"},
    {0xD6, 0, 1, "preheating_installed=on preheating_present=on"},
    {0xD6, 1, 1, "bypass_installed=on bypass_present=on"},
    {0xD6, 2, 2, "type=Right type_select=Small"},
    {0xD6, 2, 3, "type=Unknown type_select=Third"},
    {0xD6, 3, 2, "size=Small size_select=Small"},
    {0xD6, 3, 3, "size=Unknown"},
    {0xD6, 4, 0x01, "fireplace_installed=on fireplace_present=on options_present=on"},
    {0xD6, 4, 0x02, "kitchen_hood_installed=on kitchen_hood_present=on options_present=on"},
    {0xD6, 4, 0x04, "options_present=on postheating_installed=on postheating_present=on"},
    {0xD6, 4, 0x38, "options_present=on"},
    {0xD6, 4, 0x40, "options_present=on postheating_pwm_mode=on postheating_pwm_mode_present=on"},
    {0xD6, 4, 0x80, "options_present=on postheating_speed_up=on"},
    {0xD6, 9, 0, "enthalpy_present=off enthalpy_select=Large enthalpy_temperature=nan"},
    {0xD6, 9, 2, "enthalpy_select=Third enthalpy_temperature=nan"},
    {0xD6, 10, 1, "ewt_present=on ewt_select=Small"},
    {0xD6, 10, 3, "ewt_present=on ewt_select=Fourth"},
    {0xDA, 0, 0x81, "error_status=A1, A8"},
    {0xDA, 1, 0x81, "error_status=E1, E8"},
    {0xDA, 2, 0x81, "last_error=A1, A8"},
    {0xDA, 3, 0x81, "last_error=E1, E8"},
    {0xDA, 4, 0x81, "second_last_error=A1, A8"},
    {0xDA, 5, 0x81, "second_last_error=E1, E8"},
    {0xDA, 6, 0x81, "third_last_error=A1, A8"},
    {0xDA, 7, 0x81, "third_last_error=E1, E8"},
    {0xDA, 8, 1, "filter_status=Full filter_status_full=on"},
    {0xDA, 8, 2, "filter_status=H2O"},
    {0xDA, 8, 3, "filter_status=Unknown"},
    {0xDA, 9, 0x81, "error_status=EA1, EA8"},
    {0xDA, 10, 0x81, "last_error=EA1, EA8"},
    {0xDA, 11, 0x81, "second_last_error=EA1, EA8"},
    {0xDA, 12, 0x81, "third_last_error=EA1, EA8"},
    {0xDA, 13, 0x81, "error_status=A9, A0"},
    {0xDA, 14, 0x81, "last_error=A9, A0"},
    {0xDA, 15, 0x81, "second_last_error=A9, A0"},
    {0xDA, 16, 0x81, "third_last_error=A9, A0"},
    {0xDE, 0, 1, "level0_hours=65536"},
    {0xDE, 1, 1, "level0_hours=256"},
    {0xDE, 2, 1, "level0_hours=1"},
    {0xDE, 3, 1, "level1_hours=65536"},
    {0xDE, 4, 1, "level1_hours=256"},
    {0xDE, 5, 1, "level1_hours=1"},
    {0xDE, 6, 1, "level2_hours=65536"},
    {0xDE, 7, 1, "level2_hours=256"},
    {0xDE, 8, 1, "level2_hours=1"},
    {0xDE, 9, 1, "frost_protection_hours=256"},
    {0xDE, 10, 1, "frost_protection_hours=1"},
    {0xDE, 11, 1, "preheating_hours=256"},
    {0xDE, 12, 1, "preheating_hours=1"},
    {0xDE, 13, 1, "bypass_open_hours=256"},
    {0xDE, 14, 1, "bypass_open_hours=1"},
    {0xDE, 15, 21, "filter_hours=5376 filter_weeks_remaining=0"},
    {0xDE, 16, 168, "filter_hours=168 filter_weeks_remaining=15"},
    {0xDE, 17, 1, "level3_hours=65536"},
    {0xDE, 18, 1, "level3_hours=256"},
    {0xDE, 19, 1, "level3_hours=1"},
    {0xE0, 2, 10, "bypass_factor=10"},
    {0xE0, 3, 10, "bypass_step=10"},
    {0xE0, 4, 10, "bypass_correction=10"},
    {0xE0, 6, 1, "summer_mode=on"},
    {0xE2, 0, 1, "preheating_valve=Open"},
    {0xE2, 0, 2, "preheating_valve=Unknown"},
    {0xE2, 1, 1, "frost_protection_active=on"},
    {0xE2, 3, 1, "frost_protection_minutes=256"},
    {0xE2, 4, 1, "frost_protection_minutes=1"},
    {0xE2, 5, 2, "frost_protection_level=HighProtection frost_protection_select=Small"},
    {0xE2, 5, 3, "frost_protection_level=NominalProtection frost_protection_select=Third"},
    {0xE2, 5, 4, "frost_protection_level=Economy frost_protection_select=Fourth"},
    {0xE2, 5, 0, "frost_protection_level=Unknown"},
};

inline void run_value_tests()
{
  ValueRig rig;
  std::map<std::string, std::pair<uint8_t, uint8_t>> sources; // reply and byte of each entity
  std::set<std::pair<uint8_t, uint8_t>> known;
  for (uint8_t reply : {0xD6, 0xE2}) // First what others depend on: enthalpy sensor, frost protection.
    rig.decode(reply, replies().at(reply));
  for (const auto &entry : replies())
    rig.decode(entry.first, entry.second);
  const auto before = rig.states();

  auto check = [&](uint8_t reply, uint8_t byte, uint8_t value, const std::string &expected)
  {
    known.insert({reply, byte});
    auto data = replies().at(reply);
    data[byte] = value;
    rig.decode(reply, data);
    std::string changes;
    for (const auto &entry : rig.states())
      if (entry.second != before.at(entry.first))
      {
        changes += (changes.empty() ? "" : " ") + entry.first + "=" + entry.second;
        sources[entry.first] = {reply, byte};
      }
    if (changes != expected)
      std::fprintf(stderr, "Reply %02X, byte %u = %02X changes \"%s\" instead of \"%s\"\n", reply, byte, value,
                   changes.c_str(), expected.c_str());
    CHECK(changes == expected);
    rig.decode(reply, replies().at(reply));
    rig.decode(0x98, replies().at(0x98)); // A status without an enthalpy sensor has cleared it.
    CHECK(rig.states() == before);
  };

  for (const Bits &row : BITS)
  {
    std::istringstream names(row.names);
    std::string name;
    unsigned bit = 1;
    for (; names >> name; bit <<= 1)
      check(row.reply, row.byte, bit, name + "=on");
    if (bit < 0x100)
      check(row.reply, row.byte, 0x100 - bit, "");
  }
  for (const Value &row : VALUES)
    check(row.reply, row.byte, row.value, row.changes);
  for (const auto &entry : replies())
    for (uint8_t byte = 0; byte < entry.second.size(); byte++)
      if (!known.count({entry.first, byte}) && !std::isalpha(entry.second[byte]))
        check(entry.first, byte, 0xFF, "");
  for (const auto &entry : before)
    CHECK(sources.count(entry.first)); // Not forgotten in the tables.
  // Calculated from the temperatures, but not while the bypass is open.
  sources["heat_recovery_efficiency"] = sources["supply_air_efficiency"] = sources.at("bypass_valve");

  // Each entity alone makes the component ask for its reply, what changes at any time in
  // every round.
  for (const auto &entry : sources)
  {
    const uint8_t reply = entry.second.first;
    ValueRig alone(entry.first);
    alone.decode(0xD6, replies().at(0xD6));
    alone.component.update_counter_ = -4; // The versions and the status, then two rounds.
    int asked = 0;
    for (int i = 0; i < 28; i++)
    {
      alone.component.expected_reply_ = 0;
      alone.component.update();
      asked += alone.sent() == expected_frame(reply - 1, {});
    }
    CHECK(asked >= (reply == 0xD6 ? 2 : 1));
  }

  // Without an answer no measurement stays as it was.
  rig.component.last_valid_response_ = esphome::millis() - 100000;
  rig.component.last_health_check_ = esphome::millis() - 2000;
  rig.component.check_communication_();
  for (const auto &name : rig.measurements)
    CHECK(rig.shown[name]() == "nan");
}

// The numbers of the other messages, also of those that only the frame log names.
inline void run_number_tests()
{
  const uint8_t numbers[][2] = {{CMD_SET_TEST_MODE, 0x01},
                                {RES_SET_TEST_MODE, 0x02},
                                {CMD_SET_OUTPUTS, 0x05},
                                {CMD_SET_ANALOG_OUTPUTS, 0x07},
                                {CMD_SET_FLAPS, 0x09},
                                {CMD_EXIT_TEST_MODE, 0x19},
                                {RES_EXIT_TEST_MODE, 0x1A},
                                {CMD_GET_DATA, 0x33},
                                {CMD_GET_CC_EASE_PARAMETERS, 0x35},
                                {CMD_CCEASE_BUTTON_STATUS, 0x37},
                                {CMD_GET_RF_COMMAND, 0x39},
                                {CMD_SET_DISPLAY, 0x3C},
                                {CMD_SEND_RF_COMMAND, 0x40},
                                {RES_COMBIFLOW, 0x4A},
                                {CMD_SET_BOOTLOADER_MODE, 0x65},
                                {RES_SET_BOOTLOADER_MODE, 0x66},
                                {CMD_WRITE_FLASH_BLOCK, 0x6F},
                                {RES_WRITE_FLASH_BLOCK, 0x70},
                                {CMD_READ_FLASH_BLOCK, 0x71},
                                {RES_READ_FLASH_BLOCK, 0x72},
                                {CMD_EXIT_BOOTLOADER_MODE, 0x73},
                                {RES_EXIT_BOOTLOADER_MODE, 0x74},
                                {CMD_SET_LEVEL, 0x99},
                                {CMD_SET_RS232_MODE, 0x9B},
                                {RES_SET_RS232_MODE, 0x9C},
                                {CMD_SET_ANALOG_VALUES, 0x9F},
                                {CMD_SET_TIME_DELAY, 0xCB},
                                {CMD_SET_VENTILATION_LEVEL, 0xCF},
                                {CMD_SET_COMFORT_TEMPERATURE, 0xD3},
                                {CMD_SET_STATUS, 0xD7},
                                {CMD_RESET_AND_SELF_TEST, 0xDB},
                                {CMD_SET_FROST_PROTECTION, 0xE3},
                                {CMD_SET_EWT_POSTHEATING, 0xED}};
  for (const auto &entry : numbers)
    CHECK(entry[0] == entry[1]);
}
