#pragma once

#include "esphome/components/comfoair/comfoair.h"
#include "protocol_clock.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <numeric>
#include <vector>

inline const char *test_case_name = "startup";

// Keep checks active even when the firmware build defines NDEBUG.
#define CHECK(condition)                                                                                               \
  do                                                                                                                   \
  {                                                                                                                    \
    if (!(condition))                                                                                                  \
    {                                                                                                                  \
      std::fprintf(stderr, "FAIL %s (%s:%d): %s\n", test_case_name, __FILE__, __LINE__, #condition);                   \
      std::abort();                                                                                                    \
    }                                                                                                                  \
  } while (0)

class TestUART : public esphome::uart::UARTComponent
{
public:
  std::vector<uint8_t> output;
  std::deque<uint8_t> input;
  void write_array(const uint8_t *data, size_t len) override { output.insert(output.end(), data, data + len); }
  bool peek_byte(uint8_t *data) override
  {
    if (input.empty())
      return false;
    *data = input.front();
    return true;
  }
  bool read_array(uint8_t *data, size_t len) override
  {
    if (input.size() < len)
      return false;
    while (len--)
    {
      *data++ = input.front();
      input.pop_front();
    }
    return true;
  }
  size_t available() override { return input.size(); }
  esphome::uart::UARTFlushResult flush() override { return esphome::uart::UARTFlushResult::UART_FLUSH_RESULT_SUCCESS; }

protected:
  void check_logger_conflict() override {}
};

class TestComfoAir : public esphome::comfoair::ComfoAirComponent
{
public:
  using ComfoAirComponent::bootloader_version_;
  using ComfoAirComponent::bootloader_version_received_;
  using ComfoAirComponent::bus_busy_since_;
  using ComfoAirComponent::bus_owner_;
  using ComfoAirComponent::BusOwner;
  using ComfoAirComponent::calcChecksum_;
  using ComfoAirComponent::caRxIdx_u8;
  using ComfoAirComponent::check_communication_;
  using ComfoAirComponent::checkRx_;
  using ComfoAirComponent::connector_board_version_;
  using ComfoAirComponent::connector_board_version_received_;
  using ComfoAirComponent::firmware_version_;
  using ComfoAirComponent::firmware_version_received_;
  using ComfoAirComponent::last_command_sent_;
  using ComfoAirComponent::parseRxMessage_;
  using ComfoAirComponent::publish_observed_diagnostics_;
  using ComfoAirComponent::queued_command_count_;
  using ComfoAirComponent::queued_commands_;
  using ComfoAirComponent::send_control_command_;
  using ComfoAirComponent::update_counter_;
  using ComfoAirComponent::write_command_;
};

// Wire fixtures follow registers.h, not the component's encoder. Keep a few
// literal known frames as independent goldens for this builder too.
inline std::vector<uint8_t> wire_frame(uint8_t command, const std::vector<uint8_t> &payload)
{
  const uint8_t length = payload.size();
  std::vector<uint8_t> result{0x07, 0xF0, 0x00, command, length};
  auto append_escaped = [&result](uint8_t byte)
  {
    result.push_back(byte);
    if (byte == 0x07)
      result.push_back(byte);
  };
  for (auto byte : payload)
    append_escaped(byte);
  append_escaped(std::accumulate(payload.begin(), payload.end(), 173 + command + length) & 0xFF);
  result.insert(result.end(), {0x07, 0x0F});
  return result;
}

inline const std::vector<uint8_t> wire_ack{0x07, 0xF3};

inline void receive(TestComfoAir &component, TestUART &input, const std::vector<uint8_t> &wire)
{
  CHECK(input.input.empty());
  input.input.assign(wire.begin(), wire.end());
  component.loop();
  CHECK(input.input.empty());
}

struct DecoderFixture
{
  TestUART uart;
  TestComfoAir component;
  DecoderFixture()
  {
    component.set_uart_parent(&uart);
    component.setup();
  }
  void decode(uint8_t command, std::initializer_list<uint8_t> payload)
  {
    std::vector<uint8_t> message{0, command, uint8_t(payload.size())};
    message.insert(message.end(), payload.begin(), payload.end());
    CHECK(component.parseRxMessage_(message.data()));
    component.publish_observed_diagnostics_();
  }
};

template <typename Function> void run_case(const char *name, Function run)
{
  test_case_name = name;
  test_clock::now_ms = 10000;
  CHECK(esphome::millis() == 10000);
  run();
  std::printf("PASS %s\n", name);
}
