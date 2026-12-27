#pragma once

// New in ComfoAir Unleashed (GPL-3.0).
//
// The messages on the ComfoAir serial line: takes the bytes apart into frames,
// ACKs and damaged pieces, and names and explains every known message.
//
// Without ESPHome headers, so it can be built and tested alone. The messages
// are described in doc/protocol.md.

#include "registers.h"

#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <initializer_list>

namespace esphome
{
namespace comfoair
{

// Who sent a frame.
enum class FrameSource : uint8_t
{
  UNIT = 0,  // the ventilation unit
  ESP = 1,   // this component
  PANEL = 2, // the wall panel (display proxy or tap UART)
};

inline const char *frame_source_name(FrameSource source)
{
  switch (source)
  {
  case FrameSource::UNIT:
    return "unit";
  case FrameSource::ESP:
    return "esp";
  default:
    return "panel";
  }
}

// --- Taking the line apart ---

// One item found on the line. The pointers are valid during the report only.
struct LineItem
{
  enum Type : uint8_t
  {
    FRAME,   // complete, with a valid checksum
    ACK,     // 07 F3
    DAMAGED, // bytes that form neither
  };
  Type type;
  uint8_t command;     // FRAME: command byte
  const uint8_t *data; // FRAME: payload, doubled 0x07 already removed
  uint8_t length;
  const uint8_t *raw; // bytes as received; none for an ACK inside a frame
  uint8_t raw_length;
  const char *reason; // DAMAGED: what is wrong
};

// Splits one direction of the line into items. Every byte ends up in exactly
// one item; an ACK inside a frame is reported in addition, inside a damaged one
// possibly twice. Unlike the receiver that controls the unit, it knows the length of
// a frame while reading it and keeps the bytes of damaged frames.
class LineParser
{
public:
  // Longest documented payload: a flash block with its address (bootloader).
  static const uint8_t MAX_DATA = 67;
  static const uint8_t MAX_RAW = 96;

  // Take one byte and pass everything it completes to report(const LineItem &).
  template <typename Report> void feed(uint8_t byte, Report &&report)
  {
    if (this->raw_length_ >= MAX_RAW)
    {
      // The last byte can be the first one of the next frame.
      this->drop_(this->raw_[MAX_RAW - 1] == COMMAND_PREFIX ? MAX_RAW - 1 : MAX_RAW, "no end", report);
      this->read_(report);
    }
    this->raw_[this->raw_length_++] = byte;
    this->read_(report);
  }

  // The line went silent: whatever is still open will not be completed.
  template <typename Report> void flush(Report &&report)
  {
    while (!this->idle())
    {
      this->drop_(this->raw_length_, "cut off", report);
      this->read_(report);
    }
  }

  // True when no byte waits for a continuation.
  bool idle() const { return this->raw_length_ == 0; }

private:
  static const uint8_t CHECKSUM_START = 173;

  enum class State : uint8_t
  {
    OUTSIDE,
    HEADER,
    DATA,
    CHECKSUM,
    STOP,
    BROKEN, // not a valid frame any more, collect it until its end
  };

  template <typename Report> void read_(Report &&report)
  {
    while (this->position_ < this->raw_length_)
      this->take_(this->raw_[this->position_++], report);
  }

  template <typename Report> void take_(uint8_t byte, Report &&report)
  {
    // The byte before was a 0x07 that is not (yet) one half of a pair.
    const bool marker = this->prefix_;
    this->prefix_ = false;

    if (marker && byte == COMMAND_HEAD_CMD)
    {
      // A new frame begins, so anything still open stays incomplete.
      if (this->position_ > 2)
      {
        this->drop_(this->position_ - 2, "cut off", report);
        return;
      }
      this->header_length_ = 0;
      this->state_ = State::HEADER;
      return;
    }
    if (marker && byte == COMMAND_HEAD_ACK)
    {
      this->take_ack_(report);
      return;
    }
    switch (this->state_)
    {
    case State::OUTSIDE:
      this->prefix_ = byte == COMMAND_PREFIX;
      break;
    case State::HEADER:
      this->take_header_(byte);
      break;
    case State::DATA:
      this->take_data_(byte, marker, report);
      break;
    case State::CHECKSUM:
      this->take_checksum_(byte, marker, report);
      break;
    case State::STOP:
      this->take_stop_(byte, marker, report);
      break;
    case State::BROKEN:
      if (marker && byte == COMMAND_TAIL)
        this->drop_(this->position_, nullptr, report);
      else
        this->prefix_ = byte == COMMAND_PREFIX && !marker;
      break;
    }
  }

  template <typename Report> void take_ack_(Report &&report)
  {
    if (this->state_ == State::OUTSIDE)
    {
      if (this->position_ > 2)
      {
        this->drop_(this->position_ - 2, "stray bytes", report);
        return;
      }
      report(LineItem{LineItem::ACK, 0, nullptr, 0, this->raw_, 2, nullptr});
      this->remove_(2);
      return;
    }
    // Inside a frame the frame continues after the ACK: a 0x07 that belongs to
    // the data or the checksum would have been doubled.
    if (this->state_ == State::HEADER)
      this->header_length_--; // Its 0x07 was taken for the first or second header byte.
    report(LineItem{LineItem::ACK, 0, nullptr, 0, nullptr, 0, nullptr});
  }

  // Two command bytes and the length. They are never doubled, so only the
  // first two can be told from a marker (no message is longer than MAX_DATA).
  void take_header_(uint8_t byte)
  {
    this->header_[this->header_length_++] = byte;
    if (this->header_length_ == 3)
    {
      this->data_length_ = 0;
      if (this->header_[0] != 0x00)
        this->break_(byte, "wrong first byte");
      else if (byte > MAX_DATA)
        this->break_(byte, "wrong length");
      else
        this->state_ = byte == 0 ? State::CHECKSUM : State::DATA;
      return;
    }
    this->prefix_ = byte == COMMAND_PREFIX;
  }

  template <typename Report> void take_data_(uint8_t byte, bool marker, Report &&report)
  {
    if (marker)
    {
      if (byte == COMMAND_TAIL)
      {
        this->drop_(this->position_, "too short", report);
        return;
      }
      this->add_data_(COMMAND_PREFIX);
      if (byte == COMMAND_PREFIX)
        return;
      // A 0x07 that was not doubled. The control path accepts that too, so
      // take it as data and go on with this byte.
      if (this->state_ == State::CHECKSUM)
      {
        this->take_checksum_(byte, false, report);
        return;
      }
    }
    if (byte == COMMAND_PREFIX)
      this->prefix_ = true;
    else
      this->add_data_(byte);
  }

  void add_data_(uint8_t byte)
  {
    this->data_[this->data_length_++] = byte;
    if (this->data_length_ == this->header_[2])
      this->state_ = State::CHECKSUM;
  }

  // It is not known how a unit sends a checksum of 0x07: take it once or doubled.
  template <typename Report> void take_checksum_(uint8_t byte, bool marker, Report &&report)
  {
    if (!marker && byte == COMMAND_PREFIX)
    {
      this->prefix_ = true;
      return;
    }
    if (marker && byte == COMMAND_TAIL)
    {
      this->drop_(this->position_, "too short", report);
      return;
    }
    if (marker && byte != COMMAND_PREFIX)
    {
      this->break_(byte, "no end marker");
      return;
    }
    this->checksum_ = byte;
    this->checksum_doubled_ = false;
    this->state_ = State::STOP;
    // The second 0x07 is the other half of the checksum or starts the marker.
    this->prefix_ = marker;
  }

  template <typename Report> void take_stop_(uint8_t byte, bool marker, Report &&report)
  {
    if (!marker && byte == COMMAND_PREFIX)
    {
      this->prefix_ = true;
    }
    else if (marker && byte == COMMAND_PREFIX && this->checksum_ == COMMAND_PREFIX && !this->checksum_doubled_)
    {
      this->checksum_doubled_ = true;
      this->prefix_ = true;
    }
    else if (marker && byte == COMMAND_TAIL)
    {
      uint8_t sum = CHECKSUM_START;
      for (uint8_t header : this->header_)
        sum += header;
      for (uint8_t i = 0; i < this->data_length_; i++)
        sum += this->data_[i];
      if (sum != this->checksum_)
      {
        this->drop_(this->position_, "wrong checksum", report);
        return;
      }
      report(LineItem{LineItem::FRAME, this->header_[1], this->data_, this->data_length_, this->raw_, this->position_,
                      nullptr});
      this->remove_(this->position_);
    }
    else
    {
      this->break_(byte, "no end marker");
    }
  }

  void break_(uint8_t byte, const char *reason)
  {
    this->state_ = State::BROKEN;
    this->reason_ = reason;
    this->prefix_ = byte == COMMAND_PREFIX;
  }

  // Report the first length bytes as damaged.
  template <typename Report> void drop_(uint8_t length, const char *reason, Report &&report)
  {
    if (this->state_ == State::OUTSIDE)
      reason = "stray bytes";
    else if (this->state_ == State::BROKEN)
      reason = this->reason_;
    // A frame that breaks off can hide the start of the next one: the 0x07 of
    // that start then looks like a length or like one half of a pair.
    for (uint8_t i = 2; i + 1 < length; i++)
    {
      if (this->raw_[i] == COMMAND_PREFIX && this->raw_[i + 1] == COMMAND_HEAD_CMD)
      {
        length = i;
        reason = "cut off";
        break;
      }
    }
    report(LineItem{LineItem::DAMAGED, 0, nullptr, 0, this->raw_, length, reason});
    this->remove_(length);
  }

  // Forget the first length bytes and read the ones behind them again.
  void remove_(uint8_t length)
  {
    this->raw_length_ -= length;
    memmove(this->raw_, this->raw_ + length, this->raw_length_);
    this->position_ = 0;
    this->state_ = State::OUTSIDE;
    this->prefix_ = false;
  }

  State state_{State::OUTSIDE};
  bool prefix_{false};
  bool checksum_doubled_{false};
  uint8_t checksum_{0};
  uint8_t header_[3]{};
  uint8_t header_length_{0};
  uint8_t data_[MAX_DATA]{};
  uint8_t data_length_{0};
  uint8_t raw_[MAX_RAW]{}; // everything since the end of the last item
  uint8_t raw_length_{0};
  uint8_t position_{0}; // the next byte of raw_ to read
  const char *reason_{nullptr};
};

// --- Known messages ---

struct CommandInfo
{
  uint8_t command;
  uint8_t length; // data bytes of the documented message
  const char *name;
};

inline const CommandInfo *find_command(uint8_t command)
{
  static const CommandInfo commands[] = {
      {CMD_SET_TEST_MODE, 0, "start test mode"},
      {RES_SET_TEST_MODE, 0, "test mode started"},
      {CMD_GET_INPUTS, 0, "get inputs"},
      {RES_GET_INPUTS, 2, "inputs"},
      {CMD_SET_OUTPUTS, 2, "test: set outputs"},
      {CMD_SET_ANALOG_OUTPUTS, 3, "test: set analog outputs"},
      {CMD_SET_FLAPS, 2, "test: set valves"},
      {CMD_GET_FAN_STATUS, 0, "get fan status"},
      {RES_GET_FAN_STATUS, 6, "fan status"},
      {CMD_GET_VALVE_STATUS, 0, "get valve status"},
      {RES_GET_VALVE_STATUS, 4, "valve status"},
      {CMD_GET_TEMPERATURE_STATUS, 0, "get temperature status"},
      {RES_GET_TEMPERATURE_STATUS, 4, "temperature status"},
      {CMD_GET_BUTTON_STATUS, 0, "get key status"},
      {RES_GET_BUTTON_STATUS, 1, "key status"},
      {CMD_GET_ANALOG_INPUTS, 0, "get analog inputs"},
      {RES_GET_ANALOG_INPUTS, 4, "analog inputs"},
      {CMD_EXIT_TEST_MODE, 0, "end test mode"},
      {RES_EXIT_TEST_MODE, 0, "test mode ended"},
      {CMD_GET_DATA, 0, "panel: get data"},
      {CMD_GET_CC_EASE_PARAMETERS, 5, "panel: clock and room temperature"},
      {CMD_CCEASE_BUTTON_STATUS, 7, "panel: keys"},
      {CMD_SET_PARAMETER, 5, "panel clock and backlight"},
      {CMD_GET_RF_COMMAND, 16, "panel: RF telegram received"},
      {CMD_SET_DISPLAY, 10, "panel display"},
      {CMD_SET_RF_ADDRESS, 4, "RF network address"},
      {CMD_SEND_RF_COMMAND, 21, "RF telegram to send"},
      {RES_COMBIFLOW, 0, "Combiflow acknowledged"},
      {CMD_COMBIFLOW, 3, "Combiflow data"},
      {CMD_SET_COMBIFLOW, 2, "data for Combiflow"},
      {CMD_SET_BOOTLOADER_MODE, 0, "start bootloader"},
      {RES_SET_BOOTLOADER_MODE, 0, "bootloader started"},
      {CMD_GET_BOOTLOADER_VERSION, 0, "get bootloader version"},
      {RES_GET_BOOTLOADER_VERSION, 13, "bootloader version"},
      {CMD_GET_FIRMWARE_VERSION, 0, "get firmware version"},
      {RES_GET_FIRMWARE_VERSION, 13, "firmware version"},
      {CMD_WRITE_FLASH_BLOCK, 67, "bootloader: write flash"},
      {RES_WRITE_FLASH_BLOCK, 1, "flash status"},
      {CMD_READ_FLASH_BLOCK, 3, "bootloader: read flash"},
      {RES_READ_FLASH_BLOCK, 64, "flash data"},
      {CMD_EXIT_BOOTLOADER_MODE, 0, "end bootloader"},
      {RES_EXIT_BOOTLOADER_MODE, 0, "bootloader ended"},
      {CMD_GET_SENSOR_DATA, 0, "get sensor data"},
      {RES_GET_SENSOR_DATA, 17, "sensor data"},
      {CMD_SET_LEVEL, 1, "set level"},
      {CMD_SET_RS232_MODE, 1, "set RS232 mode"},
      {RES_SET_RS232_MODE, 1, "RS232 mode"},
      {CMD_GET_ANALOG_VALUES, 0, "get analog settings"},
      {RES_GET_ANALOG_VALUES, 19, "analog settings"},
      {CMD_SET_ANALOG_VALUES, 19, "set analog settings"},
      {CMD_GET_CONNECTOR_BOARD_VERSION, 0, "get connector board version"},
      {RES_GET_CONNECTOR_BOARD_VERSION, 14, "connector board version"},
      {CMD_GET_COOLING_STATUS, 0, "get cooling unit status"},
      {RES_GET_COOLING_STATUS, 8, "cooling unit status"},
      {CMD_GET_TIME_DELAY, 0, "get time delays"},
      {RES_GET_TIME_DELAY, 8, "time delays"},
      {CMD_SET_TIME_DELAY, 8, "set time delays"},
      {CMD_GET_VENTILATION_LEVEL, 0, "get ventilation levels"},
      {RES_GET_VENTILATION_LEVEL, 14, "ventilation levels"},
      {CMD_SET_VENTILATION_LEVEL, 9, "set ventilation levels"},
      {CMD_GET_TEMPERATURES, 0, "get temperatures"},
      {RES_GET_TEMPERATURES, 9, "temperatures"},
      {CMD_SET_COMFORT_TEMPERATURE, 1, "set comfort temperature"},
      {CMD_GET_STATUS, 0, "get status"},
      {RES_GET_STATUS, 11, "status"},
      {CMD_SET_STATUS, 8, "set status"},
      {CMD_GET_FAULTS, 0, "get faults"},
      {RES_GET_FAULTS, 17, "faults"},
      {CMD_RESET_AND_SELF_TEST, 4, "reset and self-test"},
      {CMD_GET_OPERATION_HOURS, 0, "get operating hours"},
      {RES_GET_OPERATION_HOURS, 20, "operating hours"},
      {CMD_GET_BYPASS_CONTROL_STATUS, 0, "get bypass control"},
      {RES_GET_BYPASS_CONTROL_STATUS, 7, "bypass control"},
      {CMD_GET_PREHEATING_STATUS, 0, "get preheating status"},
      {RES_GET_PREHEATING_STATUS, 6, "preheating status"},
      {CMD_SET_FROST_PROTECTION, 2, "set frost protection level"},
      {CMD_GET_RF_STATUS, 0, "get RF status"},
      {RES_GET_RF_STATUS, 7, "RF status"},
      {CMD_GET_LAST_8_TIMES_PREHEATING, 0, "get preheating history"},
      {RES_GET_LAST_8_TIMES_PREHEATING, 8, "preheating history"},
      {CMD_EWT_POST_HEATING, 0, "get EWT and post-heating"},
      {RES_EWT_POST_HEATING, 7, "EWT and post-heating"},
      {CMD_SET_EWT_POSTHEATING, 5, "set EWT and post-heating"},
  };
  for (const CommandInfo &info : commands)
    if (info.command == command)
      return &info;
  return nullptr;
}

// Every request that only reads. The unit answers each with command + 1. Left
// out on purpose: test mode drives relays, fans and valves directly, and the
// bootloader can overwrite the firmware.
static const uint8_t READ_COMMANDS[] = {
    CMD_GET_BOOTLOADER_VERSION,
    CMD_GET_FIRMWARE_VERSION,
    CMD_GET_CONNECTOR_BOARD_VERSION,
    CMD_GET_STATUS,
    CMD_GET_INPUTS,
    CMD_GET_FAN_STATUS,
    CMD_GET_VALVE_STATUS,
    CMD_GET_TEMPERATURE_STATUS,
    CMD_GET_BUTTON_STATUS,
    CMD_GET_ANALOG_INPUTS,
    CMD_GET_SENSOR_DATA,
    CMD_GET_ANALOG_VALUES,
    CMD_GET_COOLING_STATUS,
    CMD_GET_TIME_DELAY,
    CMD_GET_VENTILATION_LEVEL,
    CMD_GET_TEMPERATURES,
    CMD_GET_FAULTS,
    CMD_GET_OPERATION_HOURS,
    CMD_GET_BYPASS_CONTROL_STATUS,
    CMD_GET_PREHEATING_STATUS,
    CMD_GET_RF_STATUS,
    CMD_GET_LAST_8_TIMES_PREHEATING,
    CMD_EWT_POST_HEATING,
};
static const uint8_t READ_COMMAND_COUNT = sizeof(READ_COMMANDS);

// --- Explaining messages ---

// Appends text to a fixed buffer and cuts it at the end.
class TextWriter
{
public:
  TextWriter(char *out, size_t size) : out_(out), size_(size) { this->out_[0] = 0; }

  __attribute__((format(printf, 2, 3))) void add(const char *format, ...)
  {
    va_list args;
    va_start(args, format);
    this->add_(format, args);
    va_end(args);
  }

  // Like add, but as the next entry of a comma-separated list.
  __attribute__((format(printf, 2, 3))) void item(const char *format, ...)
  {
    if (this->length_ != 0 && this->out_[this->length_ - 1] != ' ')
      this->add(", ");
    va_list args;
    va_start(args, format);
    this->add_(format, args);
    va_end(args);
  }

  // The names of the set bits, lowest first. Returns false when none is set.
  bool bits(uint8_t value, std::initializer_list<const char *> names)
  {
    uint8_t bit = 0;
    bool any = false;
    for (const char *name : names)
    {
      const bool set = value & (1u << bit++);
      if (set)
        this->item("%s", name);
      any |= set;
    }
    return any;
  }

  // The set bits as numbers behind a prefix, bit 0 being first: " A1 A3".
  void numbers(uint8_t value, const char *prefix, uint8_t first)
  {
    for (uint8_t bit = 0; bit < 8; bit++)
      if (value & (1u << bit))
        this->add(" %s%u", prefix, first + bit);
  }

  // "58 3E 4E"
  void hex(const uint8_t *data, uint8_t length)
  {
    for (uint8_t i = 0; i < length; i++)
      this->add(i == 0 ? "%02X" : " %02X", data[i]);
  }

private:
  void add_(const char *format, va_list args)
  {
    const size_t room = this->size_ - this->length_;
    const int written = vsnprintf(this->out_ + this->length_, room, format, args);
    if (written > 0)
      this->length_ += static_cast<size_t>(written) < room ? static_cast<size_t>(written) : room - 1;
  }

  char *out_;
  size_t size_;
  size_t length_{0};
};

inline float raw_temperature(uint8_t raw) { return raw / 2.0f - 20.0f; }

// The unit's week starts on Saturday.
inline const char *weekday_name(uint8_t day)
{
  static const char *const names[] = {"Sat", "Sun", "Mon", "Tue", "Wed", "Thu", "Fri"};
  return day < 7 ? names[day] : "day ?";
}

inline const char *level_name(uint8_t level)
{
  static const char *const names[] = {"auto", "absent", "low", "medium", "high"};
  return level < 5 ? names[level] : "unknown";
}

inline const char *rs232_mode_name(uint8_t mode)
{
  static const char *const names[] = {"no connection", "PC only", "panel only", "PC master", "PC log mode"};
  return mode < 5 ? names[mode] : "unknown";
}

// One more than the panel's P52.
inline const char *frost_level_name(uint8_t level)
{
  static const char *const names[] = {"unknown", "guaranteed", "high", "nominal", "economy"};
  return level < 5 ? names[level] : "unknown";
}

// Character shown by a seven-segment digit (segments A..G = 0x01..0x40).
inline char segment_character(uint8_t segments)
{
  static const struct
  {
    uint8_t segments;
    char character;
  } characters[] = {
      {0x00, ' '}, {0x3F, '0'}, {0x06, '1'}, {0x5B, '2'}, {0x4F, '3'}, {0x66, '4'}, {0x6D, '5'},
      {0x7D, '6'}, {0x07, '7'}, {0x27, '7'}, {0x7F, '8'}, {0x6F, '9'}, {0x77, 'A'}, {0x7C, 'b'},
      {0x39, 'C'}, {0x58, 'c'}, {0x5E, 'd'}, {0x79, 'E'}, {0x71, 'F'}, {0x3D, 'G'}, {0x76, 'H'},
      {0x74, 'h'}, {0x1E, 'J'}, {0x38, 'L'}, {0x54, 'n'}, {0x5C, 'o'}, {0x73, 'P'}, {0x50, 'r'},
      {0x78, 't'}, {0x3E, 'U'}, {0x1C, 'u'}, {0x40, '-'}, {0x08, '_'},
  };
  for (const auto &entry : characters)
    if (entry.segments == (segments & 0x7F))
      return entry.character;
  return '?';
}

// "InR" on the display (0x3C): commissioning, INIT on a ComfoSense.
inline bool display_shows_init(const uint8_t *d)
{
  return (d[5] & 0x7F) == 0x06 && (d[6] & 0x7F) == 0x54 && (d[7] & 0x7F) == 0x50 && (d[8] & 0x7F) == 0;
}

// The panel's display (0x3C, 10 bytes): weekday, clock, level digit, a value
// of up to three digits, then the symbols that are lit.
inline void describe_display(const uint8_t *d, TextWriter &out)
{
  bool any_day = false;
  for (uint8_t day = 0; day < 7; day++)
  {
    if (d[0] & (1u << day))
    {
      out.add(any_day ? " %s" : "%s", weekday_name(day));
      any_day = true;
    }
  }
  // The first digit only knows 1 and 2; its segments A, D, E and G are one.
  char first = ' ';
  if ((d[1] & 0x07) == 0x06)
    first = '1';
  else if ((d[1] & 0x07) == 0x03)
    first = '2';
  else if ((d[1] & 0x07) != 0)
    first = '?';
  if (first != ' ' || (d[2] & 0x7F) || (d[3] & 0x7F) || (d[4] & 0x7F))
  {
    if (any_day)
      out.add(" ");
    if (first != ' ')
      out.add("%c", first);
    out.add("%c:%c%c", segment_character(d[2]), segment_character(d[3]), segment_character(d[4]));
  }
  const bool init = display_shows_init(d);
  if (init)
    out.item("InR");
  else if (d[5] & 0x7F)
    out.item("level %c", segment_character(d[5]));
  if (!init && ((d[6] & 0x7F) || (d[7] & 0x7F) || (d[8] & 0x7F)))
  {
    out.item("shows ");
    if (d[6] & 0x7F)
      out.add("%c", segment_character(d[6]));
    out.add("%c%s%c%s", segment_character(d[7]), (d[8] & 0x80) ? "." : "", segment_character(d[8]),
            (d[9] & 0x01) ? " C" : "");
  }
  out.bits(d[1] >> 3, {"AUTO", "MANUAL", "FILTER", "I", "E"});
  static const char *const symbols[] = {"fan", "kitchen hood", "preheating", "frost", "EWT", "post-heating"};
  for (uint8_t i = 0; i < 6; i++)
    if (d[2 + i] & 0x80)
      out.item("%s", symbols[i]);
  out.bits(d[9] >> 1, {"bypass", "X1", "X2", "X3", "house", "supply air", "exhaust air"});
}

inline uint32_t rf_address(const uint8_t *d)
{
  return static_cast<uint32_t>(d[3]) << 24 | static_cast<uint32_t>(d[2]) << 16 | static_cast<uint32_t>(d[1]) << 8 |
         d[0];
}

inline const char *rf_device_name(uint8_t type)
{
  switch (type)
  {
  case 0x00:
    return "all";
  case 0x01:
    return "fan";
  case 0x03:
    return "remote";
  case 0x12:
    return "ComfoAir";
  case 0x16:
    return "timer remote";
  case 0x18:
    return "CO2 sensor";
  default:
    return "unknown";
  }
}

inline const char *rf_command_name(uint8_t command)
{
  switch (command)
  {
  case 0x01:
    return "set voltage";
  case 0x02:
    return "set speed";
  case 0x03:
    return "set timer";
  case 0x04:
    return "join network";
  case 0x05:
    return "reply";
  case 0x06:
    return "open for linking";
  case 0x07:
    return "settings";
  case 0x0B:
    return "linked";
  case 0x0C:
    return "available";
  case 0x0D:
  case 0x10:
    return "query";
  case 0x1D:
    return "query reply";
  default:
    return "unknown";
  }
}

// The 16 bytes of a Zehnder RF telegram (0x39 and 0x40).
inline void describe_rf_telegram(const uint8_t *d, TextWriter &out)
{
  out.add("%s (0x%02X) from %s 0x%02X/%02X to %s 0x%02X/%02X, lifetime %u, %u data bytes:", rf_command_name(d[5]), d[5],
          rf_device_name(d[2]), d[2], d[3], rf_device_name(d[0]), d[0], d[1], d[4], d[6]);
  for (uint8_t i = 7; i < 16; i++)
    out.add(" %02X", d[i]);
}

inline void describe_faults(const char *label, uint8_t a, uint8_t e, uint8_t ea, uint8_t a_high, TextWriter &out)
{
  out.item("%s", label);
  out.numbers(a, "A", 1);
  out.numbers(a_high & 0x7F, "A", 9);
  if (a_high & 0x80)
    out.add(" A0");
  out.numbers(e, "E", 1);
  out.numbers(ea, "EA", 1);
  if ((a | a_high | e | ea) == 0)
    out.add(" none");
}

// "<name> v<major>.<minor>"; the name is ten characters, padded with spaces or
// zeros, and the connector board ends it with a lone "v".
inline void describe_version(const uint8_t *version, const uint8_t *name, TextWriter &out)
{
  char text[11];
  uint8_t length = 0;
  while (length < 10 && name[length] != 0)
  {
    text[length] = (name[length] >= 0x20 && name[length] < 0x7F) ? static_cast<char>(name[length]) : '?';
    length++;
  }
  if (length > 1 && text[length - 1] == 'v' && text[length - 2] == ' ')
    length--;
  while (length > 0 && text[length - 1] == ' ')
    length--;
  text[length] = 0;
  out.add("%s v%u.%02u", text, version[0], version[1]);
}

inline void describe_status(const uint8_t *d, uint8_t enthalpy, uint8_t ewt, TextWriter &out)
{
  out.item("%s", d[2] == 1 ? "left" : (d[2] == 2 ? "right" : "side unknown"));
  out.item("%s", d[3] == 1 ? "large" : (d[3] == 2 ? "small" : "size unknown"));
  out.item("installed: ");
  if ((d[0] | d[1] | d[4] | enthalpy | ewt) == 0)
    out.add("nothing");
  if (d[0])
    out.item("preheating");
  if (d[1])
    out.item("bypass");
  out.bits(d[4], {"fireplace", "kitchen hood", "post-heating", "option 0x08", "option 0x10", "option 0x20",
                  "post-heating PWM", "more air while post-heating"});
  if (enthalpy)
    out.item("enthalpy exchanger%s", enthalpy == 2 ? " without sensor" : "");
  if (ewt)
    out.item("EWT %s", ewt == 1 ? "regulated" : "unregulated");
}

inline void describe_analog_settings(const uint8_t *d, TextWriter &out)
{
  static const char *const names[] = {"1", "2", "3", "4", "RF"};
  out.add("present: ");
  if (!out.bits(d[0], {"1", "2", "3", "4", "RF"}))
    out.add("none");
  for (uint8_t i = 0; i < 5; i++)
  {
    out.item("%s %u-%u %% set %u %s%s", names[i], d[3 + 3 * i], d[4 + 3 * i], d[5 + 3 * i],
             (d[1] & (1u << i)) ? "regulate" : "control", (d[2] & (1u << i)) ? " negative" : "");
  }
  out.item("priority %s", d[18] == 0 ? "analog inputs" : (d[18] == 1 ? "weekly program" : "unknown"));
}

// Explain the data of a known message in plain ASCII. It must have at least the
// length given in find_command(). Writes nothing for a message without data.
inline void describe_message(uint8_t command, const uint8_t *d, TextWriter &out)
{
  switch (command)
  {
  case RES_GET_INPUTS:
  {
    const bool step = out.bits(d[0], {"L1", "L2"});
    if (!out.bits(d[1], {"bathroom switch", "kitchen hood switch", "external filter", "heat recovery",
                         "bathroom switch 2"}) &&
        !step)
      out.add("none active");
    break;
  }
  case RES_GET_FAN_STATUS:
  {
    const unsigned supply = d[2] << 8 | d[3];
    const unsigned exhaust = d[4] << 8 | d[5];
    out.add("supply %u %% %u rpm, exhaust %u %% %u rpm", d[0], supply ? 1875000u / supply : 0u, d[1],
            exhaust ? 1875000u / exhaust : 0u);
    break;
  }
  case RES_GET_VALVE_STATUS:
    if (d[0] == 0xFF)
      out.add("bypass unknown");
    else
      out.add("bypass %u %%", d[0]);
    out.item("preheating valve %s", d[1] == 0 ? "closed" : (d[1] == 1 ? "open" : "unknown"));
    out.item("motor currents %u and %u", d[2], d[3]);
    break;
  case RES_GET_TEMPERATURE_STATUS:
    out.add("outside %.1f, supply %.1f, return %.1f, exhaust %.1f C", raw_temperature(d[0]), raw_temperature(d[1]),
            raw_temperature(d[2]), raw_temperature(d[3]));
    break;
  case RES_GET_BUTTON_STATUS:
    if (d[0] == 0 || d[0] == 0xFF)
      out.add("%s", d[0] == 0 ? "no key pressed" : "error");
    else
      out.add("key code %u", d[0]);
    break;
  case RES_GET_ANALOG_INPUTS:
    for (uint8_t i = 0; i < 4; i++)
      out.item("%u: %.1f V", i + 1, d[i] / 25.5f);
    break;
  case CMD_GET_CC_EASE_PARAMETERS:
    out.add("%s %u:%02u, room %.1f C, panel v%u.%u", weekday_name(d[0]), d[1], d[2], raw_temperature(d[3]), d[4] >> 4,
            d[4] & 0x0F);
    break;
  case CMD_CCEASE_BUTTON_STATUS:
  {
    static const char *const keys[] = {"fan", "mode", "clock", "temperature", "plus", "minus"};
    if ((d[0] | d[1] | d[2] | d[3] | d[4] | d[5]) == 0)
      out.add("no key");
    for (uint8_t i = 0; i < 6; i++)
      if (d[i])
        out.item("%s %u ms", keys[i], d[i] * 16u);
    out.item("status %02X", d[6]);
    break;
  }
  case CMD_SET_PARAMETER:
    out.add("%s %u:%02u, backlight %u %%, timeout %u", weekday_name(d[0]), d[1], d[2], d[4], d[3]);
    break;
  case CMD_GET_RF_COMMAND:
    describe_rf_telegram(d, out);
    break;
  case CMD_SET_DISPLAY:
    describe_display(d, out);
    break;
  case CMD_SET_RF_ADDRESS:
    out.add("0x%08lX", static_cast<unsigned long>(rf_address(d)));
    break;
  case CMD_SEND_RF_COMMAND:
    describe_rf_telegram(d, out);
    out.item("on address 0x%08lX", static_cast<unsigned long>(rf_address(d + 16)));
    out.bits(d[20], {"repeat the last one first", "wait 250 ms", "also listen there"});
    break;
  case CMD_COMBIFLOW:
    out.add("slow down %u %%, speed up %u %%, faults %02X", d[0], d[1], d[2]);
    break;
  case CMD_SET_COMBIFLOW:
    out.add("exhaust %u %%, %s", d[0], (d[1] & 0x01) ? "filter full" : "filter ok");
    break;
  case RES_GET_BOOTLOADER_VERSION:
  case RES_GET_FIRMWARE_VERSION:
    describe_version(d, d + 3, out);
    out.add(" b%u", d[2]);
    break;
  case RES_GET_SENSOR_DATA:
    out.add("enthalpy sensor %.1f C %u %%, coefficient %u %%, timer %u min", raw_temperature(d[0]), d[1], d[4],
            d[5] * 12u);
    out.item("analog 1-4: %u %u %u %u %%", d[2], d[3], d[11], d[12]);
    out.item("they want supply/exhaust: %u/%u %u/%u %u/%u %u/%u %%", d[7], d[8], d[9], d[10], d[13], d[14], d[15],
             d[16]);
    break;
  case CMD_SET_LEVEL:
    out.add("%s", level_name(d[0]));
    break;
  case CMD_SET_RS232_MODE:
    out.add("%s", d[0] == 0 ? "end" : rs232_mode_name(d[0]));
    break;
  case RES_SET_RS232_MODE:
    out.add("%s", rs232_mode_name(d[0]));
    break;
  case RES_GET_ANALOG_VALUES:
  case CMD_SET_ANALOG_VALUES:
    describe_analog_settings(d, out);
    break;
  case RES_GET_CONNECTOR_BOARD_VERSION:
    describe_version(d, d + 2, out);
    if (d[12])
      out.item("CC Ease v%u.%u", d[12] >> 4, d[12] & 0x0F);
    if (d[13])
      out.item("CC Luxe v%u.%u", d[13] >> 4, d[13] & 0x0F);
    break;
  case RES_GET_COOLING_STATUS:
    out.add("status %u, evaporator %.1f, condenser %.1f, outlet %.1f C, fans +%u %%", d[0], raw_temperature(d[1]),
            raw_temperature(d[2]), raw_temperature(d[3]), d[4]);
    out.bits(d[5], {"condenser sensor fault", "evaporator sensor fault", "outlet sensor fault",
                    "evaporator/condenser difference fault", "no communication"});
    out.item("version %u.%u", d[6], d[7]);
    break;
  case RES_GET_TIME_DELAY:
  case CMD_SET_TIME_DELAY:
    out.add("bathroom switch on %u off %u min, L1 off %u min, boost %u min, filter %u weeks, RF high %u/%u min, "
            "kitchen hood off %u min",
            d[0], d[1], d[2], d[3], d[4], d[5], d[6], d[7]);
    break;
  case RES_GET_VENTILATION_LEVEL:
    out.add("now %s, supply %u %% exhaust %u %%, supply fan %s; supply/exhaust absent %u/%u low %u/%u medium %u/%u "
            "high %u/%u %%",
            level_name(d[8]), d[7], d[6], d[9] == 1 ? "on" : "off", d[3], d[0], d[4], d[1], d[5], d[2], d[11], d[10]);
    if (d[12] || d[13])
      out.item("undocumented bytes %02X %02X", d[12], d[13]);
    break;
  case CMD_SET_VENTILATION_LEVEL:
    out.add("supply/exhaust absent %u/%u low %u/%u medium %u/%u high %u/%u %%", d[3], d[0], d[4], d[1], d[5], d[2],
            d[7], d[6]);
    break;
  case RES_GET_TEMPERATURES:
  {
    out.add("comfort %.1f C", raw_temperature(d[0]));
    static const char *const names[] = {"outside", "supply",       "return",      "exhaust",
                                        "EWT",     "post-heating", "kitchen hood"};
    static const uint8_t bytes[] = {1, 2, 3, 4, 6, 7, 8};
    for (uint8_t i = 0; i < 7; i++)
      if (d[5] & (1u << i))
        out.item("%s %.1f C", names[i], raw_temperature(d[bytes[i]]));
    break;
  }
  case CMD_SET_COMFORT_TEMPERATURE:
    out.add("%.1f C", raw_temperature(d[0]));
    break;
  case RES_GET_STATUS:
    describe_status(d, d[9], d[10], out);
    out.item("active:");
    out.numbers(d[6], "P", 10);
    out.numbers(d[7], "P", 18);
    out.numbers(d[8], "P", 90);
    if ((d[6] | d[7] | d[8]) == 0)
      out.add(" none");
    break;
  case CMD_SET_STATUS:
    describe_status(d, d[6], d[7], out);
    break;
  case RES_GET_FAULTS:
    describe_faults("now", d[0], d[1], d[9], d[13], out);
    describe_faults("last", d[2], d[3], d[10], d[14], out);
    describe_faults("second last", d[4], d[5], d[11], d[15], out);
    describe_faults("third last", d[6], d[7], d[12], d[16], out);
    out.item("filter %s", d[8] == 0 ? "ok" : (d[8] == 1 ? "full" : (d[8] == 2 ? "H2O" : "unknown")));
    break;
  case CMD_RESET_AND_SELF_TEST:
    for (uint8_t i = 0; i < 4; i++)
    {
      static const char *const names[] = {"reset faults", "reset settings", "start self-test", "reset filter hours"};
      if (d[i])
        out.item("%s", names[i]);
    }
    break;
  case RES_GET_OPERATION_HOURS:
  {
    auto hours = [d](uint8_t first) -> unsigned
    { return static_cast<unsigned>(d[first]) << 16 | d[first + 1] << 8 | d[first + 2]; };
    auto short_hours = [d](uint8_t first) -> unsigned { return d[first] << 8 | d[first + 1]; };
    out.add("absent %u h, low %u h, medium %u h, high %u h", hours(0), hours(3), hours(6), hours(17));
    out.item("frost protection %u h, preheating %u h, bypass open %u h, filter %u h", short_hours(9), short_hours(11),
             short_hours(13), short_hours(15));
    break;
  }
  case RES_GET_BYPASS_CONTROL_STATUS:
    out.add("%s, factor %u, position %u, correction %u", d[6] == 1 ? "summer" : "winter", d[2], d[3], d[4]);
    if (d[0] || d[1] || d[5])
      out.item("undocumented bytes %02X %02X %02X", d[0], d[1], d[5]);
    break;
  case RES_GET_PREHEATING_STATUS:
    out.add("valve %s, frost protection %s, preheating %s, %u frost minutes, frost level %u (%s)",
            d[0] == 0 ? "closed" : (d[0] == 1 ? "open" : "unknown"), d[1] ? "on" : "off", d[2] ? "on" : "off",
            static_cast<unsigned>(d[3] << 8 | d[4]), d[5], frost_level_name(d[5]));
    break;
  case CMD_SET_FROST_PROTECTION:
    out.add("frost level %u (%s)", d[1], frost_level_name(d[1]));
    break;
  case RES_GET_RF_STATUS:
    // High byte first, unlike 3E (seen on a ComfoAir 160)
    out.add("address 0x%02X%02X%02X%02X, ID 0x%02X, module %s, learning %s", d[0], d[1], d[2], d[3], d[4],
            d[5] ? "present" : "absent", d[6] ? "on" : "off");
    break;
  case RES_GET_LAST_8_TIMES_PREHEATING:
    out.add("oldest to newest:");
    for (uint8_t i = 0; i < 8; i++)
      out.add(" %u", d[i]);
    break;
  // These temperatures are plain degrees, not halves with an offset: a CA350
  // reports 07 17 00 0A 00 00 12, which is 7, 23 and 18 C.
  case RES_EWT_POST_HEATING:
    out.add("EWT below %u or above %u C +%u %%, kitchen hood +%u %%, post-heating power %u I %u target %u C", d[0],
            d[1], d[2], d[3], d[4], d[5], d[6]);
    break;
  case CMD_SET_EWT_POSTHEATING:
    out.add("EWT below %u or above %u C +%u %%, kitchen hood +%u %%, post-heating target %u C", d[0], d[1], d[2], d[3],
            d[4]);
    break;
  default:
    break;
  }
}

// "D2 temperatures [9] 58 3E 4E ... | comfort 24.0 C, ..."
inline void describe_frame(uint8_t command, const uint8_t *data, uint8_t length, TextWriter &out)
{
  const CommandInfo *info = find_command(command);
  out.add("%02X %s", command, info == nullptr ? "unknown" : info->name);
  if (length == 0)
    return;
  out.add(" [%u] ", length);
  out.hex(data, length);
  if (info == nullptr || info->length == 0 || length < info->length)
    return;
  out.add(" | ");
  describe_message(command, data, out);
}

} // namespace comfoair
} // namespace esphome
