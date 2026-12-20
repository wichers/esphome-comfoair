#pragma once

#include <cstdint>
#include <ctime>

namespace test_clock
{
inline uint64_t now_ms = 10000;
inline void advance(uint64_t ms) { now_ms += ms; }
} // namespace test_clock

// protocol.yaml redirects the generated POSIX host HAL only. Match the
// platform declaration (glibc marks clock_gettime noexcept, Darwin does not).
extern "C" int clock_gettime(clockid_t id, struct timespec *out) noexcept(noexcept(clock_gettime(id, out)))
{
  (void)id;
  out->tv_sec = test_clock::now_ms / 1000;
  out->tv_nsec = (test_clock::now_ms % 1000) * 1000000;
  return 0;
}
