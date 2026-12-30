#pragma once

// SPDX-License-Identifier: GPL-3.0-only
// CC Ease segment mapping and formatting adapted from ComfoAir Unleashed,
// Copyright (C) 2026 Juxi98; original project copyright (C) 2019-2026
// wichers and the contributors of esphome-comfoair.
// https://github.com/Juxi98/comfoair-unleashed/blob/c681600136d811dbb25ab12f34dffe9f07569f42/components/comfoair/frames.h
// Modified 2026-12-28: only the passive ten-byte display decoder is used.

#include "esphome/core/defines.h"
#ifdef USE_COMFOAIR_CC_EASE_DISPLAY

#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <initializer_list>

namespace esphome
{
namespace comfoair
{
namespace cc_ease
{
static constexpr size_t DISPLAY_SIZE = 10;

// Appends text to a fixed buffer and cuts it at the end.
class TextWriter
{
public:
  template <size_t N> explicit TextWriter(char (&out)[N]) : out_(out), size_(N) { this->out_[0] = 0; }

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

// The unit's week starts on Saturday.
inline const char *weekday_name(uint8_t day)
{
  static const char *const names[] = {"Sat", "Sun", "Mon", "Tue", "Wed", "Thu", "Fri"};
  return day < 7 ? names[day] : "day ?";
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
inline void describe_display(const uint8_t (&d)[DISPLAY_SIZE], TextWriter &out)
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
  // A standalone small t next to a numeric level is the boost timer
  // indicator, not a temperature/value. Confirmed on ComfoAir 200 in #113.
  const uint8_t level = d[5] & 0x7F;
  const bool boost = !init && (level == 0x06 || level == 0x5B || level == 0x4F) &&
                     !(d[6] & 0x7F) && !(d[7] & 0x7F) && (d[8] & 0x7F) == 0x78 && !(d[9] & 0x01);
  if (boost)
    out.item("boost timer");
  // The degree glyph is bit 0; X1/X2/X3 form the separate C or F glyph.
  const uint8_t unit_bits = d[9] & 0x1C;
  const bool has_value = !init && !boost && ((d[6] & 0x7F) || (d[7] & 0x7F) || (d[8] & 0x7F));
  const bool known_unit = has_value && (d[9] & 0x01) && (unit_bits == 0x14 || unit_bits == 0x0C);
  if (has_value)
  {
    out.item("shows ");
    if (d[6] & 0x7F)
      out.add("%c", segment_character(d[6]));
    out.add("%c%s%c%s", segment_character(d[7]), (d[8] & 0x80) ? "." : "", segment_character(d[8]),
            known_unit ? (unit_bits == 0x14 ? " C" : " F") : ((d[9] & 0x01) ? " deg" : ""));
  }
  out.bits(d[1] >> 3, {"AUTO", "MANUAL", "FILTER", "I", "E"});
  static const char *const symbols[] = {"fan", "kitchen hood", "preheating", "frost", "EWT", "post-heating"};
  for (uint8_t i = 0; i < 6; i++)
    if (d[2 + i] & 0x80)
      out.item("%s", symbols[i]);
  // Consume only an exactly recognized unit glyph; preserve other raw X bits.
  const uint8_t symbol_bits = known_unit ? (d[9] & ~0x1C) : d[9];
  out.bits(symbol_bits >> 1, {"bypass", "X1", "X2", "X3", "house", "supply air", "exhaust air"});
}

inline void raw_hex(const uint8_t (&data)[DISPLAY_SIZE], char (&out)[DISPLAY_SIZE * 2 + 1])
{
  static constexpr char hex_digits[] = "0123456789ABCDEF";
  for (size_t i = 0; i < DISPLAY_SIZE; ++i)
  {
    out[2 * i] = hex_digits[data[i] >> 4];
    out[2 * i + 1] = hex_digits[data[i] & 15];
  }
  out[DISPLAY_SIZE * 2] = '\0';
}

} // namespace cc_ease
} // namespace comfoair
} // namespace esphome

#endif // USE_COMFOAIR_CC_EASE_DISPLAY
