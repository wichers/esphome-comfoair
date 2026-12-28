#pragma once

// New in ComfoAir Unleashed (GPL-3.0).
//
// Records the traffic on the ComfoAir serial line in the log, in a catalogue
// of every message seen and in a few entities, and asks the unit for all of
// its data once. Built only when one of its options is configured.

#include "esphome/components/binary_sensor/binary_sensor.h"
#include "esphome/components/sensor/sensor.h"
#include "esphome/components/text_sensor/text_sensor.h"
#include "esphome/core/defines.h"
#include "esphome/core/hal.h"
#include "esphome/core/log.h"
#include "esphome/core/util.h"
#ifdef USE_NETWORK
#include "esphome/components/network/util.h"
#endif
#include "frames.h"

#include <algorithm>
#include <string>
#include <vector>

namespace esphome
{
namespace comfoair
{

// What the frame log prints. Must match the options in __init__.py.
enum FrameLogMode : uint8_t
{
  FRAME_LOG_DISABLED = 0,
  FRAME_LOG_CHANGES = 1, // messages that are new or differ from the last one
  FRAME_LOG_ALL = 2,
};

#ifdef USE_COMFOAIR_RECORDER

// Its own tag, so a log viewer can show the frames alone.
static const char *const FRAME_TAG = "comfoair.frames";

// What is known about one message of one sender.
struct FrameRecord
{
  static const uint8_t MAX_DATA = 32;

  FrameSource source;
  uint8_t command;
  uint8_t length; // of the last payload; only MAX_DATA bytes of it are kept
  uint8_t data[MAX_DATA];
  bool echo_expected;     // sent by the ESP, not heard on the tap yet
  bool start_value;       // the next one counts as new
  uint32_t changed_bytes; // bit n is set once byte n has changed
  uint32_t count;
  uint32_t changes;
  uint32_t last_seen; // milliseconds
};

struct DamagedRecord
{
  static const uint8_t MAX_DATA = 40;

  FrameSource source;
  uint8_t length; // bytes received; only MAX_DATA of them are kept
  uint8_t data[MAX_DATA];
  const char *reason;
  uint32_t at;
  uint32_t since_sent; // milliseconds since the ESP last sent a frame
};

class FrameCatalogue
{
public:
  static const uint8_t MAX_RECORDS = 96;
  static const uint8_t MAX_DAMAGED = 16;

  // Count a message. Returns true when it is new, wanted as a start value or its
  // data differs from the last one. What blinks is not a change: the colon of the
  // display and the bit for it in the panel's keys.
  bool add(FrameSource source, uint8_t command, const uint8_t *data, uint8_t length, uint32_t now)
  {
    const uint8_t kept = length < FrameRecord::MAX_DATA ? length : FrameRecord::MAX_DATA;
    FrameRecord *record = this->find_(source, command);
    const bool added = record == nullptr;
    if (added)
    {
      if (this->records_.size() >= MAX_RECORDS)
        return true;
      this->records_.push_back({});
      record = &this->records_.back();
      record->source = source;
      record->command = command;
      record->length = length;
    }
    bool changed = added || record->length != length;
    for (uint8_t i = 0; i < kept && !added; i++)
    {
      uint8_t ignored = 0x00;
      if (command == CMD_SET_DISPLAY && i == 0)
        ignored = 0x80;
      else if (command == CMD_CCEASE_BUTTON_STATUS && i == 6)
        ignored = 0x01;
      if (((record->data[i] ^ data[i]) & ~ignored) != 0)
      {
        record->changed_bytes |= 1u << i;
        changed = true;
      }
    }
    for (uint8_t i = 0; i < kept; i++)
      record->data[i] = data[i];
    record->length = length;
    record->count++;
    record->changes += changed && !added;
    record->last_seen = now;
    changed |= record->start_value;
    record->start_value = false;
    return changed;
  }

  // Take the next message of each kind as new. The ESP's requests without data say nothing.
  void want_start_values()
  {
    for (FrameRecord &record : this->records_)
      record.start_value = record.source != FrameSource::ESP || record.length != 0;
  }

  // A tap on the wire to the unit also hears each frame of the ESP, once and
  // right away. The panel can send the same request soon after.
  void expect_echo(uint8_t command)
  {
    if (FrameRecord *record = this->find_(FrameSource::ESP, command))
      record->echo_expected = true;
  }
  bool take_echo(uint8_t command, const uint8_t *data, uint8_t length, uint32_t now)
  {
    FrameRecord *record = this->find_(FrameSource::ESP, command);
    if (record == nullptr || !record->echo_expected || now - record->last_seen >= ECHO_MS || record->length != length ||
        length > FrameRecord::MAX_DATA || memcmp(record->data, data, length) != 0)
      return false;
    record->echo_expected = false;
    return true;
  }

  void add_damaged(FrameSource source, const uint8_t *data, uint8_t length, const char *reason, uint32_t now,
                   uint32_t since_sent)
  {
    if (this->damaged_.size() == MAX_DAMAGED)
      this->damaged_.erase(this->damaged_.begin());
    this->damaged_.push_back({});
    DamagedRecord &record = this->damaged_.back();
    record.source = source;
    record.length = length;
    for (uint8_t i = 0; i < length && i < DamagedRecord::MAX_DATA; i++)
      record.data[i] = data[i];
    record.reason = reason;
    record.at = now;
    record.since_sent = since_sent;
    this->damaged_count_++;
  }

  const std::vector<FrameRecord> &records() const { return this->records_; }
  // The last damaged pieces, oldest first, and how many there were in all.
  const std::vector<DamagedRecord> &damaged() const { return this->damaged_; }
  uint32_t damaged_count() const { return this->damaged_count_; }

private:
  // Counted from before the frame is sent, which takes up to 28 ms. The next
  // request of a panel comes 75 ms after it at the earliest.
  static const uint32_t ECHO_MS = 60;

  FrameRecord *find_(FrameSource source, uint8_t command)
  {
    for (FrameRecord &record : this->records_)
      if (record.source == source && record.command == command)
        return &record;
    return nullptr;
  }

  std::vector<FrameRecord> records_;
  std::vector<DamagedRecord> damaged_;
  uint32_t damaged_count_{0};
};

class FrameRecorder
{
public:
  void set_raw_diagnostics(bool enabled) { this->raw_diagnostics_ = enabled; }

  // --- Recording ---

  // One function for both callers: with a lambda in each, the parser is compiled twice.
  auto reporter_(FrameSource source)
  {
    return [this, source](const LineItem &item) { this->take_(source, item); };
  }

  // A byte from the unit or the panel.
  void receive(FrameSource source, uint8_t byte)
  {
    Line &line = this->lines_[source == FrameSource::UNIT ? 0 : 1];
    line.last_byte_at = millis();
    line.parser.feed(byte, this->reporter_(source));
  }

  // A frame the ESP sends to the unit. With a tap it may be heard there too.
  void sent(uint8_t command, const uint8_t *data, uint8_t length, bool tapped)
  {
    this->last_sent_at_ = millis();
    this->take_frame_(FrameSource::ESP, command, data, length);
    if (tapped)
      this->catalogue_.expect_echo(command);
  }

  // Call after the received bytes: a line that is silent now stopped sending.
  void loop()
  {
    const uint32_t now = millis();
    for (uint8_t i = 0; i < 2; i++)
    {
      Line &line = this->lines_[i];
      const FrameSource source = i == 0 ? FrameSource::UNIT : FrameSource::PANEL;
      if (!line.parser.idle() && now - line.last_byte_at > SILENCE_MS)
        line.parser.flush(this->reporter_(source));
    }
    // Without a connection only the last state would arrive, so keep the texts.
    // When there is no more room, the oldest one goes. A new connection first
    // gets the present state.
    const bool connected = this->connected_();
    if (connected && !this->was_connected_)
      this->published_at_ = now;
    this->was_connected_ = connected;
    if (!this->unpublished_.empty() && now - this->published_at_ >= PUBLISH_PAUSE_MS &&
        (connected || this->unpublished_.size() == MAX_UNPUBLISHED))
    {
      const std::string text = this->unpublished_.front();
      this->unpublished_.erase(this->unpublished_.begin());
      this->published_at_ = now;
      this->changed_frame_->publish_state(text);
    }
    if (this->listing_ && now - this->listed_at_ >= LISTING_PAUSE_MS)
    {
      this->listed_at_ = now;
      this->list_next_();
    }
  }

  FrameLogMode log_mode() const { return this->log_mode_; }
  void set_log_mode(FrameLogMode mode)
  {
    this->log_mode_ = mode;
    this->log_lines_ = 0;
  }
  void set_changed_frame(text_sensor::TextSensor *sensor) { this->changed_frame_ = sensor; }
  void set_panel_display(text_sensor::TextSensor *sensor) { this->panel_display_ = sensor; }
  // Only overheard: from a panel or a radio sender, or from the unit to a Combiflow.
  void set_panel_room_temperature(sensor::Sensor *sensor) { this->panel_room_temperature_ = sensor; }
  void set_panel_version(text_sensor::TextSensor *sensor) { this->panel_version_ = sensor; }
  void set_panel_clock(text_sensor::TextSensor *sensor) { this->panel_clock_ = sensor; }
  void set_panel_key(text_sensor::TextSensor *sensor) { this->panel_key_ = sensor; }
  void set_rf_telegram(text_sensor::TextSensor *sensor) { this->rf_telegram_ = sensor; }
  void set_combiflow_exhaust_level(sensor::Sensor *sensor) { this->combiflow_exhaust_level_ = sensor; }
  void set_combiflow_filter_full(binary_sensor::BinarySensor *sensor) { this->combiflow_filter_full_ = sensor; }
  // For the tests: another answer to whether somebody gets the states.
  void set_connected(bool (*connected)()) { this->connected_ = connected; }
  const FrameCatalogue &catalogue() const { return this->catalogue_; }

  // Print the catalogue, spread over several loops: the log connection drops
  // lines that come too fast.
  void list_catalogue()
  {
    this->listing_ = true;
    this->list_position_ = 0;
  }

  // --- Reading everything once ---

  // For a recording: the next message of each kind counts as new, and a readout
  // that is running starts again.
  void want_start_values()
  {
    this->catalogue_.want_start_values();
    this->reading_ = false;
  }

  // A running readout goes on: starting it again and again would never reach the end.
  void start_readout()
  {
    if (this->reading_)
      return;
    ESP_LOGI(FRAME_TAG, "Reading all data from the unit");
    this->reading_ = true;
    this->read_position_ = 0;
    this->read_tries_ = 0;
    this->read_answers_ = 0;
  }

  bool reading() const { return this->reading_; }

  // The request to send now, or 0 when none is left. Report it with
  // request_sent() once it is on the line.
  uint8_t next_request()
  {
    if (this->reading_ && this->read_tries_ == READ_TRIES)
    {
      const uint8_t reply = READ_COMMANDS[this->read_position_] + 1;
      ESP_LOGI(FRAME_TAG, "Read %02X %s: no answer", reply, find_command(reply)->name);
      this->finish_request_();
    }
    return this->reading_ ? READ_COMMANDS[this->read_position_] : 0;
  }
  void request_sent() { this->read_tries_++; }

private:
  // A frame takes at most 100 ms, a pause inside one means it stopped.
  static const uint32_t SILENCE_MS = 100;
  static const uint32_t LISTING_PAUSE_MS = 30;
  // The API sends an entity's state at most every 100 ms (batch_delay) and then
  // only the last one.
  static const uint32_t PUBLISH_PAUSE_MS = 150;
  static const size_t MAX_UNPUBLISHED = 64;
  static const uint8_t READ_TRIES = 2;
  // The logger cuts a line at about 500 characters.
  static const size_t LINE_SIZE = 460;

  struct Line
  {
    LineParser parser;
    uint32_t last_byte_at{0};
    uint8_t acks{0}; // since the last frame
  };

  void take_(FrameSource source, const LineItem &item)
  {
    Line &line = this->lines_[source == FrameSource::UNIT ? 0 : 1];
    switch (item.type)
    {
    case LineItem::ACK:
      line.acks++;
      break;
    case LineItem::DAMAGED:
      this->take_damaged_(source, item);
      break;
    case LineItem::FRAME:
      if (source == FrameSource::PANEL && this->catalogue_.take_echo(item.command, item.data, item.length, millis()))
        break;
      this->take_frame_(source, item.command, item.data, item.length, line.acks);
      line.acks = 0;
      break;
    }
  }

  void take_frame_(FrameSource source, uint8_t command, const uint8_t *data, uint8_t length, uint8_t acks = 0)
  {
    const uint32_t now = millis();
    if (!this->raw_diagnostics_)
    {
      // Only decoded, explicitly selected non-radio observations escape this
      // branch; neither unknown payloads nor RF addresses enter the catalogue,
      // changed_frame queue or log. Never guess what a future frame contains.
      if (command != CMD_GET_RF_COMMAND && command != CMD_SEND_RF_COMMAND)
        this->publish_heard_(source, command, data, length);
      if (this->panel_display_ != nullptr && source == FrameSource::UNIT && command == CMD_SET_DISPLAY &&
          length == CMD_SET_DISPLAY_LENGTH &&
          (!this->last_safe_display_valid_ || memcmp(this->last_safe_display_, data, CMD_SET_DISPLAY_LENGTH) != 0))
      {
        memcpy(this->last_safe_display_, data, CMD_SET_DISPLAY_LENGTH);
        this->last_safe_display_valid_ = true;
        char text[256];
        TextWriter out(text, sizeof(text));
        describe_display(data, out);
        this->panel_display_->publish_state(text);
      }
      return;
    }
    const bool changed = this->catalogue_.add(source, command, data, length, now);
    if (this->log_mode_ == FRAME_LOG_ALL || (changed && this->log_mode_ == FRAME_LOG_CHANGES))
    {
      char text[LINE_SIZE];
      TextWriter out(text, sizeof(text));
      this->add_number_(out);
      add_time_(now, out);
      out.add("%s ", frame_source_name(source));
      if (acks != 0 && this->log_mode_ == FRAME_LOG_ALL)
        out.add("ACK ");
      if (acks > 1 && this->log_mode_ == FRAME_LOG_ALL)
        out.add("x%u ", acks);
      describe_frame(command, data, length, out);
      ESP_LOGI(FRAME_TAG, "%s", text);
    }
    if (changed && this->changed_frame_ != nullptr)
    {
      // Home Assistant takes at most 255 characters, the longest frame needs 209.
      char text[256];
      TextWriter out(text, sizeof(text));
      out.add("%s %02X%s", frame_source_name(source), command, length == 0 ? "" : " ");
      out.hex(data, length);
      // Published from loop(): an automation on it must not send while this
      // frame is being sent.
      if (this->unpublished_.size() == MAX_UNPUBLISHED)
      {
        ESP_LOGW(FRAME_TAG, "Too many changes, changed_frame leaves out: %s", this->unpublished_.front().c_str());
        this->unpublished_.erase(this->unpublished_.begin());
      }
      this->unpublished_.push_back(text);
    }
    this->publish_heard_(source, command, data, length);
    if (source != FrameSource::UNIT)
      return;
    if (changed && this->panel_display_ != nullptr && command == CMD_SET_DISPLAY && length >= 10)
    {
      char text[256];
      TextWriter out(text, sizeof(text));
      describe_display(data, out);
      this->panel_display_->publish_state(text);
    }
    if (this->reading_ && this->read_tries_ != 0 && command == READ_COMMANDS[this->read_position_] + 1)
    {
      char text[LINE_SIZE];
      TextWriter out(text, sizeof(text));
      describe_frame(command, data, length, out);
      ESP_LOGI(FRAME_TAG, "Read %s", text);
      this->read_answers_++;
      this->finish_request_();
    }
  }

  void publish_heard_(FrameSource source, uint8_t command, const uint8_t *data, uint8_t length)
  {
    char text[256];
    TextWriter out(text, sizeof(text));
    if (source == FrameSource::PANEL && command == CMD_GET_CC_EASE_PARAMETERS && length >= 5)
    {
      if (this->panel_room_temperature_ != nullptr)
        this->panel_room_temperature_->publish_state(raw_temperature(data[3]));
      if (this->panel_version_ != nullptr)
      {
        out.add("v%u.%02u", data[4] >> 4, data[4] & 0x0F);
        this->panel_version_->publish_state(text);
      }
      if (this->panel_clock_ != nullptr)
      {
        TextWriter clock(text, sizeof(text));
        clock.add("%s %u:%02u", weekday_name(data[0]), data[1], data[2]);
        this->panel_clock_->publish_state(text);
      }
    }
    else if (this->panel_key_ != nullptr && source == FrameSource::PANEL && command == CMD_CCEASE_BUTTON_STATUS &&
             length >= 6)
    {
      // While a key is held its time grows, so wait for the release.
      static const char *const names[] = {"fan", "mode", "clock", "temperature", "plus", "minus"};
      bool held = false;
      for (uint8_t i = 0; i < 6; i++)
        held |= data[i] != 0;
      for (uint8_t i = 0; i < 6; i++)
      {
        if (!held && this->held_keys_[i] != 0)
          out.item("%s %.1f s", names[i], this->held_keys_[i] * 0.016f);
        this->held_keys_[i] = held ? std::max(this->held_keys_[i], data[i]) : 0;
      }
      if (text[0] != 0)
        this->panel_key_->publish_state(text);
    }
    else if (this->rf_telegram_ != nullptr && source != FrameSource::ESP &&
             (command == CMD_GET_RF_COMMAND || command == CMD_SEND_RF_COMMAND) && length >= 16)
    {
      describe_rf_telegram(data, out);
      this->rf_telegram_->publish_state(text);
    }
    else if (source == FrameSource::UNIT && command == CMD_SET_COMBIFLOW && length >= 2)
    {
      if (this->combiflow_exhaust_level_ != nullptr)
        this->combiflow_exhaust_level_->publish_state(data[0]);
      if (this->combiflow_filter_full_ != nullptr)
        this->combiflow_filter_full_->publish_state((data[1] & 0x01) != 0);
    }
  }

  void take_damaged_(FrameSource source, const LineItem &item)
  {
    if (!this->raw_diagnostics_)
      return; // Cannot identify or safely redact a truncated frame.
    const uint32_t now = millis();
    this->catalogue_.add_damaged(source, item.raw, item.raw_length, item.reason, now, now - this->last_sent_at_);
    if (this->log_mode_ != FRAME_LOG_DISABLED)
      this->log_damaged_(this->catalogue_.damaged().back(), true);
  }

  void finish_request_()
  {
    this->read_tries_ = 0;
    if (++this->read_position_ < READ_COMMAND_COUNT)
      return;
    this->reading_ = false;
    ESP_LOGI(FRAME_TAG, "Readout finished: %u of %u requests answered", this->read_answers_, READ_COMMAND_COUNT);
  }

  void list_next_()
  {
    const std::vector<FrameRecord> &records = this->catalogue_.records();
    const std::vector<DamagedRecord> &damaged = this->catalogue_.damaged();
    const size_t position = this->list_position_++;
    if (position == 0)
    {
      ESP_LOGI(FRAME_TAG, "Catalogue: %u messages, %lu damaged pieces", static_cast<unsigned>(records.size()),
               static_cast<unsigned long>(this->catalogue_.damaged_count()));
    }
    else if (position <= records.size())
    {
      this->list_record_(records[position - 1]);
    }
    else if (position <= records.size() + damaged.size())
    {
      this->log_damaged_(damaged[position - 1 - records.size()], false);
    }
    else
    {
      ESP_LOGI(FRAME_TAG, "End of the catalogue");
      this->listing_ = false;
    }
  }

  // "unit 1234x, last 0 s ago, 5 changes in bytes 2 4: D2 temperatures [9] 58 3E ... | comfort 24.0 C, ..."
  static void list_record_(const FrameRecord &record)
  {
    char text[LINE_SIZE];
    TextWriter out(text, sizeof(text));
    out.add("%s %lux, last %lu s ago", frame_source_name(record.source), static_cast<unsigned long>(record.count),
            static_cast<unsigned long>((millis() - record.last_seen) / 1000));
    if (record.changes != 0)
      out.add(", %lu changes", static_cast<unsigned long>(record.changes));
    if (record.changed_bytes != 0)
      out.add(" in bytes");
    for (uint8_t i = 0; i < FrameRecord::MAX_DATA; i++)
      if (record.changed_bytes & (1u << i))
        out.add(" %u", i + 1);
    out.add(": ");
    const uint8_t kept = record.length < FrameRecord::MAX_DATA ? record.length : FrameRecord::MAX_DATA;
    describe_frame(record.command, record.data, kept, out);
    if (record.length > kept)
      out.add(" (the first of %u bytes)", record.length);
    ESP_LOGI(FRAME_TAG, "%s", text);
  }

  void log_damaged_(const DamagedRecord &record, bool numbered)
  {
    char text[LINE_SIZE];
    TextWriter out(text, sizeof(text));
    if (numbered)
      this->add_number_(out);
    add_time_(record.at, out);
    out.add("%s damaged, %s, %u bytes, %lu ms after the last request: ", frame_source_name(record.source),
            record.reason, record.length, static_cast<unsigned long>(record.since_sent));
    out.hex(record.data, record.length < DamagedRecord::MAX_DATA ? record.length : DamagedRecord::MAX_DATA);
    ESP_LOGI(FRAME_TAG, "%s", text);
  }

  // A gap in the numbers shows that the log connection dropped lines.
  void add_number_(TextWriter &out) { out.add("#%lu ", static_cast<unsigned long>(++this->log_lines_)); }

  // Seconds since boot: lines reach the log viewer in batches, so its own
  // times are too coarse to see the order and the gaps on the line.
  static void add_time_(uint32_t time, TextWriter &out)
  {
    out.add("%lu.%03lu ", static_cast<unsigned long>(time / 1000), static_cast<unsigned long>(time % 1000));
  }

  // Somebody gets the states now. Always true with a web page, and without the API and MQTT.
  static bool receiver_connected_()
  {
#ifdef USE_WEBSERVER
    return true;
#endif
#ifdef USE_API
    if (network::is_connected() && api::global_api_server != nullptr &&
        api::global_api_server->is_connected_with_state_subscription())
      return true;
#endif
#ifdef USE_MQTT
    if (mqtt_is_connected())
      return true;
#endif
#if defined(USE_API) || defined(USE_MQTT)
    return false;
#else
    return true;
#endif
  }

  Line lines_[2]; // from the unit, from the panel
  bool raw_diagnostics_{false};
  bool last_safe_display_valid_{false};
  uint8_t last_safe_display_[CMD_SET_DISPLAY_LENGTH]{};
  FrameCatalogue catalogue_;
  FrameLogMode log_mode_{FRAME_LOG_DISABLED};
  uint32_t log_lines_{0};
  text_sensor::TextSensor *changed_frame_{nullptr};
  std::vector<std::string> unpublished_; // texts for changed_frame, oldest first
  uint32_t published_at_{0};
  bool (*connected_)(){receiver_connected_};
  bool was_connected_{false};
  text_sensor::TextSensor *panel_display_{nullptr};
  sensor::Sensor *panel_room_temperature_{nullptr};
  text_sensor::TextSensor *panel_version_{nullptr};
  text_sensor::TextSensor *panel_clock_{nullptr};
  text_sensor::TextSensor *panel_key_{nullptr};
  uint8_t held_keys_[6]{}; // how long the panel's keys are held, until they are released
  text_sensor::TextSensor *rf_telegram_{nullptr};
  sensor::Sensor *combiflow_exhaust_level_{nullptr};
  binary_sensor::BinarySensor *combiflow_filter_full_{nullptr};
  uint32_t last_sent_at_{0};
  bool listing_{false};
  uint32_t listed_at_{0};
  size_t list_position_{0};
  bool reading_{false};
  uint8_t read_position_{0};
  uint8_t read_tries_{0};
  uint8_t read_answers_{0};
};

#else

// Takes the place of the recorder in a build without it.
class FrameRecorder
{
public:
  void set_raw_diagnostics(bool) {}
  void receive(FrameSource, uint8_t) {}
  void sent(uint8_t, const uint8_t *, uint8_t, bool) {}
  void loop() {}
  FrameLogMode log_mode() const { return FRAME_LOG_DISABLED; }
  void set_log_mode(FrameLogMode) {}
  void list_catalogue() {}
  void want_start_values() {}
  void start_readout()
  {
    ESP_LOGW("comfoair",
             "Cannot read all data: the recorder is only built with one of its options, like read_all_data");
  }
  bool reading() const { return false; }
  uint8_t next_request() { return 0; }
  void request_sent() {}
};

#endif

} // namespace comfoair
} // namespace esphome
