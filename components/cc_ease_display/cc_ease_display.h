#pragma once

#include "display_frame_parser.h"
#include "esphome/components/text_sensor/text_sensor.h"
#include "esphome/components/uart/uart.h"
#include "esphome/core/component.h"

namespace esphome::cc_ease_display
{

class CcEaseDisplay : public text_sensor::TextSensor, public Component, public uart::UARTDevice
{
public:
  void loop() override
  {
    uint8_t byte;
    DisplayFrameParser::Payload display;
    while (this->available() > 0 && this->read_byte(&byte))
    {
      if (!this->parser_.consume(byte, display) || (this->has_display_ && display == this->last_display_))
        continue;
      this->last_display_ = display;
      this->has_display_ = true;

      constexpr char digits[] = "0123456789ABCDEF";
      char hex[2 * DisplayFrameParser::Payload{}.size() + 1]{};
      for (size_t i = 0; i < display.size(); i++)
      {
        hex[2 * i] = digits[display[i] >> 4];
        hex[2 * i + 1] = digits[display[i] & 0x0F];
      }
      this->publish_state(hex);
    }
  }

private:
  DisplayFrameParser parser_;
  bool has_display_{false};
  DisplayFrameParser::Payload last_display_{};
};

} // namespace esphome::cc_ease_display
