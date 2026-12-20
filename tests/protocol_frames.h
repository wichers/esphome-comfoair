#pragma once

#include "protocol_support.h"

inline const std::vector<uint8_t> escaped_frame{7, 0xF0, 0, 0x10, 1, 7, 7, 0xC5, 7, 0x0F};

struct WireParserFixture
{
  TestUART uart;
  TestComfoAir component;
  struct
  {
    uint8_t before{0xA5};
    uint8_t data[esphome::comfoair::MAX_MESSAGE_SIZE]{};
    uint8_t after{0x5A};
  } guarded;
  uint8_t offset{0};
  WireParserFixture() { component.set_uart_parent(&uart); }
  esphome::comfoair::rx_status feed(const std::vector<uint8_t> &wire)
  {
    using namespace esphome::comfoair;
    rx_status status = RX_STATUS_DEFAULT;
    for (uint8_t octet : wire)
    {
      status = component.checkRx_(guarded.data, &offset, octet);
      CHECK(offset < MAX_MESSAGE_SIZE);
      CHECK(guarded.before == 0xA5 && guarded.after == 0x5A);
    }
    return status;
  }
};

inline void wire_escapes_all_prefix_suffix_pairs()
{
  using namespace esphome::comfoair;
  WireParserFixture test;
  const auto *received = test.guarded.data;
  uint8_t message[] = {0, 0x10, 1, 0x07};
  CHECK(test.component.calcChecksum_(message) == 0xC5);
  test.component.write_command_(0x10, message + 3, 1);
  CHECK(test.uart.output == escaped_frame);
  CHECK(wire_frame(0x10, {7}) == escaped_frame);
  CHECK(test.feed(escaped_frame) == RX_STATUS_RECEIVED_MESSAGE && received[3] == 7);

  // 07 07 0F inside the data is an escaped 07 followed by data, not STOP.
  CHECK(test.feed({7, 0xF0, 0, 0x10, 4, 7, 7, 0x0F, 80, 81, 0x78, 7, 0x0F}) == RX_STATUS_RECEIVED_MESSAGE);
  CHECK(received[3] == 7 && received[4] == 0x0F && received[6] == 81);
  for (unsigned suffix = 0; suffix <= 255; ++suffix)
  {
    const std::vector<uint8_t> data{7, uint8_t(suffix), 7, 7};
    const auto expected = wire_frame(0x10, data);
    test.uart.output.clear();
    CHECK(test.component.write_command_(0x10, data.data(), data.size()));
    CHECK(test.uart.output == expected);
    CHECK(test.feed(expected) == RX_STATUS_RECEIVED_MESSAGE);
    CHECK(std::equal(data.begin(), data.end(), received + 3));
  }
}

inline void wire_accepts_escaped_and_legacy_raw_checksum()
{
  using namespace esphome::comfoair;
  WireParserFixture test;
  const std::vector<uint8_t> escaped{7, 0xF0, 0, 0x5A, 0, 7, 7, 7, 0x0F};
  CHECK(test.component.write_command_(0x5A, nullptr, 0));
  CHECK(test.uart.output == escaped);
  CHECK(test.feed(escaped) == RX_STATUS_RECEIVED_MESSAGE);
  CHECK(test.feed({7, 0xF0, 0, 0x5A, 0, 7, 7, 0x0F}) == RX_STATUS_RECEIVED_MESSAGE);
}

inline void wire_rejects_bad_frames_and_resynchronizes()
{
  using namespace esphome::comfoair;
  WireParserFixture test;
  auto corrupt = escaped_frame;
  corrupt[7] ^= 1;
  CHECK(test.feed(corrupt) == RX_STATUS_RECEIVED_INVALID_MESSAGE);
  CHECK(test.offset == 0);
  CHECK(test.feed({7, 0xF0, 0, 0x10}) != RX_STATUS_RECEIVED_MESSAGE);
  CHECK(test.feed(escaped_frame) == RX_STATUS_RECEIVED_MESSAGE);
  auto wrong_length = escaped_frame;
  wrong_length[4] = 2;
  CHECK(test.feed(wrong_length) == RX_STATUS_RECEIVED_INVALID_MESSAGE);
  test.feed(std::vector<uint8_t>(MAX_MESSAGE_SIZE * 4, 0x55));
  CHECK(test.feed(escaped_frame) == RX_STATUS_RECEIVED_MESSAGE);
  CHECK(test.feed(wire_ack) == RX_STATUS_RECEIVED_ACK);
  CHECK(test.feed({0x55, 7, 0xF3}) == RX_STATUS_RECEIVED_ACK);
  CHECK(test.offset == 0);
}

inline void wire_maximum_payload_fits_even_when_fully_escaped()
{
  using namespace esphome::comfoair;
  WireParserFixture test;
  // 30 data bytes plus checksum escaped, and the 7-byte fixed overhead.
  std::vector<uint8_t> payload(30, 7);
  CHECK(test.component.write_command_(0x6A, payload.data(), payload.size()));
  CHECK(test.uart.output == wire_frame(0x6A, payload));
  CHECK(test.uart.output.size() == 69 && test.uart.output.size() <= MAX_MESSAGE_SIZE);
  CHECK(test.feed(test.uart.output) == RX_STATUS_RECEIVED_MESSAGE);
  CHECK(test.guarded.data[2] == 30);
  CHECK(std::equal(payload.begin(), payload.end(), test.guarded.data + 3));
  test.uart.output.clear();
  payload.push_back(7);
  CHECK(!test.component.write_command_(0x10, payload.data(), payload.size()));
  CHECK(test.uart.output.empty());
  CHECK(test.feed({7, 0xF0, 0, 0x10, 31}) == RX_STATUS_RECEIVED_INVALID_MESSAGE);
  CHECK(test.offset == 0);
}

inline void wire_receive_loop_only_acks_complete_valid_messages()
{
  auto corrupt = escaped_frame;
  corrupt[7] ^= 1;
  for (const auto &wire : {escaped_frame, corrupt, wire_ack, std::vector<uint8_t>{7, 0xF0, 0, 0x10}})
  {
    DecoderFixture test;
    receive(test.component, test.uart, wire);
    CHECK(test.uart.output == (wire == escaped_frame ? wire_ack : std::vector<uint8_t>{}));
  }
}
