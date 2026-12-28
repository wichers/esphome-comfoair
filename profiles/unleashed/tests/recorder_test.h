#pragma once

// Tests of the frame parser, the message texts and the recorder. Included by
// protocol_test.h, which provides CHECK, TestUART, TestComfoAir and
// expected_frame().

#include "esphome/components/comfoair/comfoair.h"
#include <random>
#include <string>
#include <vector>

// Log lines of the running test, filled by logger.on_message in protocol.yaml.
inline std::vector<std::string> &test_log()
{
  static std::vector<std::string> lines;
  return lines;
}

inline unsigned count_log(const std::string &text)
{
  unsigned count = 0;
  for (const std::string &line : test_log())
    count += line.find(text) != std::string::npos;
  return count;
}

inline std::vector<uint8_t> from_hex(const std::string &text)
{
  std::vector<uint8_t> bytes;
  for (size_t i = 0; i + 1 < text.size(); i += 3)
    bytes.push_back(static_cast<uint8_t>(std::stoi(text.substr(i, 2), nullptr, 16)));
  return bytes;
}

inline std::string to_hex(const uint8_t *data, uint8_t length)
{
  char text[400];
  esphome::comfoair::TextWriter(text, sizeof(text)).hex(data, length);
  return text;
}

struct FrameSample
{
  const char *frame;
  const char *text;
};

// Captured from real units and quoted with their checksum.
static const FrameSample CAPTURED_FRAMES[] = {
    // ComfoAir 350 with a CC-Ease (wichers/esphome-comfoair issue 113).
    {"07 F0 00 CE 0E 0F 19 37 0F 19 37 37 37 03 01 5A 5A 00 00 6D 07 0F",
     "CE ventilation levels [14] 0F 19 37 0F 19 37 37 37 03 01 5A 5A 00 00 | now medium, supply 55 % exhaust 55 %, "
     "supply fan on; supply/exhaust absent 15/15 low 25/25 medium 55/55 high 90/90 %"},
    {"07 F0 00 D2 09 58 3E 4E 52 43 0F 28 28 28 88 07 0F",
     "D2 temperatures [9] 58 3E 4E 52 43 0F 28 28 28 | comfort 24.0 C, outside 11.0 C, supply 19.0 C, return 21.0 C, "
     "exhaust 13.5 C"},
    // The length 07 is not doubled.
    {"07 F0 00 E0 07 00 00 05 00 05 00 00 9E 07 0F",
     "E0 bypass control [7] 00 00 05 00 05 00 00 | winter, factor 5, position 0, correction 5"},
    {"07 F0 00 E2 06 00 00 00 00 00 03 98 07 0F",
     "E2 preheating status [6] 00 00 00 00 00 03 | valve closed, frost protection off, preheating off, 0 frost "
     "minutes, frost level 3 (nominal)"},
    {"07 F0 00 EC 07 07 07 17 00 0A 00 00 12 DA 07 0F",
     "EC EWT and post-heating [7] 07 17 00 0A 00 00 12 | EWT below 7 or above 23 C +0 %, kitchen hood +10 %, "
     "post-heating power 0 I 0 target 18 C"},
    // With a made-up address: the real one identifies an installation.
    {"07 F0 00 3E 04 12 34 56 78 03 07 0F", "3E RF network address [4] 12 34 56 78 | 0x78563412"},
    {"07 F0 00 9C 01 04 4E 07 0F", "9C RS232 mode [1] 04 | PC log mode"},
    {"07 F0 00 3C 0A 82 0E E6 66 07 07 5B 00 00 00 E0 11 07 0F",
     "3C panel display [10] 82 0E E6 66 07 5B 00 00 00 E0 | Sun 14:47, level 2, AUTO, fan, house, supply air, "
     "exhaust air"},
    // ComfoAir 550 with a CC-Ease (Home Assistant community, topic 173243 post 689).
    {"07 F0 00 CE 0E 0F 28 46 0F 28 46 28 28 02 01 5A 5A 00 00 8A 07 0F",
     "CE ventilation levels [14] 0F 28 46 0F 28 46 28 28 02 01 5A 5A 00 00 | now low, supply 40 % exhaust 40 %, "
     "supply fan on; supply/exhaust absent 15/15 low 40/40 medium 70/70 high 90/90 %"},
    {"07 F0 00 3C 0A 84 70 CF 5B 7D 06 00 00 00 E2 76 07 0F",
     "3C panel display [10] 84 70 CF 5B 7D 06 00 00 00 E2 | Mon 3:26, level 1, MANUAL, FILTER, I, fan, bypass, house, "
     "supply air, exhaust air"},
    {"07 F0 00 40 15 00 00 12 5E 00 06 04 A2 0F 28 BD 00 00 00 00 00 A5 5A 5A A5 00 10 07 0F",
     "40 RF telegram to send [21] 00 00 12 5E 00 06 04 A2 0F 28 BD 00 00 00 00 00 A5 5A 5A A5 00 | open for linking "
     "(0x06) from ComfoAir 0x12/5E to all 0x00/00, lifetime 0, 4 data bytes: A2 0F 28 BD 00 00 00 00 00, on address "
     "0xA55A5AA5"},
    // StorkAir WHR 930 (topic 18473 post 57).
    {"07 F0 00 04 02 00 00 B3 07 0F", "04 inputs [2] 00 00 | none active"},
    {"07 F0 00 0C 06 5A 64 02 B8 02 80 B9 07 0F",
     "0C fan status [6] 5A 64 02 B8 02 80 | supply 90 % 2693 rpm, exhaust 100 % 2929 rpm"},
    {"07 F0 00 0E 04 00 FF 00 00 BE 07 0F",
     "0E valve status [4] 00 FF 00 00 | bypass 0 %, preheating valve unknown, motor currents 0 and 0"},
    {"07 F0 00 10 04 44 4B 4A 45 DF 07 0F",
     "10 temperature status [4] 44 4B 4A 45 | outside 14.0, supply 17.5, return 17.0, exhaust 14.5 C"},
    {"07 F0 00 6A 0D 03 46 20 43 41 33 35 30 20 6C 75 78 65 87 07 0F",
     "6A firmware version [13] 03 46 20 43 41 33 35 30 20 6C 75 78 65 | CA350 luxe v3.70 b32"},
    {"07 F0 00 9C 01 01 4B 07 0F", "9C RS232 mode [1] 01 | PC only"},
    // Unit not named (topic 173243 post 582).
    {"07 F0 00 DE 14 00 23 16 01 CF 3C 00 2F AE 04 02 00 00 A8 9A 2A 6A 00 00 4B E8 07 0F",
     "DE operating hours [20] 00 23 16 01 CF 3C 00 2F AE 04 02 00 00 A8 9A 2A 6A 00 00 4B | absent 8982 h, low 118588 "
     "h, medium 12206 h, high 75 h, frost protection 1026 h, preheating 0 h, bypass open 43162 h, filter 10858 h"},
};

// The command and its data.
static const FrameSample MESSAGES[] = {
    // Logged from a ComfoAir 350 with a CC-Ease (topic 173243 post 855). Its sensor
    // data is three bytes longer than documented.
    {"3C 88 10 BF 06 06 77 00 00 00 E2", "Tue 0:11, level A, MANUAL, fan, bypass, house, supply air, exhaust air"},
    {"98 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00",
     "enthalpy sensor -20.0 C 0 %, coefficient 0 %, timer 0 min, analog 1-4: 0 0 0 0 %, they want supply/exhaust: 0/0 "
     "0/0 0/0 0/0 %"},
    {"E0 00 00 05 64 05 00 01", "summer, factor 5, position 100, correction 5"},
    {"EC 07 17 17 18 00 00 00",
     "EWT below 7 or above 23 C +23 %, kitchen hood +24 %, post-heating power 0 I 0 target 0 C"},
    // Logged from a Wernig G90-380 with a ComfoSense 67 (topic 173243 post 893).
    {"3C 81 10 BF 3F 3F 06 00 00 00 E0", "Sat 0:00, level 1, MANUAL, fan, house, supply air, exhaust air"},
    {"D6 00 01 01 02 00 00 00 00 00 02 00",
     "left, small, installed: bypass, enthalpy exchanger without sensor, active: none"},
    // Made up from doc/protocol.md.
    {"04 01 02", "L1, kitchen hood switch"},
    {"04 00 00", "none active"},
    {"0C 28 32 05 DC 04 E2", "supply 40 % 1250 rpm, exhaust 50 % 1500 rpm"},
    {"0E 64 01 02 03", "bypass 100 %, preheating valve open, motor currents 2 and 3"},
    {"0E FF 02 00 00", "bypass unknown, preheating valve unknown, motor currents 0 and 0"},
    {"10 3C 4E 52 43", "outside 10.0, supply 19.0, return 21.0, exhaust 13.5 C"},
    {"12 00", "no key pressed"},
    {"14 00 80 FF 10", "1: 0.0 V, 2: 5.0 V, 3: 10.0 V, 4: 0.6 V"},
    {"35 04 0E 05 54 12", "Wed 14:05, room 22.0 C, panel v1.02"},
    {"37 00 06 00 00 00 00 02", "mode 96 ms, status 02"},
    {"37 00 00 00 00 00 00 03", "no key, status 03"},
    {"38 04 0E 05 1E 64", "Wed 14:05, backlight 100 %, timeout 30"},
    {"39 00 00 03 21 FA 02 01 03 00 00 00 00 00 00 00 00",
     "set speed (0x02) from remote 0x03/21 to all 0x00/00, lifetime 250, 1 data bytes: 03 00 00 00 00 00 00 00 00"},
    {"3C 88 10 BF 06 06 77 00 5B ED 00", "Tue 0:11, level A, shows 2.5, MANUAL, fan"},
    // ComfoAir 160 with a ComfoSense: INIT and the party timer.
    {"3C 81 10 BF 3F 3F 06 54 50 00 E0", "Sat 0:00, InR, MANUAL, fan, house, supply air, exhaust air"},
    {"3C 81 10 BF 3F 3F 4F 00 00 78 E0", "Sat 0:00, level 3, shows  t, MANUAL, fan, house, supply air, exhaust air"},
    {"3C 00 00 00 00 00 00 00 00 00 00", ""},
    {"4B 0A 05 00", "slow down 10 %, speed up 5 %, faults 00"},
    {"4C 28 01", "exhaust 40 %, filter full"},
    {"6A 01 28 20 43 41 31 36 30 20 20 20 20 20", "CA160 v1.40 b32"},
    {"98 54 2D 0A 14 1E 05 00 01 02 03 04 28 32 05 06 07 08",
     "enthalpy sensor 22.0 C 45 %, coefficient 30 %, timer 60 min, analog 1-4: 10 20 40 50 %, they want "
     "supply/exhaust: 1/2 3/4 5/6 7/8 %"},
    {"99 01", "absent"},
    {"9B 00", "end"},
    {"9E 11 01 10 00 64 32 00 64 32 00 64 32 00 64 32 0A 5A 28 01",
     "present: 1, RF, 1 0-100 % set 50 regulate, 2 0-100 % set 50 control, 3 0-100 % set 50 control, 4 0-100 % set 50 "
     "control, RF 10-90 % set 40 control negative, priority weekly program"},
    {"A2 00 06 43 42 43 20 20 20 20 20 20 76 12 34", "CBC v0.06, CC-Ease v1.02, CC-Luxe v3.04"},
    {"AA 01 28 3C 2A 05 11 01 02",
     "status 1, evaporator 0.0, condenser 10.0, outlet 1.0 C, fans +5 %, condenser sensor fault, no communication, "
     "v1.02"},
    {"CA 05 1E 00 3C 10 0A 1E 07",
     "bathroom switch on 5 off 30 min, L1 off 0 min, boost 60 min, filter 16 weeks, RF high 10/30 min, kitchen hood "
     "off 7 min"},
    {"CF 0F 23 32 10 24 33 46 47 00", "supply/exhaust absent 16/15 low 36/35 medium 51/50 high 71/70 %"},
    {"D3 54", "22.0 C"},
    {"D6 00 01 02 02 00 00 01 02 01 00 00", "right, small, installed: bypass, active: P10 P19 P90"},
    {"D6 00 00 00 00 00 00 00 00 00 00 00", "side unknown, size unknown, installed: nothing, active: none"},
    {"D7 01 01 01 01 45 00 02 01",
     "left, large, installed: preheating, bypass, fireplace, post-heating, post-heating PWM, enthalpy exchanger "
     "without sensor, EWT regulated"},
    {"DA 03 01 01 00 00 02 00 00 01 01 00 00 00 80 01 00 00",
     "now A1 A2 A0 E1 EA1, last A1 A9, second last E2, third last none, filter full"},
    {"DA 00 00 00 00 00 00 00 00 02 00 00 00 00 00 00 00 00",
     "now none, last none, second last none, third last none, filter H2O"},
    {"DB 01 00 00 01", "reset faults, reset filter hours"},
    {"E3 00 03", "frost level 3 (nominal)"},
    {"E6 BD 28 0F A2 5E 01 00", "address 0xBD280FA2, ID 0x5E, module present, learning off"},
    {"EA 01 02 03 04 05 06 07 08", "oldest to newest: 1 2 3 4 5 6 7 8"},
    {"ED 07 17 00 0A 12", "EWT below 7 or above 23 C +0 %, kitchen hood +10 %, post-heating target 18 C"},
};

// What the parser finds in these bytes, one item per line. The line can go
// silent for a while after the first bytes.
inline std::string parse_line(const std::vector<uint8_t> &bytes, size_t before_silence = 0)
{
  LineParser parser;
  std::string found;
  auto report = [&found](const LineItem &item)
  {
    if (item.type == LineItem::ACK)
      found += "ACK";
    else if (item.type == LineItem::FRAME)
      found += to_hex(&item.command, 1) + (item.length == 0 ? "" : " ") + to_hex(item.data, item.length);
    else
      found += std::string(item.reason) + ": " + to_hex(item.raw, item.raw_length);
    found += "\n";
  };
  for (size_t i = 0; i < bytes.size(); i++)
  {
    parser.feed(bytes[i], report);
    if (i + 1 == before_silence)
      parser.flush(report);
  }
  parser.flush(report);
  CHECK(parser.idle());
  return found;
}

inline void run_frame_tests()
{
  for (const FrameSample &sample : CAPTURED_FRAMES)
  {
    LineParser parser;
    unsigned frames = 0;
    const auto bytes = from_hex(sample.frame);
    for (uint8_t byte : bytes)
    {
      parser.feed(byte,
                  [&](const LineItem &item)
                  {
                    CHECK(item.type == LineItem::FRAME && item.raw_length == bytes.size());
                    char text[460];
                    TextWriter out(text, sizeof(text));
                    describe_frame(item.command, item.data, item.length, out);
                    CHECK(std::string(text) == sample.text);
                    frames++;
                  });
    }
    CHECK(frames == 1 && parser.idle());
  }
  for (const FrameSample &sample : MESSAGES)
  {
    const auto bytes = from_hex(sample.frame);
    CHECK(find_command(bytes[0]) != nullptr && find_command(bytes[0])->length <= bytes.size() - 1);
    char text[460];
    TextWriter out(text, sizeof(text));
    describe_message(bytes[0], bytes.data() + 1, out);
    CHECK(std::string(text) == sample.text);
  }

  // Any data gives a text that ends inside the buffer. Shorter data than
  // documented is not explained: the exact-sized storage catches a read past it.
  std::mt19937 random(1);
  for (unsigned command = 0; command < 256; command++)
  {
    const CommandInfo *info = find_command(command);
    for (unsigned round = 0; round < 50; round++)
    {
      std::vector<uint8_t> data(round < 2 ? LineParser::MAX_DATA : random() % (LineParser::MAX_DATA + 1));
      for (uint8_t &byte : data)
        byte = round == 0 ? 0xFF : random();
      char text[80];
      TextWriter out(text, sizeof(text));
      describe_frame(command, data.data(), data.size(), out);
      CHECK(strlen(text) < sizeof(text));
      if (info == nullptr || data.size() < info->length)
        CHECK(strstr(text, " | ") == nullptr);
    }
  }

  // The full readout only reads, and every reply has a name and a length.
  for (uint8_t command : READ_COMMANDS)
  {
    CHECK(strncmp(find_command(command)->name, "get ", 4) == 0 && find_command(command)->length == 0);
    CHECK(find_command(command + 1)->length != 0);
    CHECK(TestComfoAir::response_for_command_(command) == command + 1);
  }

  const std::string temperatures = "D2 58 3E 4E 52 43 0F 28 28 28\n";
  auto parse = [](const char *hex) { return parse_line(from_hex(hex)); };
  // ACKs before, inside and after a frame leave it whole.
  CHECK(parse("07 F3 07 F0 00 D2 09 58 3E 07 F3 4E 52 43 0F 28 28 28 88 07 0F 07 F3") ==
        "ACK\nACK\n" + temperatures + "ACK\n");
  CHECK(parse("07 F0 07 F3 00 D2 09 58 3E 4E 52 43 0F 28 28 28 07 F3 88 07 0F") == "ACK\nACK\n" + temperatures);
  // One 00 too many, as seen on the line of a ComfoAir 160 with a ComfoSense:
  // before the command, in the data and before the end.
  CHECK(parse("07 F0 00 00 D2 09 58 3E 4E 52 43 0F 28 28 28 88 07 0F") ==
        "wrong length: 07 F0 00 00 D2 09 58 3E 4E 52 43 0F 28 28 28 88 07 0F\n");
  CHECK(parse("07 F0 00 D2 09 58 00 3E 4E 52 43 0F 28 28 28 88 07 0F 07 F0 00 9C 01 02 4C 07 0F") ==
        "no end marker: 07 F0 00 D2 09 58 00 3E 4E 52 43 0F 28 28 28 88 07 0F\n9C 02\n");
  CHECK(parse("07 F0 00 9C 01 02 4C 00 07 0F") == "no end marker: 07 F0 00 9C 01 02 4C 00 07 0F\n");
  // Other damage. What follows is found again.
  CHECK(parse("07 F0 00 9C 01 02 4D 07 0F") == "wrong checksum: 07 F0 00 9C 01 02 4D 07 0F\n");
  CHECK(parse("07 F0 F3 00 D2 09 07 0F") == "wrong first byte: 07 F0 F3 00 D2 09 07 0F\n");
  CHECK(parse("07 F0 00 D2 09 58 3E 07 0F") == "too short: 07 F0 00 D2 09 58 3E 07 0F\n");
  CHECK(parse("07 F0 00 9C 01 07 0F") == "too short: 07 F0 00 9C 01 07 0F\n");
  CHECK(parse("07 F0 00 D2 09 58 07 F0 00 9C 01 02 4C 07 0F") == "cut off: 07 F0 00 D2 09 58\n9C 02\n");
  CHECK(parse("07 F0 00 D2 09 58") == "cut off: 07 F0 00 D2 09 58\n");
  CHECK(parse("00 55 07 F3 00 07 F0 00 9C 01 02 4C 07 0F 07") ==
        "stray bytes: 00 55\nACK\nstray bytes: 00\n9C 02\nstray bytes: 07\n");
  CHECK(parse("07 07 F0 00 9C 01 02 4C 07 0F") == "stray bytes: 07\n9C 02\n");
  // 07 in the data: doubled, before a marker byte, and not doubled.
  CHECK(parse("07 F0 00 9C 03 07 07 0F 07 07 69 07 0F") == "9C 07 0F 07\n");
  CHECK(parse("07 F0 00 9C 02 07 55 A7 07 0F") == "9C 07 55\n");
  CHECK(parse("07 F0 00 9C 02 55 07 A7 07 0F") == "9C 55 07\n");
  // A checksum of 07 arrives once or doubled.
  CHECK(parse("07 F0 00 5A 00 07 07 0F") == "5A\n");
  CHECK(parse("07 F0 00 5A 00 07 07 07 0F") == "5A\n");
  CHECK(parse("07 F0 00 5A 00 07 07 07 07 0F") == "no end marker: 07 F0 00 5A 00 07 07 07 07 0F\n");
  // A frame cut off before its length or inside a doubled 07 does not take the
  // next one with it.
  CHECK(parse("07 F0 00 EC 07 F0 00 9C 01 02 4C 07 0F") == "cut off: 07 F0 00 EC\n9C 02\n");
  CHECK(parse("07 F0 00 EC 07 07 07 F0 00 9C 01 02 4C 07 0F") == "cut off: 07 F0 00 EC 07 07\n9C 02\n");
  CHECK(parse("07 F0 00 D2 09 58 07 07 F0 00 9C 01 02 4C 07 0F") == "cut off: 07 F0 00 D2 09 58 07\n9C 02\n");
  // Bytes on both sides of a silence do not belong together.
  CHECK(parse_line(from_hex("07 F0 00 D2 09 07 F0 00 9C 01 02 4C 07 0F"), 6) ==
        "cut off: 07 F0 00 D2 09 07\nstray bytes: F0 00 9C 01 02 4C 07 0F\n");
  // The same bytes in a whole frame are its data.
  CHECK(parse("07 F0 00 E6 07 F0 00 9C 01 02 01 00 2A 07 0F") == "E6 F0 00 9C 01 02 01 00\n");
  // Longer than the buffer.
  const std::vector<uint8_t> noise(LineParser::MAX_RAW, 0x55);
  std::vector<uint8_t> endless = from_hex("07 F0 00 42 43");
  endless.insert(endless.end(), noise.begin(), noise.end());
  CHECK(parse_line(endless) ==
        "no end marker: " + to_hex(endless.data(), LineParser::MAX_RAW) + "\nstray bytes: 55 55 55 55 55\n");
  endless = from_hex("07 F0 00 42 43");
  for (unsigned i = 0; i < 50; i++)
    endless.insert(endless.end(), {7, 7});
  CHECK(parse_line(endless) == "no end: " + to_hex(endless.data(), LineParser::MAX_RAW - 1) +
                                   "\nstray bytes: 07 07 07 07 07 07 07 07 07 07\n");
  // A frame right behind that much noise is found.
  const std::vector<uint8_t> frame = from_hex("07 F0 00 9C 01 02 4C 07 0F");
  for (size_t length = LineParser::MAX_RAW - 9; length <= LineParser::MAX_RAW + 1; length++)
  {
    endless.assign(length, 0x55);
    endless.insert(endless.end(), frame.begin(), frame.end());
    const std::string found = parse_line(endless);
    CHECK(found.size() > 6 && found.substr(found.size() - 7) == "\n9C 02\n");
  }

  // Whatever arrives, every byte ends up in one item, and the control path
  // accepts no frame that the parser does not find as well.
  for (unsigned round = 0; round < 20000; round++)
  {
    std::vector<uint8_t> bytes;
    for (unsigned part = random() % 4; part < 4; part++)
    {
      const unsigned kind = random() % 8;
      std::vector<uint8_t> piece = from_hex(CAPTURED_FRAMES[random() % std::size(CAPTURED_FRAMES)].frame);
      const size_t at = random() % piece.size();
      if (kind == 0)
        piece = {7, 0xF3};
      else if (kind == 1)
        piece.erase(piece.begin() + at);
      else if (kind == 2)
        piece.insert(piece.begin() + at, random() % 2 ? 0 : random());
      else if (kind == 3)
        piece[at] = random();
      else if (kind == 4)
        piece.resize(at);
      bytes.insert(bytes.end(), piece.begin(), piece.end());
    }
    LineParser parser;
    std::vector<uint8_t> seen;
    unsigned frames = 0;
    auto report = [&](const LineItem &item)
    {
      if (item.type == LineItem::ACK && item.raw_length == 0)
        return; // Its bytes belong to the frame around it.
      seen.insert(seen.end(), item.raw, item.raw + item.raw_length);
      frames += item.type == LineItem::FRAME;
    };
    TestComfoAir component;
    uint8_t buffer[MAX_MESSAGE_SIZE]{};
    uint8_t index = 0;
    for (uint8_t byte : bytes)
    {
      const unsigned before = frames;
      parser.feed(byte, report);
      if (component.checkRx_(buffer, &index, byte) == RX_STATUS_RECEIVED_MESSAGE)
        CHECK(frames == before + 1);
    }
    parser.flush(report);
    CHECK(seen == bytes);
  }
}

inline void run_recorder_tests()
{
  using namespace esphome;
  using comfoair::FrameSource;
  auto append = [](std::vector<uint8_t> a, const std::vector<uint8_t> &b)
  {
    a.insert(a.end(), b.begin(), b.end());
    return a;
  };
  const auto temperatures = from_hex(CAPTURED_FRAMES[1].frame);
  const auto display = from_hex(CAPTURED_FRAMES[7].frame);

  {
    // Log modes, the two text sensors, the catalogue.
    TestUART uart, tap;
    TestComfoAir component;
    component.set_uart_parent(&uart);
    component.set_tap_uart_component(&tap);
    comfoair::ComfoAirSettingSelect log;
    log.traits.set_options({"Disabled", "Changes", "All frames"});
    component.set_frame_log(&log);
    text_sensor::TextSensor changed, panel;
    component.set_changed_frame(&changed);
    component.set_panel_display(&panel);
    comfoair::ComfoAirActionButton list;
    component.set_frame_catalogue(&list);
    component.setup();
    CHECK(log.active_index().value_or(9) == 0);
    auto receive = [&](const std::vector<uint8_t> &bytes)
    {
      uart.input.insert(uart.input.end(), bytes.begin(), bytes.end());
      component.loop();
    };
    // Every state of changed_frame, in order. Home Assistant only gets states
    // that are more than 100 ms apart.
    std::vector<std::string> published;
    uint32_t published_at = 0;
    changed.add_on_state_callback(
        [&](const std::string &state)
        {
          CHECK(published.empty() || esphome::millis() - published_at > 120);
          published_at = esphome::millis();
          published.push_back(state);
        });
    auto wait_for = [&](size_t count)
    {
      for (int i = 0; i < 200 && published.size() < count; i++)
      {
        esphome::delay(5);
        component.loop();
      }
    };

    // Disabled: nothing in the log, but the sensors and the catalogue follow.
    test_log().clear();
    receive(temperatures);
    CHECK(count_log("comfoair.frames") == 0);
    receive(display);
    wait_for(2);
    CHECK(published ==
          std::vector<std::string>({"unit D2 58 3E 4E 52 43 0F 28 28 28", "unit 3C 82 0E E6 66 07 5B 00 00 00 E0"}));
    CHECK(panel.state == "Sun 14:47, level 2, AUTO, fan, house, supply air, exhaust air");
    CHECK(component.recorder_.catalogue().records().size() == 2);

    // Changes: a repeated message and the blinking colon are none.
    log.make_call().set_option("Changes").perform();
    CHECK(log.active_index().value_or(9) == 1);
    receive(temperatures);
    receive(expected_frame(0x3C, {0x02, 0x0E, 0xE6, 0x66, 0x07, 0x5B, 0, 0, 0, 0xE0}));
    CHECK(count_log("comfoair.frames") == 0);
    receive(expected_frame(RES_GET_TEMPERATURES, {0x58, 0x3F, 0x4E, 0x52, 0x43, 0x0F, 0x28, 0x28, 0x29}));
    CHECK(count_log("unit D2 temperatures [9] 58 3F 4E 52 43 0F 28 28 29 | comfort 24.0 C, outside 11.5 C") == 1);
    CHECK(count_log(" #1 ") == 1);
    CHECK(count_log("comfoair.frames") == 1);

    // Our own requests and those of the panel. The tap also hears our own.
    component.control_gap_ms_ = 500;
    component.refresh_status_ = true;
    component.panel_reply_at_ = 0;
    component.update();
    CHECK(count_log("esp D5 get status") == 1);
    tap.input.insert(tap.input.end(), uart.output.end() - 8, uart.output.end());
    component.loop();
    CHECK(tap.input.empty() && count_log("panel D5") == 0);
    auto hear = [&](const std::vector<uint8_t> &bytes)
    {
      tap.input.insert(tap.input.end(), bytes.begin(), bytes.end());
      component.loop();
    };
    hear(expected_frame(CMD_CCEASE_BUTTON_STATUS, {0, 6, 0, 0, 0, 0, 2}));
    CHECK(count_log("panel 37 panel: keys [7] 00 06 00 00 00 00 02 | mode 96 ms, status 02") == 1);
    hear(expected_frame(CMD_CCEASE_BUTTON_STATUS, {0, 6, 0, 0, 0, 0, 3})); // It only blinks.
    CHECK(count_log("panel 37") == 1);
    wait_for(5);
    CHECK(published.size() == 5 && published[2] == "unit D2 58 3F 4E 52 43 0F 28 28 29");
    CHECK(published[3] == "esp D5" && published[4] == "panel 37 00 06 00 00 00 00 02");

    // All frames, with the ACKs in front of them.
    log.make_call().set_option("All frames").perform();
    test_log().clear();
    receive(append({7, 0xF3}, temperatures));
    receive(append({7, 0xF3, 7, 0xF3}, temperatures));
    receive(temperatures);
    CHECK(count_log("unit ACK D2 temperatures") == 1);
    CHECK(count_log("unit ACK x2 D2 temperatures") == 1);
    CHECK(count_log("unit D2 temperatures") == 1);
    // Each line has the next number. The numbers start again with the mode.
    CHECK(count_log(" #1 ") == 1 && count_log(" #2 ") == 1 && count_log(" #3 ") == 1 && count_log(" #") == 3);
    // Both lines at once: the panel's request comes before the unit's reply.
    test_log().clear();
    const auto request = expected_frame(CMD_GET_TEMPERATURES, {});
    tap.input.insert(tap.input.end(), request.begin(), request.end());
    receive(temperatures);
    CHECK(test_log().size() >= 2 && test_log()[0].find("panel D1") != std::string::npos);
    CHECK(count_log("unit D2 temperatures") == 1);

    // Damaged frames appear with their bytes, also one that just stops.
    receive(from_hex("07 F0 00 00 D2 09 58 3E 4E 52 43 0F 28 28 28 88 07 0F"));
    CHECK(count_log("unit damaged, wrong length, 18 bytes, ") == 1);
    CHECK(count_log(" ms after the last request: 07 F0 00 00 D2 09 58 3E 4E 52 43 0F 28 28 28 88 07 0F") == 1);
    receive(from_hex("07 F0 00 D2 09 58"));
    esphome::delay(10);
    component.loop();
    CHECK(count_log("cut off") == 0);
    esphome::delay(110);
    component.loop();
    CHECK(count_log("unit damaged, cut off, 6 bytes, ") == 1);
    CHECK(count_log(" #6 ") == 1 && count_log(" #7 ") == 1 && count_log(" #") == 4);

    // A message whose length changes, and one longer than the catalogue keeps.
    receive(expected_frame(0x90, {}));
    receive(expected_frame(0x90, {0}));
    receive(expected_frame(0x92, std::vector<uint8_t>(40, 1)));

    // The catalogue lists them, one line per pause.
    log.make_call().set_option("Disabled").perform();
    test_log().clear();
    list.press();
    for (int i = 0; i < 20 && count_log("End of the catalogue") == 0; i++)
    {
      component.loop();
      component.loop();
      CHECK(test_log().size() <= static_cast<size_t>(i) + 1);
      esphome::delay(31);
    }
    CHECK(count_log("Catalogue: 7 messages, 2 damaged pieces") == 1);
    CHECK(count_log("unit 7x, last 0 s ago, 2 changes in bytes 2 9: D2 temperatures [9] 58 3E") == 1);
    CHECK(count_log("unit 2x, last 0 s ago: 3C panel display [10]") == 1);
    CHECK(count_log("esp 1x, last 0 s ago: D5 get status") == 1);
    CHECK(count_log("panel 2x, last 0 s ago: 37 panel: keys") == 1);
    CHECK(count_log("unit 2x, last 0 s ago, 1 changes: 90 unknown [1] 00") == 1);
    CHECK(count_log("unit 1x, last 0 s ago: 92 unknown [32] 01") == 1 && count_log(" 01 (the first of 40 bytes)") == 1);
    CHECK(count_log("unit damaged") == 2 && count_log("End of the catalogue") == 1);
    CHECK(count_log(" #") == 0); // Only the frame log has numbers.

    // Only what the ESP itself has just sent is an echo, and only once.
    log.make_call().set_option("All frames").perform();
    const uint8_t low[] = {2};
    component.write_command_(CMD_SET_LEVEL, low, 1);
    hear(expected_frame(CMD_SET_LEVEL, {3}));
    CHECK(count_log("panel 99 set level [1] 03 | medium") == 1);
    hear(expected_frame(CMD_SET_LEVEL, {2}));
    CHECK(count_log("panel 99 set level [1] 02 | low") == 0);
    hear(expected_frame(CMD_SET_LEVEL, {2}));
    CHECK(count_log("panel 99 set level [1] 02 | low") == 1);
    component.write_command_(CMD_SET_LEVEL, low, 1);
    esphome::delay(70);
    hear(expected_frame(CMD_SET_LEVEL, {2}));
    CHECK(count_log("panel 99 set level [1] 02 | low") == 2);
    component.write_command_(CMD_SET_LEVEL, low, 1);
    hear(expected_frame(CMD_SET_LEVEL, {2}));
    CHECK(count_log("panel 99 set level [1] 02 | low") == 2);
    // The display is what the unit says, not what the tap hears.
    hear(expected_frame(0x3C, {0x01, 0x10, 0, 0, 0, 0x06, 0, 0, 0, 0}));
    CHECK(count_log("panel 3C panel display [10]") == 1);
    CHECK(panel.state == "Sun 14:47, level 2, AUTO, fan, house, supply air, exhaust air");
    // Nothing on the tap is acknowledged, decoded or taken for a pause of the panel.
    const size_t sent = uart.output.size();
    component.panel_reply_at_ = 1;
    hear(expected_frame(RES_SET_RS232_MODE, {3}));
    CHECK(component.rs232_mode() == -1 && uart.output.size() == sent && component.panel_reply_at_ == 1);

    // Damaged pieces are kept while the log is off, long ones in part.
    log.make_call().set_option("Disabled").perform();
    test_log().clear();
    auto damaged = expected_frame(0x92, std::vector<uint8_t>(50, 1));
    damaged[damaged.size() - 3]++;
    const uint32_t before = esphome::millis();
    component.write_command_(CMD_SET_LEVEL, low, 1);
    esphome::delay(20);
    receive(damaged);
    const comfoair::DamagedRecord record = component.recorder_.catalogue().damaged().back();
    CHECK(record.length == damaged.size() && record.data[comfoair::DamagedRecord::MAX_DATA - 1] == 1);
    CHECK(record.since_sent >= 20 && record.since_sent <= esphome::millis() - before);
    CHECK(count_log("comfoair.frames") == 0);
    log.make_call().set_option("Changes").perform();
    receive(damaged);
    CHECK(count_log("last request: " + to_hex(damaged.data(), comfoair::DamagedRecord::MAX_DATA)) == 1);
    CHECK(count_log(to_hex(damaged.data(), comfoair::DamagedRecord::MAX_DATA) + " ") == 0);
  }

  {
    // An automation on changed_frame sends its command after the frame that
    // triggered it, and does not lose it.
    TestUART uart;
    TestComfoAir component;
    component.set_uart_parent(&uart);
    text_sensor::TextSensor changed;
    component.set_changed_frame(&changed);
    component.setup();
    changed.add_on_state_callback(
        [&](const std::string &state)
        {
          if (state == "esp D3 58")
            component.set_comfort_temperature(21);
        });
    component.set_comfort_temperature(24);
    CHECK(uart.output == expected_frame(CMD_SET_COMFORT_TEMPERATURE, {0x58}));
    uart.output.clear();
    for (int i = 0; i < 200 && uart.output.empty(); i++)
    {
      component.loop();
      esphome::delay(5);
    }
    CHECK(uart.output == expected_frame(CMD_SET_COMFORT_TEMPERATURE, {0x52}));

    // More changes than changed_frame can take: the log says what is missing.
    test_log().clear();
    for (unsigned command = 0; command < 0x50; command++)
    {
      const auto bytes = expected_frame(0x80 + command, {});
      uart.input.assign(bytes.begin(), bytes.end());
      component.loop();
    }
    CHECK(count_log("Too many changes, changed_frame leaves out: unit 81") == 1);
    CHECK(count_log("Too many changes, changed_frame leaves out: unit CF") == 0);
  }

  {
    // The start of a recording: each message once more, then only changes again.
    TestUART uart;
    TestComfoAir component;
    component.set_uart_parent(&uart);
    text_sensor::TextSensor changed;
    component.set_changed_frame(&changed);
    component.setup();
    std::vector<std::string> published;
    changed.add_on_state_callback([&](const std::string &state) { published.push_back(state); });
    auto receive = [&](const std::vector<uint8_t> &bytes)
    {
      uart.input.assign(bytes.begin(), bytes.end());
      component.loop();
    };
    auto run = [&](uint32_t time)
    {
      const uint32_t start = esphome::millis();
      while (esphome::millis() - start < time)
      {
        component.loop();
        esphome::delay(5);
      }
    };
    const auto level = expected_frame(RES_SET_RS232_MODE, {3});
    const uint8_t low[] = {2};
    receive(temperatures);
    receive(level);
    component.write_command_(CMD_SET_LEVEL, low, 1);
    component.write_command_(CMD_GET_FAULTS, nullptr, 0);
    run(700);
    CHECK(published.size() == 4);
    published.clear();
    receive(temperatures);
    run(200);
    CHECK(published.empty());

    test_log().clear();
    component.read_all_data();
    component.recorder_.request_sent();
    component.recorder_.request_sent();
    CHECK(component.recorder_.next_request() == CMD_GET_FIRMWARE_VERSION);
    component.read_all_data(); // The running readout goes on.
    CHECK(component.recorder_.next_request() == CMD_GET_FIRMWARE_VERSION && count_log("Reading all data") == 1);
    component.start_recording(); // This one starts again.
    CHECK(component.recorder_.next_request() == CMD_GET_BOOTLOADER_VERSION && count_log("Reading all data") == 2);
    component.recorder_.want_start_values(); // Stops the readout: its requests would be recorded, too.
    for (int i = 0; i < 2; i++)
    {
      receive(temperatures);
      receive(level);
      component.write_command_(CMD_SET_LEVEL, low, 1);
      component.write_command_(CMD_GET_FAULTS, nullptr, 0);
    }
    run(700);
    CHECK(published == std::vector<std::string>({"unit D2 58 3E 4E 52 43 0F 28 28 28", "unit 9C 03", "esp 99 02"}));
    // The catalogue does not count that as a change.
    CHECK(component.recorder_.catalogue().records()[0].changes == 0);

    // Without a connection the changes wait, and none of them is lost.
    published.clear();
    component.recorder_.set_connected([] { return false; });
    for (uint8_t mode = 0; mode < 4; mode++)
      receive(expected_frame(RES_SET_RS232_MODE, {mode}));
    run(400);
    CHECK(published.empty());
    component.recorder_.set_connected([] { return true; });
    run(100);
    CHECK(published.empty()); // The present state goes first.
    run(900);
    CHECK(published == std::vector<std::string>({"unit 9C 00", "unit 9C 01", "unit 9C 02", "unit 9C 03"}));

    // When they fill the room, the oldest one goes and the newest ones stay.
    published.clear();
    component.recorder_.set_connected([] { return false; });
    for (unsigned i = 0; i < 64; i++)
      receive(expected_frame(0x40 + i, {}));
    run(400);
    CHECK(published == std::vector<std::string>({"unit 40"}));
    component.recorder_.set_connected([] { return true; });
    run(400);
    CHECK(published.size() >= 2 && published[1] == "unit 41");
  }

  {
    // A proxied panel has its own line: its request is never an echo.
    TestUART uart, display_uart;
    TestComfoAir component;
    component.set_uart_parent(&uart);
    component.set_proxy_uart_component(&display_uart);
    comfoair::ComfoAirSettingSelect log;
    log.traits.set_options({"Disabled", "Changes", "All frames"});
    component.set_frame_log(&log);
    component.setup();
    log.make_call().set_option("All frames").perform();
    test_log().clear();
    CHECK(component.write_command_(CMD_GET_TEMPERATURES, nullptr, 0));
    const auto request = expected_frame(CMD_GET_TEMPERATURES, {});
    display_uart.input.insert(display_uart.input.end(), request.begin(), request.end());
    component.loop();
    CHECK(count_log("esp D1 get temperatures") == 1 && count_log("panel D1 get temperatures") == 1);
  }

  {
    // The catalogue is bounded, and keeps the newest damaged pieces.
    comfoair::FrameCatalogue catalogue;
    for (unsigned command = 0; command < 100; command++)
      CHECK(catalogue.add(FrameSource::UNIT, command, nullptr, 0, 1));
    CHECK(catalogue.records().size() == comfoair::FrameCatalogue::MAX_RECORDS);
    CHECK(!catalogue.add(FrameSource::UNIT, 5, nullptr, 0, 2));
    const uint8_t zero[] = {0};
    CHECK(catalogue.add(FrameSource::UNIT, 6, zero, 1, 2)); // Only its length has changed.
    std::vector<uint8_t> flash(comfoair::LineParser::MAX_DATA, 1);
    CHECK(catalogue.add(FrameSource::UNIT, 5, flash.data(), flash.size(), 3));
    CHECK(catalogue.records()[5].length == flash.size() && catalogue.records()[5].count == 3);
    for (uint8_t i = 0; i < 20; i++)
      catalogue.add_damaged(FrameSource::UNIT, &i, 1, "stray bytes", i, 0);
    CHECK(catalogue.damaged().size() == comfoair::FrameCatalogue::MAX_DAMAGED && catalogue.damaged_count() == 20);
    CHECK(catalogue.damaged().front().data[0] == 4 && catalogue.damaged().back().data[0] == 19);
  }

  {
    // Full readout beside a wall panel: one request per pause of the panel, a
    // second try without an answer, then the next one.
    TestUART uart;
    TestComfoAir component;
    component.set_uart_parent(&uart);
    comfoair::ComfoAirActionButton read;
    component.set_read_all_data(&read);
    component.setup();
    component.control_gap_ms_ = 500;
    test_log().clear();
    const auto panel_reply = expected_frame(RES_SET_RS232_MODE, {2});
    auto receive = [&](const std::vector<uint8_t> &bytes)
    {
      uart.output.clear();
      uart.input.assign(bytes.begin(), bytes.end());
      component.loop();
      CHECK(uart.output == std::vector<uint8_t>({7, 0xF3}));
      uart.output.clear();
    };
    auto pause = [&]()
    {
      receive(panel_reply);
      component.loop();
      CHECK(uart.output.empty()); // Too early.
      component.panel_reply_at_ = esphome::millis() - 20;
      component.loop();
      return uart.output;
    };
    receive(panel_reply);
    read.press();
    CHECK(count_log("Reading all data from the unit") == 1);
    for (uint8_t command : comfoair::READ_COMMANDS)
    {
      CHECK(pause() == expected_frame(command, {}));
      component.panel_reply_at_ = esphome::millis() - 20;
      component.loop();
      CHECK(uart.output == expected_frame(command, {})); // Waits for the answer.
      if (command == CMD_GET_COOLING_STATUS)
      {
        component.last_write_at_ = esphome::millis() - 600;
        component.loop();
        CHECK(pause() == expected_frame(command, {}));
        component.last_write_at_ = esphome::millis() - 600;
        component.loop();
        continue;
      }
      std::vector<uint8_t> data(comfoair::find_command(command + 1)->length, 1);
      std::vector<uint8_t> reply;
      {
        TestUART out;
        TestComfoAir unit;
        unit.set_uart_parent(&out);
        unit.write_command_(command + 1, data.data(), data.size());
        reply = out.output;
      }
      receive(reply);
    }
    CHECK(count_log("Read AA cooling unit status: no answer") == 1);
    CHECK(count_log("Read D2 temperatures [9] 01 01 01 01 01 01 01 01 01 | comfort -19.5 C, outside -19.5 C") == 1);
    CHECK(count_log("Readout finished: 22 of 23 requests answered") == 1);
    CHECK(count_log("Read ") == 23 && !component.recorder_.reading());
    // Then the regular poll goes on.
    component.update_counter_ = 3;
    pause();
    component.panel_reply_at_ = 0;
    component.update_counter_ = 3;
    component.update();
    CHECK(uart.output == expected_frame(CMD_GET_VENTILATION_LEVEL, {}));
  }

  {
    // While a frame is still arriving the request waits, and does not count.
    TestUART uart, screen;
    TestComfoAir component;
    component.set_uart_parent(&uart);
    component.set_proxy_uart_component(&screen);
    uart.input = {7, 0xF0, 0};
    component.loop();
    component.read_all_data();
    for (int i = 0; i < 3; i++)
      component.loop();
    CHECK(uart.output.empty() && component.recorder_.next_request() == CMD_GET_BOOTLOADER_VERSION);
  }

  {
    // Control commands go before the readout, and it works through the proxy.
    TestUART uart, screen;
    TestComfoAir component;
    component.set_uart_parent(&uart);
    component.set_proxy_uart_component(&screen);
    component.read_all_data();
    component.loop();
    CHECK(uart.output == expected_frame(CMD_GET_BOOTLOADER_VERSION, {}));
    component.set_level(2);
    uart.output.clear();
    const auto version =
        expected_frame(RES_GET_BOOTLOADER_VERSION, {1, 40, 32, 'C', 'A', '1', '6', '0', 0, 0, 0, 0, 0});
    uart.input.assign(version.begin(), version.end());
    component.loop();
    CHECK(uart.output == std::vector<uint8_t>({7, 0xF3}) && screen.output.empty());
    component.loop();
    CHECK(uart.output == append({7, 0xF3}, expected_frame(CMD_SET_LEVEL, {2})));
    uart.input = {7, 0xF3};
    component.loop();
    uart.output.clear();
    component.loop();
    CHECK(uart.output == expected_frame(CMD_GET_VENTILATION_LEVEL, {})); // Confirms the new level.
    const auto level = expected_frame(RES_GET_VENTILATION_LEVEL, {15, 35, 50, 15, 35, 50, 35, 35, 2, 1, 70, 70});
    uart.input.assign(level.begin(), level.end());
    component.loop();
    uart.output.clear();
    component.loop();
    CHECK(uart.output == expected_frame(CMD_GET_FIRMWARE_VERSION, {}));

    // What the display sends is recorded once, not again as ours.
    const auto poll = expected_frame(CMD_GET_DATA, {});
    screen.input.assign(poll.begin(), poll.end());
    component.loop();
    unsigned panel = 0;
    for (const auto &record : component.recorder_.catalogue().records())
    {
      panel += record.source == FrameSource::PANEL && record.command == CMD_GET_DATA;
      CHECK(record.source != FrameSource::ESP || record.command != CMD_GET_DATA);
    }
    CHECK(panel == 1);
  }
}
