#pragma once

// New in ComfoAir Unleashed (GPL-3.0).
//
// Accessories a unit can have: analog inputs (0 to 10 V), radio input, ground
// heat exchanger (EWT), post-heating, enthalpy sensor and cooling unit. Also a few
// more values of the usual replies, such as the temperature sensors that are
// connected. Built only when one of the options is configured.
//
// Written from the protocol descriptions and the installer manuals, see
// doc/protocol.md. No unit with one of these accessories was at hand.

#include "esphome/components/binary_sensor/binary_sensor.h"
#include "esphome/components/number/number.h"
#include "esphome/components/select/select.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/components/switch/switch.h"
#include "esphome/components/text_sensor/text_sensor.h"
#include "esphome/core/defines.h"
#include "esphome/core/hal.h"
#include "esphome/core/log.h"
#include "registers.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

namespace esphome
{
namespace comfoair
{

// The names are the options in __init__.py. The order is that of the tables below.
enum class AccessorySensor : uint8_t
{
  ANALOG_INPUT_1_VOLTAGE,
  ANALOG_INPUT_2_VOLTAGE,
  ANALOG_INPUT_3_VOLTAGE,
  ANALOG_INPUT_4_VOLTAGE,
  ANALOG_INPUT_1,
  ANALOG_INPUT_2,
  ANALOG_INPUT_3,
  ANALOG_INPUT_4,
  ANALOG_INPUT_1_SUPPLY_DEMAND,
  ANALOG_INPUT_1_EXHAUST_DEMAND,
  ANALOG_INPUT_2_SUPPLY_DEMAND,
  ANALOG_INPUT_2_EXHAUST_DEMAND,
  ANALOG_INPUT_3_SUPPLY_DEMAND,
  ANALOG_INPUT_3_EXHAUST_DEMAND,
  ANALOG_INPUT_4_SUPPLY_DEMAND,
  ANALOG_INPUT_4_EXHAUST_DEMAND,
  ENTHALPY_HUMIDITY,
  ENTHALPY_COEFFICIENT,
  ENTHALPY_TIMER,
  POSTHEATING_POWER,
  POSTHEATING_POWER_I,
  COOLING_STATUS,
  COOLING_EVAPORATOR_TEMPERATURE,
  COOLING_CONDENSER_TEMPERATURE,
  COOLING_OUTLET_TEMPERATURE,
  COOLING_FAN_SPEED_UP,
  COUNT,
};

enum class AccessoryBinarySensor : uint8_t
{
  RF_MODULE_PRESENT,
  RF_LEARNING_MODE,
  OUTSIDE_AIR_SENSOR_PRESENT,
  SUPPLY_AIR_SENSOR_PRESENT,
  RETURN_AIR_SENSOR_PRESENT,
  EXHAUST_AIR_SENSOR_PRESENT,
  EWT_SENSOR_PRESENT,
  REHEATING_SENSOR_PRESENT,
  KITCHEN_HOOD_SENSOR_PRESENT,
  POSTHEATING_SPEED_UP_PRESENT,
  ERROR_ACTIVE, // read apart, from several bytes
  COUNT,
};

enum class AccessoryTextSensor : uint8_t
{
  PREHEATING_HISTORY,
  COOLING_FAULTS,
  COOLING_VERSION,
  CC_LUXE_VERSION,
  KEY_STATUS,
  RF_ADDRESS,
  RF_DEVICE_ID,
  COUNT,
};

// Settings. Minimum, maximum and setpoint of the inputs lie in this order in the
// unit's message.
enum class AccessoryNumber : uint8_t
{
  ANALOG_INPUT_1_MINIMUM,  // P813
  ANALOG_INPUT_1_MAXIMUM,  // P814
  ANALOG_INPUT_1_SETPOINT, // P812
  ANALOG_INPUT_2_MINIMUM,  // P823
  ANALOG_INPUT_2_MAXIMUM,  // P824
  ANALOG_INPUT_2_SETPOINT, // P822
  ANALOG_INPUT_3_MINIMUM,
  ANALOG_INPUT_3_MAXIMUM,
  ANALOG_INPUT_3_SETPOINT,
  ANALOG_INPUT_4_MINIMUM,
  ANALOG_INPUT_4_MAXIMUM,
  ANALOG_INPUT_4_SETPOINT,
  RF_INPUT_MINIMUM,               // P853
  RF_INPUT_MAXIMUM,               // P854
  RF_INPUT_SETPOINT,              // P852
  EWT_LOW_TEMPERATURE,            // P62
  EWT_HIGH_TEMPERATURE,           // P63
  EWT_SPEED_UP,                   // P61
  KITCHEN_HOOD_SPEED_UP,          // P29
  POSTHEATING_TARGET_TEMPERATURE, // P64
  COUNT,
};

enum class AccessorySwitch : uint8_t
{
  ANALOG_INPUT_1_ENABLED, // P810
  ANALOG_INPUT_2_ENABLED, // P820
  ANALOG_INPUT_3_ENABLED,
  ANALOG_INPUT_4_ENABLED,
  RF_INPUT_ENABLED, // P850
  COUNT,
};

enum class AccessorySelect : uint8_t
{
  ANALOG_INPUT_1_MODE, // P811
  ANALOG_INPUT_2_MODE, // P821
  ANALOG_INPUT_3_MODE,
  ANALOG_INPUT_4_MODE,
  RF_INPUT_MODE,            // P851
  ANALOG_INPUT_1_DIRECTION, // P815
  ANALOG_INPUT_2_DIRECTION, // P825
  ANALOG_INPUT_3_DIRECTION,
  ANALOG_INPUT_4_DIRECTION,
  RF_INPUT_DIRECTION, // P855
  PRIORITY_SELECT,    // P58
  COUNT,
};

// Settings the unit takes only as a whole, in the layout of the write command.
struct AccessorySettings
{
  uint8_t command{0};
  uint8_t length{0}; // 0 = nothing to write
  uint8_t data[CMD_SET_ANALOG_VALUES_LENGTH]{};
};

#ifdef USE_COMFOAIR_ACCESSORIES

class Accessories
{
public:
  void set(AccessorySensor id, sensor::Sensor *entity) { this->sensors_[at_(id)] = entity; }
  void set(AccessoryBinarySensor id, binary_sensor::BinarySensor *entity) { this->binary_sensors_[at_(id)] = entity; }
  void set(AccessoryTextSensor id, text_sensor::TextSensor *entity) { this->text_sensors_[at_(id)] = entity; }
  void set(AccessoryNumber id, number::Number *entity) { this->numbers_[at_(id)] = entity; }
  void set(AccessorySwitch id, switch_::Switch *entity) { this->switches_[at_(id)] = entity; }
  void set(AccessorySelect id, select::Select *entity) { this->selects_[at_(id)] = entity; }

  // --- Reading ---

  // Does a configured entity need the reply to this request?
  bool needs(uint8_t request) const
  {
    const uint8_t reply = request + 1;
    for (uint8_t i = 0; i < at_(AccessorySensor::COUNT); i++)
      if (this->sensors_[i] != nullptr && VALUES[i].reply == reply)
        return true;
    for (uint8_t i = 0; i < at_(AccessoryBinarySensor::COUNT); i++)
      if (this->binary_sensors_[i] != nullptr && BITS[i].reply == reply)
        return true;
    switch (reply)
    {
    case RES_GET_RF_STATUS:
      return this->text_(AccessoryTextSensor::RF_ADDRESS) != nullptr ||
             this->text_(AccessoryTextSensor::RF_DEVICE_ID) != nullptr;
    case RES_GET_BUTTON_STATUS:
      return this->text_(AccessoryTextSensor::KEY_STATUS) != nullptr;
    case RES_GET_CONNECTOR_BOARD_VERSION:
      return this->text_(AccessoryTextSensor::CC_LUXE_VERSION) != nullptr;
    case RES_GET_LAST_8_TIMES_PREHEATING:
      return this->text_(AccessoryTextSensor::PREHEATING_HISTORY) != nullptr;
    case RES_GET_COOLING_STATUS:
      return this->text_(AccessoryTextSensor::COOLING_FAULTS) != nullptr ||
             this->text_(AccessoryTextSensor::COOLING_VERSION) != nullptr;
    case RES_GET_ANALOG_VALUES:
      return any_(this->switches_) || any_(this->selects_) || this->any_number_(0, FIRST_EWT);
    case RES_EWT_POST_HEATING:
      return this->any_number_(FIRST_EWT, at_(AccessoryNumber::COUNT));
    default:
      return false;
    }
  }

  // The needed requests one by one, then 0. The component itself sends the others:
  // the one for the enthalpy sensor and the inputs in % (0x97), and those of the
  // versions, temperatures, status and faults.
  uint8_t request(uint8_t position) const
  {
    static const uint8_t requests[] = {CMD_GET_ANALOG_VALUES,  CMD_GET_ANALOG_INPUTS, CMD_EWT_POST_HEATING,
                                       CMD_GET_COOLING_STATUS, CMD_GET_RF_STATUS,     CMD_GET_LAST_8_TIMES_PREHEATING,
                                       CMD_GET_BUTTON_STATUS};
    for (const uint8_t request : requests)
      if (this->needs(request) && position-- == 0)
        return request;
    return 0;
  }

  // Shortest valid length of the replies decoded here, 0 for all others.
  static uint8_t reply_length(uint8_t reply)
  {
    switch (reply)
    {
    case RES_GET_BUTTON_STATUS:
      return 1;
    case RES_GET_ANALOG_INPUTS:
      return 4;
    case RES_GET_ANALOG_VALUES:
      return CMD_SET_ANALOG_VALUES_LENGTH;
    case RES_EWT_POST_HEATING:
    case RES_GET_RF_STATUS:
      return 7;
    case RES_GET_COOLING_STATUS:
    case RES_GET_LAST_8_TIMES_PREHEATING:
      return 8;
    default:
      return 0;
    }
  }

  // write_waits: a write of the settings in this reply is still in the queue.
  void decode(uint8_t reply, const uint8_t *data, uint8_t length, bool write_waits)
  {
    // Units without a cooling unit answer with zeros only.
    bool known = false;
    for (uint8_t i = 0; i < length; i++)
      known |= data[i] != 0;
    known |= reply != RES_GET_COOLING_STATUS;
    for (uint8_t i = 0; i < at_(AccessorySensor::COUNT); i++)
    {
      const Value &value = VALUES[i];
      if (this->sensors_[i] == nullptr || value.reply != reply)
        continue;
      const bool valid = known && value.byte < length && (!is_enthalpy_(i) || this->enthalpy_sensor_);
      this->sensors_[i]->publish_state(valid ? data[value.byte] * value.scale + value.offset : NAN);
    }
    for (uint8_t i = 0; i < at_(AccessoryBinarySensor::COUNT); i++)
    {
      const Bit &bit = BITS[i];
      if (this->binary_sensors_[i] != nullptr && bit.reply == reply && bit.mask != 0 && bit.byte < length)
        this->binary_sensors_[i]->publish_state((data[bit.byte] & bit.mask) != 0);
    }
    switch (reply)
    {
    case RES_GET_RF_STATUS:
      this->publish_rf_texts_(data);
      break;
    case RES_GET_BUTTON_STATUS:
      if (auto *entity = this->text_(AccessoryTextSensor::KEY_STATUS))
        entity->publish_state(data[0] == 0 ? "None" : (data[0] == 0xFF ? "Error" : "Key " + std::to_string(data[0])));
      break;
    case RES_GET_CONNECTOR_BOARD_VERSION:
      if (auto *entity = this->text_(AccessoryTextSensor::CC_LUXE_VERSION))
        if (length >= 14 && data[13] != 0)
        {
          char text[12];
          snprintf(text, sizeof(text), "v%u.%02u", data[13] >> 4, data[13] & 0x0F);
          entity->publish_state(text);
        }
      break;
    case RES_GET_FAULTS:
      // A, E and in longer replies EA and high A of the faults now.
      if (auto *entity = this->binary_sensors_[at_(AccessoryBinarySensor::ERROR_ACTIVE)])
        entity->publish_state(data[0] != 0 || data[1] != 0 || (length >= 10 && data[9] != 0) ||
                              (length >= 14 && data[13] != 0));
      break;
    case RES_GET_LAST_8_TIMES_PREHEATING:
      this->publish_preheating_history_(data);
      break;
    case RES_GET_COOLING_STATUS:
      this->publish_cooling_texts_(data, known);
      break;
    case RES_GET_ANALOG_VALUES:
      this->take_settings_(this->analog_, data, write_waits);
      break;
    case RES_EWT_POST_HEATING:
    {
      // The write command leaves out the two values of the post-heating power.
      const uint8_t settings[CMD_SET_EWT_POSTHEATING_LENGTH] = {data[0], data[1], data[2], data[3], data[6]};
      this->take_settings_(this->ewt_, settings, write_waits);
      break;
    }
    default:
      break;
    }
  }

  // The enthalpy values mean something only with a sensor (status byte 9 = 1).
  void set_enthalpy_sensor(bool present) { this->enthalpy_sensor_ = present; }

  // The unit does not answer any more.
  void forget()
  {
    this->analog_.valid = this->ewt_.valid = false;
    for (auto *entity : this->sensors_)
      if (entity != nullptr)
        entity->publish_state(NAN);
  }

  // --- Writing ---

  // The settings with one of them changed. Length 0: not possible.
  AccessorySettings change(AccessoryNumber id, float value) const
  {
    const uint8_t index = at_(id);
    const bool ewt = index >= FIRST_EWT;
    const uint8_t byte = ewt ? index - FIRST_EWT : FIRST_INPUT_BYTE + index;
    const uint8_t low = number_minimum_(index), high = number_maximum_(index);
    if (!std::isfinite(value) || std::floor(value) != value || value < low || value > high)
    {
      ESP_LOGW(LOG_TAG, "%.1f rejected, the setting takes whole numbers from %u to %u", value, low, high);
      return {};
    }
    AccessorySettings changed = this->copy_(ewt ? this->ewt_ : this->analog_);
    if (changed.length == 0)
      return changed;
    changed.data[byte] = static_cast<uint8_t>(value);
    // Each lower limit is followed by its upper limit.
    const bool limit = ewt ? byte < 2 : index % 3 < 2;
    const uint8_t lower = ewt ? 0 : FIRST_INPUT_BYTE + index / 3 * 3;
    if (limit && changed.data[lower] > changed.data[lower + 1])
    {
      ESP_LOGW(LOG_TAG, "%.0f rejected, the lower limit would be above the upper one (%u and %u)", value,
               changed.data[lower], changed.data[lower + 1]);
      return {};
    }
    return changed;
  }

  AccessorySettings change(AccessorySwitch id, bool state) const
  {
    AccessorySettings changed = this->copy_(this->analog_);
    set_bit_(changed.data[0], at_(id), state);
    return changed;
  }

  AccessorySettings change(AccessorySelect id, size_t option) const
  {
    AccessorySettings changed = this->copy_(this->analog_);
    const uint8_t index = at_(id);
    if (option > 1)
      return {};
    if (id == AccessorySelect::PRIORITY_SELECT)
      changed.data[PRIORITY_BYTE] = static_cast<uint8_t>(option);
    else
      set_bit_(changed.data[1 + index / INPUTS], index % INPUTS, option == 1);
    return changed;
  }

  // These settings go to the unit. They count from now on.
  void accept(const AccessorySettings &settings)
  {
    Block &block = settings.command == CMD_SET_ANALOG_VALUES ? this->analog_ : this->ewt_;
    memcpy(block.data, settings.data, settings.length);
    this->publish_settings();
  }

  // A command has gone to the unit. Look later whether it was taken.
  void sent(uint8_t command)
  {
    for (Block *block : {&this->analog_, &this->ewt_})
    {
      if (block->command != command)
        continue;
      block->written_at = millis();
      block->unconfirmed = block->ask = true;
    }
  }

  // A request that shows whether a write was taken, 0 if there is none to send now.
  uint8_t confirmation() const
  {
    for (const Block *block : {&this->analog_, &this->ewt_})
      if (block->ask && (!block->unconfirmed || !too_early_(*block)))
        return block->request;
    return 0;
  }
  void confirmation_sent(uint8_t request)
  {
    (request == this->analog_.request ? this->analog_ : this->ewt_).ask = false;
  }

  // The unit has other settings now, for example after a reset.
  void read_settings_again()
  {
    this->analog_.ask = this->needs(this->analog_.request);
    this->ewt_.ask = this->needs(this->ewt_.request);
  }

  // Show the settings as they are, also after a change that was not possible.
  void publish_settings()
  {
    for (uint8_t i = 0; i < at_(AccessoryNumber::COUNT); i++)
    {
      const Block &block = i < FIRST_EWT ? this->analog_ : this->ewt_;
      if (this->numbers_[i] != nullptr && block.valid)
        this->numbers_[i]->publish_state(block.data[i < FIRST_EWT ? FIRST_INPUT_BYTE + i : i - FIRST_EWT]);
    }
    if (!this->analog_.valid)
      return;
    const uint8_t *data = this->analog_.data;
    for (uint8_t i = 0; i < at_(AccessorySwitch::COUNT); i++)
      if (this->switches_[i] != nullptr)
        this->switches_[i]->publish_state((data[0] >> i & 1) != 0);
    for (uint8_t i = 0; i < at_(AccessorySelect::PRIORITY_SELECT); i++)
      if (this->selects_[i] != nullptr)
        this->selects_[i]->publish_state(static_cast<size_t>(data[1 + i / INPUTS] >> i % INPUTS & 1));
    auto *priority = this->selects_[at_(AccessorySelect::PRIORITY_SELECT)];
    if (priority != nullptr && data[PRIORITY_BYTE] <= 1)
      priority->publish_state(static_cast<size_t>(data[PRIORITY_BYTE]));
  }

private:
  static constexpr const char *LOG_TAG = "comfoair";
  static const uint8_t INPUTS = 5; // four analog inputs and the radio input
  static const uint8_t FIRST_EWT = static_cast<uint8_t>(AccessoryNumber::EWT_LOW_TEMPERATURE);
  static const uint8_t FIRST_INPUT_BYTE = 3; // behind the three bytes with one bit per input
  static const uint8_t PRIORITY_BYTE = 18;
  // A reply shortly after a write can still show the old settings.
  static const uint32_t CONFIRM_MS = 1500;

  // Where the unit reports a value: value = byte * scale + offset.
  struct Value
  {
    uint8_t reply;
    uint8_t byte;
    float scale;
    float offset;
  };
  static constexpr float VOLT = 10.0f / 255.0f;
  static constexpr Value VALUES[static_cast<uint8_t>(AccessorySensor::COUNT)] = {
      {RES_GET_ANALOG_INPUTS, 0, VOLT, 0},       // ANALOG_INPUT_1_VOLTAGE
      {RES_GET_ANALOG_INPUTS, 1, VOLT, 0},       // ANALOG_INPUT_2_VOLTAGE
      {RES_GET_ANALOG_INPUTS, 2, VOLT, 0},       // ANALOG_INPUT_3_VOLTAGE
      {RES_GET_ANALOG_INPUTS, 3, VOLT, 0},       // ANALOG_INPUT_4_VOLTAGE
      {RES_GET_SENSOR_DATA, 2, 1, 0},            // ANALOG_INPUT_1
      {RES_GET_SENSOR_DATA, 3, 1, 0},            // ANALOG_INPUT_2
      {RES_GET_SENSOR_DATA, 11, 1, 0},           // ANALOG_INPUT_3
      {RES_GET_SENSOR_DATA, 12, 1, 0},           // ANALOG_INPUT_4
      {RES_GET_SENSOR_DATA, 7, 1, 0},            // ANALOG_INPUT_1_SUPPLY_DEMAND
      {RES_GET_SENSOR_DATA, 8, 1, 0},            // ANALOG_INPUT_1_EXHAUST_DEMAND
      {RES_GET_SENSOR_DATA, 9, 1, 0},            // ANALOG_INPUT_2_SUPPLY_DEMAND
      {RES_GET_SENSOR_DATA, 10, 1, 0},           // ANALOG_INPUT_2_EXHAUST_DEMAND
      {RES_GET_SENSOR_DATA, 13, 1, 0},           // ANALOG_INPUT_3_SUPPLY_DEMAND
      {RES_GET_SENSOR_DATA, 14, 1, 0},           // ANALOG_INPUT_3_EXHAUST_DEMAND
      {RES_GET_SENSOR_DATA, 15, 1, 0},           // ANALOG_INPUT_4_SUPPLY_DEMAND
      {RES_GET_SENSOR_DATA, 16, 1, 0},           // ANALOG_INPUT_4_EXHAUST_DEMAND
      {RES_GET_SENSOR_DATA, 1, 1, 0},            // ENTHALPY_HUMIDITY
      {RES_GET_SENSOR_DATA, 4, 1, 0},            // ENTHALPY_COEFFICIENT
      {RES_GET_SENSOR_DATA, 5, 12, 0},           // ENTHALPY_TIMER
      {RES_EWT_POST_HEATING, 4, 1, 0},           // POSTHEATING_POWER
      {RES_EWT_POST_HEATING, 5, 1, 0},           // POSTHEATING_POWER_I
      {RES_GET_COOLING_STATUS, 0, 1, 0},         // COOLING_STATUS
      {RES_GET_COOLING_STATUS, 1, 0.5f, -20.0f}, // COOLING_EVAPORATOR_TEMPERATURE
      {RES_GET_COOLING_STATUS, 2, 0.5f, -20.0f}, // COOLING_CONDENSER_TEMPERATURE
      {RES_GET_COOLING_STATUS, 3, 0.5f, -20.0f}, // COOLING_OUTLET_TEMPERATURE
      {RES_GET_COOLING_STATUS, 4, 1, 0},         // COOLING_FAN_SPEED_UP
  };

  // Where the unit reports a yes or no: value = byte & mask.
  struct Bit
  {
    uint8_t reply;
    uint8_t byte;
    uint8_t mask; // 0 = read apart
  };
  static constexpr Bit BITS[static_cast<uint8_t>(AccessoryBinarySensor::COUNT)] = {
      {RES_GET_RF_STATUS, 5, 0xFF},    // RF_MODULE_PRESENT
      {RES_GET_RF_STATUS, 6, 0xFF},    // RF_LEARNING_MODE
      {RES_GET_TEMPERATURES, 5, 0x01}, // OUTSIDE_AIR_SENSOR_PRESENT, T1
      {RES_GET_TEMPERATURES, 5, 0x02}, // SUPPLY_AIR_SENSOR_PRESENT, T2
      {RES_GET_TEMPERATURES, 5, 0x04}, // RETURN_AIR_SENSOR_PRESENT, T3
      {RES_GET_TEMPERATURES, 5, 0x08}, // EXHAUST_AIR_SENSOR_PRESENT, T4
      {RES_GET_TEMPERATURES, 5, 0x10}, // EWT_SENSOR_PRESENT
      {RES_GET_TEMPERATURES, 5, 0x20}, // REHEATING_SENSOR_PRESENT
      {RES_GET_TEMPERATURES, 5, 0x40}, // KITCHEN_HOOD_SENSOR_PRESENT
      {RES_GET_STATUS, 4, 0x80},       // POSTHEATING_SPEED_UP_PRESENT
      {RES_GET_FAULTS, 0, 0},          // ERROR_ACTIVE
  };

  struct Block
  {
    uint8_t request;
    uint8_t command;
    uint8_t length;
    uint8_t data[CMD_SET_ANALOG_VALUES_LENGTH]{};
    bool valid{false};       // data comes from the unit, or was sent to it since
    bool unconfirmed{false}; // sent and not seen in a reply yet
    bool ask{false};         // a request for a reply is due
    uint32_t written_at{0};
  };

  template <typename ID> static constexpr uint8_t at_(ID id) { return static_cast<uint8_t>(id); }

  template <typename Entity, size_t N> static bool any_(Entity *const (&entities)[N])
  {
    for (const auto *entity : entities)
      if (entity != nullptr)
        return true;
    return false;
  }

  bool any_number_(uint8_t from, uint8_t to) const
  {
    for (uint8_t i = from; i < to; i++)
      if (this->numbers_[i] != nullptr)
        return true;
    return false;
  }

  text_sensor::TextSensor *text_(AccessoryTextSensor id) const { return this->text_sensors_[at_(id)]; }

  static bool is_enthalpy_(uint8_t index)
  {
    return index >= at_(AccessorySensor::ENTHALPY_HUMIDITY) && index <= at_(AccessorySensor::ENTHALPY_TIMER);
  }

  // Limits of the installer menu, the same as in __init__.py. Those of the EWT, the
  // post-heating and the kitchen hood are of the ComfoAir 350. For the hood Zehnder
  // names 1 as the lowest value, 0 is allowed here as well.
  static uint8_t number_minimum_(uint8_t index)
  {
    static const uint8_t ewt[] = {0, 10, 0, 0, 5};
    return index < FIRST_EWT ? 0 : ewt[index - FIRST_EWT];
  }
  static uint8_t number_maximum_(uint8_t index)
  {
    static const uint8_t input[] = {99, 100, 100};
    static const uint8_t ewt[] = {15, 25, 99, 99, 40};
    return index < FIRST_EWT ? input[index % 3] : ewt[index - FIRST_EWT];
  }

  static void set_bit_(uint8_t &byte, uint8_t bit, bool state)
  {
    byte = state ? byte | 1u << bit : byte & ~(1u << bit);
  }

  static bool too_early_(const Block &block) { return millis() - block.written_at < CONFIRM_MS; }

  AccessorySettings copy_(const Block &block) const
  {
    AccessorySettings settings;
    if (!block.valid)
    {
      ESP_LOGW(LOG_TAG, "The setting cannot be changed before the unit has reported it");
      return settings;
    }
    settings.command = block.command;
    settings.length = block.length;
    memcpy(settings.data, block.data, block.length);
    return settings;
  }

  void take_settings_(Block &block, const uint8_t *data, bool write_waits)
  {
    if (write_waits || (block.unconfirmed && too_early_(block)))
      return;
    if (block.unconfirmed && memcmp(block.data, data, block.length) != 0)
      ESP_LOGW(LOG_TAG, "The unit reports other settings than command 0x%02X has sent", block.command);
    block.unconfirmed = false;
    memcpy(block.data, data, block.length);
    block.valid = true;
    this->publish_settings();
  }

  void publish_preheating_history_(const uint8_t *data)
  {
    auto *entity = this->text_(AccessoryTextSensor::PREHEATING_HISTORY);
    if (entity == nullptr)
      return;
    std::string text;
    for (uint8_t i = 0; i < 8; i++)
      text += (i == 0 ? "" : ", ") + std::to_string(data[i]);
    entity->publish_state(text);
  }

  // In the byte order of a ComfoAir 160. A German description names the other one.
  void publish_rf_texts_(const uint8_t *data)
  {
    char text[12];
    if (auto *entity = this->text_(AccessoryTextSensor::RF_ADDRESS))
    {
      snprintf(text, sizeof(text), "%02X%02X%02X%02X", data[0], data[1], data[2], data[3]);
      entity->publish_state(text);
    }
    if (auto *entity = this->text_(AccessoryTextSensor::RF_DEVICE_ID))
    {
      snprintf(text, sizeof(text), "%02X", data[4]);
      entity->publish_state(text);
    }
  }

  void publish_cooling_texts_(const uint8_t *data, bool installed)
  {
    static const char *const NOT_INSTALLED = "Not installed";
    if (auto *entity = this->text_(AccessoryTextSensor::COOLING_FAULTS))
    {
      static const char *const names[] = {"Condenser sensor", "Evaporator sensor", "Outlet sensor",
                                          "Evaporator and condenser difference", "No communication"};
      std::string text;
      for (uint8_t i = 0; i < 5; i++)
        if (data[5] >> i & 1)
          text += (text.empty() ? "" : ", ") + std::string(names[i]);
      entity->publish_state(!installed ? NOT_INSTALLED : (text.empty() ? "None" : text));
    }
    if (auto *entity = this->text_(AccessoryTextSensor::COOLING_VERSION))
    {
      char text[12];
      snprintf(text, sizeof(text), "v%u.%02u", data[6], data[7]);
      entity->publish_state(installed ? text : NOT_INSTALLED);
    }
  }

  sensor::Sensor *sensors_[static_cast<uint8_t>(AccessorySensor::COUNT)]{};
  binary_sensor::BinarySensor *binary_sensors_[static_cast<uint8_t>(AccessoryBinarySensor::COUNT)]{};
  text_sensor::TextSensor *text_sensors_[static_cast<uint8_t>(AccessoryTextSensor::COUNT)]{};
  number::Number *numbers_[static_cast<uint8_t>(AccessoryNumber::COUNT)]{};
  switch_::Switch *switches_[static_cast<uint8_t>(AccessorySwitch::COUNT)]{};
  select::Select *selects_[static_cast<uint8_t>(AccessorySelect::COUNT)]{};
  Block analog_{CMD_GET_ANALOG_VALUES, CMD_SET_ANALOG_VALUES, CMD_SET_ANALOG_VALUES_LENGTH};
  Block ewt_{CMD_EWT_POST_HEATING, CMD_SET_EWT_POSTHEATING, CMD_SET_EWT_POSTHEATING_LENGTH};
  bool enthalpy_sensor_{false};
};

#else

// Without its options the accessories take no memory and send nothing.
class Accessories
{
public:
  bool needs(uint8_t) const { return false; }
  uint8_t request(uint8_t) const { return 0; }
  static uint8_t reply_length(uint8_t) { return 0; }
  void decode(uint8_t, const uint8_t *, uint8_t, bool) {}
  void set_enthalpy_sensor(bool) {}
  void forget() {}
  template <typename ID, typename Value> AccessorySettings change(ID, Value) const { return {}; }
  void accept(const AccessorySettings &) {}
  void sent(uint8_t) {}
  uint8_t confirmation() const { return 0; }
  void confirmation_sent(uint8_t) {}
  void read_settings_again() {}
  void publish_settings() {}
};

#endif

} // namespace comfoair
} // namespace esphome
