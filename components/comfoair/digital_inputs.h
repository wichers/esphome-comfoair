#pragma once

// Passive 0x04 input readback, based on Juxi98/comfoair-unleashed (GPL-3.0).
// Never schedules 0x03; the owner of the UART transaction has not changed.
#include "esphome/components/binary_sensor/binary_sensor.h"
#include "esphome/core/hal.h"
#include "registers.h"

namespace esphome
{
namespace comfoair
{

class DigitalInputObserver
{
public:
  enum Input : uint8_t
  {
    L1,
    L2,
    BATHROOM,
    KITCHEN_HOOD,
    EXTERNAL_FILTER,
    HEAT_RECOVERY,
    BATHROOM_2,
    COUNT
  };

  void set_entity(Input input, binary_sensor::BinarySensor *entity)
  {
    this->entities_[input] = entity;
    if (entity != nullptr)
      this->configured_ |= 1U << input;
  }

  // Called only for a complete, checksummed unit frame, after unescaping.
  // The documented layout is two bytes; don't infer flags from other lengths.
  void observe(const uint8_t *frame)
  {
    if (!this->configured_ || frame[0] != 0 || frame[1] != RES_GET_INPUTS || frame[2] != 2)
      return;
    this->bits_ = (frame[3] & 0x03U) | ((frame[4] & 0x1FU) << 2U);
    this->seen_at_ = millis();
    this->valid_ = true;
    this->pending_ = this->configured_;
  }

  template <typename SafeToPublish> void publish(uint32_t timeout, SafeToPublish safe)
  {
    for (uint8_t i = 0; i < COUNT; ++i)
    {
      // Independent expiry even while other registers keep responding. Check
      // after each callback too, in case it occupied the CPU past the deadline.
      if (this->valid_ && millis() - this->seen_at_ > timeout)
      {
        this->valid_ = false;
        this->pending_ = this->configured_;
        i = 0; // Earlier entities may still hold the formerly fresh snapshot.
      }
      if (!this->pending_ || !safe())
        return;
      const uint8_t bit = 1U << i;
      if (this->pending_ & bit)
      {
        this->pending_ &= ~bit;
        if (this->valid_)
          this->entities_[i]->publish_state((this->bits_ & bit) != 0);
        else
          this->entities_[i]->invalidate_state();
      }
    }
  }

private:
  binary_sensor::BinarySensor *entities_[COUNT]{};
  uint32_t seen_at_{0};
  uint8_t configured_{0};
  uint8_t pending_{0};
  uint8_t bits_{0};
  bool valid_{false};
};

} // namespace comfoair
} // namespace esphome
