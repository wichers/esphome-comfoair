#pragma once

// Panel-to-proxy framing. The five observed 0x37 ACK positions are from
// thk29's CA200 captures; inspired by Juxi98's Unleashed recovery (GPL-3.0).
// Unlike the fork's receiver, retain the ACK as a separate transport event.
#include "registers.h"
#include <cstdint>
#include <cstring>

namespace esphome
{
namespace comfoair
{
namespace panel_rx
{
enum class Event : uint8_t
{
  NONE,
  ACK,
  FRAME,
  FRAME_AND_ACK,
  INVALID
};
enum class FrameState : uint8_t
{
  INCOMPLETE,
  INVALID,
  VALID
};

// Header bytes are not escaped. Payload 0x07 must be doubled. Accept either
// checksum representation (raw or escaped) as the existing unit receiver does.
// Compare the entire remaining tail to its possible forms. This distinguishes
// a valid prefix, e.g. length 07 followed by F3, from a proven broken frame.
inline FrameState decode(const uint8_t *raw, uint8_t length, uint8_t max_payload, uint8_t *decoded,
                         uint8_t &checksum_at)
{
  if (length < 5)
    return FrameState::INCOMPLETE;
  if (raw[0] != 7 || raw[1] != 0xF0 || raw[4] > max_payload)
    return FrameState::INVALID;
  memcpy(decoded, raw + 2, 3);
  uint8_t sum = 173 + raw[2] + raw[3] + raw[4];
  uint8_t pos = 5;
  for (uint8_t i = 0; i < raw[4]; ++i)
  {
    if (pos == length)
      return FrameState::INCOMPLETE;
    const uint8_t value = raw[pos++];
    if (value == 7)
    {
      if (pos == length)
        return FrameState::INCOMPLETE;
      if (raw[pos++] != 7)
        return FrameState::INVALID;
    }
    decoded[3 + i] = value;
    sum += value;
  }
  checksum_at = pos;
  decoded[3 + raw[4]] = sum;
  const uint8_t ordinary[] = {sum, 7, 0x0F};
  const uint8_t escaped[] = {7, 7, 7, 0x0F};
  const size_t remaining = length - pos;
  if (remaining <= sizeof(ordinary) && memcmp(raw + pos, ordinary, remaining) == 0)
    return remaining == sizeof(ordinary) ? FrameState::VALID : FrameState::INCOMPLETE;
  if (sum == 7 && remaining <= sizeof(escaped) && memcmp(raw + pos, escaped, remaining) == 0)
    return remaining == sizeof(escaped) ? FrameState::VALID : FrameState::INCOMPLETE;
  return FrameState::INVALID;
}

// Accept a single unambiguous recovery of the five positions actually seen:
// before/after command, before checksum, before STOP, or inside STOP. Do not
// extrapolate this to other commands, multiple ACKs, or unit-origin traffic.
// A message is only returned after verifying both the length and checksum.
template <uint8_t Capacity>
bool recover_nested(const uint8_t *raw, uint8_t length, uint8_t max_payload, uint8_t *decoded)
{
  if (length < 10)
    return false;
  uint8_t candidate[Capacity]{};
  uint8_t content[Capacity]{};
  bool found = false;
  for (uint8_t at = 3; at + 1 < length; ++at)
  {
    if (raw[at] != 7 || raw[at + 1] != 0xF3)
      continue;
    const uint8_t clean = length - 2;
    memcpy(candidate, raw, at);
    memcpy(candidate + at, raw + at + 2, length - at - 2);
    uint8_t checksum_at = 0;
    if (decode(candidate, clean, max_payload, content, checksum_at) != FrameState::VALID || content[0] != 0 ||
        content[1] != CMD_CCEASE_BUTTON_STATUS || content[2] != 7)
      continue;
    if (at != 3 && at != 4 && at != checksum_at && at != clean - 2 && at != clean - 1)
      continue;
    if (found)
      return false; // Even a checksummed reconstruction must be unique.
    found = true;
    memcpy(decoded, content, 4 + content[2]);
  }
  return found;
}

// A new START can overlap the old header's length byte (07 followed by
// legitimate first data F0). Keep the ordinary prefix while plausible; once
// it is invalid, an independently checksummed trailing frame can resync it.
template <uint8_t Capacity>
bool recover_clean_suffix(const uint8_t *raw, uint8_t length, uint8_t max_payload, uint8_t *decoded)
{
  uint8_t content[Capacity]{};
  bool found = false;
  for (uint8_t at = 2; at + 8 <= length; ++at)
  {
    if (raw[at] != 7 || raw[at + 1] != 0xF0)
      continue;
    uint8_t checksum_at = 0;
    if (decode(raw + at, length - at, max_payload, content, checksum_at) != FrameState::VALID)
      continue;
    if (found)
      return false;
    found = true;
    memcpy(decoded, content, 4 + content[2]);
  }
  return found;
}

inline bool unescaped_marker(const uint8_t *raw, uint8_t length)
{
  // The byte at index 4 is the unescaped LENGTH; never count it as a
  // prefix for the first data byte. This also handles a length of 7.
  uint8_t pos = length - 1;
  uint8_t prefixes = 0;
  while (pos > 5 && raw[pos - 1] == 7)
  {
    --pos;
    ++prefixes;
  }
  return (prefixes & 1U) != 0;
}

// Same bounded buffer as the existing proxy receiver. The unit direction
// deliberately keeps its original parser: no raw unit-side nested ACK capture.
template <uint8_t Capacity> Event feed(uint8_t *raw, uint8_t &size, uint8_t byte, uint8_t max_payload)
{
  if (size == 0)
  {
    if (byte == 7)
      raw[size++] = byte;
    return Event::NONE;
  }
  if (size == 1)
  {
    if (byte == 0xF3)
    {
      size = 0;
      return Event::ACK;
    }
    if (byte == 0xF0)
      raw[size++] = byte;
    else if (byte != 7)
      size = 0;
    return Event::NONE;
  }
  if (size == Capacity)
  {
    const bool start = raw[size - 1] == 7 && byte == 0xF0;
    size = 0;
    if (start || byte == 7)
      raw[size++] = 7;
    if (start)
      raw[size++] = 0xF0;
    return Event::INVALID;
  }
  raw[size++] = byte;
  if (size == 4 && raw[2] == 7 && byte == 0xF0)
  {
    // A second START before the old header even reached its length.
    raw[0] = 7;
    raw[1] = 0xF0;
    size = 2;
    return Event::INVALID;
  }
  uint8_t decoded[Capacity]{};
  uint8_t checksum_at = 0;
  const FrameState normal = decode(raw, size, max_payload, decoded, checksum_at);
  if (normal == FrameState::VALID)
  {
    memcpy(raw, decoded, 4 + decoded[2]);
    size = 0;
    return Event::FRAME;
  }
  // Never reinterpret a valid ordinary frame or a potentially valid prefix.
  if (normal != FrameState::INVALID)
    return Event::NONE;
  if (byte == 0x0F)
  {
    uint8_t nested_content[Capacity]{};
    const bool nested = recover_nested<Capacity>(raw, size, max_payload, nested_content);
    const bool suffix = recover_clean_suffix<Capacity>(raw, size, max_payload, decoded);
    if (nested && suffix)
    {
      size = 0;
      return Event::INVALID; // A checksum alone cannot resolve two interpretations.
    }
    if (nested || suffix)
    {
      const uint8_t *content = nested ? nested_content : decoded;
      memcpy(raw, content, 4 + content[2]);
      size = 0;
      return nested ? Event::FRAME_AND_ACK : Event::FRAME;
    }
  }
  if (byte == 0xF0 && (unescaped_marker(raw, size) || (size == 5 && raw[3] == 7)))
  {
    // Discard the incomplete/broken predecessor, keep the new start.
    raw[0] = 7;
    raw[1] = 0xF0;
    size = 2;
    return Event::INVALID;
  }
  if (byte == 0x0F && unescaped_marker(raw, size))
  {
    size = 0;
    return Event::INVALID;
  }
  // An ambiguous STOP interruption may be an escaped payload; leave it for
  // a valid completion, next start or bounded-buffer resynchronization.
  return Event::NONE;
}
} // namespace panel_rx
} // namespace comfoair
} // namespace esphome
