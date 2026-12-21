#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace esphome::cc_ease_display
{

// Standalone wire parser for a passive tap. The main ComfoAir parser also owns
// a command bus and sends ACKs; this parser has no access to the UART.
class DisplayFrameParser
{
public:
  using Payload = std::array<uint8_t, 10>;

  bool consume(uint8_t byte, Payload &display)
  {
    switch (this->state_)
    {
    case State::SYNC:
      if (this->prefix_)
      {
        this->prefix_ = false;
        if (byte == START)
          this->start_();
      }
      else
        this->prefix_ = byte == PREFIX;
      break;
    case State::COMMAND_HIGH:
      this->is_display_ = byte == 0x00;
      this->checksum_ = static_cast<uint8_t>(0xAD + byte);
      this->prefix_ = byte == PREFIX;
      this->state_ = State::COMMAND_LOW;
      break;
    case State::COMMAND_LOW:
      if (this->prefix_ && byte == START)
        this->start_();
      else
      {
        this->is_display_ &= byte == 0x3C;
        this->checksum_ += byte;
        this->prefix_ = byte == PREFIX;
        this->state_ = State::LENGTH;
      }
      break;
    case State::LENGTH:
      if (this->prefix_ && byte == START)
        this->start_();
      else
      {
        this->is_display_ &= byte == this->payload_.size();
        this->checksum_ += byte;
        this->remaining_ = byte;
        this->prefix_ = false;
        this->state_ = byte == 0 ? State::CHECKSUM : State::PAYLOAD;
      }
      break;
    case State::PAYLOAD:
      if (this->prefix_)
      {
        this->prefix_ = false;
        if (byte == PREFIX)
          this->append_(PREFIX);
        else if (byte == START)
          this->start_();  // A new frame interrupted an incomplete frame.
        else
          this->reset_(); // Unexpected control marker, including early stop.
      }
      else if (byte == PREFIX)
        this->prefix_ = true;
      else
        this->append_(byte);
      break;
    case State::CHECKSUM:
      this->checksum_matches_ = byte == this->checksum_;
      this->state_ = byte == PREFIX ? State::CHECKSUM_PREFIX : State::STOP_PREFIX;
      break;
    case State::CHECKSUM_PREFIX:
      if (byte == START)
        this->start_();
      else if (byte == PREFIX)
        this->state_ = State::CHECKSUM_PREFIX_PAIR;
      else
        this->reset_();
      break;
    case State::CHECKSUM_PREFIX_PAIR:
      // A checksum of 0x07 can be raw (07 07 0F) or escaped (07 07 07 0F).
      if (byte == STOP)
        return this->finish_(display);
      if (byte == PREFIX)
        this->state_ = State::STOP_SUFFIX;
      else if (byte == START)
        this->start_();
      else
        this->reset_();
      break;
    case State::STOP_PREFIX:
      if (byte == PREFIX)
        this->state_ = State::STOP_SUFFIX;
      else
        this->reset_();
      break;
    case State::STOP_SUFFIX:
      if (byte == STOP)
        return this->finish_(display);
      if (byte == START)
        this->start_();
      else
        this->reset_(byte == PREFIX);
      break;
    }
    return false;
  }

private:
  static constexpr uint8_t PREFIX = 0x07;
  static constexpr uint8_t START = 0xF0;
  static constexpr uint8_t STOP = 0x0F;
  enum class State : uint8_t
  {
    SYNC,
    COMMAND_HIGH,
    COMMAND_LOW,
    LENGTH,
    PAYLOAD,
    CHECKSUM,
    CHECKSUM_PREFIX,
    CHECKSUM_PREFIX_PAIR,
    STOP_PREFIX,
    STOP_SUFFIX,
  };

  void start_()
  {
    this->state_ = State::COMMAND_HIGH;
    this->prefix_ = false;
  }

  void reset_(bool prefix = false)
  {
    this->state_ = State::SYNC;
    this->prefix_ = prefix;
  }

  void append_(uint8_t byte)
  {
    if (this->is_display_)
      this->payload_[this->payload_.size() - this->remaining_] = byte;
    this->checksum_ += byte;
    if (--this->remaining_ == 0)
      this->state_ = State::CHECKSUM;
  }

  bool finish_(Payload &display)
  {
    this->reset_();
    if (!this->is_display_ || !this->checksum_matches_)
      return false;
    display = this->payload_;
    return true;
  }

  State state_{State::SYNC};
  bool prefix_{false};
  bool is_display_{false};
  bool checksum_matches_{false};
  uint8_t checksum_{0};
  uint8_t remaining_{0};
  Payload payload_{};
};

} // namespace esphome::cc_ease_display
