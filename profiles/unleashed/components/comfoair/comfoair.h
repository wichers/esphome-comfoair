#pragma once

// Part of ComfoAir Unleashed (GPL-3.0). Based on esphome-comfoair by wichers and
// contributors, https://github.com/wichers/esphome-comfoair, and modified since
// December 2026.

#include "accessories.h"
#include "esphome.h"
#include "esphome/components/button/button.h"
#include "esphome/components/climate/climate.h"
#include "esphome/components/climate/climate_mode.h"
#include "esphome/components/climate/climate_traits.h"
#include "esphome/components/number/number.h"
#include "esphome/components/select/select.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/components/switch/switch.h"
#ifdef USE_TEXT
#include "esphome/components/text/text.h"
#endif
#include "esphome/components/text_sensor/text_sensor.h"
#include "esphome/components/uart/uart.h"
#include "esphome/core/component.h"
#include "recorder.h"
#include "registers.h"

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

namespace esphome
{
namespace comfoair
{

// Results of checkRx_, for the unit and for the panel
typedef enum
{
  RX_STATUS_DEFAULT,                   // default (should not happen. coding error?)
  RX_STATUS_RECEIVED_ACK,              // ACK received
  RX_STATUS_RECEIVED_MESSAGE,          // message received
  RX_STATUS_RECEIVED_INVALID_MESSAGE,  // invalid message received (rx error)
  RX_STATUS_RECEIVED_START_OF_MESSAGE, // found rx-Start and adjusted buffer accordingly (just 4 info. no error.)
  RX_STATUS_WRAPPED_BUFFER_INDEX       // wrapped buffer index (just 4 info. no error.)
} rx_status;

static const uint8_t COMFOAIR_MIN_SUPPORTED_TEMP = 12;
static const uint8_t COMFOAIR_MAX_SUPPORTED_TEMP = 29;
static const float COMFOAIR_SUPPORTED_TEMP_STEP = 0.5f;
static const uint8_t MAX_MESSAGE_SIZE = 70U;
// Reserve enough room for start/stop markers, command, length, and a
// worst-case escaped checksum in addition to a fully escaped payload.
static const uint8_t MAX_PROTOCOL_DATA_SIZE = (MAX_MESSAGE_SIZE - 9U) / 2U;

static const char *TAG = "comfoair";
static constexpr char COMFOAIR_COMPONENT_VERSION[] = "1.0.0";

// Settings behind ComfoAirSettingNumber. 0..7 are the bytes of the time delay
// reply (0xCA) and write (0xCB), in that order.
enum ComfoAirNumberSetting : uint8_t
{
  SETTING_BATHROOM_SWITCH_ON_DELAY = 0,        // P21
  SETTING_BATHROOM_SWITCH_OFF_DELAY = 1,       // P22
  SETTING_L1_SWITCH_OFF_DELAY = 2,             // P23
  SETTING_BOOST_VENTILATION_TIME = 3,          // P27
  SETTING_FILTER_WARNING_INTERVAL = 4,         // P24
  SETTING_RF_HIGH_TIME_SHORT = 5,              // P25
  SETTING_RF_HIGH_TIME_LONG = 6,               // P26
  SETTING_EXTRACTOR_HOOD_SWITCH_OFF_DELAY = 7, // P20
  SETTING_TIME_DELAY_COUNT = 8,
  SETTING_COMFORT_TEMPERATURE = 8, // P41
  SETTING_COUNT = 9,
  SETTING_FAN_LEVEL = 16, // and up: four levels of the exhaust fan, then of the supply fan
  SETTING_ACCESSORY = 32, // and up: AccessoryNumber
};

// Limits of the time delay bytes, from the installer manuals.
static const uint8_t TIME_DELAY_MIN[SETTING_TIME_DELAY_COUNT] = {0, 0, 0, 0, 10, 1, 1, 0};
static const uint8_t TIME_DELAY_MAX[SETTING_TIME_DELAY_COUNT] = {15, 120, 120, 120, 26, 20, 120, 180};

// Selects behind ComfoAirSettingSelect.
enum ComfoAirSelectSetting : uint8_t
{
  SELECT_UNIT_TYPE = 0,        // status byte 2: 1 = left, 2 = right
  SELECT_ENTHALPY = 1,         // status byte 6: 0 = absent, 1 = present, 2 = without sensor (P59)
  SELECT_EWT = 2,              // status byte 7: 0 = absent, 1 = regulated, 2 or 3 = unregulated (P60)
  SELECT_FRAME_LOG = 3,        // FrameLogMode of the recorder, not a setting of the unit
  SELECT_BALANCE = 4,          // fans that run, reached by presses of the mode key
  SELECT_FROST_PROTECTION = 5, // 0xE2 byte 5, written with 0xE3 (P52 + 1)
  SELECT_RS232_MODE = 6,       // who may use the serial line (0x9B)
  SELECT_SETTING_COUNT = 7,
  SELECT_ACCESSORY = 32, // and up: AccessorySelect
};

// Installed options behind ComfoAirOptionSwitch (status bytes of 0xD6 / 0xD7).
enum ComfoAirOptionSetting : uint8_t
{
  OPTION_PREHEATING = 0,           // byte 0 (P51)
  OPTION_BYPASS = 1,               // byte 1
  OPTION_FIREPLACE = 2,            // byte 4 bit 0x01 (P50)
  OPTION_KITCHEN_HOOD = 3,         // byte 4 bit 0x02
  OPTION_POSTHEATING = 4,          // byte 4 bit 0x04
  OPTION_POSTHEATING_PWM = 5,      // byte 4 bit 0x40
  OPTION_POSTHEATING_SPEED_UP = 6, // byte 4 bit 0x80, more air while it heats
  OPTION_SETTING_COUNT = 7,
  // Not installed options:
  OPTION_BOOST = 7, // reached by the fan key
  OPTION_INIT = 8,  // commissioning, reached by the fan key and the mode key together
  OPTION_COUNT = 9,
  OPTION_ACCESSORY = 32, // and up: AccessorySwitch
};

// Place of the installed options in the status payload. Mask 0xFF: the byte is 0 or 1.
static const uint8_t OPTION_BYTES[OPTION_SETTING_COUNT] = {0, 1, 4, 4, 4, 4, 4};
static const uint8_t OPTION_MASKS[OPTION_SETTING_COUNT] = {0xFF, 0xFF, 0x01, 0x02, 0x04, 0x40, 0x80};

// Keys of a CC-Ease, as the bytes of command 0x37.
enum ComfoAirKey : uint8_t
{
  KEY_FAN = 0,
  KEY_MODE = 1,
  KEY_CLOCK = 2,
  KEY_TEMPERATURE = 3,
  KEY_PLUS = 4,
  KEY_MINUS = 5,
  KEY_COUNT = 6,
};

// Fans that run, as shown in the last byte of the display.
static const uint8_t FANS_SUPPLY = 0x40;
static const uint8_t FANS_EXHAUST = 0x80;
static const uint8_t FANS_BOTH = FANS_SUPPLY | FANS_EXHAUST;
// In the order of the options of balance_select and of the presets.
static const uint8_t FAN_CHOICES[] = {FANS_BOTH, FANS_SUPPLY, FANS_EXHAUST};

// Actions behind ComfoAirActionButton. 0..3 are the bytes of command 0xDB.
enum ComfoAirAction : uint8_t
{
  ACTION_RESET_ERRORS = 0,
  ACTION_RESET_SETTINGS = 1,
  ACTION_SELF_TEST = 2,
  ACTION_RESET_FILTER = 3,
  ACTION_READ_ALL_DATA = 16,
  ACTION_FRAME_CATALOGUE = 17,
  ACTION_SYNC_FAN_LEVELS = 18,
};

// Fan level limits per level (absent, low, medium, high), from the installer
// manual (P30..P37). Absent also accepts 0, which stops that fan.
static const uint8_t FAN_LEVEL_MIN[4] = {15, 16, 17, 18};
static const uint8_t FAN_LEVEL_MAX[4] = {97, 98, 99, 100};

// Fan mode for each level the unit reports: Auto, Absent, Low, Medium, High. The fans keep
// running at the absent percentages, so Absent is Quiet, not Off.
static const climate::ClimateFanMode LEVEL_FAN_MODES[] = {climate::CLIMATE_FAN_AUTO, climate::CLIMATE_FAN_QUIET,
                                                          climate::CLIMATE_FAN_LOW, climate::CLIMATE_FAN_MEDIUM,
                                                          climate::CLIMATE_FAN_HIGH};

class ComfoAirComponent;

// Base of the controls: the component that does the work, and the number of what this one changes.
class ComfoAirControl
{
public:
  void attach(ComfoAirComponent *parent, uint8_t id)
  {
    this->parent_ = parent;
    this->id_ = id;
  }

protected:
  ComfoAirComponent *parent_{nullptr};
  uint8_t id_{0};
};

class ComfoAirSizeSelect : public select::Select, public ComfoAirControl
{
protected:
  // SelectCall validates the option and passes its index. The string overload
  // stays Select's own, which maps a valid option to this index overload.
  using select::Select::control;
  void control(size_t index) override;
};

// A setting the unit reports and accepts as part of a larger block (ComfoAirNumberSetting).
class ComfoAirSettingNumber : public number::Number, public ComfoAirControl
{
protected:
  void control(float value) override;
};

// An installer option (status reply 0xD6, written with 0xD7), or another ComfoAirOptionSetting.
class ComfoAirOptionSwitch : public switch_::Switch, public ComfoAirControl
{
protected:
  void write_state(bool state) override;
};

// A multiple-choice setting (ComfoAirSelectSetting).
class ComfoAirSettingSelect : public select::Select, public ComfoAirControl
{
protected:
  using select::Select::control;
  void control(size_t index) override;
};

// Presses one or two keys of a CC-Ease (command 0x37). Its number is 1 << ComfoAirKey of each.
class ComfoAirKeyButton : public button::Button, public ComfoAirControl
{
public:
  void set_hold(uint8_t hold) { this->hold_ = hold; } // in steps of 16 ms

protected:
  void press_action() override;

  uint8_t hold_{0};
};

// Every other button (ComfoAirAction).
class ComfoAirActionButton : public button::Button, public ComfoAirControl
{
protected:
  void press_action() override;
};

#ifdef USE_TEXT
// The field for the password of settings_reset. What is entered is only compared: it is
// not kept, and Home Assistant never gets it back.
class ComfoAirPasswordText : public text::Text
{
public:
  static const uint32_t VALID_MS = 60000;
  static const uint32_t MASK_MS = 1000;
  void set_password(const std::string &password) { this->password_ = password; }
  // Whether the last entry was right and not older than a minute. Works once for each entry.
  bool use()
  {
    const bool valid = this->right_ && millis() - this->entered_at_ < VALID_MS;
    this->right_ = false;
    return valid;
  }
  // A browser only empties the field when the state changes: first to a mask, then back.
  void clear_mask()
  {
    if (millis() - this->entered_at_ >= VALID_MS)
      this->right_ = false; // For good, also after millis() has wrapped around.
    if (!this->state.empty() && millis() - this->entered_at_ >= MASK_MS)
      this->publish_state("");
  }

protected:
  void control(const std::string &value) override
  {
    this->right_ = value == this->password_;
    this->entered_at_ = millis();
    this->publish_state("********");
  }

  std::string password_;
  uint32_t entered_at_{0};
  bool right_{false};
};
#endif

// An entity of the configuration, and the setter that __init__.py calls for it.
#define COMFOAIR_ENTITY(kind, name)                                                                                    \
  kind *name{nullptr};                                                                                                 \
  void set_##name(kind *value) { this->name = value; }

// The setter for a control: the list the component keeps it in, and the number of what it changes.
#define COMFOAIR_CONTROL(kind, name, list, id)                                                                         \
  void set_##name(kind *control) { this->attach_(this->list[id], control, id); }

// A fan level (0 = absent .. 3 = high) of a side (0 = exhaust, 1 = supply).
#define COMFOAIR_FAN_LEVEL(name, side, level)                                                                          \
  ComfoAirSettingNumber *name{nullptr};                                                                                \
  void set_##name(ComfoAirSettingNumber *control)                                                                      \
  {                                                                                                                    \
    this->attach_(this->name, control, SETTING_FAN_LEVEL + 4 * side + level);                                          \
  }

class ComfoAirComponent : public climate::Climate, public PollingComponent, public uart::UARTDevice
{
  friend class ComfoAirSettingNumber;
  friend class ComfoAirOptionSwitch;
  friend class ComfoAirSettingSelect;
  friend class ComfoAirActionButton;
  friend class ComfoAirKeyButton;

public:
  // No ESP-originated unit setting writes by default on the integration branch.
  void set_integration_raw_diagnostics(bool enabled)
  {
    this->integration_raw_diagnostics_ = enabled;
    this->recorder_.set_raw_diagnostics(enabled);
  }
  void set_integration_basic_writes(bool enabled) { this->integration_basic_writes_ = enabled; }

  // Poll every 2000 ms
  ComfoAirComponent() : Climate(), PollingComponent(2000), UARTDevice() {}

  void setup() override
  {
    this->started_at_ = millis();
    // Start with Fan only; never publish the default (Off).
    this->mode = climate::CLIMATE_MODE_FAN_ONLY;
    // Climate leaves the target uninitialised. The ventilation-level reply
    // publishes the climate before the first temperature reply, so start unknown.
    this->target_temperature = NAN;
    this->publish_setting_select_(SELECT_FRAME_LOG);
    publish_(this->component_version, COMFOAIR_COMPONENT_VERSION);
#ifdef USE_TEXT
    if (this->settings_reset_password_ != nullptr)
      this->settings_reset_password_->publish_state("");
#endif
    // A restart between a key press and its release would leave the key held.
    if (this->keys_used_())
      this->release_keys();
    this->display_asked_at_ = this->started_at_;
  }

  // Return the traits of this controller.
  climate::ClimateTraits traits() override
  {
    auto traits = climate::ClimateTraits();
    traits.add_feature_flags(climate::CLIMATE_SUPPORTS_CURRENT_TEMPERATURE);
    if (this->climate_off_mode_)
      traits.set_supported_modes({climate::CLIMATE_MODE_OFF, climate::CLIMATE_MODE_FAN_ONLY});
    else
      traits.set_supported_modes({climate::CLIMATE_MODE_FAN_ONLY});
    traits.set_visual_min_temperature(COMFOAIR_MIN_SUPPORTED_TEMP);
    traits.set_visual_max_temperature(COMFOAIR_MAX_SUPPORTED_TEMP);
    traits.set_visual_target_temperature_step(COMFOAIR_SUPPORTED_TEMP_STEP);
    // The sensors send a mean. With 0.5 here, Home Assistant would round it to half degrees again.
    traits.set_visual_current_temperature_step(0.1f);
    traits.set_supported_fan_modes({
        climate::CLIMATE_FAN_LOW,
        climate::CLIMATE_FAN_MEDIUM,
        climate::CLIMATE_FAN_HIGH,
    });
    // Units without sensors at the analog inputs run Absent after Auto.
    if (this->climate_auto_fan_mode_)
      traits.add_supported_fan_mode(climate::CLIMATE_FAN_AUTO);
    // Absent under its own name instead of Quiet (registered in set_absent_fan_mode_name).
    if (this->absent_fan_mode_name_ == nullptr)
      traits.add_supported_fan_mode(climate::CLIMATE_FAN_QUIET);
    return traits;
  }

  // Override control to change settings of the climate device.
  void control(const climate::ClimateCall &call) override
  {
    if (this->climate_off_mode_ && call.get_mode().has_value())
    {
      if (*call.get_mode() == climate::CLIMATE_MODE_OFF)
      {
        // Off: stop both fans at the absent level by setting it to 0 %.
        if (this->set_absent_levels_(0, 0))
          this->set_level_(0x01);
      }
      else if (*call.get_mode() == climate::CLIMATE_MODE_FAN_ONLY)
      {
        this->restore_absent_levels_();
      }
    }
    if (call.has_custom_fan_mode() && this->absent_fan_mode_name_ != nullptr &&
        call.get_custom_fan_mode() == this->absent_fan_mode_name_)
    {
      this->restore_absent_levels_();
      this->set_level_(0x01);
    }
    else if (call.get_fan_mode().has_value())
    {
      const auto wanted = *call.get_fan_mode();
      for (uint8_t level = this->climate_auto_fan_mode_ ? 0 : 1; level < 5; level++)
      {
        if (LEVEL_FAN_MODES[level] != wanted)
          continue;
        // Any fan mode leaves Off: the absent level runs again.
        this->restore_absent_levels_();
        this->set_level_(level);
      }
    }
    if (call.has_custom_preset())
    {
      for (uint8_t i = 0; i < 3; i++)
        if (this->fan_presets_[i] != nullptr && call.get_custom_preset() == this->fan_presets_[i])
          this->start_key_goal_(this->fans_goal_, FAN_CHOICES[i]);
    }
    if (call.get_target_temperature().has_value())
    {
      set_comfort_temperature_(*call.get_target_temperature());
    }
  }

  void dump_config() override
  {
    ESP_LOGCONFIG(TAG, "ComfoAir:");
    ESP_LOGCONFIG(TAG, "  Component version: %s (ComfoAir Unleashed)", COMFOAIR_COMPONENT_VERSION);
    ESP_LOGCONFIG(TAG, "  Communication timeout: %u ms", static_cast<unsigned>(this->communication_timeout_));
    // At boot this runs before the unit has answered the version requests;
    // each version is also logged when it arrives.
    if (!this->bootloader_version_received_ && !this->firmware_version_received_ &&
        !this->connector_board_version_received_)
    {
      ESP_LOGCONFIG(TAG, "  Unit versions: not received yet");
    }
    if (this->bootloader_version_received_)
      this->log_version_(LOG_STR("Bootloader"), this->bootloader_version_);
    if (this->firmware_version_received_)
      this->log_version_(LOG_STR("Firmware"), this->firmware_version_);
    if (this->connector_board_version_received_)
      this->log_connector_board_version_();
    if (this->has_proxy_uart_)
    {
      ESP_LOGCONFIG(TAG, "  Wall panel through proxy_uart: enabled");
    }
  }

  void update() override
  {
    // Do not start ESP polls while the display owns the unit bus or has a
    // command waiting, while queued control commands wait for the bus, or in the
    // pause after a control command.
    if (this->queued_command_count_ != 0 || this->in_display_quiet_window_() || this->in_control_gap_() ||
        (this->has_proxy_uart_ && (this->proxy_msg_pending_ || this->bus_owner_ != BusOwner::IDLE)))
      return;
    // A wall panel on the same line polls every 200 ms: wait for its pause
    // (loop() runs the update then).
    if (!this->send_window_open_())
    {
      this->update_deferred_ = true;
      return;
    }
    // A running readout goes on in the next pause, not at the next poll.
    this->update_deferred_ = this->recorder_.reading();

    // Confirm writes using device responses, including rejected or expired writes.
    if (this->confirm_(this->refresh_status_, CMD_GET_STATUS))
      return;
    if (this->refresh_level_)
    {
      if (write_command_(CMD_GET_VENTILATION_LEVEL, nullptr, 0))
      {
        this->refresh_level_ = false;
        this->level_reply_wanted_ = true;
        this->level_repolls_ = LEVEL_REPOLLS;
        this->level_polled_at_ = millis();
      }
      return;
    }
    // A write is confirmed by the level reply. Ask again, at most once a second, while a
    // level or fan level write waits for its confirmation: a reply that came
    // too early to be checked would otherwise leave it to the next poll cycle.
    // Without a pending check, an unanswered readback is asked again at most
    // LEVEL_REPOLLS times.
    if (this->level_reply_wanted_ && this->level_repolls_ == 0 && !this->confirmation_pending_())
      this->level_reply_wanted_ = false;
    if ((this->level_reply_wanted_ || this->confirmation_pending_()) &&
        (millis() - this->level_polled_at_) >= LEVEL_REPOLL_MS)
    {
      if (write_command_(CMD_GET_VENTILATION_LEVEL, nullptr, 0))
      {
        if (this->level_reply_wanted_)
        {
          ESP_LOGD(TAG, "No level reply yet, asking again");
          if (this->level_repolls_ != 0)
            this->level_repolls_--;
        }
        else
        {
          ESP_LOGV(TAG, "Asking for the level to confirm a write");
        }
        this->level_polled_at_ = millis();
        return;
      }
    }
    if (this->confirm_(this->refresh_temperatures_, CMD_GET_TEMPERATURES) ||
        this->confirm_(this->refresh_time_delay_, CMD_GET_TIME_DELAY) ||
        this->confirm_(this->refresh_frost_, CMD_GET_PREHEATING_STATUS))
      return;
    if (const uint8_t request = this->accessories_.confirmation())
    {
      if (write_command_(request, nullptr, 0))
        this->accessories_.confirmation_sent(request);
      return;
    }
    if (this->confirm_(this->refresh_faults_, CMD_GET_FAULTS))
      return;
    if (const uint8_t request = this->recorder_.next_request())
    {
      if (write_command_(request, nullptr, 0))
        this->recorder_.request_sent();
      return;
    }

    // The fans take about a minute to reach a new speed: meanwhile ask for them
    // first, and for the usual value in the next pause (see loop()).
    if (this->fan_polls_ != 0 && this->fan_polls_-- % 2 == 0 && this->needed_(CMD_GET_FAN_STATUS))
    {
      write_command_(CMD_GET_FAN_STATUS, nullptr, 0);
      this->update_deferred_ = true;
      return;
    }

    ESP_LOGD(TAG, "Component update: %d", update_counter_);
    // Of the slots from FIRST_VERSION_SLOT to before FIRST_ACCESSORY_SLOT.
    static const uint8_t requests[] = {
        // Once after the start:
        CMD_GET_BOOTLOADER_VERSION, CMD_GET_FIRMWARE_VERSION, CMD_GET_CONNECTOR_BOARD_VERSION, CMD_GET_STATUS,
        // In every round, from slot 0 on:
        CMD_GET_FAN_STATUS, CMD_GET_VALVE_STATUS, CMD_GET_SENSOR_DATA, CMD_GET_VENTILATION_LEVEL, CMD_GET_TEMPERATURES,
        CMD_GET_FAULTS, CMD_GET_BYPASS_CONTROL_STATUS, CMD_GET_OPERATION_HOURS, CMD_GET_PREHEATING_STATUS,
        CMD_GET_TIME_DELAY, CMD_GET_INPUTS, CMD_GET_STATUS};
    static_assert(sizeof(requests) == FIRST_ACCESSORY_SLOT - FIRST_VERSION_SLOT);
    uint8_t request = 0; // Shortly after the start there is none.
    if (update_counter_ >= FIRST_ACCESSORY_SLOT)
      request = this->accessories_.request(update_counter_ - FIRST_ACCESSORY_SLOT);
    else if (update_counter_ >= FIRST_VERSION_SLOT)
      request = requests[update_counter_ - FIRST_VERSION_SLOT];
    // A slot without configured entities sends nothing and must still advance.
    // Only a send that fails in this update keeps the slot for the next update.
    if (request != 0 && (update_counter_ < 0 || this->needed_(request)) && !write_command_(request, nullptr, 0))
      return;

    update_counter_++;
    if (update_counter_ >= FIRST_ACCESSORY_SLOT &&
        this->accessories_.request(update_counter_ - FIRST_ACCESSORY_SLOT) == 0)
    {
      // The versions are asked for once after boot. Ask again if that got lost, but
      // only a few times: a unit may not know one of them.
      update_counter_ = 0;
      if (this->has_valid_response_ && this->version_retries_ != 0 && this->versions_missing_())
      {
        this->version_retries_--;
        update_counter_ = FIRST_VERSION_SLOT;
      }
    }
  }

  void loop() override
  {
    this->check_communication_();
#ifdef USE_TEXT
    if (this->settings_reset_password_ != nullptr)
      this->settings_reset_password_->clear_mask();
#endif
    if (this->has_proxy_uart_)
    {
      // A partial unit frame blocks the bus (see try_acquire_bus_), so drop it
      // when the transaction times out or when the unit stops sending mid-frame.
      if (this->bus_owner_ != BusOwner::IDLE && (millis() - this->bus_busy_since_) > BUS_TRANSACTION_TIMEOUT_MS)
      {
        ESP_LOGW(TAG, "Unit bus transaction timeout (owner=%u), releasing", static_cast<unsigned>(this->bus_owner_));
        this->caRxIdx_u8 = 0;
        this->release_bus_();
      }
      else if (this->bus_owner_ == BusOwner::IDLE && this->caRxIdx_u8 != 0 &&
               (millis() - this->last_unit_rx_) > BUS_TRANSACTION_TIMEOUT_MS)
      {
        ESP_LOGW(TAG, "Dropping incomplete unit frame (%u bytes)", this->caRxIdx_u8);
        this->caRxIdx_u8 = 0;
      }
      this->flush_pending_proxy_command_();
      this->service_keys_();
      this->flush_queued_commands_();
      this->service_rx_(this->uart_proxy_, this->proxy_rx_buffer_, &this->proxy_rx_idx_, true);
    }
    else if (!this->in_control_gap_())
    {
      this->service_keys_();
      this->flush_queued_commands_();
    }
    if (!this->has_proxy_uart_ && this->expected_reply_ != 0 &&
        (millis() - this->last_write_at_) >= BUS_TRANSACTION_TIMEOUT_MS)
    {
      ESP_LOGD(TAG, "No reply 0x%02X from the unit within %u ms", this->expected_reply_,
               static_cast<unsigned>(BUS_TRANSACTION_TIMEOUT_MS));
      this->expected_reply_ = 0;
    }
    this->release_held_level_();
    this->check_key_goals_();
    if (this->update_deferred_ && this->send_window_open_())
      this->update();

    // The tap first: when both lines have bytes, the panel's request came before
    // the unit's reply.
    uint8_t tapped;
    while (this->uart_tap_ != nullptr && this->uart_tap_->available() != 0 && this->uart_tap_->read_byte(&tapped))
      this->recorder_.receive(FrameSource::PANEL, tapped);
    this->service_rx_(*this, this->caRxBuffer_au8, &this->caRxIdx_u8, false);
    this->recorder_.loop();
  }

  float get_setup_priority() const override { return setup_priority::DATA; }

  void log_version_(const LogString *part, const uint8_t *p)
  {
    ESP_LOGCONFIG(TAG, "  %s %.10s v%0d.%02d b%2d", LOG_STR_ARG(part), p + 3, p[0], p[1], p[2]);
  }

  void log_connector_board_version_()
  {
    const uint8_t *p = this->connector_board_version_;
    ESP_LOGCONFIG(TAG, "  Connector Board %.10s v%0d.%02d", p + 2, p[0], p[1]);
    // Braces: with a log level below CONFIG the macro is empty.
    if (p[12] != 0)
    {
      ESP_LOGCONFIG(TAG, "  CC-Ease v%0d.%02d", p[12] >> 4, p[12] & 0x0f);
    }
    if (p[13] != 0)
    {
      ESP_LOGCONFIG(TAG, "  CC-Luxe v%0d.%02d", p[13] >> 4, p[13] & 0x0f);
    }
  }

  void reset_errors() { this->send_action_(ACTION_RESET_ERRORS); }
  void reset_filters() { this->send_action_(ACTION_RESET_FILTER); }

  // Backward-compatible names used by existing YAML configurations.
  void error_reset() { this->reset_errors(); }
  void filter_reset() { this->reset_filters(); }

  void set_proxy_uart_component(uart::UARTComponent *proxy)
  {
    this->uart_proxy_.set_uart_parent(proxy);
    this->has_proxy_uart_ = true;
  }
  // Receives what a wall panel sends to the unit, for the recorder only.
  void set_tap_uart_component(uart::UARTComponent *tap) { this->uart_tap_ = tap; }

  void set_level(int level) { set_level_(level); }
  // Set the unit's RS232 mode (command 0x9B): 0 = end, 1 = PC only,
  // 3 = PC master, 4 = PC log mode.
  bool set_rs232_mode(uint8_t mode)
  {
    if (mode != 0 && mode != 1 && mode != 3 && mode != 4)
    {
      ESP_LOGW(TAG, "Ignoring invalid RS232 mode %u", mode);
      return false;
    }
    ESP_LOGI(TAG, "Setting RS232 mode to %u", mode);
    uint8_t command[1] = {mode};
    return send_control_command_(CMD_SET_RS232_MODE, command, sizeof(command));
  }
  // RS232 mode from the unit's last reply 0x9C (-1: none seen): 0 = without
  // connection, 1 = PC only, 2 = panel only, 3 = PC master, 4 = PC log mode.
  int rs232_mode() const { return this->rs232_mode_; }
  // Press a key of a CC-Ease (see ComfoAirKey, command 0x37) for hold x 16 ms.
  // The release follows by itself. Returns false while a press or a release waits.
  bool press_key(uint8_t key, uint8_t hold) { return key < KEY_COUNT && this->press_keys(1u << key, hold); }
  // The same with several keys at once: keys = 1 << ComfoAirKey of each.
  bool press_keys(uint8_t keys, uint8_t hold)
  {
    if (keys == 0 || keys >= 1u << KEY_COUNT || hold == 0 || this->key_hold_ != 0 || this->key_releases_ != 0)
      return false;
    this->keys_ = keys;
    this->key_hold_ = hold;
    this->key_hold_at_ = millis();
    return true;
  }
  // Report that no key is pressed. The unit answers with its display.
  void release_keys() { this->key_releases_ = KEY_RELEASES; }
  void set_comfort_temperature(float temperature) { set_comfort_temperature_(temperature); }
  void set_communication_timeout(uint32_t timeout) { this->communication_timeout_ = timeout; }
  void set_climate_use_supply_air(bool value) { this->climate_use_supply_air_ = value; }
  // Report Absent as a custom fan mode with this name instead of Quiet.
  void set_absent_fan_mode_name(const char *name)
  {
    this->absent_fan_mode_name_ = name;
    this->set_supported_custom_fan_modes({name});
  }
  // Offer the fans that run as presets of the climate, like the balance select.
  void set_climate_fan_presets(const char *both, const char *supply, const char *exhaust)
  {
    this->fan_presets_[0] = both;
    this->fan_presets_[1] = supply;
    this->fan_presets_[2] = exhaust;
    this->set_supported_custom_presets({both, supply, exhaust});
  }
  // Offer climate mode Off: it sets both absent levels to 0 % and selects Absent.
  void set_climate_off_mode(bool value) { this->climate_off_mode_ = value; }
  // Offer fan mode Auto (level 0). Without sensors at the analog inputs a
  // ComfoAir 160 runs Absent after it, so Auto can be left out.
  void set_climate_auto_fan_mode(bool value) { this->climate_auto_fan_mode_ = value; }
  void set_efficiency_min_temperature_difference(float value) { this->efficiency_min_delta_ = value; }

  // Start the unit's self-test (P76).
  void start_self_test() { this->run_action_(ACTION_SELF_TEST); }
  // Reset all settings to factory defaults (P75). Does not ask for settings_reset_password.
  void reset_settings() { this->run_action_(ACTION_RESET_SETTINGS); }
  // Ask the unit for everything it can report and log the answers. Only reads.
  void read_all_data() { this->run_action_(ACTION_READ_ALL_DATA); }
  // The same at the start of a recording: changed_frame then gets each message once, changed or not.
  void start_recording()
  {
    this->recorder_.want_start_values();
    this->read_all_data();
  }
  // 1 = large, 2 = small
  bool set_unit_size(uint8_t raw_size)
  {
    const char *name = unit_size_name_(raw_size);
    if (name == nullptr)
    {
      ESP_LOGW(TAG, "Ignoring invalid unit size request: %u", raw_size);
      return false;
    }
    if (!this->status_payload_valid_)
    {
      ESP_LOGW(TAG, "Unit size cannot be changed before initial status is received");
      return false;
    }
    ESP_LOGI(TAG, "Setting unit size to %s", name);
    if (this->change_byte_(CMD_SET_STATUS, this->status_payload_, 3, raw_size, this->refresh_status_))
    {
      this->forget_fan_levels_();
      return true;
    }
    this->publish_size_entities_(this->current_unit_size_);
    return false;
  }
  // Set a time delay (see ComfoAirNumberSetting) in minutes, or weeks for the filter interval.
  bool set_time_delay(uint8_t index, float value) { return this->set_time_delay_(index, value); }
  // Set a fan level in %: side 0 = exhaust (return) air, 1 = supply air;
  // level 0 = absent, 1 = low, 2 = medium, 3 = high.
  bool set_fan_level(uint8_t side, uint8_t level, float value)
  {
    if (side > 1 || level > 3)
      return false;
    if (!this->fan_levels_valid_ || !this->fan_level_allowed_(side, level, value))
    {
      ESP_LOGW(TAG,
               "Fan level change to %.1f rejected: need the settings of the unit, absent 0 or 15-97, low 16-98, "
               "medium 17-99, high 18-100, and every level above the one below",
               value);
    }
    else if (this->change_byte_(CMD_SET_VENTILATION_LEVEL, this->fan_levels_, fan_level_byte_(side, level),
                                static_cast<uint8_t>(value), this->refresh_level_))
    {
      return true;
    }
    // Undo a rejected change in the frontend.
    if (this->fan_levels_valid_)
      publish_(this->fan_level_entity_(side, level), this->fan_levels_[fan_level_byte_(side, level)]);
    return false;
  }

protected:
  // Every entity is optional.
  static void publish_(sensor::Sensor *entity, float value)
  {
    if (entity != nullptr)
      entity->publish_state(value);
  }
  static void publish_(binary_sensor::BinarySensor *entity, bool state)
  {
    if (entity != nullptr)
      entity->publish_state(state);
  }
  static void publish_(text_sensor::TextSensor *entity, const char *text)
  {
    if (entity != nullptr)
      entity->publish_state(text);
  }
  static void publish_(number::Number *entity, float value)
  {
    if (entity != nullptr)
      entity->publish_state(value);
  }
  static void publish_(switch_::Switch *entity, bool state)
  {
    if (entity != nullptr)
      entity->publish_state(state);
  }

  static bool any_(std::initializer_list<const EntityBase *> entities)
  {
    for (const auto *entity : entities)
      if (entity != nullptr)
        return true;
    return false;
  }

  template <typename Control> void attach_(Control *&place, Control *control, uint8_t id)
  {
    place = control;
    control->attach(this, id);
  }

  // A press of a ComfoAirActionButton.
  void press_action_(uint8_t action)
  {
#ifdef USE_TEXT
    if (action == ACTION_RESET_SETTINGS && this->settings_reset_password_ != nullptr &&
        !this->settings_reset_password_->use())
    {
      ESP_LOGW(TAG, "Settings not reset: enter the password first, then press the button within a minute");
      return;
    }
#endif
    this->run_action_(action);
  }

  void run_action_(uint8_t action)
  {
    switch (action)
    {
    case ACTION_RESET_ERRORS:
    case ACTION_RESET_FILTER:
      this->send_action_(action);
      break;
    case ACTION_SELF_TEST:
      ESP_LOGI(TAG, "Sending self-test");
      if (this->send_action_(action))
        this->refresh_faults_ = this->needed_(CMD_GET_FAULTS);
      break;
    case ACTION_RESET_SETTINGS:
      ESP_LOGI(TAG, "Sending settings reset");
      if (!this->send_action_(action))
        break;
      // Every setting may have changed; read them back.
      this->forget_fan_levels_();
      this->refresh_status_ = true;
      this->refresh_temperatures_ = true;
      this->refresh_time_delay_ = true;
      this->accessories_.read_settings_again();
      this->refresh_faults_ = this->needed_(CMD_GET_FAULTS);
      break;
    case ACTION_READ_ALL_DATA:
      if (!this->integration_raw_diagnostics_)
        return; // Active catalogue sweeps must be explicitly opted in.
      this->recorder_.start_readout();
      this->update_deferred_ = true;
      break;
    case ACTION_FRAME_CATALOGUE:
      this->recorder_.list_catalogue();
      break;
    case ACTION_SYNC_FAN_LEVELS:
      this->set_fan_percentages();
      break;
    }
  }

  // nullptr for a value without a name.
  static const char *unit_size_name_(uint8_t raw_size)
  {
    return raw_size == 1 ? "Large" : (raw_size == 2 ? "Small" : nullptr);
  }

  void publish_size_entities_(uint8_t raw_size)
  {
    this->current_unit_size_ = raw_size;
    const char *name = unit_size_name_(raw_size);
    publish_(this->size, name != nullptr ? name : "Unknown");
    if (this->size_select_ == nullptr)
      return;
    // Braces: with a log level below WARN the macro is empty.
    if (name != nullptr)
    {
      this->size_select_->publish_state(name);
    }
    else
    {
      ESP_LOGW(TAG, "Unsupported unit size value: %u", raw_size);
    }
  }

  // Read back what a write may have changed. True: this poll is used for it, sent or not.
  bool confirm_(bool &wanted, uint8_t request)
  {
    if (!wanted)
      return false;
    wanted = !this->write_command_(request, nullptr, 0);
    return true;
  }

  // Another unit size and a reset of all settings bring factory values into the fan levels.
  // The old ones are not sent again, and changes wait until the new ones are known.
  void forget_fan_levels_()
  {
    this->fan_levels_check_ = this->fan_levels_valid_ = false;
    this->refresh_level_ = true;
  }

  // Command 0xDB has a byte for each action.
  bool send_action_(uint8_t action)
  {
    uint8_t command[CMD_RESET_AND_SELF_TEST_LENGTH] = {0, 0, 0, 0};
    command[action] = 1;
    return this->send_control_command_(CMD_RESET_AND_SELF_TEST, command, sizeof(command));
  }

  // Send a block of settings with one byte changed: the unit takes it only as a whole.
  // It counts at once, so that the next change builds on it, and is read back.
  template <uint8_t LENGTH>
  bool change_byte_(uint8_t command, uint8_t (&block)[LENGTH], uint8_t index, uint8_t value, bool &refresh)
  {
    const uint8_t before = block[index];
    block[index] = value;
    if (!this->send_control_command_(command, block, LENGTH))
    {
      block[index] = before;
      return false;
    }
    refresh = true;
    return true;
  }

  void set_level_(int level)
  {
    if (level < 0 || level > 4)
    {
      ESP_LOGI(TAG, "Ignoring invalid level request: %i", level);
      return;
    }

    ESP_LOGI(TAG, "Setting level to: %i", level);
    // Without a proxy the unit dropped new fan levels when the level command
    // came right after them, so the level waits until they are confirmed.
    if (this->fan_levels_pending_())
    {
      ESP_LOGD(TAG, "Level %i waits for the fan levels to be confirmed", level);
      this->held_level_ = level;
      return;
    }
    this->held_level_ = -1;
    if (!this->send_level_command_(static_cast<uint8_t>(level)))
      return;
    // Auto is not checked: the unit then reports the level the panel chose.
    this->requested_level_ = level == 0 ? -1 : level;
    // A mismatching readback might be an operator using the wall panel. Do not
    // enforce the last HA request by replaying it on a live installation.
    this->level_retries_ = 0;
#ifdef USE_HOST
    if (this->synthetic_full_protocol_)
      this->level_retries_ = LEVEL_RETRIES;
#endif
    this->note_level_written_(millis());
  }

  // True while a fan level write without a proxy is queued or not confirmed.
  bool fan_levels_pending_()
  {
    if (this->has_proxy_uart_ || this->control_gap_ms_ == 0)
      return false;
    return this->is_queued_(CMD_SET_VENTILATION_LEVEL) ||
           (this->fan_levels_check_ && (millis() - this->fan_levels_written_at_) <= LEVEL_CONFIRM_TIMEOUT_MS);
  }

  // True while a level or fan level write waits for the unit to confirm it.
  bool confirmation_pending_()
  {
    const uint32_t now = millis();
    return (this->fan_levels_check_ && (now - this->fan_levels_written_at_) <= LEVEL_CONFIRM_TIMEOUT_MS) ||
           (this->requested_level_ >= 0 && (now - this->level_written_at_) <= LEVEL_CONFIRM_TIMEOUT_MS);
  }

  // Send a held level once the fan levels are confirmed or given up.
  void release_held_level_()
  {
    if (this->held_level_ < 0 || this->fan_levels_pending_())
      return;
    const int level = this->held_level_;
    this->held_level_ = -1;
    this->set_level_(level);
  }

  bool send_level_command_(uint8_t level)
  {
    uint8_t command[CMD_SET_LEVEL_LENGTH] = {level};
    if (!send_control_command_(CMD_SET_LEVEL, command, sizeof(command)))
      return false;
    this->refresh_level_ = true;
    return true;
  }

  // Compare a level reply with the last requested level. Resend it a few times
  // if the unit did not take it (a command can get lost on the line).
  void check_requested_level_(uint8_t reported)
  {
    if (this->requested_level_ < 0 || this->is_queued_(CMD_SET_LEVEL)) // Not sent yet.
      return;
    const uint32_t age = millis() - this->level_written_at_;
    if (reported == this->requested_level_ || age > LEVEL_CONFIRM_TIMEOUT_MS)
    {
      this->requested_level_ = -1;
      return;
    }
    // A reply to a poll sent before the level command still shows the old level.
    if (age < LEVEL_CONFIRM_MIN_MS)
      return;
    if (this->level_retries_ == 0)
    {
      ESP_LOGW(TAG, "Unit did not take level %d (reports %u)", this->requested_level_, reported);
      this->requested_level_ = -1;
      return;
    }
    this->level_retries_--;
    ESP_LOGW(TAG, "Unit reports level %u instead of %d, sending it again", reported, this->requested_level_);
    if (this->send_level_command_(static_cast<uint8_t>(this->requested_level_)))
      this->note_level_written_(millis());
  }

  bool set_comfort_temperature_(float temperature)
  {
    if (!std::isfinite(temperature) || temperature < COMFOAIR_MIN_SUPPORTED_TEMP ||
        temperature > COMFOAIR_MAX_SUPPORTED_TEMP)
    {
      ESP_LOGI(TAG, "Ignoring invalid temperature request: %.1f", temperature);
      return false;
    }

    ESP_LOGI(TAG, "Setting temperature to: %.1f", temperature);
    // Round to the unit's 0.5 degree steps; truncation turned 21.4999 into 21.0.
    uint8_t command[CMD_SET_COMFORT_TEMPERATURE_LENGTH] = {static_cast<uint8_t>(lroundf((temperature + 20.0f) * 2.0f))};
    if (!send_control_command_(CMD_SET_COMFORT_TEMPERATURE, command, sizeof(command)))
      return false;
    this->refresh_temperatures_ = true;
    return true;
  }

  void set_fan_percentages()
  {
    if (!this->fan_levels_valid_)
    {
      ESP_LOGW(TAG, "Cannot change fan settings before the unit has sent them");
      return;
    }
    if (send_control_command_(CMD_SET_VENTILATION_LEVEL, this->fan_levels_, sizeof(this->fan_levels_)))
      this->refresh_level_ = true;
  }

  ComfoAirSettingNumber *fan_level_entity_(uint8_t side, uint8_t level) const
  {
    ComfoAirSettingNumber *const entities[] = {
        return_air_level_absent, return_air_level_low, return_air_level_medium, return_air_level_high,
        supply_air_level_absent, supply_air_level_low, supply_air_level_medium, supply_air_level_high};
    return entities[4 * side + level];
  }

  // Payload of 0xCF: absent, low and medium of the exhaust fan, the same of the supply fan, then high of both.
  static uint8_t fan_level_byte_(uint8_t side, uint8_t level) { return level == 3 ? 6 + side : 3 * side + level; }
  // The same byte in the reply 0xCE, which has four others before the high levels.
  static uint8_t reported_fan_level_(const uint8_t *data, uint8_t byte) { return data[byte < 6 ? byte : byte + 4]; }

  // Validate one fan level like the ComfoSense does: absent is 0 or 15..97,
  // low 16..98, medium 17..99, high 18..100, and each level above the one below.
  bool fan_level_allowed_(uint8_t side, uint8_t level, float value) const
  {
    if (!std::isfinite(value) || std::floor(value) != value)
      return false;
    if (level == 0 && value == 0)
      return true;
    // A lower level of 0 (fan stopped while absent) puts no bound on the next one: that one is at least 16.
    return value >= FAN_LEVEL_MIN[level] && value <= FAN_LEVEL_MAX[level] &&
           (level == 0 || value > this->fan_levels_[fan_level_byte_(side, level - 1)]) &&
           (level == 3 || value < this->fan_levels_[fan_level_byte_(side, level + 1)]);
  }

  // Write both absent levels (0xCF bytes 0 and 3) in one command.
  bool set_absent_levels_(uint8_t exhaust, uint8_t supply)
  {
    if (!this->fan_levels_valid_ || !this->fan_level_allowed_(0, 0, exhaust) || !this->fan_level_allowed_(1, 0, supply))
    {
      ESP_LOGW(TAG, "Absent level change to %u/%u %% rejected: need the settings of the unit and absent below low",
               exhaust, supply);
      return false;
    }
    // Values the unit has not confirmed yet are sent again.
    if (!this->fan_levels_check_ && this->fan_levels_[0] == exhaust && this->fan_levels_[3] == supply)
      return true;
    uint8_t candidate[sizeof(this->fan_levels_)];
    memcpy(candidate, this->fan_levels_, sizeof(candidate));
    candidate[0] = exhaust;
    candidate[3] = supply;
    if (!send_control_command_(CMD_SET_VENTILATION_LEVEL, candidate, sizeof(candidate)))
      return false;
    memcpy(this->fan_levels_, candidate, sizeof(candidate));
    this->refresh_level_ = true;
    return true;
  }

  // The last absent level that was not 0 %. Low may have been lowered meanwhile.
  uint8_t running_absent_level_(uint8_t side) const
  {
    const int low = this->fan_levels_[fan_level_byte_(side, 1)];
    return std::min<int>(this->absent_restore_[side], std::max<int>(FAN_LEVEL_MIN[0], low - 1));
  }

  // Leave Off: let both fans run again while absent.
  void restore_absent_levels_()
  {
    if (!this->climate_off_mode_ || !this->fan_levels_valid_)
      return;
    // Only one of them at 0 % is a setting of its own, not Off.
    if (this->fan_levels_[0] != 0 || this->fan_levels_[3] != 0)
      return;
    this->set_absent_levels_(this->running_absent_level_(0), this->running_absent_level_(1));
  }

  bool set_time_delay_(uint8_t index, float value)
  {
    if (index >= SETTING_TIME_DELAY_COUNT)
      return false;
    if (!this->time_delays_valid_ || !std::isfinite(value) || std::floor(value) != value ||
        value < TIME_DELAY_MIN[index] || value > TIME_DELAY_MAX[index])
    {
      ESP_LOGW(TAG, "Time delay %u change to %.1f rejected: need the settings of the unit and an integer from %u to %u",
               index, value, TIME_DELAY_MIN[index], TIME_DELAY_MAX[index]);
      this->publish_time_delay_numbers_();
      return false;
    }
    if (this->change_byte_(CMD_SET_TIME_DELAY, this->time_delays_, index, static_cast<uint8_t>(value),
                           this->refresh_time_delay_))
      return true;
    this->publish_time_delay_numbers_();
    return false;
  }

  void publish_time_delay_numbers_()
  {
    if (!this->time_delays_valid_)
      return;
    for (uint8_t i = 0; i < SETTING_TIME_DELAY_COUNT; i++)
      publish_(this->numbers_[i], this->time_delays_[i]);
  }

  void set_setting_number_(uint8_t setting, float value)
  {
    if (setting >= SETTING_ACCESSORY)
      this->change_accessory_(static_cast<AccessoryNumber>(setting - SETTING_ACCESSORY), value);
    else if (setting >= SETTING_FAN_LEVEL)
      this->set_fan_level((setting - SETTING_FAN_LEVEL) / 4, (setting - SETTING_FAN_LEVEL) % 4, value);
    else if (setting != SETTING_COMFORT_TEMPERATURE)
      this->set_time_delay_(setting, value);
    else if (!this->set_comfort_temperature_(value) && std::isfinite(this->target_temperature))
      this->numbers_[setting]->publish_state(this->target_temperature);
  }

  // The unit takes these settings only together with their neighbours.
  template <typename ID, typename Value> void change_accessory_(ID id, Value value)
  {
    const AccessorySettings settings = this->accessories_.change(id, value);
    if (settings.length != 0 && this->send_control_command_(settings.command, settings.data, settings.length))
      this->accessories_.accept(settings);
    else
      this->accessories_.publish_settings();
  }

  void publish_status_settings_()
  {
    if (!this->status_payload_valid_)
      return;
    for (uint8_t i = 0; i < OPTION_SETTING_COUNT; i++)
      publish_(this->option_switches_[i], (this->status_payload_[OPTION_BYTES[i]] & OPTION_MASKS[i]) != 0);
    for (uint8_t i = SELECT_UNIT_TYPE; i <= SELECT_EWT; i++)
      this->publish_setting_select_(i);
  }

  void set_option_(uint8_t option, bool state)
  {
    if (option >= OPTION_ACCESSORY)
      return this->change_accessory_(static_cast<AccessorySwitch>(option - OPTION_ACCESSORY), state);
    if (option == OPTION_BOOST)
      return this->start_key_goal_(this->boost_goal_, state);
    if (option == OPTION_INIT)
      return this->set_init_mode_(state);
    if (!this->status_payload_valid_)
    {
      ESP_LOGW(TAG, "Option cannot be changed before the initial status is received");
      return;
    }
    const uint8_t mask = OPTION_MASKS[option], before = this->status_payload_[OPTION_BYTES[option]];
    ESP_LOGI(TAG, "Setting option %u to %s", option, ONOFF(state));
    this->change_byte_(CMD_SET_STATUS, this->status_payload_, OPTION_BYTES[option],
                       !state ? before & ~mask : (mask == 0xFF ? 1 : before | mask), this->refresh_status_);
    this->publish_status_settings_();
  }

  // The raw device value behind each select, as an option index (-1 = unknown).
  int setting_select_index_(uint8_t setting) const
  {
    switch (setting)
    {
    case SELECT_UNIT_TYPE:
      return this->status_payload_valid_ ? static_cast<int>(this->status_payload_[2]) - 1 : -1;
    case SELECT_ENTHALPY:
      return this->status_payload_valid_ ? this->status_payload_[6] : -1;
    case SELECT_EWT:
      // One protocol description lists unregulated as 2, the other one and the
      // manual of the ComfoAir 180 as 3. The select offers both.
      return this->status_payload_valid_ ? this->status_payload_[7] : -1;
    case SELECT_FRAME_LOG:
      return this->recorder_.log_mode();
    case SELECT_BALANCE:
      for (uint8_t option = 0; option < sizeof(FAN_CHOICES); option++)
        if (FAN_CHOICES[option] == this->fans_)
          return option;
      return -1;
    case SELECT_FROST_PROTECTION:
      return static_cast<int>(this->frost_level_) - 1;
    case SELECT_RS232_MODE:
      // 0 (no connection) and 2 (panel only) are the state after "end". The other modes
      // need not all be offered.
      if (this->rs232_mode_ == 2)
        return 0;
      for (size_t i = 0; i < this->rs232_modes_.size(); i++)
        if (this->rs232_modes_[i] == this->rs232_mode_)
          return i;
      return -1;
    default:
      return -1;
    }
  }

  void publish_setting_select_(uint8_t setting)
  {
    if (this->setting_selects_[setting] == nullptr)
      return;
    const int index = this->setting_select_index_(setting);
    if (index < 0)
      return;
    // By index: the names of the options are up to the YAML.
    // Braces: with a log level below WARN the macro is empty.
    if (this->setting_selects_[setting]->has_index(index))
    {
      this->setting_selects_[setting]->publish_state(static_cast<size_t>(index));
    }
    else
    {
      ESP_LOGW(TAG, "Unsupported value %d for setting select %u", index, setting);
    }
  }

  void set_setting_select_(uint8_t setting, size_t index)
  {
    if (setting >= SELECT_ACCESSORY)
      return this->change_accessory_(static_cast<AccessorySelect>(setting - SELECT_ACCESSORY), index);
    if (setting == SELECT_FRAME_LOG)
    {
      this->recorder_.set_log_mode(static_cast<FrameLogMode>(index));
      return this->publish_setting_select_(setting);
    }
    if (setting == SELECT_BALANCE)
      return this->start_key_goal_(this->fans_goal_, FAN_CHOICES[index]);
    if (setting == SELECT_FROST_PROTECTION)
      return this->set_frost_protection_(index + 1);
    if (setting == SELECT_RS232_MODE)
    {
      this->set_rs232_mode(this->rs232_modes_[index]);
      return;
    }
    if (!this->status_payload_valid_)
    {
      ESP_LOGW(TAG, "Setting cannot be changed before the initial status is received");
      return;
    }
    static const uint8_t bytes[] = {2, 6, 7};
    ESP_LOGI(TAG, "Setting %s", this->setting_selects_[setting]->option_at(index));
    this->change_byte_(CMD_SET_STATUS, this->status_payload_, bytes[setting],
                       setting == SELECT_UNIT_TYPE ? index + 1 : index, this->refresh_status_);
    this->publish_setting_select_(setting);
  }

  // The select changes when the unit reports the new level.
  void set_frost_protection_(uint8_t level)
  {
    if (this->frost_level_ == 0)
    {
      ESP_LOGW(TAG, "Frost protection cannot be changed before the unit has reported it");
      return;
    }
    ESP_LOGI(TAG, "Setting frost protection level %u", level);
    const uint8_t command[CMD_SET_FROST_PROTECTION_LENGTH] = {0, level};
    if (this->send_control_command_(CMD_SET_FROST_PROTECTION, command, sizeof(command)))
      this->refresh_frost_ = true;
  }

  // --- key presses ---
  //
  // The unit has no command for a boost, INIT or for running one fan only. A CC-Ease
  // reaches them with its keys (0x37) and sees the result on its display (0x3C).
  // One press is one frame with the hold time and then frames without a key.
  // A second frame with a hold time could count as a second press.

  // A state of the unit to reach by key presses.
  struct KeyGoal
  {
    bool active{false};
    bool level_sent{false}; // the first attempt was a level command
    bool moved{false};      // an attempt changed what the display shows
    bool level_written_since{false}; // real timestamp update, not a stale value from a previous millis epoch
    uint8_t target{0};
    uint8_t before{0}; // state shown before the last attempt
    uint8_t attempts{0};
    uint32_t since{0}; // start, or last attempt
  };

  // Every existing assignment to the level timestamp goes through this
  // helper. A goal must distinguish a real event after its anchor from a
  // timestamp (including zero) left over from an older millis epoch.
  void note_level_written_(uint32_t now)
  {
    this->level_written_at_ = now;
    this->boost_goal_.level_written_since = true;
    this->fans_goal_.level_written_since = true;
  }

  static void reset_key_goal_since_(KeyGoal &goal, uint32_t now)
  {
    goal.since = now;
    goal.level_written_since = false;
  }

  bool keys_used_() const
  {
    return this->option_switches_[OPTION_BOOST] != nullptr || this->setting_selects_[SELECT_BALANCE] != nullptr ||
           this->fan_presets_[0] != nullptr || this->option_switches_[OPTION_INIT] != nullptr || this->key_buttons_;
  }

  bool display_used_() const
  {
    return this->keys_used_() || any_({this->boost_ventilation_active, this->init_mode_active, this->auto_mode_active,
                                       this->sensor_demand_active, this->time_delay_active, this->internal_filter_full,
                                       this->external_filter_full, this->frost_symbol_active, this->running_level});
  }

  // After a restart, hear first whether a panel polls.
  bool can_send_keys_()
  {
    return millis() - this->started_at_ >= PANEL_SILENT_MS && !this->in_control_gap_() &&
           !this->in_display_quiet_window_() && this->send_window_open_() &&
           (!this->has_proxy_uart_ || (this->bus_owner_ == BusOwner::IDLE && this->caRxIdx_u8 == 0));
  }

  // Send a waiting key press or its release. Without a panel that asks for the
  // display, the report that no key is pressed also asks for it.
  void service_keys_()
  {
    const uint32_t now = millis();
    if (this->display_seen_ && now - this->display_at_ >= DISPLAY_LOST_MS)
    {
      this->forget_display_();
      this->publish_fans_();
    }
    if (this->key_hold_ != 0 && now - this->key_hold_at_ > QUEUED_COMMAND_TIMEOUT_MS)
    {
      ESP_LOGW(TAG, "Key not pressed, the line was not free");
      this->key_hold_ = 0;
    }
    const uint32_t interval = this->display_seen_ ? DISPLAY_FRESH_MS : DISPLAY_RETRY_MS;
    const bool ask = this->display_used_() && now - this->display_asked_at_ >= interval &&
                     (!this->display_seen_ || now - this->display_at_ >= interval);
    if ((this->key_hold_ == 0 && this->key_releases_ == 0 && !ask) || !this->can_send_keys_())
      return;
    uint8_t keys[CMD_CCEASE_BUTTON_STATUS_LENGTH] = {0, 0, 0, 0, 0, 0, 0x03};
    const bool press = this->key_releases_ == 0 && this->key_hold_ != 0;
    for (uint8_t key = 0; press && key < KEY_COUNT; key++)
      if (this->keys_ >> key & 1)
        keys[key] = this->key_hold_;
    // Only a press needs the pause after a control command.
    if (!(press ? this->write_control_(CMD_CCEASE_BUTTON_STATUS, keys, sizeof(keys))
                : this->write_command_(CMD_CCEASE_BUTTON_STATUS, keys, sizeof(keys))))
      return;
    this->display_asked_at_ = now;
    if (press)
    {
      ESP_LOGD(TAG, "Pressed keys 0x%02X for %u ms", this->keys_, this->key_hold_ * 16u);
      this->key_hold_ = 0;
      this->key_releases_ = KEY_RELEASES;
      this->press_unanswered_ = true;
      this->state_before_press_ = this->display_state_;
      this->display_settling_ = true;
      this->display_changed_at_ = now;
    }
    else if (this->key_releases_ != 0)
    {
      this->key_releases_--;
    }
  }

  void start_key_goal_(KeyGoal &goal, uint8_t target)
  {
    // The same wish again must not press the key again, unless a level sent
    // since has ended the boost. thk29/Juxi98 (b762979): compare unsigned
    // elapsed ages rather than the signed timestamp difference at 2^31 ms.
    // The event flag additionally handles a stale/never-written timestamp
    // across a complete uint32_t clock rollover; zero can also be a real write.
    const uint32_t now = millis();
    if (goal.active && goal.target == target &&
        (!goal.level_written_since || now - this->level_written_at_ >= now - goal.since))
      return;
    goal = KeyGoal{};
    goal.active = true;
    goal.target = target;
    reset_key_goal_since_(goal, now);
    // Ask for the display and for the level.
    this->key_releases_ = std::max<uint8_t>(this->key_releases_, 1);
    this->refresh_level_ = true;
    this->update_deferred_ = true;
  }

  // The fans on the display, for the select and the presets of the climate.
  void publish_fans_()
  {
    this->publish_setting_select_(SELECT_BALANCE);
    if (this->fan_presets_[0] == nullptr)
      return;
    const int option = this->setting_select_index_(SELECT_BALANCE);
    // Unknown: "none", because Home Assistant ignores an empty preset over MQTT.
    if (option < 0)
      this->set_preset_(climate::CLIMATE_PRESET_NONE);
    else
      this->set_custom_preset_(this->fan_presets_[option]);
    // The first level reply publishes the climate, not before it has a fan mode.
    if (this->fan_mode.has_value() || this->has_custom_fan_mode())
      this->publish_state();
  }

  // A button for keys: only the person who presses it knows what it should do now.
  void press_keys_(uint8_t keys, uint8_t hold)
  {
    if (this->boost_goal_.active || this->fans_goal_.active || this->init_wanted_ >= 0 || !this->press_keys(keys, hold))
      ESP_LOGW(TAG, "Key not pressed, another press is still running");
  }

  // Commissioning: the same press starts and ends it, so press only after a display
  // that is newer than the wish, and only once until the display has changed.
  void set_init_mode_(bool state)
  {
    if (this->boost_goal_.active || this->fans_goal_.active)
    {
      ESP_LOGW(TAG, "INIT not changed, another key press is still running");
      this->option_switches_[OPTION_INIT]->publish_state(this->init_running_);
      return;
    }
    if (this->init_wanted_ == static_cast<int8_t>(state))
      return;
    this->init_wanted_ = state;
    this->init_wanted_at_ = millis();
    this->key_releases_ = std::max<uint8_t>(this->key_releases_, 1); // Asks for the display.
  }

  void check_init_mode_()
  {
    const bool wanted = this->init_wanted_ != 0;
    const uint32_t now = millis();
    const bool shown = this->key_hold_ == 0 && this->key_releases_ == 0 && this->display_seen_ &&
                       static_cast<int32_t>(this->display_at_ - this->init_wanted_at_) > 0 &&
                       now - this->display_at_ < DISPLAY_FRESH_MS + DISPLAY_REPLY_MS;
    if (this->init_pressed_)
    {
      if (shown && this->init_running_ != this->init_before_)
        this->init_pressed_ = false;
      else if (now - this->init_pressed_at_ < INIT_ANSWER_MS)
        return;
      else if (this->init_running_ == wanted)
        this->init_wanted_ = -1; // The wish was taken back, and the press did nothing.
      else
        this->end_init_wish_("did not change as requested");
      if (this->init_pressed_)
      {
        this->init_pressed_ = false;
        return;
      }
    }
    if (shown && this->init_running_ == wanted)
    {
      this->init_wanted_ = -1;
      return;
    }
    // Start it only from a display with a level, not from a menu. A level that waits or is
    // not confirmed yet would be sent into the commissioning.
    const bool allowed = !wanted || (this->display_normal_ && !this->boost_running_);
    const bool ready = shown && !this->display_settling_ && this->queued_command_count_ == 0 && this->held_level_ < 0 &&
                       !this->confirmation_pending_();
    if ((ready && !allowed) || now - this->init_wanted_at_ >= INIT_ANSWER_MS)
    {
      this->end_init_wish_("not changed, the display does not allow it now");
      return;
    }
    if (!ready || !this->can_send_keys_())
      return;
    this->press_keys(1u << KEY_FAN | 1u << KEY_MODE, KEY_PAIR);
    this->service_keys_();
    this->init_pressed_ = this->key_hold_ == 0;
    this->key_hold_ = 0; // Not sent: look at the display again first.
    this->init_before_ = this->init_running_;
    this->init_pressed_at_ = millis();
  }

  void end_init_wish_(const char *what)
  {
    ESP_LOGW(TAG, "INIT %s (display %02X %02X %02X %02X)", what, this->display_digits_[0], this->display_digits_[1],
             this->display_digits_[2], this->display_digits_[3]);
    this->init_wanted_ = -1;
    this->option_switches_[OPTION_INIT]->publish_state(this->init_running_);
  }

  void check_key_goals_()
  {
    if (this->init_wanted_ >= 0)
    {
      const uint32_t now = millis();
      reset_key_goal_since_(this->boost_goal_, now); // They wait.
      reset_key_goal_since_(this->fans_goal_, now);
      this->check_init_mode_();
    }
    else if (this->boost_goal_.active)
    {
      reset_key_goal_since_(this->fans_goal_, millis()); // Its time starts after the boost.
      this->check_key_goal_(this->boost_goal_, true);
    }
    else if (this->fans_goal_.active)
    {
      this->check_key_goal_(this->fans_goal_, false);
    }
  }

  void check_key_goal_(KeyGoal &goal, bool boost)
  {
    // A level that waits or is not confirmed can still change what is shown.
    if (this->queued_command_count_ != 0 || this->held_level_ >= 0 || this->confirmation_pending_())
      return;
    const uint32_t now = millis();
    // Only a display since the start or the last attempt counts.
    const bool known = this->key_hold_ == 0 && this->key_releases_ == 0 && this->display_seen_ &&
                       !this->display_settling_ && this->display_normal_ &&
                       static_cast<int32_t>(this->display_at_ - goal.since) > 0 &&
                       now - this->display_at_ < DISPLAY_FRESH_MS + DISPLAY_REPLY_MS && (boost || this->fans_ != 0);
    const uint8_t shown = boost ? static_cast<uint8_t>(this->boost_running_) : this->fans_;
    if (known && shown == goal.target)
    {
      goal.active = false;
      this->refresh_level_ = true;
      return;
    }
    const bool started = goal.attempts != 0;
    uint32_t age = now - goal.since;
    if (started)
      age = std::min(age, now - this->display_changed_at_);
    bool failed = age > (started ? KEY_ANSWER_MS + DISPLAY_FRESH_MS + DISPLAY_REPLY_MS : KEY_START_MS);
    if (known)
    {
      const bool moved = started && shown != goal.before;
      // Until then the unit can still show the old state.
      if (started && !moved &&
          std::min(this->display_at_ - goal.since, this->display_at_ - this->display_changed_at_) < KEY_ANSWER_MS)
        return;
      goal.moved = goal.moved || moved;
      // The fan key is pressed once: a second press could change the level. The
      // mode key only turns the fans on in turn.
      const uint8_t most = boost ? (goal.level_sent ? 2 : 1) : (goal.moved ? 6 : 3);
      failed = goal.attempts >= most;
    }
    if (failed)
    {
      const char *what = started ? "did not change as requested" : "not changed, no level on the display";
      ESP_LOGW(TAG, "%s %s (display %02X %02X %02X %02X, fans %02X)", boost ? "Boost ventilation" : "Fan selection",
               what, this->display_digits_[0], this->display_digits_[1], this->display_digits_[2],
               this->display_digits_[3], this->fans_);
      goal.active = false;
      return;
    }
    // Decide only when a press can go out at once, with what is shown now.
    if (!known || !this->can_send_keys_())
      return;
    // Choosing a level at the panel ended a boost on the tested unit. Choosing
    // the level the unit has anyway changes nothing else, so try that before the
    // key. A high level can come from the boost itself.
    const bool first_off = boost && goal.target == 0 && !started;
    if (first_off && static_cast<int32_t>(this->level_at_ - goal.since) <= 0 && age < KEY_ANSWER_MS)
      return; // The level now is not known yet.
    if (first_off && !this->display_auto_ && this->reported_level_ >= 1 && this->reported_level_ <= 3)
    {
      this->set_level_(this->reported_level_);
      // The display shows whether this worked. A resend could undo a level chosen
      // at the panel in the meantime.
      this->requested_level_ = -1;
      goal.level_sent = true;
    }
    else
    {
      this->press_key(boost ? KEY_FAN : KEY_MODE, boost && goal.target != 0 ? KEY_LONG : KEY_SHORT);
      this->service_keys_();
      if (this->key_hold_ != 0)
      {
        this->key_hold_ = 0; // Not sent: look at the display again first.
        return;
      }
    }
    goal.before = shown;
    goal.attempts++;
    reset_key_goal_since_(goal, millis()); // Sending can take several ms.
  }

  // The display of a CC-Ease (0x3C, at least 10 bytes). The upper bits of the
  // digits are symbols.
  void read_display_(const uint8_t *data)
  {
    const uint32_t now = millis();
    this->display_seen_ = true;
    this->display_at_ = now;
    for (uint8_t i = 0; i < 4; i++)
      this->display_digits_[i] = data[5 + i] & 0x7F;
    const uint8_t *digits = this->display_digits_;
    this->boost_running_ = digits[0] == 0x4F && digits[3] == 0x78; // "3  t"
    // The manual shows an "A" in the last digit while a sensor changes the level.
    const bool sensor = digits[3] == 0x77 && (digits[0] == 0x06 || digits[0] == 0x5B || digits[0] == 0x4F);
    this->display_normal_ =
        this->boost_running_ || (digits[0] != 0 && digits[1] == 0 && digits[2] == 0 && (digits[3] == 0 || sensor));
    this->display_auto_ = (data[1] & 0x08) != 0;
    publish_(this->option_switches_[OPTION_BOOST], this->boost_running_);
    publish_(this->boost_ventilation_active, this->boost_running_);
    this->init_running_ = display_shows_init(data);
    publish_(this->init_mode_active, this->init_running_);
    publish_(this->option_switches_[OPTION_INIT], this->init_running_);
    publish_(this->auto_mode_active, this->display_auto_);
    publish_(this->sensor_demand_active, sensor);
    publish_(this->time_delay_active, digits[3] == 0x78 && !std::isnan(this->displayed_level_()));
    // FILTER with I or E. The symbols may blink, so they count for a while.
    this->publish_symbol_(this->internal_filter_full, data[1], 0x20 | 0x40, &this->internal_filter_at_);
    this->publish_symbol_(this->external_filter_full, data[1], 0x20 | 0x80, &this->external_filter_at_);
    this->publish_symbol_(this->frost_symbol_active, data[5], 0x80, &this->frost_symbol_at_);
    publish_(this->running_level, this->displayed_level_());
    const uint8_t fans = data[9] & FANS_BOTH;
    this->display_state_ = fans | static_cast<uint8_t>(this->boost_running_);
    // After a press or a level the unit can still show the old state for a while.
    const uint32_t age = now - this->display_changed_at_;
    const bool answered = !this->press_unanswered_ || this->display_state_ != this->state_before_press_;
    if (age >= (answered ? KEY_SETTLE_MS : KEY_ANSWER_MS))
      this->display_settling_ = this->press_unanswered_ = false;
    if (fans != this->fans_)
    {
      this->fans_ = fans;
      this->publish_fans_();
    }
  }

  // The level the display shows, also during a boost or a delay. A menu shows none.
  float displayed_level_() const
  {
    static const uint8_t levels[] = {0x77, 0x06, 0x5B, 0x4F}; // A, 1, 2, 3
    const uint8_t *digits = this->display_digits_;
    if (digits[1] == 0 && digits[2] == 0 && (digits[3] == 0 || digits[3] == 0x77 || digits[3] == 0x78))
      for (uint8_t level = 0; level < sizeof(levels); level++)
        if (levels[level] == digits[0])
          return level;
    return NAN;
  }

  void publish_symbol_(binary_sensor::BinarySensor *entity, uint8_t symbols, uint8_t mask, uint32_t *seen_at)
  {
    const uint32_t now = millis();
    if ((symbols & mask) == mask)
      *seen_at = now == 0 ? 1 : now;
    else if (now - *seen_at >= SYMBOL_BLINK_MS)
      *seen_at = 0;
    publish_(entity, *seen_at != 0);
  }

  void forget_display_()
  {
    this->display_seen_ = false;
    this->boost_running_ = false;
    this->init_running_ = false;
    this->internal_filter_at_ = this->external_filter_at_ = this->frost_symbol_at_ = 0;
    publish_(this->running_level, NAN);
    this->fans_ = 0;
    if (this->fan_presets_[0] != nullptr)
      this->set_preset_(climate::CLIMATE_PRESET_NONE);
    for (auto *entity :
         {this->boost_ventilation_active, this->init_mode_active, this->auto_mode_active, this->sensor_demand_active,
          this->time_delay_active, this->internal_filter_full, this->external_filter_full, this->frost_symbol_active})
      if (entity != nullptr)
        entity->invalidate_state();
  }

  // The fake UART harness may exercise the complete fork. This override has no
  // YAML/codegen setter and is not compiled into ESP8266/ESP32 firmware.
#ifdef USE_HOST
  bool synthetic_full_protocol_{false};
#endif
  bool integration_raw_diagnostics_{false};
  bool integration_basic_writes_{false};
  bool integration_tx_allowed_(uint8_t command, const uint8_t *data, uint8_t length) const
  {
#ifdef USE_HOST
    if (this->synthetic_full_protocol_)
      return true;
#endif
    // Allow only known, payload-free queries. In particular 0x37 with all-zero
    // keys is *not* a query: even a release can interfere with a wall panel.
    if (length == 0)
      return memchr(READ_COMMANDS, command, READ_COMMAND_COUNT) != nullptr;
    if (!this->integration_basic_writes_ || data == nullptr || length != 1)
      return false;
    return (command == CMD_SET_LEVEL && data[0] >= 1 && data[0] <= 4) ||
           (command == CMD_SET_COMFORT_TEMPERATURE && data[0] >= 64 && data[0] <= 98);
  }

  // --- TX functions ---

  // Build TX-array
  bool write_command_(const uint8_t command, const uint8_t *command_data, uint8_t command_data_length)
  {
    if (!this->integration_tx_allowed_(command, command_data, command_data_length))
      return false;
    if (command_data_length > MAX_PROTOCOL_DATA_SIZE)
    {
      ESP_LOGW(TAG, "Command 0x%02X payload is too large: %u", command, command_data_length);
      return false;
    }
    if (this->has_proxy_uart_ && !this->try_acquire_bus_(BusOwner::ESP))
    {
      ESP_LOGD(TAG, "Unit bus busy, deferring ESP command 0x%02X", command);
      return false;
    }
    this->expected_reply_ = response_for_command_(command);
    this->last_write_at_ = millis();
    this->panel_pause_used_ = true;

    uint8_t message_au8_au8[MAX_MESSAGE_SIZE]{};
    message_au8_au8[0] = 0x00;
    message_au8_au8[1] = command;
    message_au8_au8[2] = command_data_length;
    for (uint8_t idx_u8 = 0; idx_u8 < command_data_length; idx_u8++)
    {
      message_au8_au8[3 + idx_u8] = command_data[idx_u8];
    }
    this->recorder_.sent(command, command_data, command_data_length, this->uart_tap_ != nullptr);
    this->txMessageTo_(*this, message_au8_au8);
    return true;
  }

  void txMessageTo_(uart::UARTDevice &dst, uint8_t message_au8[])
  {
#if ESPHOME_LOG_LEVEL >= ESPHOME_LOG_LEVEL_VERBOSE
    if (!this->integration_raw_diagnostics_ || message_au8[2] == 0)
    {
      ESP_LOGV(TAG, "TX 0x%02X", message_au8[1]);
    }
    else
    {
      char hex[MAX_MESSAGE_SIZE * 3];
      ESP_LOGV(TAG, "TX 0x%02X data %s", message_au8[1],
               format_hex_pretty_to(hex, message_au8 + 3, message_au8[2], ' '));
    }
#endif

    uint8_t txBuffer_au8[MAX_MESSAGE_SIZE]; // TX buffer
    // Start
    txBuffer_au8[0] = 0x07;
    txBuffer_au8[1] = 0xF0;
    // Command
    txBuffer_au8[2] = message_au8[0];
    txBuffer_au8[3] = message_au8[1];
    // Size
    txBuffer_au8[4] = message_au8[2];
    // Data
    uint8_t idx_message_u8 = 3U;
    uint8_t idx_txBuffer_u8 = 5U;
    while (idx_message_u8 < message_au8[2] + 3)
    {
      // copy current byte
      txBuffer_au8[idx_txBuffer_u8] = message_au8[idx_message_u8];
      if (message_au8[idx_message_u8] == 0x07U)
      {
        // repeat 0x07 in TX
        idx_txBuffer_u8++;
        txBuffer_au8[idx_txBuffer_u8] = 0x07U;
      }
      idx_message_u8++;
      idx_txBuffer_u8++;
    }
    // Checksum
    const uint8_t checksum = calcChecksum_(message_au8);
    txBuffer_au8[idx_txBuffer_u8] = checksum;
    if (checksum == COMMAND_PREFIX)
    {
      idx_txBuffer_u8++;
      txBuffer_au8[idx_txBuffer_u8] = checksum;
    }
    idx_txBuffer_u8++;
    // Stop
    txBuffer_au8[idx_txBuffer_u8] = 0x07;
    idx_txBuffer_u8++;
    txBuffer_au8[idx_txBuffer_u8] = 0x0F;

    idx_txBuffer_u8++;
    dst.write_array(txBuffer_au8, idx_txBuffer_u8);
    dst.flush();
  }

  // RX & TX common checksum function
  uint8_t calcChecksum_(uint8_t message_au8[])
  {
    // Calculates checksum.
    // Doubled 0x07 has to be removed beforehand!
    uint16_t sum = 0xADU; // = 173
    uint8_t idx = 0U;

    while (idx <= message_au8[2] + 2)
    {
      // sum up all message bytes including
      // command, length and data
      sum = sum + message_au8[idx];
      idx++;
    }

    // return only LSB of sum
    return ((uint8_t)sum);
  }

  // --- RX functions ---

  bool escaped_marker_(const uint8_t *buffer, uint8_t index) const
  {
    // The length 0x07 of these messages is not doubled: it is no prefix of the data behind it.
    const bool length_7 = index > 4 && buffer[4] == 0x07 &&
                          (buffer[3] == RES_GET_RF_STATUS || buffer[3] == RES_EWT_POST_HEATING ||
                           buffer[3] == RES_GET_BYPASS_CONTROL_STATUS || buffer[3] == CMD_CCEASE_BUTTON_STATUS);
    const uint8_t first = length_7 ? 5 : 0;
    uint8_t prefixes = 0;
    while (index > first && buffer[--index] == COMMAND_PREFIX)
      prefixes++;
    return prefixes % 2 == 0;
  }

  bool rx_stop_(uint8_t *buffer, uint8_t index)
  {
    if (!escaped_marker_(buffer, index))
      return true;
    // A raw checksum of 0x07 followed by STOP also has an even prefix count.
    uint8_t candidate[MAX_MESSAGE_SIZE];
    memcpy(candidate, buffer, MAX_MESSAGE_SIZE);
    const uint8_t checksum_index = isolateRxMessage_(candidate, index);
    return checksum_index == candidate[2] + 3U && calcChecksum_(candidate) == candidate[checksum_index];
  }

  rx_status checkRx_(uint8_t rxBuffer[], uint8_t *index_u8, uint8_t rc)
  {
    /* Manage and analyze rx bytes.
      return indicates ACK or MESSAGE.
    */
    rx_status return_val = RX_STATUS_DEFAULT;

    // store received byte in array
    rxBuffer[*index_u8] = rc;

    // analyze array

    // Two possible message beginnings:
    // 1. 0x07 0xF3 -> is an ACK
    // 2. 0x07 0xF0 -> is the beginning of an actual message which has to end with 0x07 0x0F

    if (*index_u8 == 1U && rxBuffer[0] == 0x07 && rxBuffer[1] == 0xF3)
    {
      // received ACK
      return_val = RX_STATUS_RECEIVED_ACK;
      *index_u8 = 0U;
    }
    else if (*index_u8 > 1U && !escaped_marker_(rxBuffer, *index_u8) && rxBuffer[*index_u8 - 1] == 0x07 &&
             rxBuffer[*index_u8] == 0xF3)
    {
      // received ACK
      return_val = RX_STATUS_RECEIVED_ACK;
      *index_u8 = 0U;
    }
    else if (*index_u8 > 1U && !escaped_marker_(rxBuffer, *index_u8) && rxBuffer[*index_u8 - 1] == 0x07 &&
             rxBuffer[*index_u8] == 0xF0)
    {
      // The start of a new message: a 0x07 in the data is doubled, and
      // escaped_marker_ knows the messages with the length 0x07.
      rxBuffer[0] = 0x07;
      rxBuffer[1] = 0xF0;
      *index_u8 = 2U;
      return_val = RX_STATUS_RECEIVED_START_OF_MESSAGE;
    }
    else if (*index_u8 == 4U && rxBuffer[0] == 0x07 && rxBuffer[1] == 0xF0 && rxBuffer[4] > MAX_PROTOCOL_DATA_SIZE)
    {
      char hex[5 * 3];
      ESP_LOGD(TAG, "RX payload is too large: %u, frame starts with %s", rxBuffer[4],
               format_hex_pretty_to(hex, rxBuffer, 5, ' '));
      return_val = RX_STATUS_RECEIVED_INVALID_MESSAGE;
      *index_u8 = 0U;
    }
    else if (*index_u8 >= 7U && rxBuffer[0] == 0x07 && rxBuffer[1] == 0xF0 && rxBuffer[*index_u8 - 1] == 0x07 &&
             rxBuffer[*index_u8] == 0x0F && rx_stop_(rxBuffer, *index_u8))
    {
      // new message received:
      // remove "START" and "STOP" plus
      // eliminate double 0x07 within data area
      // Keep the raw frame for the diagnostic below; isolation works in place.
      uint8_t raw[MAX_MESSAGE_SIZE];
      const uint8_t raw_length = *index_u8 + 1U;
      memcpy(raw, rxBuffer, raw_length);
      const uint8_t checksum_index = isolateRxMessage_(rxBuffer, *index_u8);
      const uint8_t expected_checksum_index = rxBuffer[2] + 3U;

      if (checksum_index != expected_checksum_index)
      {
        char hex[MAX_MESSAGE_SIZE * 3];
        ESP_LOGD(TAG, "RX length mismatch for command 0x%02X: expected %u data bytes, frame %s", rxBuffer[1],
                 rxBuffer[2], this->integration_raw_diagnostics_ ? format_hex_pretty_to(hex, raw, raw_length, ' ') : "redacted");
        return_val = RX_STATUS_RECEIVED_INVALID_MESSAGE;
        *index_u8 = 0U;
      }
      else if (calcChecksum_(rxBuffer) == rxBuffer[checksum_index])
      {
        // message is valid
        return_val = RX_STATUS_RECEIVED_MESSAGE;
        *index_u8 = 0U;
      }
      else
      {
        // message invalid
        return_val = RX_STATUS_RECEIVED_INVALID_MESSAGE;
        ESP_LOGD(TAG, "RX checksum mismatch for command 0x%02X: calculated %02X, received %02X", rxBuffer[1],
                 calcChecksum_(rxBuffer), rxBuffer[checksum_index]);
        *index_u8 = 0U;
      }
    }
    else
    {
      return_val = RX_STATUS_WRAPPED_BUFFER_INDEX;
      *index_u8 = (1 + *index_u8) % MAX_MESSAGE_SIZE;
    }
    return return_val;
  }

  // Log the data of a reply the component does not decode (often one the
  // ComfoSense asked for), only when it differs from the last one seen.
  void log_undecoded_reply_(uint8_t command, const uint8_t *data, uint8_t length)
  {
#if ESPHOME_LOG_LEVEL >= ESPHOME_LOG_LEVEL_VERBOSE
    if (!this->integration_raw_diagnostics_)
      return;
    uint32_t hash = 2166136261u; // FNV-1a
    for (uint8_t i = 0; i < length; i++)
      hash = (hash ^ data[i]) * 16777619u;
    hash ^= length;
    uint8_t slot = 0;
    while (slot < this->undecoded_reply_count_ && this->undecoded_replies_[slot].command != command)
      slot++;
    if (slot < this->undecoded_reply_count_)
    {
      if (this->undecoded_replies_[slot].hash == hash)
        return;
    }
    else if (slot < MAX_UNDECODED_REPLIES)
    {
      this->undecoded_reply_count_++;
    }
    if (slot < MAX_UNDECODED_REPLIES)
      this->undecoded_replies_[slot] = {command, hash};
    char hex[MAX_MESSAGE_SIZE * 3];
    ESP_LOGV(TAG, "Reply 0x%02X not decoded, %u data bytes: %s", command, length,
             format_hex_pretty_to(hex, data, length, ' '));
#endif
  }

  uint8_t isolateRxMessage_(uint8_t rxBuffer[], uint8_t size)
  {
    uint8_t read_idx_u8 = 2U; // skip/remove/ignore "START"-bytes
    uint8_t write_idx_u8 = 0U;

    // copy "COMMAND" and "SIZE"
    while (read_idx_u8 < 5U)
    {
      rxBuffer[write_idx_u8] = rxBuffer[read_idx_u8];
      read_idx_u8++;
      write_idx_u8++;
    }

    // copy "DATA" while removing doubled 0x07 in data area if applicable
    while (((write_idx_u8 - 3U) < rxBuffer[2]) && (read_idx_u8 < size - 2))
    {
      rxBuffer[write_idx_u8] = rxBuffer[read_idx_u8];
      if ((rxBuffer[read_idx_u8] == 0x07U) && (rxBuffer[read_idx_u8 + 1U] == 0x07U))
      {
        // skip next byte which is expected to be 0x07 according to reverse
        // engineered protocol
        read_idx_u8++;
      }
      read_idx_u8++;
      write_idx_u8++;
    }

    // copy "Checksum". Some implementations send a checksum of 0x07 raw,
    // while others escape it like payload data. Accept both forms.
    if (read_idx_u8 == size - 3U && rxBuffer[read_idx_u8] == COMMAND_PREFIX &&
        rxBuffer[read_idx_u8 + 1U] == COMMAND_PREFIX)
    {
      rxBuffer[write_idx_u8] = COMMAND_PREFIX;
    }
    else if (read_idx_u8 == size - 2U)
    {
      rxBuffer[write_idx_u8] = rxBuffer[read_idx_u8];
    }
    else
    {
      return MAX_MESSAGE_SIZE;
    }
    // return resulting size of array
    return (write_idx_u8);
  }

  // A reply to a request of the component: its shortest valid length and what reads it.
  struct Reply
  {
    uint8_t number;
    uint8_t length;
    void (ComfoAirComponent::*read)(const uint8_t *data, uint8_t length);
  };

  // Takes a message of the unit: 0x00, reply, length, data. True for a complete reply
  // to one of the requests of update().
  bool parseRxMessage_(const uint8_t *message)
  {
    const uint8_t number = message[1], length = message[2], *data = message + 3;
    Reply reply{number, Accessories::reply_length(number), nullptr};
    for (const Reply &entry : REPLIES)
      if (progmem_read_byte(&entry.number) == number)
        progmem_memcpy(&reply, &entry, sizeof(reply));
    if (reply.length == 0)
    {
      if (message[0] == 0 && number == CMD_SET_DISPLAY && length >= CMD_SET_DISPLAY_LENGTH)
        this->read_display_(data);
      else if (message[0] == 0 && number == RES_SET_RS232_MODE && length >= 1)
        this->read_rs232_mode_(data[0]);
      else
        this->log_undecoded_reply_(number, data, length);
      return false;
    }
    if (message[0] != 0 || length < reply.length)
    {
      ESP_LOGW(TAG, "Ignoring response 0x%02X with %u data bytes, need %u", number, length, reply.length);
      return false;
    }
    if (reply.read != nullptr)
      (this->*reply.read)(data, length);
    // The reply to a request has the next number, and so has the write command after it.
    if (number != RES_GET_RF_STATUS || this->integration_raw_diagnostics_)
      this->accessories_.decode(number, data, length, this->is_queued_(number + 1));
    this->last_valid_response_ = millis();
    this->has_valid_response_ = true;
    return true;
  }

  // Also sent to a wall panel that polls 0x33: only changes count.
  void read_rs232_mode_(uint8_t mode)
  {
    if (mode == this->rs232_mode_)
      return;
    ESP_LOGI(TAG, "Unit reports RS232 mode %u", mode);
    this->rs232_mode_ = mode;
    this->publish_setting_select_(SELECT_RS232_MODE);
  }

  void read_bootloader_version_(const uint8_t *data, uint8_t length)
  {
    this->take_version_(LOG_STR("Bootloader"), data, length, bootloader_version_, bootloader_version_received_,
                        bootloader_version);
  }

  void read_firmware_version_(const uint8_t *data, uint8_t length)
  {
    this->take_version_(LOG_STR("Firmware"), data, length, firmware_version_, firmware_version_received_,
                        firmware_version);
  }

  void read_enthalpy_temperature_(const uint8_t *data, uint8_t)
  {
    // Status 2 is an enthalpy exchanger without a temperature sensor.
    publish_(enthalpy_temperature, status_payload_valid_ && status_payload_[6] == 1 ? raw_temperature(data[0]) : NAN);
  }

  void read_connector_board_version_(const uint8_t *data, uint8_t length)
  {
    memcpy(connector_board_version_, data, std::min<size_t>(length, sizeof(connector_board_version_)));
    if (!connector_board_version_received_)
    {
      connector_board_version_received_ = true;
      log_connector_board_version_();
    }
    if (connector_board_version != nullptr)
      connector_board_version->publish_state(version_text_(connector_board_version_, 2, false));
    if (cc_ease_version != nullptr && length >= 13 && connector_board_version_[12] != 0)
    {
      char buffer[16];
      snprintf(buffer, sizeof(buffer), "v%d.%02d", connector_board_version_[12] >> 4,
               connector_board_version_[12] & 0x0f);
      cc_ease_version->publish_state(buffer);
    }
  }

  void read_fan_status_(const uint8_t *data, uint8_t)
  {
    publish_(intake_fan_speed, data[0]);
    publish_(exhaust_fan_speed, data[1]);
    publish_(intake_fan_speed_rpm, fan_rpm_(encode_uint16(data[2], data[3])));
    publish_(exhaust_fan_speed_rpm, fan_rpm_(encode_uint16(data[4], data[5])));
  }

  void read_valve_status_(const uint8_t *data, uint8_t)
  {
    this->bypass_position_ = data[0];
    // 0xFF means that the unit does not know the position.
    const bool bypass_known = data[0] != 0xFF;
    publish_(bypass_valve, bypass_known ? data[0] : NAN);
    if (bypass_known)
      publish_(bypass_valve_open, data[0] != 0);
    else if (bypass_valve_open != nullptr)
      bypass_valve_open->invalidate_state();
    // Value 2 means unknown; do not publish it as a false closed state.
    if (data[1] <= 1)
      publish_(preheating_state, data[1] == 1);
    publish_(motor_current_bypass, data[2]);
    publish_(motor_current_preheating, data[3]);
  }

  void read_bypass_control_(const uint8_t *data, uint8_t)
  {
    publish_(bypass_factor, data[2]);
    publish_(bypass_step, data[3]);
    publish_(bypass_correction, data[4]);
    publish_(summer_mode, data[6] != 0);
  }

  void read_ventilation_level_(const uint8_t *data, uint8_t)
  {
    this->level_reply_wanted_ = false;
    ESP_LOGD(TAG, "Level %02X", data[8]);
    ESP_LOGV(TAG, "Supply/exhaust: absent %i/%i, low %i/%i, medium %i/%i, high %i/%i %%", data[3], data[0], data[4],
             data[1], data[5], data[2], data[11], data[10]);

    publish_(return_air_level, data[6]);
    publish_(supply_air_level, data[7]);
    // Byte from command 0x99 minus 1: Auto=-1, Absent=0, Low=1, Medium=2, High=3.
    publish_(ventilation_level, static_cast<int>(data[8]) - 1);

    // A new power of the fans, whoever chose it.
    const int32_t power = encode_uint16(data[6], data[7]);
    if (this->fan_power_ >= 0 && power != this->fan_power_)
      this->fan_polls_ = FAN_POLLS | (this->fan_polls_ & 1); // The cycle goes on.
    this->fan_power_ = power;

    // Shortly after a level command the reply can still show the old level.
    if (millis() - this->level_written_at_ >= LEVEL_CONFIRM_MIN_MS)
    {
      this->reported_level_ = data[8];
      this->level_at_ = millis();
    }
    this->fan_stopped_ = data[6] == 0 || data[7] == 0;
    this->check_requested_level_(data[8]);

    // Remember running absent levels, so leaving Off can restore them.
    if (data[0] != 0 && data[0] <= 100)
      this->absent_restore_[0] = data[0];
    if (data[3] != 0 && data[3] <= 100)
      this->absent_restore_[1] = data[3];

    // Fan Speed. Absent is a fan mode (Quiet, or its custom name). Mode Off
    // is only offered on request: Absent with both absent levels at 0 %.
    mode = (this->climate_off_mode_ && data[8] == 0x01 && data[0] == 0 && data[3] == 0)
               ? climate::CLIMATE_MODE_OFF
               : climate::CLIMATE_MODE_FAN_ONLY;
    if (data[8] == 0x01 && this->absent_fan_mode_name_ != nullptr)
      this->set_custom_fan_mode_(this->absent_fan_mode_name_);
    else if (data[8] < 5)
      this->set_fan_mode_(LEVEL_FAN_MODES[data[8]]);

    if (!this->is_queued_(CMD_SET_VENTILATION_LEVEL))
    {
      this->fan_levels_valid_ = true;
      for (uint8_t i = 0; i < 8; i++)
      {
        this->fan_levels_[i] = reported_fan_level_(data, i);
        this->fan_levels_valid_ &= this->fan_levels_[i] <= 100;
      }
      this->fan_levels_[8] = 0;
    }
    // Not confirmed yet: the next change must build on the values written,
    // not on the unit's old ones.
    if (this->check_written_fan_levels_(data))
      memcpy(this->fan_levels_, this->fan_levels_expected_, sizeof(this->fan_levels_));

    for (uint8_t side = 0; side < 2; side++)
      for (uint8_t level = 0; level < 4; level++)
        publish_(this->fan_level_entity_(side, level), reported_fan_level_(data, fan_level_byte_(side, level)));

    publish_state();

    // Supply air fan active (1 = active / 0 = inactive)
    publish_(supply_fan_active, data[9] == 1);
  }

  void read_faults_(const uint8_t *data, uint8_t length)
  {
    const uint8_t status = data[8];
    static const char *const names[] = {"Ok", "Full", "H2O"};
    publish_(filter_status, status < 3 ? names[status] : "Unknown");
    // The faults now, then the history (P71..P73): A, E, EA and high A bytes of each
    // entry. EA and high A are optional.
    text_sensor::TextSensor *entries[] = {error_status, last_error, second_last_error, third_last_error};
    for (uint8_t i = 0; i < 4; i++)
    {
      if (entries[i] == nullptr)
        continue;
      std::string faults;
      append_faults_(faults, data[2 * i], "A", 1);
      append_faults_(faults, data[2 * i + 1], "E", 1);
      if (length >= 10 + i)
        append_faults_(faults, data[9 + i], "EA", 1);
      if (length >= 14 + i)
      {
        // Bits 0 to 6 are A9 to A15, bit 7 is A0.
        append_faults_(faults, data[13 + i] & 0x7F, "A", 9);
        append_faults_(faults, data[13 + i] & 0x80, "A", -7);
      }
      entries[i]->publish_state(faults.empty() ? "None" : faults);
    }
    // Keep the binary sensor unknown when the protocol does not report a valid OK/full value.
    if (status <= 1)
      publish_(filter_status_full, status == 1);
  }

  void read_temperatures_(const uint8_t *data, uint8_t)
  {
    // comfort temperature
    target_temperature = raw_temperature(data[0]);

    // Byte 6 tells which sensors the unit has. The value of any other means nothing.
    const std::pair<sensor::Sensor *, uint8_t> temperatures[] = {
        {outside_air_temperature, data[1]}, // T1
        {supply_air_temperature, data[2]},  // T2
        {return_air_temperature, data[3]},  // T3
        {exhaust_air_temperature, data[4]}, // T4
        {ewt_temperature, data[6]},         {reheating_temperature, data[7]}, {kitchen_hood_temperature, data[8]},
    };
    for (uint8_t i = 0; i < 7; i++)
      publish_(temperatures[i].first, data[5] & 1 << i ? raw_temperature(temperatures[i].second) : NAN);
    const uint8_t source = this->climate_use_supply_air_ ? 2 : 3;
    // Prefer the configured sensor's filtered state (mean of a minute by
    // default), so the climate shows the same smoothed value as the sensor.
    sensor::Sensor *source_sensor = this->climate_use_supply_air_ ? supply_air_temperature : return_air_temperature;
    if (!(data[5] & 1 << (source - 1)))
      current_temperature = NAN;
    else if (source_sensor != nullptr && source_sensor->has_state() && !std::isnan(source_sensor->state))
      current_temperature = source_sensor->state;
    else
      current_temperature = raw_temperature(data[source]);
    publish_state();
    publish_(this->numbers_[SETTING_COMFORT_TEMPERATURE], target_temperature);
    this->publish_efficiency_(data);
  }

  void read_status_(const uint8_t *data, uint8_t)
  {
    publish_(preheating_present, data[0]);
    publish_(bypass_present, data[1]);
    publish_(type, data[2] == 1 ? "Left" : (data[2] == 2 ? "Right" : "Unknown"));
    publish_size_entities_(data[3]);
    publish_(options_present, data[4]);
    publish_(fireplace_present, data[4] & 0x01);
    publish_(kitchen_hood_present, data[4] & 0x02);
    publish_(postheating_present, data[4] & 0x04);
    publish_(postheating_pwm_mode_present, data[4] & 0x40);
    publish_(p10_active, data[6] & 0x01);
    publish_(p11_active, data[6] & 0x02);
    publish_(p12_active, data[6] & 0x04);
    publish_(p13_active, data[6] & 0x08);
    publish_(p14_active, data[6] & 0x10);
    publish_(p15_active, data[6] & 0x20);
    publish_(p16_active, data[6] & 0x40);
    publish_(p17_active, data[6] & 0x80);
    publish_(p18_active, data[7] & 0x01);
    publish_(p19_active, data[7] & 0x02);
    publish_(p90_active, data[8] & 0x01);
    publish_(p91_active, data[8] & 0x02);
    publish_(p92_active, data[8] & 0x04);
    publish_(p93_active, data[8] & 0x08);
    publish_(p94_active, data[8] & 0x10);
    publish_(p95_active, data[8] & 0x20);
    publish_(p96_active, data[8] & 0x40);
    publish_(p97_active, data[8] & 0x80);
    publish_(enthalpy_present, data[9]);
    if (data[9] != 1)
      publish_(enthalpy_temperature, NAN);
    publish_(ewt_present, data[10]);

    if (this->status_payload_valid_ && this->status_reply_outdated_(data))
    {
      // Options that were just written count, not the old ones in this reply. Ask again.
      this->refresh_status_ = true;
      return;
    }
    // Kept in the layout of 0xD7: bytes 0-5, 9 and 10 of this reply.
    memcpy(status_payload_, data, 6);
    status_payload_[6] = data[9];
    status_payload_[7] = data[10];
    status_payload_valid_ = true;
    this->status_unconfirmed_ = false;
    this->accessories_.set_enthalpy_sensor(data[9] == 1);
    this->publish_status_settings_();
  }

  void read_operation_hours_(const uint8_t *data, uint8_t)
  {
    publish_(level0_hours, encode_uint24(data[0], data[1], data[2]));
    publish_(level1_hours, encode_uint24(data[3], data[4], data[5]));
    publish_(level2_hours, encode_uint24(data[6], data[7], data[8]));
    publish_(level3_hours, encode_uint24(data[17], data[18], data[19]));
    publish_(frost_protection_hours, encode_uint16(data[9], data[10]));
    publish_(bypass_open_hours, encode_uint16(data[13], data[14]));
    publish_(preheating_hours, encode_uint16(data[11], data[12]));
    publish_(filter_hours, encode_uint16(data[15], data[16]));
    // As the ComfoSense shows it: until the filter warning. The unit does not report it.
    if (this->time_delays_valid_)
      publish_(filter_weeks_remaining, std::max(0.0f, this->time_delays_[SETTING_FILTER_WARNING_INTERVAL] -
                                                          encode_uint16(data[15], data[16]) / (24.0f * 7)));
  }

  void read_preheating_status_(const uint8_t *data, uint8_t)
  {
    if (data[5] >= 1 && data[5] <= 4 && data[5] != this->frost_level_)
    {
      this->frost_level_ = data[5];
      this->publish_setting_select_(SELECT_FROST_PROTECTION);
    }
    publish_(preheating_valve, data[0] == 0 ? "Closed" : (data[0] == 1 ? "Open" : "Unknown"));
    this->frost_active_ = data[1] != 0;
    this->frost_state_known_ = true;
    publish_(frost_protection_active, data[1] != 0);
    if (data[2] <= 1)
      publish_(preheating_active, data[2] == 1);
    publish_(frost_protection_minutes, encode_uint16(data[3], data[4]));
    // The panel counts the same levels from 0 (P52).
    static const char *const levels[] = {"Unknown", "GuaranteedProtection", "HighProtection", "NominalProtection",
                                         "Economy"};
    publish_(frost_protection_level, levels[data[5] < 5 ? data[5] : 0]);
  }

  void read_time_delays_(const uint8_t *data, uint8_t)
  {
    publish_(bathroom_switch_on_delay_minutes, data[0]);
    publish_(bathroom_switch_off_delay_minutes, data[1]);
    publish_(l1_switch_off_delay_minutes, data[2]);
    publish_(boost_ventilation_minutes, data[3]);
    publish_(filter_warning_weeks, data[4]);
    publish_(rf_high_time_short_minutes, data[5]);
    publish_(rf_high_time_long_minutes, data[6]);
    publish_(extractor_hood_switch_off_delay_minutes, data[7]);
    if (!this->is_queued_(CMD_SET_TIME_DELAY))
    {
      memcpy(this->time_delays_, data, sizeof(this->time_delays_));
      this->time_delays_valid_ = true;
    }
    this->publish_time_delay_numbers_();
  }

  void read_inputs_(const uint8_t *data, uint8_t)
  {
    publish_(l1_switch_input, data[0] & 0x01);
    publish_(l2_switch_input, data[0] & 0x02);
    publish_(bathroom_switch_input, data[1] & 0x01);
    publish_(kitchen_hood_switch_input, data[1] & 0x02);
    publish_(external_filter_input, data[1] & 0x04);
    publish_(heat_recovery_input, data[1] & 0x08);
    publish_(bathroom_switch_2_input, data[1] & 0x10);
  }

  void check_communication_()
  {
    const uint32_t now = millis();
    if (now - this->last_health_check_ < 1000)
      return;
    this->last_health_check_ = now;
    const uint32_t age = now - (this->has_valid_response_ ? this->last_valid_response_ : this->started_at_);
    // The age stays there, otherwise a unit that is silent for 2^32 ms would seem to be back.
    if (age > INT32_MAX)
      this->last_valid_response_ = now - INT32_MAX;
    const bool online = this->has_valid_response_ && age <= this->communication_timeout_;
    publish_(this->connected, online);
    publish_(this->response_age, this->has_valid_response_ ? age / 1000.0f : NAN);
    if (online)
    {
      this->status_clear_warning();
      this->communication_timed_out_ = false;
    }
    else if (age > this->communication_timeout_ && !this->communication_timed_out_)
    {
      this->communication_timed_out_ = true;
      this->status_set_warning("No valid ComfoAir response");
      this->fan_levels_valid_ = false;
      this->status_payload_valid_ = false;
      this->time_delays_valid_ = false;
      this->accessories_.forget();
      this->bypass_position_ = 0xFF;
      this->frost_state_known_ = false;
      this->frost_level_ = 0;
      this->reported_level_ = 0;
      this->boost_goal_.active = false;
      this->fans_goal_.active = false;
      this->init_wanted_ = -1;
      this->init_pressed_ = false;
      this->key_hold_ = 0;
      this->rs232_mode_ = -1; // Lost with the power of the unit.
      if (this->setting_selects_[SELECT_RS232_MODE] != nullptr)
        this->setting_selects_[SELECT_RS232_MODE]->publish_state(size_t{0});
      this->forget_display_();
      sensor::Sensor *measurements[] = {heat_recovery_efficiency,
                                        supply_air_efficiency,
                                        intake_fan_speed,
                                        exhaust_fan_speed,
                                        intake_fan_speed_rpm,
                                        exhaust_fan_speed_rpm,
                                        ventilation_level,
                                        outside_air_temperature,
                                        supply_air_temperature,
                                        return_air_temperature,
                                        exhaust_air_temperature,
                                        enthalpy_temperature,
                                        ewt_temperature,
                                        reheating_temperature,
                                        kitchen_hood_temperature,
                                        return_air_level,
                                        supply_air_level,
                                        bypass_factor,
                                        bypass_step,
                                        bypass_correction,
                                        bypass_open_hours,
                                        motor_current_bypass,
                                        motor_current_preheating,
                                        preheating_hours,
                                        level0_hours,
                                        level1_hours,
                                        level2_hours,
                                        level3_hours,
                                        frost_protection_hours,
                                        frost_protection_minutes,
                                        filter_hours,
                                        bypass_valve,
                                        bathroom_switch_on_delay_minutes,
                                        bathroom_switch_off_delay_minutes,
                                        l1_switch_off_delay_minutes,
                                        boost_ventilation_minutes,
                                        filter_warning_weeks,
                                        filter_weeks_remaining,
                                        rf_high_time_short_minutes,
                                        rf_high_time_long_minutes,
                                        extractor_hood_switch_off_delay_minutes};
      for (auto *measurement : measurements)
        publish_(measurement, NAN);
      this->current_temperature = NAN;
      this->target_temperature = NAN;
      this->publish_state();
    }
  }

  // The names of the set bits. The lowest bit has the number first.
  static void append_faults_(std::string &out, uint8_t bits, const char *prefix, int first)
  {
    for (int i = 0; i < 8; i++)
    {
      if (bits & (1u << i))
      {
        if (!out.empty())
          out += ", ";
        out += prefix;
        out += std::to_string(first + i);
      }
    }
  }

  static int fan_rpm_(uint16_t period) { return period == 0 ? 0 : static_cast<int>(1875000.0f / period); }

  // Does a configured entity need the reply to this request?
  bool needed_(uint8_t request) const
  {
    switch (request)
    {
    case CMD_GET_FAN_STATUS:
      return any_({intake_fan_speed, exhaust_fan_speed, intake_fan_speed_rpm, exhaust_fan_speed_rpm});
    case CMD_GET_VALVE_STATUS:
      return any_({bypass_valve, bypass_valve_open, preheating_state, motor_current_bypass, motor_current_preheating,
                   heat_recovery_efficiency, supply_air_efficiency});
    case CMD_GET_SENSOR_DATA:
      return enthalpy_temperature != nullptr || this->accessories_.needs(request);
    case CMD_GET_FAULTS:
      return any_({filter_status, filter_status_full, error_status, last_error, second_last_error, third_last_error}) ||
             this->accessories_.needs(request);
    case CMD_GET_BYPASS_CONTROL_STATUS:
      return any_({bypass_factor, bypass_step, bypass_correction, summer_mode});
    case CMD_GET_INPUTS:
      return any_({l1_switch_input, l2_switch_input, bathroom_switch_input, kitchen_hood_switch_input,
                   external_filter_input, heat_recovery_input, bathroom_switch_2_input});
    default:
      return true; // Always asked for, or accessories_ has checked.
    }
  }

  bool versions_missing_() const
  {
    return (bootloader_version != nullptr && !this->bootloader_version_received_) ||
           (firmware_version != nullptr && !this->firmware_version_received_) ||
           ((connector_board_version != nullptr || cc_ease_version != nullptr ||
             this->accessories_.needs(CMD_GET_CONNECTOR_BOARD_VERSION)) &&
            !this->connector_board_version_received_);
  }

  void take_version_(const LogString *part, const uint8_t *data, uint8_t length, uint8_t (&version)[13], bool &received,
                     text_sensor::TextSensor *entity)
  {
    memcpy(version, data, std::min<size_t>(length, sizeof(version)));
    if (!received)
      this->log_version_(part, version);
    received = true;
    if (entity != nullptr)
      entity->publish_state(version_text_(version, 3, true));
  }

  // "<name> v<major>.<minor>[ b<build>]" from a version reply. The name is up
  // to ten characters, padded with spaces or zeros.
  static std::string version_text_(const uint8_t *p, uint8_t name_offset, bool has_build)
  {
    std::string name;
    for (uint8_t i = 0; i < 10 && p[name_offset + i] != 0; i++)
    {
      const uint8_t c = p[name_offset + i];
      // One space between two words, none in front.
      if (c != ' ' || (!name.empty() && name.back() != ' '))
        name += (c >= 0x20 && c < 0x7F) ? static_cast<char>(c) : '?';
    }
    // Drop a lone "v" the connector board puts at the end of its name field
    // ("CBC      v" -> "CBC"), and the last space.
    if (name == "v" || name == "V" || name.ends_with(" v") || name.ends_with(" V"))
      name.pop_back();
    if (name.ends_with(' '))
      name.pop_back();
    char buffer[24];
    if (has_build)
      snprintf(buffer, sizeof(buffer), "v%d.%02d b%d", p[0], p[1], p[2]);
    else
      snprintf(buffer, sizeof(buffer), "v%d.%02d", p[0], p[1]);
    return name.empty() ? std::string(buffer) : name + " " + buffer;
  }

  // Heat recovery efficiency from the temperature reply (0xD2).
  //   Exhaust side: (T3 return - T4 exhaust) / (T3 return - T1 outside)
  //   Supply side:  (T2 supply - T1 outside) / (T3 return - T1 outside)
  // The exhaust side is the better measure: the supply fan warms the supply
  // air and the supply sensor sits behind it. Both are unknown while the
  // bypass is open, frost protection runs, a fan stands still, or indoor and
  // outdoor are too close.
  void publish_efficiency_(const uint8_t *data)
  {
    if (heat_recovery_efficiency == nullptr && supply_air_efficiency == nullptr)
      return;
    const uint8_t present = data[5];
    const float outside = raw_temperature(data[1]);
    const float supply = raw_temperature(data[2]);
    const float ret = raw_temperature(data[3]);
    const float exhaust = raw_temperature(data[4]);
    const float delta = ret - outside;
    const bool valid = (present & 0x05) == 0x05 && this->bypass_position_ == 0 && !this->fan_stopped_ &&
                       this->frost_state_known_ && !this->frost_active_ && delta >= this->efficiency_min_delta_;
    auto clamp = [](float value) { return std::max(0.0f, std::min(100.0f, value)); };
    publish_(heat_recovery_efficiency, valid && (present & 0x08) ? clamp((ret - exhaust) / delta * 100.0f) : NAN);
    publish_(supply_air_efficiency, valid && (present & 0x02) ? clamp((supply - outside) / delta * 100.0f) : NAN);
  }

  enum class BusOwner : uint8_t
  {
    IDLE = 0,
    ESP = 1,
    PROXY = 2,
  };

  static const uint32_t BUS_TRANSACTION_TIMEOUT_MS = 500;
  // Expected reply when the unit picks one of several messages.
  static const uint8_t ANY_REPLY = 0xFF;
  static const uint32_t DISPLAY_QUIET_MS = 250;
  // Pause of a wall panel without a proxy (see send_window_open_).
  static const uint32_t PANEL_PAUSE_START_MS = 10;
  static const uint32_t PANEL_PAUSE_END_MS = 90;
  static const uint32_t PANEL_SILENT_MS = 1000;
  static const uint8_t MAX_QUEUED_COMMANDS = 4;
  static const uint8_t MAX_QUEUED_COMMAND_DATA = CMD_SET_ANALOG_VALUES_LENGTH;
  static const uint32_t QUEUED_COMMAND_TIMEOUT_MS = 5000;
  // Without a proxy, wait this long after a control command before the next
  // write: the unit dropped a level command sent right after new fan levels.
  static const uint32_t CONTROL_GAP_MS = 500;
  uint32_t control_gap_ms_{CONTROL_GAP_MS};
  static const uint8_t LEVEL_RETRIES = 3;
  // A reply shortly after a write can still show the old level or fan levels.
  static const uint32_t LEVEL_CONFIRM_MIN_MS = 1500;
  // Readbacks of the level after a write that got no reply.
  static const uint8_t LEVEL_REPOLLS = 3;
  static const uint32_t LEVEL_REPOLL_MS = 1000;
  static const uint32_t LEVEL_CONFIRM_TIMEOUT_MS = 15000;

  struct QueuedCommand
  {
    uint8_t command;
    uint8_t length;
    uint8_t data[MAX_QUEUED_COMMAND_DATA];
    uint32_t queued_at;
  };

  // Control commands (level, temperature, resets, fan levels, unit size) must
  // not get lost while the display owns the bus. Send them now when possible,
  // or queue them for loop(). Returns false when the command is rejected.
  bool send_control_command_(uint8_t command, const uint8_t *data, uint8_t length)
  {
    // Reject before staging a control, too. A blocked request cannot become a
    // delayed write or be reported as successfully queued.
    if (!this->integration_tx_allowed_(command, data, length))
      return false;
    // A key is released before anything else is sent.
    if (this->queued_command_count_ == 0 && this->key_releases_ == 0 && !this->in_display_quiet_window_() &&
        !this->in_control_gap_() && this->send_window_open_() && this->write_control_(command, data, length))
      return true;
    if (length > MAX_QUEUED_COMMAND_DATA)
      return false;
    // A newer value replaces a queued one. Filter and error reset share the
    // command, so a reset only replaces an identical reset.
    uint8_t slot = 0;
    while (slot < this->queued_command_count_ &&
           (this->queued_commands_[slot].command != command ||
            (command == CMD_RESET_AND_SELF_TEST && memcmp(this->queued_commands_[slot].data, data, length) != 0)))
      slot++;
    if (slot == MAX_QUEUED_COMMANDS)
    {
      ESP_LOGW(TAG, "Unit bus busy and command queue full, rejecting command 0x%02X", command);
      return false;
    }
    if (slot == this->queued_command_count_)
    {
      this->queued_command_count_++;
      ESP_LOGD(TAG, "Unit bus busy, queued command 0x%02X", command);
    }
    else
    {
      ESP_LOGD(TAG, "Unit bus busy, replaced queued command 0x%02X", command);
    }
    QueuedCommand &queued = this->queued_commands_[slot];
    queued.command = command;
    queued.length = length;
    memcpy(queued.data, data, length);
    queued.queued_at = millis();
    return true;
  }

  bool is_queued_(uint8_t command) const
  {
    for (uint8_t i = 0; i < this->queued_command_count_; i++)
      if (this->queued_commands_[i].command == command)
        return true;
    return false;
  }

  bool write_control_(uint8_t command, const uint8_t *data, uint8_t length)
  {
    if (!this->write_command_(command, data, length))
      return false;
    this->accessories_.sent(command);
    if (!this->has_proxy_uart_)
    {
      this->last_control_write_ = millis();
      this->control_gap_active_ = true;
    }
    if ((command == CMD_SET_STATUS && data[3] != this->current_unit_size_) ||
        (command == CMD_RESET_AND_SELF_TEST && data[ACTION_RESET_SETTINGS] != 0))
      this->forget_fan_levels_(); // Again, because a write of them can have waited in front.
    if (command == CMD_SET_STATUS)
    {
      this->status_written_at_ = millis();
      this->status_unconfirmed_ = true;
    }
    if (command == CMD_SET_LEVEL)
    {
      const uint32_t now = millis();
      this->note_level_written_(now);
      this->display_changed_at_ = now;
      this->display_settling_ = true; // A level can end a boost.
      this->reported_level_ = data[0];
    }
    if (command == CMD_SET_VENTILATION_LEVEL && length == sizeof(this->fan_levels_expected_))
    {
      // A resend (also one that waited in the queue) keeps the retry count.
      const bool resend = this->fan_levels_check_ && memcmp(this->fan_levels_expected_, data, length) == 0;
      memcpy(this->fan_levels_expected_, data, length);
      this->fan_levels_written_at_ = millis();
      if (!resend)
        this->fan_levels_retries_ = LEVEL_RETRIES;
      this->fan_levels_check_ = true;
    }
    return true;
  }

  // A reply shortly after a write can still show the old options.
  bool status_reply_outdated_(const uint8_t *data) const
  {
    if (this->is_queued_(CMD_SET_STATUS))
      return true;
    return this->status_unconfirmed_ && millis() - this->status_written_at_ < LEVEL_CONFIRM_MIN_MS &&
           (memcmp(this->status_payload_, data, 6) != 0 || memcmp(this->status_payload_ + 6, data + 9, 2) != 0);
  }

  // Compare a level reply with the fan levels last written. Resend them a few
  // times if the unit did not take them (a command can get lost on the line).
  // Returns true while the values written still count, not the reply's.
  bool check_written_fan_levels_(const uint8_t *data)
  {
    if (!this->fan_levels_check_ || this->is_queued_(CMD_SET_VENTILATION_LEVEL)) // Not sent yet.
      return false;
    bool match = true;
    for (uint8_t i = 0; i < 8; i++)
      match &= reported_fan_level_(data, i) == this->fan_levels_expected_[i];
    const uint32_t age = millis() - this->fan_levels_written_at_;
    if (match || age > LEVEL_CONFIRM_TIMEOUT_MS)
    {
      this->fan_levels_check_ = false;
      return false;
    }
    // Too early to tell: the reply can still show the old values.
    if (age < LEVEL_CONFIRM_MIN_MS)
      return true;
    if (this->fan_levels_retries_ == 0)
    {
      ESP_LOGW(TAG, "Unit did not take the new fan levels");
      this->fan_levels_check_ = false;
      return false;
    }
    this->fan_levels_retries_--;
    ESP_LOGW(TAG, "Unit reports other fan levels than written, sending them again");
    if (send_control_command_(CMD_SET_VENTILATION_LEVEL, this->fan_levels_expected_,
                              sizeof(this->fan_levels_expected_)))
      this->refresh_level_ = true;
    return true;
  }

  // Without a proxy nothing tells when the unit is done with a command, so
  // keep a short pause after each control command.
  bool in_control_gap_()
  {
    if (this->control_gap_active_ && (millis() - this->last_control_write_) >= this->control_gap_ms_)
      this->control_gap_active_ = false;
    // A control command also waits for the reply to a running poll.
    const bool reply_pending = !this->has_proxy_uart_ && this->control_gap_ms_ != 0 && this->expected_reply_ != 0 &&
                               (millis() - this->last_write_at_) < BUS_TRANSACTION_TIMEOUT_MS;
    return this->control_gap_active_ || reply_pending;
  }

  // Without a proxy a wall panel shares the line and polls the unit every
  // 200 ms. Its next poll comes about 165 ms after the unit's reply, so the ESP
  // sends one frame right after that reply (after the panel's ACK) and waits
  // for the next pause otherwise. A panel that stays silent for a second is
  // taken as absent and the ESP sends at once.
  bool send_window_open_() const
  {
    if (this->has_proxy_uart_ || this->panel_reply_at_ == 0)
      return true;
    const uint32_t age = millis() - this->panel_reply_at_;
    if (age >= PANEL_SILENT_MS)
      return true;
    return !this->panel_pause_used_ && age >= PANEL_PAUSE_START_MS && age <= PANEL_PAUSE_END_MS;
  }

  // Stay quiet briefly after a frame is mirrored, so ESP commands do not land
  // between the unit's ACK and its reply, or before the display's ACK. The
  // display's ACK ends the window (see forward_display_ack_).
  bool in_display_quiet_window_() const
  {
    return this->has_proxy_uart_ && this->last_display_frame_ != 0 &&
           (millis() - this->last_display_frame_) < DISPLAY_QUIET_MS;
  }

  // Send the oldest queued command when the bus is free, one per transaction.
  void flush_queued_commands_()
  {
    while (this->queued_command_count_ != 0)
    {
      const QueuedCommand &next = this->queued_commands_[0];
      const bool expired = (millis() - next.queued_at) > QUEUED_COMMAND_TIMEOUT_MS;
      if (expired)
        ESP_LOGW(TAG, "Unit bus busy for too long, dropping command 0x%02X", next.command);
      else if (this->in_display_quiet_window_() || this->in_control_gap_() || !this->send_window_open_() ||
               !this->write_control_(next.command, next.data, next.length))
        return;
      this->queued_command_count_--;
      memmove(&this->queued_commands_[0], &this->queued_commands_[1],
              this->queued_command_count_ * sizeof(QueuedCommand));
      if (!expired)
        return;
    }
  }

  bool try_acquire_bus_(BusOwner who)
  {
    if (!this->has_proxy_uart_)
      return true;
    if (this->bus_owner_ != BusOwner::IDLE || this->caRxIdx_u8 != 0)
      return false;
    this->bus_owner_ = who;
    this->bus_busy_since_ = millis();
    return true;
  }

  static uint8_t response_for_command_(uint8_t command)
  {
    // This list also tells which requests the unit answers with command + 1.
    if (command == CMD_SET_RS232_MODE || memchr(READ_COMMANDS, command, READ_COMMAND_COUNT) != nullptr)
      return command + 1;
    switch (command)
    {
    case CMD_GET_DATA:
      return ANY_REPLY;
    case CMD_GET_CC_EASE_PARAMETERS:
    case CMD_CCEASE_BUTTON_STATUS:
      return CMD_SET_DISPLAY;
    case CMD_GET_RF_COMMAND:
      return CMD_SEND_RF_COMMAND;
    default:
      return 0;
    }
  }

  // Does this message end the running transaction?
  bool is_awaited_(uint8_t reply) const
  {
    return this->expected_reply_ == 0 || this->expected_reply_ == ANY_REPLY || this->expected_reply_ == reply;
  }

  void release_bus_()
  {
    this->bus_owner_ = BusOwner::IDLE;
    this->expected_reply_ = 0;
  }

  void send_ack_to_(uart::UARTDevice &dst)
  {
    dst.write_byte(COMMAND_PREFIX);
    dst.write_byte(COMMAND_HEAD_ACK);
    dst.flush();
  }

  // The display ACKs the unit's reply, so its transaction is complete. A display
  // polls again at once, so do not keep the quiet window open after this.
  void forward_display_ack_()
  {
    this->send_ack_to_(*this);
    this->last_display_frame_ = 0;
  }

  void flush_pending_proxy_command_()
  {
    if (!this->proxy_msg_pending_)
      return;
    if (this->proxy_pending_is_ack_)
    {
      if (this->bus_owner_ != BusOwner::IDLE || this->caRxIdx_u8 != 0)
        return;
      this->forward_display_ack_();
      this->proxy_msg_pending_ = false;
      return;
    }
    if (!this->try_acquire_bus_(BusOwner::PROXY))
      return;
    this->expected_reply_ = response_for_command_(this->pending_proxy_msg_[1]);
    this->txMessageTo_(*this, this->pending_proxy_msg_);
    this->proxy_msg_pending_ = false;
  }

  void service_rx_(uart::UARTDevice &src, uint8_t *buf, uint8_t *idx, bool from_display)
  {
    while (src.available() != 0)
    {
      if (from_display && this->proxy_msg_pending_)
        break;
      uint8_t rx_byte_u8;
      src.read_byte(&rx_byte_u8);
      if (!from_display)
        this->last_unit_rx_ = millis();
      this->recorder_.receive(from_display ? FrameSource::PANEL : FrameSource::UNIT, rx_byte_u8);
      switch (this->checkRx_(buf, idx, rx_byte_u8))
      {
      case RX_STATUS_RECEIVED_ACK:
        if (from_display)
        {
          this->proxy_pending_is_ack_ = true;
          this->proxy_msg_pending_ = true;
          this->flush_pending_proxy_command_();
        }
        else
        {
          if (this->has_proxy_uart_ && this->bus_owner_ != BusOwner::ESP)
          {
            this->send_ack_to_(this->uart_proxy_);
            this->last_display_frame_ = millis();
          }
          // Read requests complete on their reply, not on an intermediate ACK.
          if (this->expected_reply_ == 0)
          {
            this->release_bus_();
            this->flush_pending_proxy_command_();
          }
        }
        break;
      case RX_STATUS_RECEIVED_MESSAGE:
        if (from_display)
        {
          memcpy(this->pending_proxy_msg_, buf, MAX_MESSAGE_SIZE);
          this->proxy_pending_is_ack_ = false;
          // A queued control command goes first. Otherwise a display that polls
          // without a pause keeps the bus until the command expires.
          this->service_keys_();
          this->flush_queued_commands_();
          this->proxy_msg_pending_ = true;
          this->flush_pending_proxy_command_();
        }
        else
        {
          if (this->bus_owner_ == BusOwner::ESP || !this->has_proxy_uart_)
            this->send_ack_to_(*this);
          if (!this->has_proxy_uart_ && (this->expected_reply_ == 0 || buf[1] != this->expected_reply_))
          {
            // A reply to the wall panel: the line is free until its next poll.
            this->panel_reply_at_ = millis();
            this->panel_pause_used_ = false;
          }
          ESP_LOGV(TAG, "RX 0x%02X, %u data bytes%s", buf[1], buf[2],
                   this->is_awaited_(buf[1]) ? "" : " (not the reply awaited)");
          this->parseRxMessage_(buf);
          if (this->has_proxy_uart_ && this->bus_owner_ != BusOwner::ESP)
          {
            this->txMessageTo_(this->uart_proxy_, buf);
            this->last_display_frame_ = millis();
          }
          if (this->is_awaited_(buf[1]))
          {
            this->release_bus_();
            this->flush_pending_proxy_command_();
          }
        }
        break;
      case RX_STATUS_RECEIVED_INVALID_MESSAGE:
        if (!from_display)
        {
          this->release_bus_();
          this->flush_pending_proxy_command_();
        }
        break;
      default:
        break;
      }
    }
  }

  uint8_t caRxBuffer_au8[MAX_MESSAGE_SIZE]{};
  uint8_t caRxIdx_u8 = 0;
  uint8_t proxy_rx_buffer_[MAX_MESSAGE_SIZE]{};
  uint8_t proxy_rx_idx_{0};
  uint8_t pending_proxy_msg_[MAX_MESSAGE_SIZE]{};
  bool proxy_msg_pending_{false};
  bool proxy_pending_is_ack_{false};
  bool has_proxy_uart_{false};
  BusOwner bus_owner_{BusOwner::IDLE};
  uint8_t expected_reply_{0};
  uint32_t bus_busy_since_{0};
  uint32_t last_unit_rx_{0};
  uint32_t last_display_frame_{0};
  // Last unit reply to a wall panel without a proxy, and whether the ESP
  // already sent in the pause after it.
  uint32_t panel_reply_at_{0};
  // What the options of rs232_mode_select write with command 0x9B. The first one, 0, ends the others.
  std::vector<uint8_t> rs232_modes_{0, 1, 3, 4};
  // RS232 mode from the last reply 0x9C (-1: none seen).
  int rs232_mode_{-1};
  bool panel_pause_used_{false};
  bool update_deferred_{false};
  QueuedCommand queued_commands_[MAX_QUEUED_COMMANDS]{};
  uint8_t queued_command_count_{0};
  uint32_t last_control_write_{0};
  bool control_gap_active_{false};
  // Level requested by set_level_ and not yet confirmed (-1: none).
  int requested_level_{-1};
  // Level waiting for a fan level write to be confirmed (-1: none).
  int held_level_{-1};
  // A level readback after a write has not been answered yet.
  bool level_reply_wanted_{false};
  uint8_t level_repolls_{0};
  uint32_t level_polled_at_{0};
  uint8_t level_retries_{0};
  uint32_t level_written_at_{0};
  uint32_t last_write_at_{0};
  // Fan levels last written with 0xCF and not yet confirmed.
  uint8_t fan_levels_expected_[CMD_SET_VENTILATION_LEVEL_LENGTH]{};
  bool fan_levels_check_{false};
  uint8_t fan_levels_retries_{0};
  uint32_t fan_levels_written_at_{0};
#if ESPHOME_LOG_LEVEL >= ESPHOME_LOG_LEVEL_VERBOSE
  // Last data of each reply that is not decoded, to log only changes.
  struct UndecodedReply
  {
    uint8_t command;
    uint32_t hash;
  };
  static const uint8_t MAX_UNDECODED_REPLIES = 16;
  UndecodedReply undecoded_replies_[MAX_UNDECODED_REPLIES]{};
  uint8_t undecoded_reply_count_{0};
#endif
  uart::UARTDevice uart_proxy_;
  uart::UARTComponent *uart_tap_{nullptr};
  FrameRecorder recorder_;
  Accessories accessories_;
  static const int8_t FIRST_VERSION_SLOT = -4;
  uint8_t version_retries_{3};
  // The slots of update() from here on ask for accessories.
  static const int8_t FIRST_ACCESSORY_SLOT = 12;
  int8_t update_counter_{-10};
  bool refresh_level_{false};
  static const uint8_t FAN_POLLS = 60; // 60 s with two requests every 2 s, must be even
  uint8_t fan_polls_{0};
  int32_t fan_power_{-1}; // of the exhaust and the supply fan, from the last 0xCE
  bool refresh_temperatures_{false};
  bool refresh_status_{false};
  bool refresh_time_delay_{false};
  bool refresh_frost_{false};
  uint8_t frost_level_{0};    // 0 until the first reply 0xE2
  uint8_t reported_level_{0}; // reported by 0xCE or sent since, 0 unknown or Auto
  uint32_t level_at_{0};      // of the last such reply
  bool fan_stopped_{false};
  // Key presses (0x37).
  static const uint8_t KEY_SHORT = 0x06; // 96 ms
  static const uint8_t KEY_LONG = 0xC0;  // about 3 s
  static const uint8_t KEY_PAIR = 0xE0;  // about 3.6 s, INIT needs at least 3 s
  static const uint8_t KEY_RELEASES = 3; // some of them can get lost
  static const uint32_t KEY_SETTLE_MS = 1500;
  static const uint32_t KEY_ANSWER_MS = 6000;
  static const uint32_t KEY_START_MS = 20000;
  static const uint32_t INIT_ANSWER_MS = 20000;
  uint8_t keys_{0};     // 1 << ComfoAirKey of each
  uint8_t key_hold_{0}; // of a press not sent yet, 0 = none
  uint32_t key_hold_at_{0};
  uint8_t key_releases_{0}; // still to be sent
  KeyGoal boost_goal_;
  KeyGoal fans_goal_;
  bool key_buttons_{false};
  int8_t init_wanted_{-1}; // 0 or 1 until INIT is off or on, -1 = no wish
  uint32_t init_wanted_at_{0};
  bool init_pressed_{false}; // the unit has not answered the press yet
  bool init_before_{false};  // INIT ran before the press
  uint32_t init_pressed_at_{0};
  // The unit's display (0x3C).
  static const uint32_t DISPLAY_FRESH_MS = 3000;
  static const uint32_t DISPLAY_RETRY_MS = 10000;
  static const uint32_t DISPLAY_LOST_MS = 30000;
  static const uint32_t DISPLAY_REPLY_MS = 1000; // longest time from asking to the reply
  bool display_seen_{false};
  bool display_settling_{false}; // no display since the last press or level took effect
  bool press_unanswered_{false}; // the display has not changed since the last press
  bool display_normal_{false};   // a level, with or without a boost
  bool display_auto_{false};     // the AUTO symbol
  bool boost_running_{false};
  bool init_running_{false};
  static const uint32_t SYMBOL_BLINK_MS = 10000;
  uint32_t internal_filter_at_{0}; // when the symbols were seen last, 0 = off
  uint32_t external_filter_at_{0};
  uint32_t frost_symbol_at_{0};
  uint8_t fans_{0};               // FANS_..., 0 unknown
  uint8_t display_state_{0};      // FANS_... and 1 for a boost
  uint8_t state_before_press_{0}; // display_state_ when the last press was sent
  uint8_t display_digits_[4]{};   // digits 5 to 8 without symbols
  uint32_t display_at_{0};
  uint32_t display_asked_at_{0};
  uint32_t display_changed_at_{0}; // last key press or level command, which can change it
  bool refresh_faults_{false};
  uint8_t time_delays_[CMD_SET_TIME_DELAY_LENGTH]{};
  bool time_delays_valid_{false};
  uint8_t bypass_position_{0xFF}; // 0xFF until the first valve reply
  bool frost_active_{false};
  bool frost_state_known_{false};
  float efficiency_min_delta_{5.0f};
  ComfoAirSettingNumber *numbers_[SETTING_COUNT]{};
  ComfoAirOptionSwitch *option_switches_[OPTION_COUNT]{};
  ComfoAirSettingSelect *setting_selects_[SELECT_SETTING_COUNT]{};
#ifdef USE_TEXT
  ComfoAirPasswordText *settings_reset_password_{nullptr};
#endif
  uint8_t fan_levels_[CMD_SET_VENTILATION_LEVEL_LENGTH]{};
  bool fan_levels_valid_{false};
  uint32_t started_at_{0};
  uint32_t last_valid_response_{0};
  uint32_t last_health_check_{0};
  bool bootloader_version_received_{false};
  bool firmware_version_received_{false};
  bool connector_board_version_received_{false};
  uint32_t communication_timeout_{90000};
  bool climate_use_supply_air_{false};
  const char *absent_fan_mode_name_{nullptr};
  const char *fan_presets_[3]{}; // both, supply only, exhaust only
  bool climate_off_mode_{false};
  bool climate_auto_fan_mode_{true};
  // Last nonzero absent level per fan: exhaust, supply.
  uint8_t absent_restore_[2]{15, 15};
  bool has_valid_response_{false};
  bool communication_timed_out_{false};
  uint8_t status_payload_[8]{0};
  bool status_payload_valid_{false};
  bool status_unconfirmed_{false};
  uint32_t status_written_at_{0};
  uint8_t current_unit_size_{0};
  ComfoAirSizeSelect *size_select_{nullptr};

  uint8_t bootloader_version_[13]{0};
  uint8_t firmware_version_[13]{0};
  uint8_t connector_board_version_[14]{0};

public:
  COMFOAIR_ENTITY(binary_sensor::BinarySensor, connected)
  COMFOAIR_ENTITY(sensor::Sensor, response_age)
  COMFOAIR_ENTITY(text_sensor::TextSensor, type)
  COMFOAIR_ENTITY(text_sensor::TextSensor, size)
  COMFOAIR_ENTITY(text_sensor::TextSensor, filter_status)
  COMFOAIR_ENTITY(text_sensor::TextSensor, error_status)
  COMFOAIR_ENTITY(binary_sensor::BinarySensor, filter_status_full)
  COMFOAIR_ENTITY(text_sensor::TextSensor, frost_protection_level)
  COMFOAIR_ENTITY(text_sensor::TextSensor, preheating_valve)
  COMFOAIR_ENTITY(sensor::Sensor, intake_fan_speed)
  COMFOAIR_ENTITY(sensor::Sensor, exhaust_fan_speed)
  COMFOAIR_ENTITY(sensor::Sensor, intake_fan_speed_rpm)
  COMFOAIR_ENTITY(sensor::Sensor, exhaust_fan_speed_rpm)
  COMFOAIR_ENTITY(sensor::Sensor, ventilation_level)
  COMFOAIR_ENTITY(sensor::Sensor, outside_air_temperature)
  COMFOAIR_ENTITY(sensor::Sensor, supply_air_temperature)
  COMFOAIR_ENTITY(sensor::Sensor, return_air_temperature)
  COMFOAIR_ENTITY(sensor::Sensor, exhaust_air_temperature)
  COMFOAIR_ENTITY(sensor::Sensor, enthalpy_temperature)
  COMFOAIR_ENTITY(sensor::Sensor, ewt_temperature)
  COMFOAIR_ENTITY(sensor::Sensor, reheating_temperature)
  COMFOAIR_ENTITY(sensor::Sensor, kitchen_hood_temperature)
  COMFOAIR_ENTITY(sensor::Sensor, return_air_level)
  COMFOAIR_ENTITY(sensor::Sensor, supply_air_level)
  COMFOAIR_ENTITY(sensor::Sensor, bypass_factor)
  COMFOAIR_ENTITY(sensor::Sensor, bypass_step)
  COMFOAIR_ENTITY(sensor::Sensor, bypass_correction)
  COMFOAIR_ENTITY(sensor::Sensor, bypass_open_hours)
  COMFOAIR_ENTITY(sensor::Sensor, motor_current_bypass)
  COMFOAIR_ENTITY(sensor::Sensor, motor_current_preheating)
  COMFOAIR_ENTITY(sensor::Sensor, preheating_hours)
  COMFOAIR_ENTITY(sensor::Sensor, level0_hours)
  COMFOAIR_ENTITY(sensor::Sensor, level1_hours)
  COMFOAIR_ENTITY(sensor::Sensor, level2_hours)
  COMFOAIR_ENTITY(sensor::Sensor, level3_hours)
  COMFOAIR_ENTITY(binary_sensor::BinarySensor, frost_protection_active)
  COMFOAIR_ENTITY(sensor::Sensor, frost_protection_hours)
  COMFOAIR_ENTITY(sensor::Sensor, frost_protection_minutes)
  COMFOAIR_ENTITY(sensor::Sensor, filter_hours)
  COMFOAIR_ENTITY(sensor::Sensor, bypass_valve)
  COMFOAIR_ENTITY(binary_sensor::BinarySensor, bypass_present)
  COMFOAIR_ENTITY(binary_sensor::BinarySensor, enthalpy_present)
  COMFOAIR_ENTITY(binary_sensor::BinarySensor, ewt_present)
  COMFOAIR_ENTITY(binary_sensor::BinarySensor, preheating_present)
  COMFOAIR_ENTITY(binary_sensor::BinarySensor, options_present)
  COMFOAIR_ENTITY(binary_sensor::BinarySensor, fireplace_present)
  COMFOAIR_ENTITY(binary_sensor::BinarySensor, kitchen_hood_present)
  COMFOAIR_ENTITY(binary_sensor::BinarySensor, postheating_present)
  COMFOAIR_ENTITY(binary_sensor::BinarySensor, postheating_pwm_mode_present)
  COMFOAIR_ENTITY(binary_sensor::BinarySensor, bypass_valve_open)
  COMFOAIR_ENTITY(binary_sensor::BinarySensor, preheating_state)
  COMFOAIR_ENTITY(binary_sensor::BinarySensor, preheating_active)
  COMFOAIR_ENTITY(binary_sensor::BinarySensor, summer_mode)
  COMFOAIR_ENTITY(binary_sensor::BinarySensor, supply_fan_active)
  COMFOAIR_ENTITY(binary_sensor::BinarySensor, boost_ventilation_active)
  COMFOAIR_ENTITY(binary_sensor::BinarySensor, init_mode_active)
  COMFOAIR_ENTITY(binary_sensor::BinarySensor, auto_mode_active)
  COMFOAIR_ENTITY(binary_sensor::BinarySensor, sensor_demand_active)
  COMFOAIR_ENTITY(binary_sensor::BinarySensor, time_delay_active)
  COMFOAIR_ENTITY(binary_sensor::BinarySensor, internal_filter_full)
  COMFOAIR_ENTITY(binary_sensor::BinarySensor, external_filter_full)
  COMFOAIR_ENTITY(binary_sensor::BinarySensor, frost_symbol_active)
  COMFOAIR_ENTITY(sensor::Sensor, running_level)
  COMFOAIR_ENTITY(sensor::Sensor, filter_weeks_remaining)
  COMFOAIR_ENTITY(binary_sensor::BinarySensor, p10_active)
  COMFOAIR_ENTITY(binary_sensor::BinarySensor, p11_active)
  COMFOAIR_ENTITY(binary_sensor::BinarySensor, p12_active)
  COMFOAIR_ENTITY(binary_sensor::BinarySensor, p13_active)
  COMFOAIR_ENTITY(binary_sensor::BinarySensor, p14_active)
  COMFOAIR_ENTITY(binary_sensor::BinarySensor, p15_active)
  COMFOAIR_ENTITY(binary_sensor::BinarySensor, p16_active)
  COMFOAIR_ENTITY(binary_sensor::BinarySensor, p17_active)
  COMFOAIR_ENTITY(binary_sensor::BinarySensor, p18_active)
  COMFOAIR_ENTITY(binary_sensor::BinarySensor, p19_active)
  COMFOAIR_ENTITY(binary_sensor::BinarySensor, p90_active)
  COMFOAIR_ENTITY(binary_sensor::BinarySensor, p91_active)
  COMFOAIR_ENTITY(binary_sensor::BinarySensor, p92_active)
  COMFOAIR_ENTITY(binary_sensor::BinarySensor, p93_active)
  COMFOAIR_ENTITY(binary_sensor::BinarySensor, p94_active)
  COMFOAIR_ENTITY(binary_sensor::BinarySensor, p95_active)
  COMFOAIR_ENTITY(binary_sensor::BinarySensor, p96_active)
  COMFOAIR_ENTITY(binary_sensor::BinarySensor, p97_active)
  COMFOAIR_ENTITY(sensor::Sensor, bathroom_switch_on_delay_minutes)
  COMFOAIR_ENTITY(sensor::Sensor, bathroom_switch_off_delay_minutes)
  COMFOAIR_ENTITY(sensor::Sensor, l1_switch_off_delay_minutes)
  COMFOAIR_ENTITY(sensor::Sensor, boost_ventilation_minutes)
  COMFOAIR_ENTITY(sensor::Sensor, filter_warning_weeks)
  COMFOAIR_ENTITY(sensor::Sensor, rf_high_time_short_minutes)
  COMFOAIR_ENTITY(sensor::Sensor, rf_high_time_long_minutes)
  COMFOAIR_ENTITY(sensor::Sensor, extractor_hood_switch_off_delay_minutes)
  COMFOAIR_FAN_LEVEL(return_air_level_absent, 0, 0)
  COMFOAIR_FAN_LEVEL(return_air_level_low, 0, 1)
  COMFOAIR_FAN_LEVEL(return_air_level_medium, 0, 2)
  COMFOAIR_FAN_LEVEL(return_air_level_high, 0, 3)
  COMFOAIR_FAN_LEVEL(supply_air_level_absent, 1, 0)
  COMFOAIR_FAN_LEVEL(supply_air_level_low, 1, 1)
  COMFOAIR_FAN_LEVEL(supply_air_level_medium, 1, 2)
  COMFOAIR_FAN_LEVEL(supply_air_level_high, 1, 3)
  COMFOAIR_ENTITY(text_sensor::TextSensor, bootloader_version)
  COMFOAIR_ENTITY(text_sensor::TextSensor, firmware_version)
  COMFOAIR_ENTITY(text_sensor::TextSensor, connector_board_version)
  COMFOAIR_ENTITY(text_sensor::TextSensor, component_version)
  COMFOAIR_ENTITY(text_sensor::TextSensor, cc_ease_version)
  COMFOAIR_ENTITY(text_sensor::TextSensor, last_error)
  COMFOAIR_ENTITY(text_sensor::TextSensor, second_last_error)
  COMFOAIR_ENTITY(text_sensor::TextSensor, third_last_error)
  COMFOAIR_ENTITY(sensor::Sensor, heat_recovery_efficiency)
  COMFOAIR_ENTITY(sensor::Sensor, supply_air_efficiency)
  COMFOAIR_ENTITY(binary_sensor::BinarySensor, l1_switch_input)
  COMFOAIR_ENTITY(binary_sensor::BinarySensor, l2_switch_input)
  COMFOAIR_ENTITY(binary_sensor::BinarySensor, bathroom_switch_input)
  COMFOAIR_ENTITY(binary_sensor::BinarySensor, kitchen_hood_switch_input)
  COMFOAIR_ENTITY(binary_sensor::BinarySensor, external_filter_input)
  COMFOAIR_ENTITY(binary_sensor::BinarySensor, heat_recovery_input)
  COMFOAIR_ENTITY(binary_sensor::BinarySensor, bathroom_switch_2_input)

  // More setters that __init__.py calls

  COMFOAIR_CONTROL(ComfoAirSettingNumber, bathroom_switch_on_delay, numbers_, SETTING_BATHROOM_SWITCH_ON_DELAY)
  COMFOAIR_CONTROL(ComfoAirSettingNumber, bathroom_switch_off_delay, numbers_, SETTING_BATHROOM_SWITCH_OFF_DELAY)
  COMFOAIR_CONTROL(ComfoAirSettingNumber, l1_switch_off_delay, numbers_, SETTING_L1_SWITCH_OFF_DELAY)
  COMFOAIR_CONTROL(ComfoAirSettingNumber, boost_ventilation_time, numbers_, SETTING_BOOST_VENTILATION_TIME)
  COMFOAIR_CONTROL(ComfoAirSettingNumber, filter_warning_interval, numbers_, SETTING_FILTER_WARNING_INTERVAL)
  COMFOAIR_CONTROL(ComfoAirSettingNumber, rf_high_time_short, numbers_, SETTING_RF_HIGH_TIME_SHORT)
  COMFOAIR_CONTROL(ComfoAirSettingNumber, rf_high_time_long, numbers_, SETTING_RF_HIGH_TIME_LONG)
  COMFOAIR_CONTROL(ComfoAirSettingNumber, extractor_hood_switch_off_delay, numbers_,
                   SETTING_EXTRACTOR_HOOD_SWITCH_OFF_DELAY)
  COMFOAIR_CONTROL(ComfoAirSettingNumber, comfort_temperature_number, numbers_, SETTING_COMFORT_TEMPERATURE)
  COMFOAIR_CONTROL(ComfoAirOptionSwitch, preheating_installed, option_switches_, OPTION_PREHEATING)
  COMFOAIR_CONTROL(ComfoAirOptionSwitch, bypass_installed, option_switches_, OPTION_BYPASS)
  COMFOAIR_CONTROL(ComfoAirOptionSwitch, fireplace_installed, option_switches_, OPTION_FIREPLACE)
  COMFOAIR_CONTROL(ComfoAirOptionSwitch, kitchen_hood_installed, option_switches_, OPTION_KITCHEN_HOOD)
  COMFOAIR_CONTROL(ComfoAirOptionSwitch, postheating_installed, option_switches_, OPTION_POSTHEATING)
  COMFOAIR_CONTROL(ComfoAirOptionSwitch, postheating_pwm_mode, option_switches_, OPTION_POSTHEATING_PWM)
  COMFOAIR_CONTROL(ComfoAirOptionSwitch, postheating_speed_up, option_switches_, OPTION_POSTHEATING_SPEED_UP)
  COMFOAIR_CONTROL(ComfoAirOptionSwitch, boost_ventilation, option_switches_, OPTION_BOOST)
  COMFOAIR_CONTROL(ComfoAirOptionSwitch, init_mode, option_switches_, OPTION_INIT)
  COMFOAIR_CONTROL(ComfoAirSettingSelect, type_select, setting_selects_, SELECT_UNIT_TYPE)
  COMFOAIR_CONTROL(ComfoAirSettingSelect, enthalpy_select, setting_selects_, SELECT_ENTHALPY)
  COMFOAIR_CONTROL(ComfoAirSettingSelect, ewt_select, setting_selects_, SELECT_EWT)
  COMFOAIR_CONTROL(ComfoAirSettingSelect, frame_log, setting_selects_, SELECT_FRAME_LOG)
  COMFOAIR_CONTROL(ComfoAirSettingSelect, balance_select, setting_selects_, SELECT_BALANCE)
  COMFOAIR_CONTROL(ComfoAirSettingSelect, frost_protection_select, setting_selects_, SELECT_FROST_PROTECTION)
  COMFOAIR_CONTROL(ComfoAirSettingSelect, rs232_mode_select, setting_selects_, SELECT_RS232_MODE)
  void set_self_test(ComfoAirActionButton *button) { button->attach(this, ACTION_SELF_TEST); }
  void set_settings_reset(ComfoAirActionButton *button) { button->attach(this, ACTION_RESET_SETTINGS); }
  void set_filter_reset(ComfoAirActionButton *button) { button->attach(this, ACTION_RESET_FILTER); }
  void set_error_reset(ComfoAirActionButton *button) { button->attach(this, ACTION_RESET_ERRORS); }
  void set_sync_fan_levels(ComfoAirActionButton *button) { button->attach(this, ACTION_SYNC_FAN_LEVELS); }
  void set_read_all_data(ComfoAirActionButton *button) { button->attach(this, ACTION_READ_ALL_DATA); }
  void set_frame_catalogue(ComfoAirActionButton *button) { button->attach(this, ACTION_FRAME_CATALOGUE); }

#ifdef USE_COMFOAIR_ACCESSORIES
  template <typename ID, typename Entity> void set_accessory(ID id, Entity *entity)
  {
    this->accessories_.set(id, entity);
  }
  void set_accessory(AccessoryNumber id, ComfoAirSettingNumber *entity)
  {
    this->accessories_.set(id, entity);
    entity->attach(this, SETTING_ACCESSORY + static_cast<uint8_t>(id));
  }
  void set_accessory(AccessorySwitch id, ComfoAirOptionSwitch *entity)
  {
    this->accessories_.set(id, entity);
    entity->attach(this, OPTION_ACCESSORY + static_cast<uint8_t>(id));
  }
  void set_accessory(AccessorySelect id, ComfoAirSettingSelect *entity)
  {
    this->accessories_.set(id, entity);
    entity->attach(this, SELECT_ACCESSORY + static_cast<uint8_t>(id));
  }
#endif

  void set_size_select(ComfoAirSizeSelect *control) { this->attach_(this->size_select_, control, 0); }

  void add_key_button(ComfoAirKeyButton *button, uint8_t keys, uint8_t hold)
  {
    button->attach(this, keys);
    button->set_hold(hold);
    this->key_buttons_ = true;
  }
  void set_rs232_modes(const std::vector<uint8_t> &modes) { this->rs232_modes_ = modes; }

#ifdef USE_COMFOAIR_RECORDER
  void set_changed_frame(text_sensor::TextSensor *sensor) { this->recorder_.set_changed_frame(sensor); }
  void set_panel_display(text_sensor::TextSensor *sensor) { this->recorder_.set_panel_display(sensor); }
  void set_panel_room_temperature(sensor::Sensor *sensor) { this->recorder_.set_panel_room_temperature(sensor); }
  void set_panel_version(text_sensor::TextSensor *sensor) { this->recorder_.set_panel_version(sensor); }
  void set_panel_clock(text_sensor::TextSensor *sensor) { this->recorder_.set_panel_clock(sensor); }
  void set_panel_key(text_sensor::TextSensor *sensor) { this->recorder_.set_panel_key(sensor); }
  void set_rf_telegram(text_sensor::TextSensor *sensor) { this->recorder_.set_rf_telegram(sensor); }
  void set_combiflow_exhaust_level(sensor::Sensor *sensor) { this->recorder_.set_combiflow_exhaust_level(sensor); }
  void set_combiflow_filter_full(binary_sensor::BinarySensor *sensor)
  {
    this->recorder_.set_combiflow_filter_full(sensor);
  }
#endif
#ifdef USE_TEXT
  void set_settings_reset_password(ComfoAirPasswordText *text) { this->settings_reset_password_ = text; }
#endif

protected:
  // In flash also on an ESP8266, so it is read with progmem_*. 0xD2 has the temperatures of
  // RES_GET_TEMPERATURE_STATUS too, and tells which sensors are there.
  static constexpr Reply REPLIES[] PROGMEM = {
      {RES_GET_BOOTLOADER_VERSION, 3, &ComfoAirComponent::read_bootloader_version_},
      {RES_GET_FIRMWARE_VERSION, 3, &ComfoAirComponent::read_firmware_version_},
      {RES_GET_CONNECTOR_BOARD_VERSION, 2, &ComfoAirComponent::read_connector_board_version_},
      {RES_GET_INPUTS, 2, &ComfoAirComponent::read_inputs_},
      {RES_GET_FAN_STATUS, 6, &ComfoAirComponent::read_fan_status_},
      {RES_GET_VALVE_STATUS, 4, &ComfoAirComponent::read_valve_status_},
      {RES_GET_TEMPERATURE_STATUS, 4, nullptr},
      {RES_GET_SENSOR_DATA, 1, &ComfoAirComponent::read_enthalpy_temperature_},
      {RES_GET_TIME_DELAY, 8, &ComfoAirComponent::read_time_delays_},
      {RES_GET_VENTILATION_LEVEL, 12, &ComfoAirComponent::read_ventilation_level_},
      {RES_GET_TEMPERATURES, 9, &ComfoAirComponent::read_temperatures_},
      {RES_GET_STATUS, 11, &ComfoAirComponent::read_status_},
      {RES_GET_FAULTS, 9, &ComfoAirComponent::read_faults_},
      {RES_GET_OPERATION_HOURS, 20, &ComfoAirComponent::read_operation_hours_},
      {RES_GET_BYPASS_CONTROL_STATUS, 7, &ComfoAirComponent::read_bypass_control_},
      {RES_GET_PREHEATING_STATUS, 6, &ComfoAirComponent::read_preheating_status_},
  };
};

// Option order from __init__.py: Large (raw 1), Small (raw 2).
inline void ComfoAirSizeSelect::control(size_t index) { this->parent_->set_unit_size(index + 1); }

inline void ComfoAirSettingNumber::control(float value) { this->parent_->set_setting_number_(this->id_, value); }

inline void ComfoAirOptionSwitch::write_state(bool state) { this->parent_->set_option_(this->id_, state); }

inline void ComfoAirSettingSelect::control(size_t index) { this->parent_->set_setting_select_(this->id_, index); }

inline void ComfoAirKeyButton::press_action() { this->parent_->press_keys_(this->id_, this->hold_); }

inline void ComfoAirActionButton::press_action() { this->parent_->press_action_(this->id_); }

} // namespace comfoair
} // namespace esphome
