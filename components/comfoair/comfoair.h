#pragma once

#include "esphome.h"
#include "esphome/components/button/button.h"
#include "esphome/components/climate/climate.h"
#include "esphome/components/climate/climate_mode.h"
#include "esphome/components/climate/climate_traits.h"
#include "esphome/components/number/number.h"
#include "esphome/components/select/select.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/components/text_sensor/text_sensor.h"
#include "esphome/components/uart/uart.h"
#include "esphome/core/component.h"
#include "panel_rx.h"
#include "registers.h"
#ifdef USE_COMFOAIR_CC_EASE_DISPLAY
#include "cc_ease_display.h"
#endif

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace esphome
{
namespace comfoair
{

// These are the possible status of the two receive functions for CA and CS
typedef enum
{
  RX_STATUS_DEFAULT,                   // default (should not happen. coding error?)
  RX_STATUS_RECEIVED_ACK,              // ACK received
  RX_STATUS_RECEIVED_MESSAGE,          // message received
  RX_STATUS_RECEIVED_MESSAGE_WITH_ACK, // checksum-validated panel frame with one nested ACK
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
static constexpr char COMFOAIR_COMPONENT_VERSION[] = "1.2.1";

class ComfoAirComponent;

class ComfoAirSizeSelect : public select::Select
{
public:
  void set_parent(ComfoAirComponent *parent) { this->parent_ = parent; }

protected:
  // SelectCall validates the option and passes its index. The string overload
  // stays Select's own, which maps a valid option to this index overload.
  using select::Select::control;
  void control(size_t index) override;

private:
  ComfoAirComponent *parent_{nullptr};
};

class ComfoAirNumber : public number::Number
{
public:
  void set_parent(ComfoAirComponent *parent) { this->parent_ = parent; }

protected:
  void control(float value) override;

private:
  ComfoAirComponent *parent_{nullptr};
};

class ComfoAirSyncButton : public button::Button
{
public:
  void set_parent(ComfoAirComponent *parent) { this->parent_ = parent; }

protected:
  void press_action() override;

private:
  ComfoAirComponent *parent_{nullptr};
};

class ComfoAirFilterResetButton : public button::Button
{
public:
  void set_parent(ComfoAirComponent *parent) { this->parent_ = parent; }

protected:
  void press_action() override;

private:
  ComfoAirComponent *parent_{nullptr};
};

class ComfoAirErrorResetButton : public button::Button
{
public:
  void set_parent(ComfoAirComponent *parent) { this->parent_ = parent; }

protected:
  void press_action() override;

private:
  ComfoAirComponent *parent_{nullptr};
};

class ComfoAirComponent : public climate::Climate, public PollingComponent, public uart::UARTDevice
{
  friend class ComfoAirSizeSelect;
  friend class ComfoAirNumber;
  friend class ComfoAirSyncButton;
  friend class ComfoAirFilterResetButton;
  friend class ComfoAirErrorResetButton;

public:
  // Poll every 2000ms (previously 600ms)
  ComfoAirComponent() : Climate(), PollingComponent(2000), UARTDevice() {}

  void setup() override
  {
    this->started_at_ = millis();
    // Fan only is the sole supported mode; never publish the default (Off).
    this->mode = climate::CLIMATE_MODE_FAN_ONLY;
    // Climate leaves the target uninitialised. The ventilation-level reply
    // publishes the climate before the first temperature reply, so start unknown.
    this->target_temperature = NAN;
    if (this->component_version_ != nullptr)
      this->component_version_->publish_state(COMFOAIR_COMPONENT_VERSION);
  }

  // Return the traits of this controller.
  climate::ClimateTraits traits() override
  {
    auto traits = climate::ClimateTraits();
    traits.add_feature_flags(climate::CLIMATE_SUPPORTS_CURRENT_TEMPERATURE);
    traits.set_supported_modes({climate::CLIMATE_MODE_FAN_ONLY});
    traits.clear_feature_flags(climate::CLIMATE_REQUIRES_TWO_POINT_TARGET_TEMPERATURE);
    traits.clear_feature_flags(climate::CLIMATE_SUPPORTS_ACTION);
    traits.set_visual_min_temperature(COMFOAIR_MIN_SUPPORTED_TEMP);
    traits.set_visual_max_temperature(COMFOAIR_MAX_SUPPORTED_TEMP);
    traits.set_visual_temperature_step(COMFOAIR_SUPPORTED_TEMP_STEP);
    traits.set_supported_fan_modes({
        climate::CLIMATE_FAN_AUTO,
        climate::CLIMATE_FAN_LOW,
        climate::CLIMATE_FAN_MEDIUM,
        climate::CLIMATE_FAN_HIGH,
        climate::CLIMATE_FAN_QUIET,
    });
    return traits;
  }

  // Override control to change settings of the climate device.
  void control(const climate::ClimateCall &call) override
  {
    if (call.get_fan_mode().has_value())
    {
      int level;

      switch (*call.get_fan_mode())
      {
      case climate::CLIMATE_FAN_HIGH:
        level = 0x04;
        break;
      case climate::CLIMATE_FAN_MEDIUM:
        level = 0x03;
        break;
      case climate::CLIMATE_FAN_LOW:
        level = 0x02;
        break;
      // Absent: fans keep running at the absent percentages, so it is reported
      // as Quiet. Off is still accepted from lambdas written for older versions.
      case climate::CLIMATE_FAN_QUIET:
      case climate::CLIMATE_FAN_OFF:
        level = 0x01;
        break;
      case climate::CLIMATE_FAN_AUTO:
        level = 0x00;
        break;
      case climate::CLIMATE_FAN_ON:
      case climate::CLIMATE_FAN_MIDDLE:
      case climate::CLIMATE_FAN_DIFFUSE:
      default:
        level = -1;
        break;
      }

      if (level >= 0)
      {
        set_level_(level);
      }
    }
    if (call.get_target_temperature().has_value())
    {
      set_comfort_temperature_(*call.get_target_temperature());
    }
  }

  void dump_config() override
  {
    ESP_LOGCONFIG(TAG, "ComfoAir:");
    ESP_LOGCONFIG(TAG, "  Component version: %s", COMFOAIR_COMPONENT_VERSION);
    ESP_LOGCONFIG(TAG, "  Communication timeout: %u ms", static_cast<unsigned>(this->communication_timeout_));
    // LOG_UPDATE_INTERVAL(this);
    // At boot this runs before the unit has answered the version requests;
    // each version is also logged when it arrives.
    if (!this->bootloader_version_received_ && !this->firmware_version_received_ &&
        !this->connector_board_version_received_)
      ESP_LOGCONFIG(TAG, "  Unit versions: not received yet");
    if (this->bootloader_version_received_)
      this->log_bootloader_version_();
    if (this->firmware_version_received_)
      this->log_firmware_version_();
    if (this->connector_board_version_received_)
      this->log_connector_board_version_();
    if (this->has_proxy_uart_)
    {
      ESP_LOGCONFIG(TAG, "  Display proxy UART: enabled (CCEase / ComfoSense)");
    }
  }

  void update() override
  {
    // thk29's CA200 trace: a panel can be busy on every periodic tick yet
    // leave short idle gaps between exchanges. Keep one due polling slot,
    // rather than skip it forever or accumulate a backlog of old polls.
    if (this->has_proxy_uart_ && !this->proxy_poll_ready_())
    {
      this->deferred_poll_ = DeferredPoll::WAITING;
      return;
    }
    // A genuinely idle opportunity may still fail unexpectedly. Keep that
    // slot due for the next periodic tick, not repeated on every loop().
    if (this->has_proxy_uart_)
      this->deferred_poll_ = DeferredPoll::RETRY_NEXT_TICK;

    // Confirm writes using device responses, including rejected or expired writes.
    if (this->refresh_status_)
    {
      if (write_command_(CMD_GET_STATUS, nullptr, 0))
      {
        this->refresh_status_ = false;
        this->deferred_poll_ = DeferredPoll::NONE;
      }
      return;
    }
    if (this->refresh_level_)
    {
      if (write_command_(CMD_GET_VENTILATION_LEVEL, nullptr, 0))
      {
        this->refresh_level_ = false;
        this->deferred_poll_ = DeferredPoll::NONE;
      }
      return;
    }
    if (this->refresh_temperatures_)
    {
      if (write_command_(CMD_GET_TEMPERATURES, nullptr, 0))
      {
        this->refresh_temperatures_ = false;
        this->deferred_poll_ = DeferredPoll::NONE;
      }
      return;
    }

    ESP_LOGD(TAG, "Component update: %d", update_counter_);
    // A slot without configured entities sends nothing and must still advance.
    // Only a send that fails in this update keeps the slot for the next update.
    this->last_command_sent_ = true;
    switch (update_counter_)
    {
    case -4:
      write_command_(CMD_GET_BOOTLOADER_VERSION, nullptr, 0);
      break;
    case -3:
      write_command_(CMD_GET_FIRMWARE_VERSION, nullptr, 0);
      break;
    case -2:
      write_command_(CMD_GET_CONNECTOR_BOARD_VERSION, nullptr, 0);
      break;
    case -1:
      write_command_(CMD_GET_STATUS, nullptr, 0);
      break;
    case 0:
      get_fan_status_();
      break;
    case 1:
      get_valve_status_();
      break;
    case 2:
      get_sensor_data_();
      break;
    case 3:
      get_ventilation_level_();
      break;
    case 4:
      get_temperatures_();
      break;
    case 5:
      get_error_status_();
      break;
    case 6:
      get_bypass_control_status_();
      break;
    case 7:
      get_operation_hours_();
      break;
    case 8:
      get_preheating_status_();
      break;
    case 9:
      get_time_delay_();
      break;
    case 10:
      // Retry a missing status once per sweep without delaying regular telemetry.
      if (!this->status_payload_valid_)
        write_command_(CMD_GET_STATUS, nullptr, 0);
      break;
    default:
      ESP_LOGI(TAG, "Component update: %d", update_counter_);
      break;
    }

    if (!this->last_command_sent_)
    {
      return;
    }

    // A successful request or an empty configured slot consumes the one due
    // update. There is no catch-up burst, even after many missed ticks.
    this->deferred_poll_ = DeferredPoll::NONE;
    update_counter_++;
    if (update_counter_ > 10 || (update_counter_ == 10 && this->status_payload_valid_))
    {
      update_counter_ = 0;
    }
  }

  void loop() override
  {
    this->check_communication_();
    /*
    TX:
    1. Build TX-array:
      - 2 Byte Command
      - 1 Byte Size = amount of data bytes (0...n)
      - 0...n data bytes = payload data (without doubled 0x07 bytes yet)
    2. Calculate and append checksum across TX-array.
    3. transmit function:
      - transmit 2 Byte "START" (0x07 0xF0)
      - transmit TX-array
        - transmit byte 1 to byte 3
        - transmit byte 4 to byte [3.byte + 3] while transmitting each 0x07 twice.
        - transmit byte [3.byte + 4].
      - transmit 2 Byte "STOP" (0x07 0x0F)

    RX:
    1. read uart byte by byte into RX-array
      - search for ACK (0x07 0xF3) -> announce new ACK
      - search for START (0x07 0xF0) and STOP (0x07 0x0F) -> announce new message
    2. remove START, STOP and doubled 0x07 from new RX-array to get clean data.
    3. calculate and verify checksum of new message.
      - send ACK?
    4. process RX data
    */

    if (this->has_proxy_uart_)
    {
      // A synchronous efficiency callback may have occupied this loop while
      // an in-flight reply arrived. Give already-buffered RX one normal read
      // before releasing its owner; no extra grace when nothing has arrived.
      const bool transaction_expired =
          this->bus_owner_ != BusOwner::IDLE && (millis() - this->bus_busy_since_) > BUS_TRANSACTION_TIMEOUT_MS;
      const bool partial_expired = this->bus_owner_ == BusOwner::IDLE && this->caRxIdx_u8 != 0 &&
                                   (millis() - this->last_unit_rx_) > BUS_TRANSACTION_TIMEOUT_MS;
      const bool buffered_after_callback = (transaction_expired || partial_expired) && this->efficiency_resume_rx_ &&
                                           !this->efficiency_resume_used_ && this->available() != 0;
      this->efficiency_resume_rx_ = false;
      if (buffered_after_callback)
        this->efficiency_resume_used_ = true;
      // A partial unit frame blocks the bus (see try_acquire_bus_), so drop it
      // when the transaction times out or when the unit stops sending mid-frame.
      if (transaction_expired && !buffered_after_callback)
      {
        ESP_LOGW(TAG, "Unit bus transaction timeout (owner=%u), releasing", static_cast<unsigned>(this->bus_owner_));
        this->caRxIdx_u8 = 0;
        this->release_bus_();
      }
      else if (partial_expired && !buffered_after_callback)
      {
        ESP_LOGW(TAG, "Dropping incomplete unit frame (%u bytes)", this->caRxIdx_u8);
        this->caRxIdx_u8 = 0;
        this->efficiency_resume_used_ = false;
      }
      this->flush_pending_proxy_command_();
      this->flush_queued_commands_();
      this->service_rx_(this->uart_proxy_, this->proxy_rx_buffer_, &this->proxy_rx_idx_, true);
    }

    this->service_rx_(*this, this->caRxBuffer_au8, &this->caRxIdx_u8, false);
#ifdef USE_COMFOAIR_CC_EASE_DISPLAY
    // Finish forwarding before publishing sensor callbacks.
    this->publish_display_();
#endif
    this->publish_observed_diagnostics_();
    this->publish_efficiencies_();
    this->service_deferred_poll_();
  }

  float get_setup_priority() const override { return setup_priority::DATA; }

  // Unit revision fields and fault history inspired by Juxi98/comfoair-unleashed
  // (GPL-3.0). These diagnostics only observe already received responses.
  void log_bootloader_version_()
  {
    ESP_LOGCONFIG(TAG, "  Bootloader %s", format_unit_version_(this->bootloader_version_, true).c_str());
  }

  void log_firmware_version_()
  {
    ESP_LOGCONFIG(TAG, "  Firmware %s", format_unit_version_(this->firmware_version_, true).c_str());
  }

  void log_connector_board_version_()
  {
    ESP_LOGCONFIG(TAG, "  Connector Board %s", format_unit_version_(this->connector_board_version_, false).c_str());
    const uint8_t *p = this->connector_board_version_;
    if (p[12] != 0 && p[12] != 0xFF)
      ESP_LOGCONFIG(TAG, "  CC-Ease %s", format_panel_version_(p[12]).c_str());
    if (p[13] != 0 && p[13] != 0xFF)
      ESP_LOGCONFIG(TAG, "  CC-Luxe %s", format_panel_version_(p[13]).c_str());
  }

  void reset_errors(void) { reset_errors_(false, true); }

  void reset_filters(void) { reset_errors_(true, false); }

  // Backward-compatible names used by existing YAML configurations.
  void error_reset(void) { reset_errors(); }
  void filter_reset(void) { reset_filters(); }

  void set_uart_component(uart::UARTComponent *parent) { set_uart_parent(parent); }
  void set_proxy_uart_component(uart::UARTComponent *proxy)
  {
    this->uart_proxy_.set_uart_parent(proxy);
    this->has_proxy_uart_ = true;
  }
  bool set_unit_size(uint8_t raw_size);
  void set_size_select(ComfoAirSizeSelect *size_select);

  void set_level(int level) { set_level_(level); }
  void set_comfort_temperature(float temperature) { set_comfort_temperature_(temperature); }
  void set_communication_timeout(uint32_t timeout) { this->communication_timeout_ = timeout; }
  void set_climate_use_supply_air(bool value) { this->climate_use_supply_air_ = value; }
  void set_connected(binary_sensor::BinarySensor *value) { this->connected = value; }
  void set_response_age(sensor::Sensor *value) { this->response_age = value; }

protected:
  enum class DeferredPoll : uint8_t
  {
    NONE,
    WAITING,
    RETRY_NEXT_TICK
  };

  bool proxy_poll_ready_()
  {
    return this->has_proxy_uart_ && this->bus_owner_ == BusOwner::IDLE && !this->proxy_msg_pending_ &&
           this->queued_command_count_ == 0 && !this->in_display_quiet_window_() && !this->efficiency_publishing_ &&
           this->caRxIdx_u8 == 0 && this->proxy_rx_idx_ == 0 && this->available() == 0 &&
           this->uart_proxy_.available() == 0;
  }

  void service_deferred_poll_()
  {
    // Called after forwarding RX/ACKs and publishing observations (which may
    // enqueue existing controls). No poll takes priority over panel traffic or
    // an existing command; no TX until this exact moment is safe.
    if (this->deferred_poll_ == DeferredPoll::WAITING && this->proxy_poll_ready_())
      this->update();
  }

  // --- setter ---

  void reset_errors_(bool filters, bool errors)
  {
    uint8_t reset_cmd[CMD_RESET_AND_SELF_TEST_LENGTH] = {errors ? (uint8_t)1 : (uint8_t)0, 0, 0,
                                                         filters ? (uint8_t)1 : (uint8_t)0};
    send_control_command_(CMD_RESET_AND_SELF_TEST, reset_cmd, sizeof(reset_cmd));
  }

  void set_level_(int level)
  {
    if (level < 0 || level > 4)
    {
      ESP_LOGI(TAG, "Ignoring invalid level request: %i", level);
      return;
    }

    ESP_LOGI(TAG, "Setting level to: %i", level);
    {
      uint8_t command[CMD_SET_LEVEL_LENGTH] = {(uint8_t)level};
      if (send_control_command_(CMD_SET_LEVEL, command, sizeof(command)))
        this->refresh_level_ = true;
    }
  }

  void set_comfort_temperature_(float temperature)
  {
    if (!std::isfinite(temperature) || temperature < COMFOAIR_MIN_SUPPORTED_TEMP ||
        temperature > COMFOAIR_MAX_SUPPORTED_TEMP)
    {
      ESP_LOGI(TAG, "Ignoring invalid temperature request: %.1f", temperature);
      return;
    }

    ESP_LOGI(TAG, "Setting temperature to: %.1f", temperature);
    {
      // Round to the unit's 0.5 degree steps; truncation turned 21.4999 into 21.0.
      uint8_t command[CMD_SET_COMFORT_TEMPERATURE_LENGTH] = {
          static_cast<uint8_t>(lroundf((temperature + 20.0f) * 2.0f))};
      if (send_control_command_(CMD_SET_COMFORT_TEMPERATURE, command, sizeof(command)))
        this->refresh_temperatures_ = true;
    }
  }

  void set_fan_percentages()
  {
    if (!this->fan_levels_valid_)
    {
      ESP_LOGW(TAG, "Retry fan settings after a complete device readback");
      return;
    }
    send_control_command_(CMD_SET_VENTILATION_LEVEL, this->fan_levels_, sizeof(this->fan_levels_));
  }

  void set_fan_percentage_(ComfoAirNumber *entity, float value)
  {
    if (!this->fan_levels_valid_)
    {
      ESP_LOGW(TAG, "Retry fan settings after a complete device readback");
      return;
    }
    if (!std::isfinite(value) || value < 15 || value > 95 || std::floor(value) != value)
    {
      ESP_LOGW(TAG, "Fan change rejected: expected an integer from 15 to 95");
      return;
    }
    ComfoAirNumber *entities[] = {return_air_level_absent, return_air_level_low, return_air_level_medium,
                                  supply_air_level_absent, supply_air_level_low, supply_air_level_medium,
                                  return_air_level_high,   supply_air_level_high};
    for (uint8_t i = 0; i < 8; i++)
    {
      if (entities[i] != entity)
        continue;
      uint8_t candidate[sizeof(this->fan_levels_)];
      memcpy(candidate, this->fan_levels_, sizeof(candidate));
      candidate[i] = static_cast<uint8_t>(value);
      send_control_command_(CMD_SET_VENTILATION_LEVEL, candidate, sizeof(candidate), 1U << i);
      return;
    }
  }

  // --- TX functions ---

  // Build TX-array
  bool write_command_(const uint8_t command, const uint8_t *command_data, uint8_t command_data_length)
  {
    this->last_command_sent_ = false;
    if (command_data_length > MAX_PROTOCOL_DATA_SIZE)
    {
      ESP_LOGW(TAG, "Command 0x%02X payload is too large: %u", command, command_data_length);
      return false;
    }
    // Even without a proxy, an earlier read must not be mistaken for write readback.
    if (command == CMD_SET_VENTILATION_LEVEL && !this->has_proxy_uart_ && this->fan_poll_pending_ &&
        (millis() - this->fan_poll_started_at_) <= BUS_TRANSACTION_TIMEOUT_MS)
    {
      ESP_LOGW(TAG, "Retry fan settings after the current ventilation read finishes");
      return false;
    }
    if (this->has_proxy_uart_ && !this->try_acquire_bus_(BusOwner::ESP))
    {
      ESP_LOGD(TAG, "Unit bus busy, deferring ESP command 0x%02X", command);
      return false;
    }
    this->expected_reply_ = response_for_command_(command);
    if (command == CMD_SET_VENTILATION_LEVEL)
    {
      // A sent write may have succeeded or failed; neither copy is safe to reuse yet.
      this->fan_levels_valid_ = false;
      this->awaiting_fan_readback_request_ = true;
      this->refresh_level_ = true;
    }
    else if (command == CMD_GET_VENTILATION_LEVEL)
    {
      this->awaiting_fan_readback_request_ = false;
      this->fan_poll_pending_ = true;
      this->fan_poll_started_at_ = millis();
    }

    uint8_t message_au8_au8[MAX_MESSAGE_SIZE]{};
    message_au8_au8[0] = 0x00;
    message_au8_au8[1] = command;
    message_au8_au8[2] = command_data_length;
    for (uint8_t idx_u8 = 0; idx_u8 < command_data_length; idx_u8++)
    {
      message_au8_au8[3 + idx_u8] = command_data[idx_u8];
    }
    this->txMessageTo_(*this, message_au8_au8);
    this->last_command_sent_ = true;
    return true;
  }

  void txMessageTo_(uart::UARTDevice &dst, uint8_t message_au8[] /*, tx_serial txPort_en */)
  {
    // add 2 bytes "START"
    // copy "COMMAND" and "SIZE"
    // copy "DATA" and double each 0x07 in data area
    // add "CHECKSUM" and escape it when needed
    // add 2 bytes "STOP"
    // transmit everything to Serial

    ESP_LOGVV(TAG, "TX: cmd: %02X size: %u", message_au8[1], message_au8[2]);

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

  void txACK_(/* tx_serial txPort_en */)
  {
    write_byte(COMMAND_PREFIX);
    write_byte(COMMAND_HEAD_ACK);
    flush();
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
      // "Kommando", "Anzahl Daten" and "Daten"
      sum = sum + message_au8[idx];
      idx++;
    }

    // return only LSB of sum
    return ((uint8_t)sum);
  }

  // --- RX functions ---

  bool escaped_marker_(const uint8_t *buffer, uint8_t index) const
  {
    uint8_t prefixes = 0;
    while (index > 0 && buffer[--index] == COMMAND_PREFIX)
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
      // This has to be the start of a new message.
      //
      // This assumption is true as long as there is no Kommando 0x.. 0x07
      // followed by a size of 0xF0. But afaik the Kommando 0x00 0x07 is of
      // size 3 and other 0x.. 0x07 commands are unknown.
      rxBuffer[0] = 0x07;
      rxBuffer[1] = 0xF0;
      *index_u8 = 2U;
      return_val = RX_STATUS_RECEIVED_START_OF_MESSAGE;
    }
    else if (*index_u8 == 4U && rxBuffer[0] == 0x07 && rxBuffer[1] == 0xF0 && rxBuffer[4] > MAX_PROTOCOL_DATA_SIZE)
    {
      ESP_LOGW(TAG, "RX payload is too large: %u", rxBuffer[4]);
      return_val = RX_STATUS_RECEIVED_INVALID_MESSAGE;
      *index_u8 = 0U;
    }
    else if (*index_u8 >= 7U && rxBuffer[0] == 0x07 && rxBuffer[1] == 0xF0 && rxBuffer[*index_u8 - 1] == 0x07 &&
             rxBuffer[*index_u8] == 0x0F && rx_stop_(rxBuffer, *index_u8))
    {
      // new message received:
      // remove "START" and "STOP" plus
      // eliminate double 0x07 within data area
      const uint8_t checksum_index = isolateRxMessage_(rxBuffer, *index_u8);
      const uint8_t expected_checksum_index = rxBuffer[2] + 3U;

      if (checksum_index != expected_checksum_index)
      {
        ESP_LOGW(TAG, "RX length mismatch for command 0x%02X: expected %u data bytes", rxBuffer[1], rxBuffer[2]);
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

  uint8_t isolateRxMessage_(uint8_t rxBuffer[], uint8_t size)
  {
    // remove "START" (2 bytes)
    // copy "COMMAND" and "SIZE" (3 bytes)
    // copy "DATA" while removing doubled 0x07 in data area if applicable
    // copy "Checksum"
    // remove/ignore "STOP" (2 bytes)
    // return resulting size of array
    uint8_t read_idx_u8 = 2U; // skip/remove/ignore "START"-bytes
    uint8_t write_idx_u8 = 0U;

    // copy "COMAND" and "SIZE"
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

  bool parseRxMessage_(uint8_t *message_au8)
  {
    // message_au8[0] = 0x00
    // message_au8[1] = command byte
    // message_au8[2] = data_length
    // message_au8[3] = first byte of data

    uint8_t msg_command_u8 = message_au8[COMMAND_IDX_MSG_ID - 2]; // -2 because prefix is removed from data
    uint8_t msg_length_u8 = message_au8[COMMAND_IDX_PROTOCOL_LENGTH - 2];
    uint8_t *msg_data = &message_au8[COMMAND_IDX_PROTOCOL_DATA_AREA - 2];

    uint8_t minimum_length;
    switch (msg_command_u8)
    {
    case RES_GET_BOOTLOADER_VERSION:
    case RES_GET_FIRMWARE_VERSION:
      minimum_length = 3;
      break;
    case RES_GET_CONNECTOR_BOARD_VERSION:
      minimum_length = 2;
      break;
    case RES_GET_FAN_STATUS:
      minimum_length = 6;
      break;
    case RES_GET_VALVE_STATUS:
    case RES_GET_TEMPERATURE_STATUS:
      minimum_length = 4;
      break;
    case RES_GET_BYPASS_CONTROL_STATUS:
      minimum_length = 7;
      break;
    case RES_GET_SENSOR_DATA:
      minimum_length = 1;
      break;
    case RES_GET_VENTILATION_LEVEL:
      minimum_length = 12;
      break;
    case RES_GET_FAULTS:
    case RES_GET_TEMPERATURES:
      minimum_length = 9;
      break;
    case RES_GET_STATUS:
      minimum_length = 11;
      break;
    case RES_GET_OPERATION_HOURS:
      minimum_length = 20;
      break;
    case RES_GET_PREHEATING_STATUS:
      minimum_length = 6;
      break;
    case RES_GET_TIME_DELAY:
      minimum_length = 8;
      break;
    default:
      return false;
    }
    if (message_au8[0] != 0 || msg_length_u8 < minimum_length)
    {
      ESP_LOGW(TAG, "Ignoring response 0x%02X with %u data bytes, need %u", msg_command_u8, msg_length_u8,
               minimum_length);
      return false;
    }

    switch (msg_command_u8)
    {
    case RES_GET_BOOTLOADER_VERSION:
      cache_version_(bootloader_version_, msg_data, msg_length_u8, true);
      if (!bootloader_version_received_)
      {
        bootloader_version_received_ = true;
        log_bootloader_version_();
      }
      if (bootloader_version != nullptr)
        this->diagnostic_versions_pending_ |= 0x01;
      break;
    case RES_GET_FIRMWARE_VERSION:
      cache_version_(firmware_version_, msg_data, msg_length_u8, true);
      if (!firmware_version_received_)
      {
        firmware_version_received_ = true;
        log_firmware_version_();
      }
      if (firmware_version != nullptr)
        this->diagnostic_versions_pending_ |= 0x02;
      break;
    case RES_GET_CONNECTOR_BOARD_VERSION:
      cache_version_(connector_board_version_, msg_data, msg_length_u8, false);
      if (!connector_board_version_received_)
      {
        connector_board_version_received_ = true;
        log_connector_board_version_();
      }
      if (connector_board_version != nullptr || cc_ease_version != nullptr || cc_luxe_version != nullptr)
        this->diagnostic_versions_pending_ |= 0x04;
      break;
    case RES_GET_FAN_STATUS:
    {
      if (this->efficiency_enabled_())
      {
        const uint16_t supply_period = static_cast<uint16_t>(msg_data[2] << 8 | msg_data[3]);
        const uint16_t exhaust_period = static_cast<uint16_t>(msg_data[4] << 8 | msg_data[5]);
        this->efficiency_fans_.confirmed = msg_data[0] > 0 && msg_data[0] <= 100 && msg_data[1] > 0 &&
                                           msg_data[1] <= 100 && supply_period != 0 && supply_period != 0xFFFF &&
                                           exhaust_period != 0 && exhaust_period != 0xFFFF;
        this->efficiency_fans_.received_at = millis();
      }
      if (intake_fan_speed != nullptr)
      {
        intake_fan_speed->publish_state(msg_data[0]);
      }
      if (exhaust_fan_speed != nullptr)
      {
        exhaust_fan_speed->publish_state(msg_data[1]);
      }
      if (intake_fan_speed_rpm != nullptr)
      {
        const uint16_t intake_period = static_cast<uint16_t>(msg_data[2] << 8 | msg_data[3]);
        intake_fan_speed_rpm->publish_state(intake_period == 0 ? 0 : static_cast<int>(1875000.0f / intake_period));
      }
      if (exhaust_fan_speed_rpm != nullptr)
      {
        const uint16_t exhaust_period = static_cast<uint16_t>(msg_data[4] << 8 | msg_data[5]);
        exhaust_fan_speed_rpm->publish_state(exhaust_period == 0 ? 0 : static_cast<int>(1875000.0f / exhaust_period));
      }
      break;
    }
    case RES_GET_VALVE_STATUS:
    {
      // 0xFF means unknown, not fully open.
      const uint8_t bypass = msg_data[0];
      if (this->efficiency_enabled_())
      {
        this->efficiency_bypass_.confirmed = bypass == 0;
        this->efficiency_bypass_.received_at = millis();
      }
      if (bypass_valve != nullptr)
      {
        bypass_valve->publish_state(bypass == 0xFF ? NAN : bypass);
      }
      if (bypass_valve_open != nullptr)
      {
        if (bypass == 0xFF)
          bypass_valve_open->invalidate_state();
        else
          bypass_valve_open->publish_state(bypass != 0);
      }
      // Value 2 means unknown; do not publish it as a false closed state.
      if (preheating_state != nullptr && msg_data[1] <= 1)
      {
        preheating_state->publish_state(msg_data[1] == 1);
      }
      if (motor_current_bypass != nullptr)
      {
        motor_current_bypass->publish_state(msg_data[2]);
      }
      if (motor_current_preheating != nullptr)
      {
        motor_current_preheating->publish_state(msg_data[3]);
      }
      break;
    }
    case RES_GET_BYPASS_CONTROL_STATUS:
    {
      if (bypass_factor != nullptr)
      {
        bypass_factor->publish_state(msg_data[2]);
      }
      if (bypass_step != nullptr)
      {
        bypass_step->publish_state(msg_data[3]);
      }
      if (bypass_correction != nullptr)
      {
        bypass_correction->publish_state(msg_data[4]);
      }
      if (summer_mode != nullptr)
      {
        summer_mode->publish_state(msg_data[6] != 0);
      }
      break;
    }
    case RES_GET_TEMPERATURE_STATUS:
    {
      // T1 / outside air
      if (outside_air_temperature != nullptr)
      {
        outside_air_temperature->publish_state((float)msg_data[0] / 2.0f - 20.0f);
      }
      // T2 / supply air
      if (supply_air_temperature != nullptr)
      {
        supply_air_temperature->publish_state((float)msg_data[1] / 2.0f - 20.0f);
      }
      // T3 / return air
      if (return_air_temperature != nullptr)
      {
        return_air_temperature->publish_state((float)msg_data[2] / 2.0f - 20.0f);
      }
      // T4 / exhaust air
      if (exhaust_air_temperature != nullptr)
      {
        exhaust_air_temperature->publish_state((float)msg_data[3] / 2.0f - 20.0f);
      }
      break;
    }
    case RES_GET_SENSOR_DATA:
    {
      if (enthalpy_temperature != nullptr)
      {
        // Status 2 is an enthalpy exchanger without a temperature sensor.
        enthalpy_temperature->publish_state(
            status_payload_valid_ && status_payload_[6] == 1 ? (float)msg_data[0] / 2.0f - 20.0f : NAN);
      }
      break;
    }
    case RES_GET_VENTILATION_LEVEL:
    {
      ESP_LOGD(TAG, "Level %02X", msg_data[8]);
      ESP_LOGV(
          TAG, "Off ab %i - Off zu %i - Low ab %i - Low zu %i - Middle ab %i - Middle zu %i - High ab %i - High zu %i",
          msg_data[0], msg_data[3], msg_data[1], msg_data[4], msg_data[2], msg_data[5], msg_data[10], msg_data[11]);

      if (return_air_level != nullptr)
      {
        return_air_level->publish_state(msg_data[6]);
      }
      if (supply_air_level != nullptr)
      {
        supply_air_level->publish_state(msg_data[7]);
      }

      // Byte from command 0x99 minus 1: Auto=-1, Absent=0, Low=1, Medium=2, High=3.
      if (ventilation_level != nullptr)
      {
        ventilation_level->publish_state(static_cast<int>(msg_data[8]) - 1);
      }

      // Fan Speed. The unit never stops ventilating, so the mode is always
      // Fan only; Absent is the Quiet fan mode, not climate mode Off.
      mode = climate::CLIMATE_MODE_FAN_ONLY;
      switch (msg_data[8])
      {
      case 0x00:
        fan_mode = climate::CLIMATE_FAN_AUTO;
        break;
      case 0x01:
        fan_mode = climate::CLIMATE_FAN_QUIET;
        break;
      case 0x02:
        fan_mode = climate::CLIMATE_FAN_LOW;
        break;
      case 0x03:
        fan_mode = climate::CLIMATE_FAN_MEDIUM;
        break;
      case 0x04:
        fan_mode = climate::CLIMATE_FAN_HIGH;
        break;
      }

      this->fan_poll_pending_ = false;
      if (!this->awaiting_fan_readback_request_)
      {
        const uint8_t indexes[] = {0, 1, 2, 3, 4, 5, 10, 11};
        this->fan_levels_valid_ = true;
        for (uint8_t i = 0; i < 8; i++)
        {
          this->fan_levels_[i] = msg_data[indexes[i]];
          this->fan_levels_valid_ &= this->fan_levels_[i] <= 100;
        }
        this->fan_levels_[8] = 0;
      }

      if (return_air_level_absent != nullptr)
        return_air_level_absent->publish_state(msg_data[0]);
      if (return_air_level_low != nullptr)
        return_air_level_low->publish_state(msg_data[1]);
      if (return_air_level_medium != nullptr)
        return_air_level_medium->publish_state(msg_data[2]);
      if (return_air_level_high != nullptr)
        return_air_level_high->publish_state(msg_data[10]);
      if (supply_air_level_absent != nullptr)
        supply_air_level_absent->publish_state(msg_data[3]);
      if (supply_air_level_low != nullptr)
        supply_air_level_low->publish_state(msg_data[4]);
      if (supply_air_level_medium != nullptr)
        supply_air_level_medium->publish_state(msg_data[5]);
      if (supply_air_level_high != nullptr)
        supply_air_level_high->publish_state(msg_data[11]);

      publish_state();

      // A newer report of an inactive/unknown supply fan vetoes earlier tachometer data.
      if (this->efficiency_enabled_() && msg_data[9] != 1)
        this->efficiency_fans_.confirmed = false;

      // Supply air fan active (1 = active / 0 = inactive)
      if (supply_fan_active != nullptr)
      {
        supply_fan_active->publish_state(msg_data[9] == 1);
      }
      break;
    }
    case RES_GET_FAULTS:
    {
      // EA (byte 9) and high A (byte 13) are optional.
      const uint8_t status = msg_data[8];
      if (filter_status != nullptr)
      {
        filter_status->publish_state(status == 0 ? "Ok" : (status == 1 ? "Full" : "Unknown"));
      }
      if (error_status != nullptr)
        error_status->publish_state(decode_fault_entry_(msg_data, msg_length_u8, 0));
      if (last_error != nullptr || second_last_error != nullptr || third_last_error != nullptr)
      {
        // Store only the defined length. An invalid reply leaves the snapshot
        // untouched; multiple valid replies in a busy cycle coalesce to the latest.
        this->diagnostic_faults_length_ = std::min<size_t>(msg_length_u8, sizeof(this->diagnostic_faults_));
        memcpy(this->diagnostic_faults_, msg_data, this->diagnostic_faults_length_);
      }
      // Keep the binary sensor unknown when the protocol does not report a valid OK/full value.
      if (filter_status_full != nullptr && status <= 1)
      {
        filter_status_full->publish_state(status == 1);
      }
      break;
    }
    case RES_GET_TEMPERATURES:
    {
      if (this->efficiency_enabled_())
      {
        // Use the presence-bearing D2 reply, not the four unqualified values in 0x10.
        this->efficiency_temperature_mask_ = msg_data[5] & 0x0F;
        this->efficiency_temperatures_at_ = millis();
        for (uint8_t i = 0; i < 4; i++)
        {
          this->efficiency_temperatures_[i] = msg_data[1 + i];
          if (msg_data[1 + i] == 0xFF)
            this->efficiency_temperature_mask_ &= ~(1u << i);
        }
      }
      // comfort temperature
      target_temperature = (float)msg_data[0] / 2.0f - 20.0f;

      // T1 / outside air
      if (outside_air_temperature != nullptr && msg_data[5] & 0x01)
      {
        outside_air_temperature->publish_state((float)msg_data[1] / 2.0f - 20.0f);
      }
      // T2 / supply air
      if (supply_air_temperature != nullptr && msg_data[5] & 0x02)
      {
        supply_air_temperature->publish_state((float)msg_data[2] / 2.0f - 20.0f);
      }
      // T3 / return air
      if (return_air_temperature != nullptr && msg_data[5] & 0x04)
      {
        return_air_temperature->publish_state((float)msg_data[3] / 2.0f - 20.0f);
      }
      // T4 / continued air
      if (exhaust_air_temperature != nullptr && msg_data[5] & 0x08)
      {
        exhaust_air_temperature->publish_state((float)msg_data[4] / 2.0f - 20.0f);
      }
      // EWT
      if (ewt_temperature != nullptr && msg_data[5] & 0x10)
      {
        ewt_temperature->publish_state((float)msg_data[6] / 2.0f - 20.0f);
      }
      // reheating
      if (reheating_temperature != nullptr && msg_data[5] & 0x20)
      {
        reheating_temperature->publish_state((float)msg_data[7] / 2.0f - 20.0f);
      }
      // kitchen hood
      if (kitchen_hood_temperature != nullptr && msg_data[5] & 0x40)
      {
        kitchen_hood_temperature->publish_state((float)msg_data[8] / 2.0f - 20.0f);
      }
      const uint8_t source = this->climate_use_supply_air_ ? 2 : 3;
      const uint8_t presence_bit = this->climate_use_supply_air_ ? 0x02 : 0x04;
      current_temperature = (msg_data[5] & presence_bit) ? (float)msg_data[source] / 2.0f - 20.0f : NAN;
      publish_state();
      break;
    }
    case RES_GET_STATUS:
    {
      if (preheating_present != nullptr)
      {
        preheating_present->publish_state(msg_data[0]);
      }

      if (bypass_present != nullptr)
      {
        bypass_present->publish_state(msg_data[1]);
      }

      if (type != nullptr)
      {
        type->publish_state(msg_data[2] == 1 ? "Left" : (msg_data[2] == 2 ? "Right" : "Unknown"));
      }

      publish_size_entities_(msg_data[3]);

      if (options_present != nullptr)
      {
        options_present->publish_state(msg_data[4]);
      }

      if (fireplace_present != nullptr)
      {
        fireplace_present->publish_state(msg_data[4] & 0x01);
      }

      if (kitchen_hood_present != nullptr)
      {
        kitchen_hood_present->publish_state(msg_data[4] & 0x02);
      }

      if (postheating_present != nullptr)
      {
        postheating_present->publish_state(msg_data[4] & 0x04);
      }

      if (postheating_pwm_mode_present != nullptr)
      {
        postheating_pwm_mode_present->publish_state(msg_data[4] & 0x40);
      }

      if (p10_active != nullptr)
      {
        p10_active->publish_state(msg_data[6] & 0x01);
      }

      if (p11_active != nullptr)
      {
        p11_active->publish_state(msg_data[6] & 0x02);
      }

      if (p12_active != nullptr)
      {
        p12_active->publish_state(msg_data[6] & 0x04);
      }

      if (p13_active != nullptr)
      {
        p13_active->publish_state(msg_data[6] & 0x08);
      }

      if (p14_active != nullptr)
      {
        p14_active->publish_state(msg_data[6] & 0x10);
      }

      if (p15_active != nullptr)
      {
        p15_active->publish_state(msg_data[6] & 0x20);
      }

      if (p16_active != nullptr)
      {
        p16_active->publish_state(msg_data[6] & 0x40);
      }

      if (p17_active != nullptr)
      {
        p17_active->publish_state(msg_data[6] & 0x80);
      }

      if (p18_active != nullptr)
      {
        p18_active->publish_state(msg_data[7] & 0x01);
      }

      if (p19_active != nullptr)
      {
        p19_active->publish_state(msg_data[7] & 0x02);
      }

      if (p90_active != nullptr)
      {
        p90_active->publish_state(msg_data[8] & 0x01);
      }

      if (p91_active != nullptr)
      {
        p91_active->publish_state(msg_data[8] & 0x02);
      }

      if (p92_active != nullptr)
      {
        p92_active->publish_state(msg_data[8] & 0x04);
      }

      if (p93_active != nullptr)
      {
        p93_active->publish_state(msg_data[8] & 0x08);
      }

      if (p94_active != nullptr)
      {
        p94_active->publish_state(msg_data[8] & 0x10);
      }

      if (p95_active != nullptr)
      {
        p95_active->publish_state(msg_data[8] & 0x20);
      }

      if (p96_active != nullptr)
      {
        p96_active->publish_state(msg_data[8] & 0x40);
      }

      if (p97_active != nullptr)
      {
        p97_active->publish_state(msg_data[8] & 0x80);
      }

      if (enthalpy_present != nullptr)
      {
        enthalpy_present->publish_state(msg_data[9]);
      }
      if (enthalpy_temperature != nullptr && msg_data[9] != 1)
      {
        enthalpy_temperature->publish_state(NAN);
      }

      if (ewt_present != nullptr)
      {
        ewt_present->publish_state(msg_data[10]);
      }

      if (msg_length_u8 >= 11)
      {
        status_payload_[0] = msg_data[0];
        status_payload_[1] = msg_data[1];
        status_payload_[2] = msg_data[2];
        status_payload_[3] = msg_data[3];
        status_payload_[4] = msg_data[4];
        status_payload_[5] = msg_data[5];
        status_payload_[6] = msg_data[9];
        status_payload_[7] = msg_data[10];
        status_payload_valid_ = true;
      }
      else
      {
        status_payload_valid_ = false;
      }
      break;
    }
    case RES_GET_OPERATION_HOURS:
    {
      if (level0_hours != nullptr)
      {
        level0_hours->publish_state((msg_data[0] << 16) | (msg_data[1] << 8) | msg_data[2]);
      }

      if (level1_hours != nullptr)
      {
        level1_hours->publish_state((msg_data[3] << 16) | (msg_data[4] << 8) | msg_data[5]);
      }

      if (level2_hours != nullptr)
      {
        level2_hours->publish_state((msg_data[6] << 16) | (msg_data[7] << 8) | msg_data[8]);
      }

      if (level3_hours != nullptr)
      {
        level3_hours->publish_state((msg_data[17] << 16) | (msg_data[18] << 8) | msg_data[19]);
      }

      if (frost_protection_hours != nullptr)
      {
        frost_protection_hours->publish_state((msg_data[9] << 8) | msg_data[10]);
      }

      if (bypass_open_hours != nullptr)
      {
        bypass_open_hours->publish_state((msg_data[13] << 8) | msg_data[14]);
      }

      if (preheating_hours != nullptr)
      {
        preheating_hours->publish_state((msg_data[11] << 8) | msg_data[12]);
      }

      if (filter_hours != nullptr)
      {
        filter_hours->publish_state((msg_data[15] << 8) | msg_data[16]);
      }
      break;
    }
    case RES_GET_PREHEATING_STATUS:
    {
      if (this->efficiency_enabled_())
      {
        // Only a confirmed inactive frost guard and preheater are usable.
        this->efficiency_frost_clear_.confirmed = msg_data[1] == 0 && msg_data[2] == 0;
        this->efficiency_frost_clear_.received_at = millis();
      }
      if (preheating_valve != nullptr)
      {
        std::string name_preheating_valve;
        switch (msg_data[0])
        {
        case 0:
          name_preheating_valve = "Closed";
          break;

        case 1:
          name_preheating_valve = "Open";
          break;

        default:
          name_preheating_valve = "Unknown";
          break;
        }
        preheating_valve->publish_state(name_preheating_valve);
      }

      if (frost_protection_active != nullptr)
      {
        frost_protection_active->publish_state(msg_data[1] != 0);
      }

      if (preheating_active != nullptr && msg_data[2] <= 1)
      {
        preheating_active->publish_state(msg_data[2] == 1);
      }

      if (frost_protection_minutes != nullptr)
      {
        frost_protection_minutes->publish_state((msg_data[3] << 8) | msg_data[4]);
      }

      if (frost_protection_level != nullptr)
      {
        std::string name_frost_protection_level;
        switch (msg_data[5])
        {
        case 0:
          name_frost_protection_level = "GuaranteedProtection";
          break;

        case 1:
          name_frost_protection_level = "HighProtection";
          break;

        case 2:
          name_frost_protection_level = "NominalProtection";
          break;

        case 3:
          name_frost_protection_level = "Economy";
          break;

        default:
          name_frost_protection_level = "Unknown";
          break;
        }
        frost_protection_level->publish_state(name_frost_protection_level);
      }
      break;
    }
    case RES_GET_TIME_DELAY:
    {
      if (bathroom_switch_on_delay_minutes != nullptr)
      {
        bathroom_switch_on_delay_minutes->publish_state(msg_data[0]);
      }

      if (bathroom_switch_off_delay_minutes != nullptr)
      {
        bathroom_switch_off_delay_minutes->publish_state(msg_data[1]);
      }

      if (l1_switch_off_delay_minutes != nullptr)
      {
        l1_switch_off_delay_minutes->publish_state(msg_data[2]);
      }

      if (boost_ventilation_minutes != nullptr)
      {
        boost_ventilation_minutes->publish_state(msg_data[3]);
      }

      if (filter_warning_weeks != nullptr)
      {
        filter_warning_weeks->publish_state(msg_data[4]);
      }

      if (rf_high_time_short_minutes != nullptr)
      {
        rf_high_time_short_minutes->publish_state(msg_data[5]);
      }

      if (rf_high_time_long_minutes != nullptr)
      {
        rf_high_time_long_minutes->publish_state(msg_data[6]);
      }

      if (extractor_hood_switch_off_delay_minutes != nullptr)
      {
        extractor_hood_switch_off_delay_minutes->publish_state(msg_data[7]);
      }
      break;
    }
    }
    this->last_valid_response_ = millis();
    this->has_valid_response_ = true;
    if (this->efficiency_enabled_())
    {
      this->efficiency_update_pending_ = true;
      this->efficiency_temperature_pending_ |= msg_command_u8 == RES_GET_TEMPERATURES;
    }
    return true;
  }

  // --- getter ---

  void check_communication_()
  {
    const uint32_t now = millis();
    if (now - this->last_health_check_ < 1000)
      return;
    this->last_health_check_ = now;
    const uint32_t age = now - (this->has_valid_response_ ? this->last_valid_response_ : this->started_at_);
    const bool online = this->has_valid_response_ && age <= this->communication_timeout_;
    if (this->connected != nullptr)
      this->connected->publish_state(online);
    if (this->response_age != nullptr)
      this->response_age->publish_state(this->has_valid_response_ ? age / 1000.0f : NAN);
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
      for (uint8_t i = 0; i < this->queued_command_count_; i++)
      {
        if (this->queued_commands_[i].command != CMD_SET_VENTILATION_LEVEL)
          continue;
        this->remove_queued_command_(i);
        break;
      }
      this->status_payload_valid_ = false;
      sensor::Sensor *measurements[] = {intake_fan_speed,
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
                                        rf_high_time_short_minutes,
                                        rf_high_time_long_minutes,
                                        extractor_hood_switch_off_delay_minutes};
      for (auto *measurement : measurements)
        if (measurement != nullptr)
          measurement->publish_state(NAN);
      this->current_temperature = NAN;
      this->target_temperature = NAN;
      this->publish_state();
    }
  }

  bool safe_to_publish_observation_()
  {
    // Publishing an ESPHome entity may synchronously run a YAML on_value
    // automation that requests a control write. Wait until RX has been
    // mirrored and the existing display-ACK quiet window has ended.
    return !this->has_proxy_uart_ ||
           (this->bus_owner_ == BusOwner::IDLE && this->caRxIdx_u8 == 0 && this->proxy_rx_idx_ == 0 &&
            !this->proxy_msg_pending_ && !this->in_display_quiet_window_() && this->uart_proxy_.available() == 0);
  }

  void publish_observed_diagnostics_()
  {
    if ((this->diagnostic_versions_pending_ == 0 && this->diagnostic_faults_length_ == 0) ||
        !this->safe_to_publish_observation_())
      return;

    const uint8_t versions = this->diagnostic_versions_pending_;
    this->diagnostic_versions_pending_ = 0;
    if ((versions & 0x01) && bootloader_version != nullptr)
      bootloader_version->publish_state(format_unit_version_(bootloader_version_, true));
    if ((versions & 0x02) && firmware_version != nullptr)
      firmware_version->publish_state(format_unit_version_(firmware_version_, true));
    if (versions & 0x04)
    {
      if (connector_board_version != nullptr)
        connector_board_version->publish_state(format_unit_version_(connector_board_version_, false));
      // Bytes 12 and 13 are optional packed revisions, not live panel queries.
      if (cc_ease_version != nullptr)
        cc_ease_version->publish_state(format_panel_version_(connector_board_version_[12]));
      if (cc_luxe_version != nullptr)
        cc_luxe_version->publish_state(format_panel_version_(connector_board_version_[13]));
    }
    const uint8_t length = this->diagnostic_faults_length_;
    this->diagnostic_faults_length_ = 0;
    if (length != 0)
    {
      text_sensor::TextSensor *entries[] = {last_error, second_last_error, third_last_error};
      for (uint8_t i = 0; i < 3; i++)
        if (entries[i] != nullptr)
          entries[i]->publish_state(decode_fault_entry_(this->diagnostic_faults_, length, i + 1));
    }
  }

  // Temperature-ratio estimates inspired by Juxi98/comfoair-unleashed
  // (GPL-3.0). Inputs are independent observations from already-scheduled replies.
  struct EfficiencyConfirmation
  {
    uint32_t received_at{0};
    bool confirmed{false};
  };

  bool efficiency_enabled_() const
  {
    return this->heat_recovery_efficiency != nullptr || this->supply_air_efficiency != nullptr;
  }

  void publish_efficiencies_()
  {
    if (!this->efficiency_enabled_())
      return;
    const uint32_t now = millis();
    if (!this->efficiency_update_pending_ && now - this->efficiency_evaluated_at_ < 1000)
      return;
    this->efficiency_evaluated_at_ = now;
    this->efficiency_update_pending_ = false;
    const bool temperature_update = this->efficiency_temperature_pending_;
    this->efficiency_temperature_pending_ = false;

    // Unlike the last-known version/history snapshots, a live numeric
    // estimate must expire even if continuous proxy traffic keeps it busy.
    // Finish receive/forwarding first, then defer any user callback's ESP
    // write through the existing control queue, never changing RX ownership.
    const bool awaiting_ack = this->in_display_quiet_window_();
    const bool rx_in_progress = this->has_proxy_uart_ && (this->bus_owner_ != BusOwner::IDLE || this->caRxIdx_u8 != 0);
    this->efficiency_publishing_ = true;
    this->update_efficiencies_(now, temperature_update);
    this->efficiency_publishing_ = false;
    if (rx_in_progress && millis() != now)
      this->efficiency_resume_rx_ = true;
    // A user callback could exceed the quiet window. Give the panel its
    // normal ACK opportunity after returning instead of racing that ACK.
    if (awaiting_ack && !this->in_display_quiet_window_())
    {
      const uint32_t resumed_at = millis();
      this->last_display_frame_ = resumed_at != 0 ? resumed_at : UINT32_MAX;
    }
  }

  void update_efficiencies_(uint32_t now, bool temperature_update)
  {
    // Default sweep is 20-22 s; bound each input to one sweep plus modest
    // tolerance, or the user's shorter communication timeout. Unsigned ages
    // also work across millis() wrap; expiration clears the validity flags.
    const uint32_t max_age = std::min<uint32_t>(30000, this->communication_timeout_);
    EfficiencyConfirmation *checks[] = {&this->efficiency_fans_, &this->efficiency_bypass_,
                                        &this->efficiency_frost_clear_};
    bool valid = true;
    for (auto *check : checks)
    {
      if (now - check->received_at > max_age)
        check->confirmed = false;
      valid &= check->confirmed;
    }
    if (now - this->efficiency_temperatures_at_ > max_age)
      this->efficiency_temperature_mask_ = 0;

    // D2 temperatures are all in the same frame and have 0.5 C increments.
    // The offsets cancel in each difference. Do not clamp an implausible
    // ratio or let a too-small/reversed temperature delta look meaningful.
    const uint8_t *t = this->efficiency_temperatures_;
    const int delta = int(t[2]) - int(t[0]);
    valid &= (this->efficiency_temperature_mask_ & 0x05) == 0x05 && delta >= 10;
    auto estimate = [&](uint8_t presence, int change)
    {
      if (!valid || (this->efficiency_temperature_mask_ & presence) == 0 || change < 0 || change > delta)
        return NAN;
      return 100.0f * change / delta;
    };

    auto publish = [&](sensor::Sensor *sensor, float value)
    {
      if (sensor == nullptr)
        return;
      const float previous = sensor->get_raw_state();
      if (temperature_update || (!std::isnan(value) && value != previous) ||
          (std::isnan(value) && !std::isnan(previous)))
        sensor->publish_state(value);
    };

    publish(this->heat_recovery_efficiency, estimate(0x08, int(t[2]) - int(t[3])));
    publish(this->supply_air_efficiency, estimate(0x02, int(t[1]) - int(t[0])));
  }

  template <size_t N> void cache_version_(uint8_t (&version)[N], const uint8_t *data, uint8_t length, bool has_beta)
  {
    // Older/shorter replies are valid but must never retain suffix bytes from
    // a previous full reply. Only decode the complete documented name field.
    const size_t revision_length = has_beta ? 3 : 2;
    memset(version, 0, N);
    memcpy(version, data, std::min<size_t>(length, N));
    if (length < revision_length + 10)
      memset(version + revision_length, 0, 10);
  }

  std::string format_unit_version_(const uint8_t *version, bool has_beta) const
  {
    if (version[0] == 0xFF || version[1] == 0xFF || (has_beta && version[2] == 0xFF))
      return "Unknown";

    // Names are fixed-width ASCII, possibly NUL/FF/space-padded. Do not let
    // an unknown label or serial control character leak into the entity/log.
    const uint8_t *label = version + (has_beta ? 3 : 2);
    std::string name;
    bool ended = false;
    for (size_t i = 0; i < 10; i++)
    {
      uint8_t c = label[i];
      if (c == 0 || c == 0xFF)
        ended = true;
      else if (c < 0x20 || c > 0x7E || (ended && c != ' '))
      {
        name.clear();
        break;
      }
      else if (!ended)
        name += static_cast<char>(c);
    }
    while (!name.empty() && name.back() == ' ')
      name.pop_back();

    char revision[32];
    if (has_beta)
      snprintf(revision, sizeof(revision), "v%u.%02u b%u", static_cast<unsigned>(version[0]),
               static_cast<unsigned>(version[1]), static_cast<unsigned>(version[2]));
    else
      snprintf(revision, sizeof(revision), "v%u.%02u", static_cast<unsigned>(version[0]),
               static_cast<unsigned>(version[1]));
    return name.empty() ? std::string(revision) : name + " " + revision;
  }

  std::string format_panel_version_(uint8_t packed) const
  {
    // Absent and all-ones revisions do not establish an installed panel.
    if (packed == 0 || packed == 0xFF)
      return "Unknown";
    char revision[16];
    snprintf(revision, sizeof(revision), "v%u.%02u", static_cast<unsigned>(packed >> 4),
             static_cast<unsigned>(packed & 0x0F));
    return revision;
  }

  std::string decode_fault_entry_(const uint8_t *data, uint8_t length, uint8_t index) const
  {
    // Index 0 is the live fault; 1..3 are the stored history entries.
    // The parser already enforces a minimum of nine data bytes.
    std::string faults;
    this->append_fault_bits_(faults, data[2 * index], "A", 1);
    this->append_fault_bits_(faults, data[2 * index + 1], "E", 1);
    if (length >= 10 + index)
      this->append_fault_bits_(faults, data[9 + index], "EA", 1);
    if (length >= 14 + index)
      this->append_fault_ahigh_(faults, data[13 + index]);
    return faults.empty() ? "None" : faults;
  }

  void append_fault_bits_(std::string &out, uint8_t bits, const char *prefix, int start_num) const
  {
    for (int i = 0; i < 8; i++)
    {
      if (bits & (1u << i))
      {
        if (!out.empty())
          out += ", ";
        out += prefix;
        out += std::to_string(start_num + i);
      }
    }
  }

  void append_fault_ahigh_(std::string &out, uint8_t bits) const
  {
    for (int i = 0; i < 7; i++)
    {
      if (bits & (1u << i))
      {
        if (!out.empty())
          out += ", ";
        out += "A";
        out += std::to_string(9 + i);
      }
    }
    if (bits & 0x80)
    {
      if (!out.empty())
        out += ", ";
      out += "A0";
    }
  }

  void get_fan_status_()
  {
    if (intake_fan_speed != nullptr || exhaust_fan_speed != nullptr || intake_fan_speed_rpm != nullptr ||
        exhaust_fan_speed_rpm != nullptr)
    {
      ESP_LOGD(TAG, "getting fan status");
      write_command_(CMD_GET_FAN_STATUS, nullptr, 0);
    }
  }

  void get_valve_status_()
  {
    if (bypass_valve != nullptr || bypass_valve_open != nullptr || preheating_state != nullptr ||
        motor_current_bypass != nullptr || motor_current_preheating != nullptr)
    {
      ESP_LOGD(TAG, "getting valve status");
      write_command_(CMD_GET_VALVE_STATUS, nullptr, 0);
    }
  }

  void get_error_status_()
  {
    if (filter_status != nullptr || filter_status_full != nullptr || error_status != nullptr)
    {
      ESP_LOGD(TAG, "getting error status");
      write_command_(CMD_GET_FAULTS, nullptr, 0);
    }
  }

  void get_bypass_control_status_()
  {
    if (bypass_factor != nullptr || bypass_step != nullptr || bypass_correction != nullptr || summer_mode != nullptr)
    {
      ESP_LOGD(TAG, "getting bypass control");
      write_command_(CMD_GET_BYPASS_CONTROL_STATUS, nullptr, 0);
    }
  }

  void get_sensor_data_()
  {
    if (enthalpy_temperature != nullptr)
    {
      ESP_LOGD(TAG, "getting sensor data");
      write_command_(CMD_GET_SENSOR_DATA, nullptr, 0);
    }
  }

  void get_ventilation_level_()
  {
    ESP_LOGD(TAG, "getting ventilation level");
    write_command_(CMD_GET_VENTILATION_LEVEL, nullptr, 0);
  }

  void get_temperatures_()
  {
    ESP_LOGD(TAG, "getting temperatures");
    write_command_(CMD_GET_TEMPERATURES, nullptr, 0);
  }

  void get_operation_hours_()
  {
    ESP_LOGD(TAG, "getting operation hours");
    write_command_(CMD_GET_OPERATION_HOURS, nullptr, 0);
  }

  void get_preheating_status_()
  {
    ESP_LOGD(TAG, "getting preheating status");
    write_command_(CMD_GET_PREHEATING_STATUS, nullptr, 0);
  }

  void get_time_delay_()
  {
    ESP_LOGD(TAG, "getting time delay");
    write_command_(CMD_GET_TIME_DELAY, nullptr, 0);
  }

  void publish_size_entities_(uint8_t raw_size);
  const char *unit_size_text_label_(uint8_t raw_size) const;
  const char *unit_size_option_label_(uint8_t raw_size) const;

  enum class BusOwner : uint8_t
  {
    IDLE = 0,
    ESP = 1,
    PROXY = 2,
  };

  static const uint32_t BUS_TRANSACTION_TIMEOUT_MS = 500;
  static const uint32_t DISPLAY_QUIET_MS = 250;
  static const uint8_t MAX_QUEUED_COMMANDS = 4;
  static const uint8_t MAX_QUEUED_COMMAND_DATA = CMD_SET_VENTILATION_LEVEL_LENGTH;
  static const uint32_t QUEUED_COMMAND_TIMEOUT_MS = 5000;

  struct QueuedCommand
  {
    uint8_t command;
    uint8_t length;
    uint8_t data[MAX_QUEUED_COMMAND_DATA];
    uint8_t fan_edit_mask;
    uint32_t queued_at;
  };

  // Control commands (level, temperature, resets, fan levels, unit size) must
  // not get lost while the display owns the bus. Send them now when possible,
  // or queue them for loop(). Returns false when the command is rejected.
  bool send_control_command_(uint8_t command, const uint8_t *data, uint8_t length, uint8_t fan_edit_mask = 0)
  {
    if (this->queued_command_count_ == 0 && !this->in_display_quiet_window_() &&
        this->write_command_(command, data, length))
      return true;
    if (!this->has_proxy_uart_ || length > MAX_QUEUED_COMMAND_DATA)
      return false;
    for (uint8_t i = 0; i < this->queued_command_count_; i++)
    {
      QueuedCommand &queued = this->queued_commands_[i];
      if (queued.command != command)
        continue;
      // A newer value replaces a queued one. Filter and error reset share the
      // command, so a reset only replaces an identical reset.
      const bool same_payload = queued.length == length && memcmp(queued.data, data, length) == 0;
      if (command != CMD_RESET_AND_SELF_TEST || same_payload)
      {
        queued.length = length;
        if (command == CMD_SET_VENTILATION_LEVEL && (millis() - queued.queued_at) <= QUEUED_COMMAND_TIMEOUT_MS)
        {
          for (uint8_t j = 0; j < 8; j++)
            if (fan_edit_mask & (1U << j))
              queued.data[j] = data[j];
          queued.fan_edit_mask |= fan_edit_mask;
        }
        else
        {
          memcpy(queued.data, data, length);
          queued.fan_edit_mask = fan_edit_mask;
        }
        queued.queued_at = millis();
        ESP_LOGD(TAG, "Unit bus busy, replaced queued command 0x%02X", command);
        return true;
      }
    }
    if (this->queued_command_count_ >= MAX_QUEUED_COMMANDS)
    {
      ESP_LOGW(TAG, "Unit bus busy and command queue full, rejecting command 0x%02X", command);
      return false;
    }
    QueuedCommand &queued = this->queued_commands_[this->queued_command_count_++];
    queued.command = command;
    queued.length = length;
    memcpy(queued.data, data, length);
    queued.fan_edit_mask = fan_edit_mask;
    queued.queued_at = millis();
    ESP_LOGD(TAG, "Unit bus busy, queued command 0x%02X", command);
    return true;
  }

  // Stay quiet briefly after a frame is mirrored, so ESP commands do not land
  // between the unit's ACK and its reply, or before the display's ACK. The
  // display's ACK ends the window (see forward_display_ack_).
  bool in_display_quiet_window_() const
  {
    return this->has_proxy_uart_ && this->last_display_frame_ != 0 &&
           (millis() - this->last_display_frame_) < DISPLAY_QUIET_MS;
  }

  void remove_queued_command_(uint8_t index)
  {
    this->queued_command_count_--;
    if (index < this->queued_command_count_)
      memmove(&this->queued_commands_[index], &this->queued_commands_[index + 1],
              (this->queued_command_count_ - index) * sizeof(QueuedCommand));
  }

  // Send the oldest queued command when the bus is free, one per transaction.
  void flush_queued_commands_()
  {
    while (this->queued_command_count_ != 0)
    {
      const QueuedCommand &next = this->queued_commands_[0];
      const bool expired = (millis() - next.queued_at) > QUEUED_COMMAND_TIMEOUT_MS;
      const bool fan_write = next.command == CMD_SET_VENTILATION_LEVEL;
      const bool missing_baseline = fan_write && !this->fan_levels_valid_;
      if (expired)
        ESP_LOGW(TAG, "Unit bus busy for too long, dropping command 0x%02X", next.command);
      else if (missing_baseline)
        ESP_LOGW(TAG, "Dropping queued fan settings without a complete device baseline");
      else
      {
        if (this->in_display_quiet_window_())
          return;
        uint8_t candidate[sizeof(this->fan_levels_)];
        const uint8_t *data = next.data;
        if (fan_write)
        {
          // Only edited values are queued; preserve other values from the latest readback.
          memcpy(candidate, this->fan_levels_, sizeof(candidate));
          for (uint8_t i = 0; i < 8; i++)
            if (next.fan_edit_mask & (1U << i))
              candidate[i] = next.data[i];
          data = candidate;
        }
        if (!this->write_command_(next.command, data, next.length))
          return;
      }
      this->remove_queued_command_(0);
      if (!expired && !missing_baseline)
        return;
    }
  }

  bool try_acquire_bus_(BusOwner who)
  {
    if (!this->has_proxy_uart_)
      return true;
    if (this->bus_owner_ != BusOwner::IDLE || this->caRxIdx_u8 != 0 ||
        (who == BusOwner::ESP && (this->efficiency_publishing_ || this->proxy_pending_ack_before_message_ ||
                                  (this->proxy_msg_pending_ && this->proxy_pending_is_ack_))))
      return false;
    this->bus_owner_ = who;
    this->bus_busy_since_ = millis();
    this->efficiency_resume_used_ = false;
    return true;
  }

  // Sentinels are outside the one-byte response-code space. An unrecognized
  // 0x33 request shape is forwarded, but cannot claim a reply by that code.
  static constexpr uint16_t PANEL_DATA_REPLY = 0x100;
  static constexpr uint16_t UNMATCHED_PANEL_DATA = 0x101;

  static uint16_t response_for_panel_frame_(const uint8_t *frame)
  {
    if (frame[1] == CMD_GET_DATA && (frame[0] != 0 || frame[2] != 0))
      return UNMATCHED_PANEL_DATA;
    return response_for_command_(frame[1]);
  }

  static uint16_t response_for_command_(uint8_t command)
  {
    switch (command)
    {
    case CMD_GET_BOOTLOADER_VERSION:
    case CMD_GET_FIRMWARE_VERSION:
    case CMD_GET_CONNECTOR_BOARD_VERSION:
    case CMD_GET_INPUTS:
    case CMD_GET_FAN_STATUS:
    case CMD_GET_VALVE_STATUS:
    case CMD_GET_TEMPERATURE_STATUS:
    case CMD_GET_BUTTON_STATUS:
    case CMD_GET_ANALOG_INPUTS:
    case CMD_GET_SENSOR_DATA:
    case CMD_GET_ANALOG_VALUES:
    case CMD_GET_TIME_DELAY:
    case CMD_GET_VENTILATION_LEVEL:
    case CMD_GET_TEMPERATURES:
    case CMD_GET_STATUS:
    case CMD_GET_FAULTS:
    case CMD_GET_OPERATION_HOURS:
    case CMD_GET_BYPASS_CONTROL_STATUS:
    case CMD_GET_PREHEATING_STATUS:
    case CMD_GET_RF_STATUS:
    case CMD_GET_LAST_8_TIMES_PREHEATING:
      return command + 1;
    case CMD_GET_DATA:
      return PANEL_DATA_REPLY;
    case CMD_GET_CC_EASE_PARAMETERS:
    case CMD_CCEASE_BUTTON_STATUS:
      return RES_GET_CC_EASE_PARAMETERS;
    case CMD_GET_RF_COMMAND:
      return RES_GET_RF_COMMAND;
    default:
      return 0;
    }
  }

  bool matches_expected_reply_(const uint8_t *frame) const
  {
    if (this->expected_reply_ == 0)
      return true;
    // A panel 0x0033/0 gets one of several replies, not request+1. Match
    // an exact extended-command/code/length only after wire validation.
    if (this->expected_reply_ == PANEL_DATA_REPLY)
    {
      if (this->bus_owner_ != BusOwner::PROXY || frame[0] != 0)
        return false;
      switch (frame[1])
      {
      case RES_GET_CC_EASE_PARAMETERS: // CA200 display
        return frame[2] == 10;
      case RES_GET_DATA_2: // 0x3E
        return frame[2] == 4;
      case RES_GET_DATA_4: // 0x98
        return frame[2] == 17;
      case RES_GET_DATA_5: // 0x9C
        return frame[2] == 1;
      case RES_GET_DATA_6: // 0xAA
        return frame[2] == 8;
      case RES_GET_DATA_7: // 0xCE
        return frame[2] == 14;
      case RES_GET_DATA_8: // 0xD2
        return frame[2] == 9;
      case RES_GET_DATA_9:  // 0xE0
      case RES_GET_DATA_11: // 0xEC
        return frame[2] == 7;
      case RES_GET_DATA_10: // 0xE2
        return frame[2] == 6;
      default:
        return false;
      }
    }
    if (this->expected_reply_ == RES_GET_CC_EASE_PARAMETERS)
      return frame[0] == 0 && frame[1] == RES_GET_CC_EASE_PARAMETERS && frame[2] == 10;
    if (this->expected_reply_ == RES_GET_RF_COMMAND)
      return frame[0] == 0 && frame[1] == RES_GET_RF_COMMAND && frame[2] == 21;
    return frame[1] == this->expected_reply_;
  }

  void release_bus_()
  {
    this->bus_owner_ = BusOwner::IDLE;
    this->expected_reply_ = 0;
    this->efficiency_resume_used_ = false;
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
    if (this->proxy_pending_is_ack_ || this->proxy_pending_ack_before_message_)
    {
      if (this->bus_owner_ != BusOwner::IDLE || this->caRxIdx_u8 != 0)
        return;
      this->forward_display_ack_();
      if (this->proxy_pending_is_ack_)
      {
        this->proxy_msg_pending_ = false;
        return;
      }
      // A nested ACK and its validated frame are retained separately. The
      // ACK follows the usual panel path; don't lose either while ESP owns
      // the bus. Once ACKed, existing queued controls keep their priority.
      this->proxy_pending_ack_before_message_ = false;
      this->flush_queued_commands_();
    }
    if (!this->try_acquire_bus_(BusOwner::PROXY))
      return;
    this->expected_reply_ = response_for_panel_frame_(this->pending_proxy_msg_);
    this->txMessageTo_(*this, this->pending_proxy_msg_);
    this->proxy_msg_pending_ = false;
  }

  rx_status checkPanelRx_(uint8_t *buf, uint8_t *idx, uint8_t byte)
  {
    switch (panel_rx::feed<MAX_MESSAGE_SIZE>(buf, *idx, byte, MAX_PROTOCOL_DATA_SIZE))
    {
    case panel_rx::Event::ACK:
      return RX_STATUS_RECEIVED_ACK;
    case panel_rx::Event::FRAME:
      return RX_STATUS_RECEIVED_MESSAGE;
    case panel_rx::Event::FRAME_AND_ACK:
      return RX_STATUS_RECEIVED_MESSAGE_WITH_ACK;
    case panel_rx::Event::INVALID:
      return RX_STATUS_RECEIVED_INVALID_MESSAGE;
    default:
      return RX_STATUS_DEFAULT;
    }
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
      const rx_status status =
          from_display ? this->checkPanelRx_(buf, idx, rx_byte_u8) : this->checkRx_(buf, idx, rx_byte_u8);
      switch (status)
      {
      case RX_STATUS_RECEIVED_ACK:
        if (from_display)
        {
          if (this->bus_owner_ == BusOwner::IDLE && this->caRxIdx_u8 == 0)
            this->forward_display_ack_();
          else
          {
            this->proxy_pending_is_ack_ = true;
            this->proxy_pending_ack_before_message_ = false;
            this->proxy_msg_pending_ = true;
          }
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
      case RX_STATUS_RECEIVED_MESSAGE_WITH_ACK:
      case RX_STATUS_RECEIVED_MESSAGE:
        if (from_display)
        {
          memcpy(this->pending_proxy_msg_, buf, MAX_MESSAGE_SIZE);
          this->proxy_pending_is_ack_ = false;
          this->proxy_pending_ack_before_message_ = status == RX_STATUS_RECEIVED_MESSAGE_WITH_ACK;
          // A queued control command goes first, but not ahead of a validated
          // nested panel ACK. A recovered frame remains queued until safe.
          if (!this->proxy_pending_ack_before_message_)
            this->flush_queued_commands_();
          this->proxy_msg_pending_ = true;
          this->flush_pending_proxy_command_();
        }
        else
        {
          if (this->bus_owner_ == BusOwner::ESP || !this->has_proxy_uart_)
            this->txACK_();
          this->parseRxMessage_(buf);
#ifdef USE_COMFOAIR_CC_EASE_DISPLAY
          // Unit RX only, already unescaped/checksummed. Do not treat this
          // passive observation as a poll response or change connection health.
          if ((this->display_raw_ || this->display_text_) && buf[0] == 0 && buf[1] == RES_GET_CC_EASE_PARAMETERS &&
              buf[2] == cc_ease::DISPLAY_SIZE &&
              (!this->display_seen_ || memcmp(this->display_data_, buf + 3, cc_ease::DISPLAY_SIZE) != 0))
          {
            memcpy(this->display_data_, buf + 3, cc_ease::DISPLAY_SIZE);
            this->display_seen_ = true;
            this->display_pending_ = true;
          }
#endif
          if (this->has_proxy_uart_ && this->bus_owner_ != BusOwner::ESP)
          {
            this->txMessageTo_(this->uart_proxy_, buf);
            this->last_display_frame_ = millis();
          }
          if (this->matches_expected_reply_(buf))
          {
            this->release_bus_();
            this->flush_pending_proxy_command_();
          }
        }
        break;
      case RX_STATUS_RECEIVED_INVALID_MESSAGE:
        if (!from_display)
        {
          ESP_LOGW(TAG, "RX: Invalid message (checksum, length or payload limit; from CA350).");
          // A damaged reply cannot complete a pending panel read. Wait for a
          // valid match or the existing transaction timeout; never ACK damage.
          if (this->bus_owner_ == BusOwner::PROXY && this->expected_reply_ != 0)
            break;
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
  bool proxy_pending_ack_before_message_{false};
  bool has_proxy_uart_{false};
  bool last_command_sent_{true};
  DeferredPoll deferred_poll_{DeferredPoll::NONE};
  BusOwner bus_owner_{BusOwner::IDLE};
  uint16_t expected_reply_{0};
  uint32_t bus_busy_since_{0};
  uint32_t last_unit_rx_{0};
  uint32_t last_display_frame_{0};
  QueuedCommand queued_commands_[MAX_QUEUED_COMMANDS]{};
  uint8_t queued_command_count_{0};
  uart::UARTDevice uart_proxy_;
  int8_t update_counter_{-10};
  bool refresh_level_{false};
  bool refresh_temperatures_{false};
  bool refresh_status_{false};
  uint8_t fan_levels_[CMD_SET_VENTILATION_LEVEL_LENGTH]{};
  bool fan_levels_valid_{false};
  bool awaiting_fan_readback_request_{false};
  bool fan_poll_pending_{false};
  uint32_t fan_poll_started_at_{0};
  uint32_t started_at_{0};
  uint32_t last_valid_response_{0};
  uint32_t last_health_check_{0};
  bool bootloader_version_received_{false};
  bool firmware_version_received_{false};
  bool connector_board_version_received_{false};
  uint32_t communication_timeout_{90000};
  bool climate_use_supply_air_{false};
  bool has_valid_response_{false};
  bool communication_timed_out_{false};
  uint8_t status_payload_[8]{0};
  bool status_payload_valid_{false};
  uint8_t current_unit_size_{0};
  ComfoAirSizeSelect *size_select_{nullptr};
  text_sensor::TextSensor *component_version_{nullptr};
#ifdef USE_COMFOAIR_CC_EASE_DISPLAY
  text_sensor::TextSensor *display_raw_{nullptr};
  text_sensor::TextSensor *display_text_{nullptr};
  uint8_t display_data_[cc_ease::DISPLAY_SIZE]{};
  bool display_seen_{false};
  bool display_pending_{false};

  void publish_display_()
  {
    if (!this->display_pending_)
      return;
    // ESPHome on_value callbacks run synchronously. A slow callback must
    // not consume the panel ACK opportunity or overlap an unfinished frame.
    if (!this->safe_to_publish_observation_())
      return;
    this->display_pending_ = false;
    if (this->display_raw_ != nullptr)
    {
      char text[cc_ease::DISPLAY_SIZE * 2 + 1];
      cc_ease::raw_hex(this->display_data_, text);
      this->display_raw_->publish_state(text);
    }
    if (this->display_text_ != nullptr)
    {
      char text[256];
      cc_ease::TextWriter writer(text);
      cc_ease::describe_display(this->display_data_, writer);
      // The blinking colon changes the raw frame, but not the readable time.
      if (!this->display_text_->has_state() || this->display_text_->get_raw_state() != text)
        this->display_text_->publish_state(text);
    }
  }
#endif

  uint8_t bootloader_version_[13]{0};
  uint8_t firmware_version_[13]{0};
  uint8_t connector_board_version_[14]{0};
  uint8_t diagnostic_versions_pending_{0};
  uint8_t diagnostic_faults_length_{0};
  uint8_t diagnostic_faults_[17]{};

  EfficiencyConfirmation efficiency_fans_, efficiency_bypass_, efficiency_frost_clear_;
  uint32_t efficiency_temperatures_at_{0};
  uint8_t efficiency_temperature_mask_{0};
  uint8_t efficiency_temperatures_[4]{};
  uint32_t efficiency_evaluated_at_{0};
  bool efficiency_update_pending_{false};
  bool efficiency_temperature_pending_{false};
  bool efficiency_publishing_{false};
  bool efficiency_resume_rx_{false};
  bool efficiency_resume_used_{false};

public:
  binary_sensor::BinarySensor *connected{nullptr};
  sensor::Sensor *response_age{nullptr};
  text_sensor::TextSensor *type{nullptr};
  text_sensor::TextSensor *size{nullptr};
  text_sensor::TextSensor *filter_status{nullptr};
  text_sensor::TextSensor *error_status{nullptr};
  text_sensor::TextSensor *bootloader_version{nullptr};
  text_sensor::TextSensor *firmware_version{nullptr};
  text_sensor::TextSensor *connector_board_version{nullptr};
  text_sensor::TextSensor *cc_ease_version{nullptr};
  text_sensor::TextSensor *cc_luxe_version{nullptr};
  text_sensor::TextSensor *last_error{nullptr};
  text_sensor::TextSensor *second_last_error{nullptr};
  text_sensor::TextSensor *third_last_error{nullptr};
  binary_sensor::BinarySensor *filter_status_full{nullptr};
  text_sensor::TextSensor *frost_protection_level{nullptr};
  text_sensor::TextSensor *preheating_valve{nullptr};
  sensor::Sensor *intake_fan_speed{nullptr};
  sensor::Sensor *exhaust_fan_speed{nullptr};
  sensor::Sensor *intake_fan_speed_rpm{nullptr};
  sensor::Sensor *exhaust_fan_speed_rpm{nullptr};
  sensor::Sensor *ventilation_level{nullptr};
  sensor::Sensor *outside_air_temperature{nullptr};
  sensor::Sensor *supply_air_temperature{nullptr};
  sensor::Sensor *return_air_temperature{nullptr};
  sensor::Sensor *exhaust_air_temperature{nullptr};
  sensor::Sensor *heat_recovery_efficiency{nullptr};
  sensor::Sensor *supply_air_efficiency{nullptr};
  sensor::Sensor *enthalpy_temperature{nullptr};
  sensor::Sensor *ewt_temperature{nullptr};
  sensor::Sensor *reheating_temperature{nullptr};
  sensor::Sensor *kitchen_hood_temperature{nullptr};
  sensor::Sensor *return_air_level{nullptr};
  sensor::Sensor *supply_air_level{nullptr};
  sensor::Sensor *bypass_factor{nullptr};
  sensor::Sensor *bypass_step{nullptr};
  sensor::Sensor *bypass_correction{nullptr};
  sensor::Sensor *bypass_open_hours{nullptr};
  sensor::Sensor *motor_current_bypass{nullptr};
  sensor::Sensor *motor_current_preheating{nullptr};
  sensor::Sensor *preheating_hours{nullptr};
  sensor::Sensor *level0_hours{nullptr};
  sensor::Sensor *level1_hours{nullptr};
  sensor::Sensor *level2_hours{nullptr};
  sensor::Sensor *level3_hours{nullptr};
  binary_sensor::BinarySensor *frost_protection_active{nullptr};
  sensor::Sensor *frost_protection_hours{nullptr};
  sensor::Sensor *frost_protection_minutes{nullptr};
  sensor::Sensor *filter_hours{nullptr};
  sensor::Sensor *bypass_valve{nullptr};
  binary_sensor::BinarySensor *bypass_present{nullptr};
  binary_sensor::BinarySensor *enthalpy_present{nullptr};
  binary_sensor::BinarySensor *ewt_present{nullptr};
  binary_sensor::BinarySensor *preheating_present{nullptr};
  binary_sensor::BinarySensor *options_present{nullptr};
  binary_sensor::BinarySensor *fireplace_present{nullptr};
  binary_sensor::BinarySensor *kitchen_hood_present{nullptr};
  binary_sensor::BinarySensor *postheating_present{nullptr};
  binary_sensor::BinarySensor *postheating_pwm_mode_present{nullptr};
  binary_sensor::BinarySensor *bypass_valve_open{nullptr};
  binary_sensor::BinarySensor *preheating_state{nullptr};
  binary_sensor::BinarySensor *preheating_active{nullptr};
  binary_sensor::BinarySensor *summer_mode{nullptr};
  binary_sensor::BinarySensor *supply_fan_active{nullptr};
  binary_sensor::BinarySensor *p10_active{nullptr};
  binary_sensor::BinarySensor *p11_active{nullptr};
  binary_sensor::BinarySensor *p12_active{nullptr};
  binary_sensor::BinarySensor *p13_active{nullptr};
  binary_sensor::BinarySensor *p14_active{nullptr};
  binary_sensor::BinarySensor *p15_active{nullptr};
  binary_sensor::BinarySensor *p16_active{nullptr};
  binary_sensor::BinarySensor *p17_active{nullptr};
  binary_sensor::BinarySensor *p18_active{nullptr};
  binary_sensor::BinarySensor *p19_active{nullptr};
  binary_sensor::BinarySensor *p90_active{nullptr};
  binary_sensor::BinarySensor *p91_active{nullptr};
  binary_sensor::BinarySensor *p92_active{nullptr};
  binary_sensor::BinarySensor *p93_active{nullptr};
  binary_sensor::BinarySensor *p94_active{nullptr};
  binary_sensor::BinarySensor *p95_active{nullptr};
  binary_sensor::BinarySensor *p96_active{nullptr};
  binary_sensor::BinarySensor *p97_active{nullptr};
  sensor::Sensor *bathroom_switch_on_delay_minutes{nullptr};
  sensor::Sensor *bathroom_switch_off_delay_minutes{nullptr};
  sensor::Sensor *l1_switch_off_delay_minutes{nullptr};
  sensor::Sensor *boost_ventilation_minutes{nullptr};
  sensor::Sensor *filter_warning_weeks{nullptr};
  sensor::Sensor *rf_high_time_short_minutes{nullptr};
  sensor::Sensor *rf_high_time_long_minutes{nullptr};
  sensor::Sensor *extractor_hood_switch_off_delay_minutes{nullptr};
  ComfoAirNumber *return_air_level_absent{nullptr};
  ComfoAirNumber *return_air_level_low{nullptr};
  ComfoAirNumber *return_air_level_medium{nullptr};
  ComfoAirNumber *return_air_level_high{nullptr};
  ComfoAirNumber *supply_air_level_absent{nullptr};
  ComfoAirNumber *supply_air_level_low{nullptr};
  ComfoAirNumber *supply_air_level_medium{nullptr};
  ComfoAirNumber *supply_air_level_high{nullptr};
  ComfoAirSyncButton *sync_button_{nullptr};
  ComfoAirFilterResetButton *filter_reset_button_{nullptr};
  ComfoAirErrorResetButton *error_reset_button_{nullptr};

  // public functions

#ifdef USE_COMFOAIR_CC_EASE_DISPLAY
  void set_cc_ease_display_raw(text_sensor::TextSensor *sensor) { this->display_raw_ = sensor; }
  void set_cc_ease_display(text_sensor::TextSensor *sensor) { this->display_text_ = sensor; }
#endif
  void set_component_version(text_sensor::TextSensor *version) { this->component_version_ = version; }
  void set_type(text_sensor::TextSensor *type) { this->type = type; };
  void set_size(text_sensor::TextSensor *size) { this->size = size; };
  void set_intake_fan_speed(sensor::Sensor *intake_fan_speed) { this->intake_fan_speed = intake_fan_speed; };
  void set_exhaust_fan_speed(sensor::Sensor *exhaust_fan_speed) { this->exhaust_fan_speed = exhaust_fan_speed; };
  void set_intake_fan_speed_rpm(sensor::Sensor *intake_fan_speed_rpm)
  {
    this->intake_fan_speed_rpm = intake_fan_speed_rpm;
    this->intake_fan_speed_rpm->set_accuracy_decimals(0);
  };
  void set_exhaust_fan_speed_rpm(sensor::Sensor *exhaust_fan_speed_rpm)
  {
    this->exhaust_fan_speed_rpm = exhaust_fan_speed_rpm;
    this->exhaust_fan_speed_rpm->set_accuracy_decimals(0);
  };
  void set_ventilation_level(sensor::Sensor *ventilation_level) { this->ventilation_level = ventilation_level; };
  void set_bypass_valve(sensor::Sensor *bypass_valve) { this->bypass_valve = bypass_valve; };
  void set_bypass_present(binary_sensor::BinarySensor *bypass_present) { this->bypass_present = bypass_present; };
  void set_enthalpy_present(binary_sensor::BinarySensor *enthalpy_present)
  {
    this->enthalpy_present = enthalpy_present;
  };
  void set_ewt_present(binary_sensor::BinarySensor *ewt_present) { this->ewt_present = ewt_present; };
  void set_preheating_present(binary_sensor::BinarySensor *preheating_present)
  {
    this->preheating_present = preheating_present;
  };
  void set_options_present(binary_sensor::BinarySensor *options_present) { this->options_present = options_present; };
  void set_fireplace_present(binary_sensor::BinarySensor *fireplace_present)
  {
    this->fireplace_present = fireplace_present;
  };
  void set_kitchen_hood_present(binary_sensor::BinarySensor *kitchen_hood_present)
  {
    this->kitchen_hood_present = kitchen_hood_present;
  };
  void set_postheating_present(binary_sensor::BinarySensor *postheating_present)
  {
    this->postheating_present = postheating_present;
  };
  void set_postheating_pwm_mode_present(binary_sensor::BinarySensor *postheating_pwm_mode_present)
  {
    this->postheating_pwm_mode_present = postheating_pwm_mode_present;
  };
  void set_bypass_valve_open(binary_sensor::BinarySensor *bypass_valve_open)
  {
    this->bypass_valve_open = bypass_valve_open;
  };
  void set_preheating_state(binary_sensor::BinarySensor *preheating_state)
  {
    this->preheating_state = preheating_state;
  };
  void set_preheating_active(binary_sensor::BinarySensor *preheating_active)
  {
    this->preheating_active = preheating_active;
  };
  void set_outside_air_temperature(sensor::Sensor *outside_air_temperature)
  {
    this->outside_air_temperature = outside_air_temperature;
  };
  void set_supply_air_temperature(sensor::Sensor *supply_air_temperature)
  {
    this->supply_air_temperature = supply_air_temperature;
  };
  void set_return_air_temperature(sensor::Sensor *return_air_temperature)
  {
    this->return_air_temperature = return_air_temperature;
  };
  void set_exhaust_air_temperature(sensor::Sensor *exhaust_air_temperature)
  {
    this->exhaust_air_temperature = exhaust_air_temperature;
  };
  void set_heat_recovery_efficiency(sensor::Sensor *sensor) { this->heat_recovery_efficiency = sensor; }
  void set_supply_air_efficiency(sensor::Sensor *sensor) { this->supply_air_efficiency = sensor; }
  void set_enthalpy_temperature(sensor::Sensor *enthalpy_temperature)
  {
    this->enthalpy_temperature = enthalpy_temperature;
  };
  void set_ewt_temperature(sensor::Sensor *ewt_temperature) { this->ewt_temperature = ewt_temperature; };
  void set_reheating_temperature(sensor::Sensor *reheating_temperature)
  {
    this->reheating_temperature = reheating_temperature;
  };
  void set_kitchen_hood_temperature(sensor::Sensor *kitchen_hood_temperature)
  {
    this->kitchen_hood_temperature = kitchen_hood_temperature;
  };
  void set_return_air_level(sensor::Sensor *return_air_level) { this->return_air_level = return_air_level; };
  void set_supply_air_level(sensor::Sensor *supply_air_level) { this->supply_air_level = supply_air_level; };
  void set_supply_fan_active(binary_sensor::BinarySensor *supply_fan_active)
  {
    this->supply_fan_active = supply_fan_active;
  };
  void set_filter_status(text_sensor::TextSensor *filter_status) { this->filter_status = filter_status; };
  void set_filter_status_full(binary_sensor::BinarySensor *filter_status_full)
  {
    this->filter_status_full = filter_status_full;
  };
  void set_bypass_factor(sensor::Sensor *bypass_factor) { this->bypass_factor = bypass_factor; };
  void set_bypass_step(sensor::Sensor *bypass_step) { this->bypass_step = bypass_step; };
  void set_bypass_correction(sensor::Sensor *bypass_correction) { this->bypass_correction = bypass_correction; };
  void set_bypass_open_hours(sensor::Sensor *bypass_open_hours) { this->bypass_open_hours = bypass_open_hours; };
  void set_motor_current_bypass(sensor::Sensor *motor_current_bypass)
  {
    this->motor_current_bypass = motor_current_bypass;
  };
  void set_motor_current_preheating(sensor::Sensor *motor_current_preheating)
  {
    this->motor_current_preheating = motor_current_preheating;
  };
  void set_preheating_hours(sensor::Sensor *preheating_hours) { this->preheating_hours = preheating_hours; };
  void set_preheating_valve(text_sensor::TextSensor *preheating_valve) { this->preheating_valve = preheating_valve; };
  void set_level0_hours(sensor::Sensor *level0_hours) { this->level0_hours = level0_hours; };
  void set_level1_hours(sensor::Sensor *level1_hours) { this->level1_hours = level1_hours; };
  void set_level2_hours(sensor::Sensor *level2_hours) { this->level2_hours = level2_hours; };
  void set_level3_hours(sensor::Sensor *level3_hours) { this->level3_hours = level3_hours; };
  void set_frost_protection_active(binary_sensor::BinarySensor *frost_protection_active)
  {
    this->frost_protection_active = frost_protection_active;
  };
  void set_frost_protection_hours(sensor::Sensor *frost_protection_hours)
  {
    this->frost_protection_hours = frost_protection_hours;
  };
  void set_frost_protection_minutes(sensor::Sensor *frost_protection_minutes)
  {
    this->frost_protection_minutes = frost_protection_minutes;
  };
  void set_frost_protection_level(text_sensor::TextSensor *frost_protection_level)
  {
    this->frost_protection_level = frost_protection_level;
  };
  void set_filter_hours(sensor::Sensor *filter_hours) { this->filter_hours = filter_hours; };
  void set_summer_mode(binary_sensor::BinarySensor *summer_mode) { this->summer_mode = summer_mode; };
  void set_p10_active(binary_sensor::BinarySensor *p10_active) { this->p10_active = p10_active; };
  void set_p11_active(binary_sensor::BinarySensor *p11_active) { this->p11_active = p11_active; };
  void set_p12_active(binary_sensor::BinarySensor *p12_active) { this->p12_active = p12_active; };
  void set_p13_active(binary_sensor::BinarySensor *p13_active) { this->p13_active = p13_active; };
  void set_p14_active(binary_sensor::BinarySensor *p14_active) { this->p14_active = p14_active; };
  void set_p15_active(binary_sensor::BinarySensor *p15_active) { this->p15_active = p15_active; };
  void set_p16_active(binary_sensor::BinarySensor *p16_active) { this->p16_active = p16_active; };
  void set_p17_active(binary_sensor::BinarySensor *p17_active) { this->p17_active = p17_active; };
  void set_p18_active(binary_sensor::BinarySensor *p18_active) { this->p18_active = p18_active; };
  void set_p19_active(binary_sensor::BinarySensor *p19_active) { this->p19_active = p19_active; };
  void set_p90_active(binary_sensor::BinarySensor *p90_active) { this->p90_active = p90_active; };
  void set_p91_active(binary_sensor::BinarySensor *p91_active) { this->p91_active = p91_active; };
  void set_p92_active(binary_sensor::BinarySensor *p92_active) { this->p92_active = p92_active; };
  void set_p93_active(binary_sensor::BinarySensor *p93_active) { this->p93_active = p93_active; };
  void set_p94_active(binary_sensor::BinarySensor *p94_active) { this->p94_active = p94_active; };
  void set_p95_active(binary_sensor::BinarySensor *p95_active) { this->p95_active = p95_active; };
  void set_p96_active(binary_sensor::BinarySensor *p96_active) { this->p96_active = p96_active; };
  void set_p97_active(binary_sensor::BinarySensor *p97_active) { this->p97_active = p97_active; };
  void set_bathroom_switch_on_delay_minutes(sensor::Sensor *bathroom_switch_on_delay_minutes)
  {
    this->bathroom_switch_on_delay_minutes = bathroom_switch_on_delay_minutes;
  };
  void set_bathroom_switch_off_delay_minutes(sensor::Sensor *bathroom_switch_off_delay_minutes)
  {
    this->bathroom_switch_off_delay_minutes = bathroom_switch_off_delay_minutes;
  };
  void set_l1_switch_off_delay_minutes(sensor::Sensor *l1_switch_off_delay_minutes)
  {
    this->l1_switch_off_delay_minutes = l1_switch_off_delay_minutes;
  };
  void set_boost_ventilation_minutes(sensor::Sensor *boost_ventilation_minutes)
  {
    this->boost_ventilation_minutes = boost_ventilation_minutes;
  };
  void set_filter_warning_weeks(sensor::Sensor *filter_warning_weeks)
  {
    this->filter_warning_weeks = filter_warning_weeks;
  };
  void set_rf_high_time_short_minutes(sensor::Sensor *rf_high_time_short_minutes)
  {
    this->rf_high_time_short_minutes = rf_high_time_short_minutes;
  };
  void set_rf_high_time_long_minutes(sensor::Sensor *rf_high_time_long_minutes)
  {
    this->rf_high_time_long_minutes = rf_high_time_long_minutes;
  };
  void set_extractor_hood_switch_off_delay_minutes(sensor::Sensor *extractor_hood_switch_off_delay_minutes)
  {
    this->extractor_hood_switch_off_delay_minutes = extractor_hood_switch_off_delay_minutes;
  };
  void set_return_air_level_absent(ComfoAirNumber *number)
  {
    this->return_air_level_absent = number;
    if (number != nullptr)
      number->set_parent(this);
  }
  void set_return_air_level_low(ComfoAirNumber *number)
  {
    this->return_air_level_low = number;
    if (number != nullptr)
      number->set_parent(this);
  }
  void set_return_air_level_medium(ComfoAirNumber *number)
  {
    this->return_air_level_medium = number;
    if (number != nullptr)
      number->set_parent(this);
  }
  void set_return_air_level_high(ComfoAirNumber *number)
  {
    this->return_air_level_high = number;
    if (number != nullptr)
      number->set_parent(this);
  }
  void set_supply_air_level_absent(ComfoAirNumber *number)
  {
    this->supply_air_level_absent = number;
    if (number != nullptr)
      number->set_parent(this);
  }
  void set_supply_air_level_low(ComfoAirNumber *number)
  {
    this->supply_air_level_low = number;
    if (number != nullptr)
      number->set_parent(this);
  }
  void set_supply_air_level_medium(ComfoAirNumber *number)
  {
    this->supply_air_level_medium = number;
    if (number != nullptr)
      number->set_parent(this);
  }
  void set_supply_air_level_high(ComfoAirNumber *number)
  {
    this->supply_air_level_high = number;
    if (number != nullptr)
      number->set_parent(this);
  }
  void set_sync_fan_levels(ComfoAirSyncButton *button)
  {
    this->sync_button_ = button;
    if (button != nullptr)
      button->set_parent(this);
  }
  void set_error_status(text_sensor::TextSensor *sensor) { this->error_status = sensor; }
  void set_bootloader_version(text_sensor::TextSensor *sensor) { this->bootloader_version = sensor; }
  void set_firmware_version(text_sensor::TextSensor *sensor) { this->firmware_version = sensor; }
  void set_connector_board_version(text_sensor::TextSensor *sensor) { this->connector_board_version = sensor; }
  void set_cc_ease_version(text_sensor::TextSensor *sensor) { this->cc_ease_version = sensor; }
  void set_cc_luxe_version(text_sensor::TextSensor *sensor) { this->cc_luxe_version = sensor; }
  void set_last_error(text_sensor::TextSensor *sensor) { this->last_error = sensor; }
  void set_second_last_error(text_sensor::TextSensor *sensor) { this->second_last_error = sensor; }
  void set_third_last_error(text_sensor::TextSensor *sensor) { this->third_last_error = sensor; }
  void set_filter_reset(ComfoAirFilterResetButton *button)
  {
    this->filter_reset_button_ = button;
    if (button != nullptr)
      button->set_parent(this);
  }
  void set_error_reset(ComfoAirErrorResetButton *button)
  {
    this->error_reset_button_ = button;
    if (button != nullptr)
      button->set_parent(this);
  }
};

inline const char *ComfoAirComponent::unit_size_text_label_(uint8_t raw_size) const
{
  switch (raw_size)
  {
  case 1:
    return "Large";
  case 2:
    return "Small";
  default:
    return "Unknown";
  }
}

inline const char *ComfoAirComponent::unit_size_option_label_(uint8_t raw_size) const
{
  switch (raw_size)
  {
  case 1:
    return "Large";
  case 2:
    return "Small";
  default:
    return nullptr;
  }
}

inline void ComfoAirComponent::publish_size_entities_(uint8_t raw_size)
{
  current_unit_size_ = raw_size;
  if (size != nullptr)
  {
    size->publish_state(unit_size_text_label_(raw_size));
  }
  if (size_select_ != nullptr)
  {
    if (const char *option = unit_size_option_label_(raw_size))
    {
      size_select_->publish_state(option);
    }
    else
    {
      ESP_LOGW(TAG, "Unsupported unit size value: %u", raw_size);
    }
  }
}

inline bool ComfoAirComponent::set_unit_size(uint8_t raw_size)
{
  if (raw_size != 1 && raw_size != 2)
  {
    ESP_LOGW(TAG, "Ignoring invalid unit size request: %u", raw_size);
    return false;
  }

  if (!status_payload_valid_)
  {
    ESP_LOGW(TAG, "Unit size cannot be changed before initial status is received");
    publish_size_entities_(current_unit_size_);
    return false;
  }

  uint8_t payload[sizeof(status_payload_)];
  memcpy(payload, status_payload_, sizeof(status_payload_));
  payload[3] = raw_size;

  ESP_LOGI(TAG, "Setting unit size to %s", unit_size_text_label_(raw_size));
  if (!send_control_command_(CMD_SET_STATUS, payload, sizeof(payload)))
  {
    publish_size_entities_(current_unit_size_);
    return false;
  }

  this->refresh_status_ = true;

  return true;
}

inline void ComfoAirComponent::set_size_select(ComfoAirSizeSelect *size_select)
{
  this->size_select_ = size_select;
  if (this->size_select_ != nullptr)
  {
    this->size_select_->set_parent(this);
    if (const char *option = this->unit_size_option_label_(this->current_unit_size_))
    {
      this->size_select_->publish_state(option);
    }
  }
}

inline void ComfoAirSizeSelect::control(size_t index)
{
  if (this->parent_ == nullptr)
  {
    ESP_LOGW(TAG, "Unit size select has no parent component configured");
    return;
  }

  // Option order from __init__.py: Large (raw 1), Small (raw 2).
  uint8_t raw_size = 0;
  switch (index)
  {
  case 0:
    raw_size = 1;
    break;
  case 1:
    raw_size = 2;
    break;
  default:
    ESP_LOGW(TAG, "Unit size select index %zu not supported", index);
    return;
  }

  if (!this->parent_->set_unit_size(raw_size))
  {
    if (const char *current_option = this->parent_->unit_size_option_label_(this->parent_->current_unit_size_))
    {
      this->publish_state(current_option);
    }
  }
}

inline void ComfoAirNumber::control(float value)
{
  if (this->parent_ != nullptr)
  {
    this->parent_->set_fan_percentage_(this, value);
  }
}

inline void ComfoAirSyncButton::press_action()
{
  if (this->parent_ != nullptr)
  {
    this->parent_->set_fan_percentages();
  }
}

inline void ComfoAirFilterResetButton::press_action()
{
  if (this->parent_ != nullptr)
    this->parent_->filter_reset();
}

inline void ComfoAirErrorResetButton::press_action()
{
  if (this->parent_ != nullptr)
    this->parent_->error_reset();
}

} // namespace comfoair
} // namespace esphome
