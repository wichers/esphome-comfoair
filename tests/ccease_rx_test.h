#pragma once

#include <cstdio>
#include <cstdlib>
#include <deque>
#include <string>
#include <vector>

#include "esphome/components/cc_ease_display/cc_ease_display.h"

class DisplayTestUART : public esphome::uart::UARTComponent
{
public:
  void write_array(const uint8_t *, size_t) override { ++this->writes; }
  bool read_array(uint8_t *data, size_t len) override
  {
    if (len > this->input.size())
      return false;
    for (size_t i = 0; i < len; i++)
    {
      data[i] = this->input.front();
      this->input.pop_front();
    }
    return true;
  }
  bool peek_byte(uint8_t *data) override
  {
    if (this->input.empty())
      return false;
    *data = this->input.front();
    return true;
  }
  size_t available() override { return this->input.size(); }
  esphome::uart::UARTFlushResult flush() override
  {
    ++this->flushes;
    return esphome::uart::UARTFlushResult::UART_FLUSH_RESULT_SUCCESS;
  }
  void check_logger_conflict() override {}
  std::deque<uint8_t> input;
  unsigned writes{0};
  unsigned flushes{0};
};

inline void check_cc_ease_receive_only(esphome::cc_ease_display::CcEaseDisplay &display)
{
  const auto require = [](bool condition, const char *description)
  {
    if (!condition)
    {
      std::fprintf(stderr, "FAIL CC Ease RX-only: %s\n", description);
      std::exit(1);
    }
  };
  DisplayTestUART uart;
  display.set_uart_parent(&uart);
  unsigned publications = 0;
  display.add_on_state_callback([&publications](const std::string &) { ++publications; });
  const auto rx = [&](const std::vector<uint8_t> &wire)
  {
    uart.input.insert(uart.input.end(), wire.begin(), wire.end());
    display.loop();
    require(uart.input.empty(), "input was not drained");
    require(uart.writes == 0 && uart.flushes == 0, "unexpected UART transmission or flush");
  };

  // Literal one-direction wire frame: ChristianGue, esphome-comfoair issue #113.
  // 07 07 is the escaped last minute digit, not two payload bytes.
  const std::vector<uint8_t> actual{7, 0xF0, 0, 0x3C, 10, 0x82, 0x0E, 0xE6, 0x66,
                                    7, 7, 0x5B, 0, 0, 0, 0xE0, 0x11, 7, 0x0F};
  // Actual unrelated telemetry from the same capture (0xE0 bypass status).
  rx({7, 0xF3, 7, 0xF0, 0, 0xE0, 7, 0, 0, 5, 0, 5, 0, 0, 0x9E, 7, 0x0F});
  require(!display.has_state() && publications == 0, "unrelated traffic produced a startup state");

  rx({actual.begin(), actual.begin() + 10});
  require(!display.has_state(), "incomplete escaped frame was published");
  rx({actual.begin() + 10, actual.end()});
  require(display.has_state() && display.state == "820EE666075B000000E0" && publications == 1,
          "capture payload did not round-trip as 20 upper-case hex characters");
  rx(actual);
  require(publications == 1, "duplicate display frame was republished");

  auto bad_checksum = actual;
  bad_checksum[16] ^= 0x01;
  rx(bad_checksum);
  auto wrong_command_high = actual;
  wrong_command_high[2] = 1;
  wrong_command_high[16] = 0x12;
  rx(wrong_command_high);
  rx({7, 0xF0, 0, 0x3C, 9, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xF2, 7, 0x0F});
  rx({7, 0xF0, 0, 0x3C, 11, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xF4, 7, 0x0F});
  // A 0x07 followed by a non-control byte is not a valid data escape.
  auto bad_escape = actual;
  bad_escape.erase(bad_escape.begin() + 10);
  rx(bad_escape);
  require(publications == 1, "invalid header, length, checksum or escape replaced the state");

  // Feed an interrupted frame, followed by a synthetic minute change (digit 8).
  rx({7, 0xF0, 0, 0x3C, 10, 0x82});
  const std::vector<uint8_t> changed{7, 0xF0, 0, 0x3C, 10, 0x82, 0x0E, 0xE6, 0x66,
                                     0x7F, 0x5B, 0, 0, 0, 0xE0, 0x89, 7, 0x0F};
  rx(changed);
  require(display.state == "820EE6667F5B000000E0" && publications == 2, "failed to resynchronize and report a change");

  // Synthetic 0x07 checksum accepted in both encodings. Embedded 07 F0,
  // 07 F3 and 07 0F remain payload because each leading 07 is stuffed.
  for (bool escaped_checksum : {false, true})
  {
    std::vector<uint8_t> escape_case{7, 0xF0, 0, 0x3C, 10, 7, 7, 0xF0, 7, 7, 0xF3, 7, 7, 0x0F,
                                     0, 0, 0, 0x0D, 7};
    if (escaped_checksum)
      escape_case.push_back(7);
    escape_case.insert(escape_case.end(), {7, 0x0F});
    rx(escape_case);
    require(display.state == "07F007F3070F0000000D", "payload or checksum escaping was mishandled");
  }
  require(publications == 3, "duplicate checksum variants should expose identical state");
  std::puts("PASS CC Ease RX-only: replay, exact payload, resynchronization, bad frames, no writes");
}
