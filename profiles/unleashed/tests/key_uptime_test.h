#pragma once

#include "protocol_clock.h"
#include "protocol_test.h"
#include <optional>

// thk29 reported the signed-age bug on a Mac which had been up 24.8 days.
// This harness drives actual start_key_goal_ and set_level() at explicit
// uint32_t millis boundaries; no wall-clock waiting or physical UART writes.
struct KeyUptimeCase
{
  const char *name;
  uint64_t anchor, repeat;
  std::optional<uint64_t> before_write, after_write;
  bool restart;
};

inline int run_key_uptime_tests()
{
  using namespace esphome;
  const KeyUptimeCase cases[] = {
      {"ordinary no write", 1000, 1020, {}, {}, false},
      {"below signed cutoff", 0x7FFFFFF0ULL, 0x80000004ULL, {}, {}, false},
      {"at signed cutoff", 0x80000000ULL, 0x80000014ULL, {}, {}, false},
      {"above signed cutoff", 0x80000010ULL, 0x80000024ULL, {}, {}, false},
      {"no write across full wrap", 0xFFFFFFF0ULL, 0x100000004ULL, {}, {}, false},
      {"no write after full wrap", 0x100000010ULL, 0x100000024ULL, {}, {}, false},
      {"level before goal", 1000, 1020, 990, {}, false},
      {"level after goal", 1000, 1020, {}, 1005, true},
      {"same millisecond level", 1000, 1020, {}, 1000, false},
      {"prior level across wrap", 0xFFFFFFF0ULL, 0x100000010ULL, 0xFFFFFF00ULL, {}, false},
      {"stale level in previous epoch", 0xFFFFFFF0ULL, 0x10000000AULL, 5, {}, false},
      {"actual level at rollover zero", 0xFFFFFFF0ULL, 0x100000005ULL, {}, 0x100000000ULL, true},
  };
  unsigned passed = 0, failed = 0;
  for (const auto &sample : cases)
  {
    for (bool boost : {false, true})
    {
      test_clock::now_ms = sample.before_write.value_or(sample.anchor);
      if (millis() != static_cast<uint32_t>(test_clock::now_ms))
      {
        std::fprintf(stderr, "Deterministic clock mismatch: %u != %u\n", millis(),
                     static_cast<uint32_t>(test_clock::now_ms));
        return 2;
      }
      TestUART uart;
      TestComfoAir component;
      component.set_uart_parent(&uart);
      component.setup();
      auto &goal = boost ? component.boost_goal_ : component.fans_goal_;
      const uint8_t target = boost ? 1 : 2;
      bool valid = true;
      const auto set_level = [&]()
      {
        uart.output.clear();
        component.set_level(2);
        valid = valid && uart.output == expected_frame(CMD_SET_LEVEL, {2}) &&
                component.level_written_at_ == static_cast<uint32_t>(test_clock::now_ms);
        uart.output.clear();
      };
      if (sample.before_write)
        set_level();
      test_clock::now_ms = sample.anchor;
      component.start_key_goal_(goal, target);
      valid = valid && goal.active && goal.target == target && goal.since == static_cast<uint32_t>(sample.anchor);
      // A completed first press is represented by the real goal's attempt
      // counter. The repeated same wish must not reset it unless a later level
      // has legitimately invalidated that wish. Actual wire flow is covered
      // by the original native key tests and a separate timed replay.
      goal.attempts = 1;
      component.key_releases_ = 0;
      component.refresh_level_ = false;
      component.update_deferred_ = false;
      if (sample.after_write)
      {
        test_clock::now_ms = *sample.after_write;
        set_level();
      }
      const auto releases_before = component.key_releases_;
      const bool refresh_before = component.refresh_level_;
      const bool deferred_before = component.update_deferred_;
      test_clock::now_ms = sample.repeat;
      component.start_key_goal_(goal, target);
      valid = valid && uart.output.empty() && goal.active && goal.target == target;
      if (sample.restart)
        valid = valid && goal.attempts == 0 && goal.since == static_cast<uint32_t>(sample.repeat) &&
                component.key_releases_ == 1 && component.refresh_level_ && component.update_deferred_;
      else
        valid = valid && goal.attempts == 1 && goal.since == static_cast<uint32_t>(sample.anchor) &&
                component.key_releases_ == releases_before && component.refresh_level_ == refresh_before &&
                component.update_deferred_ == deferred_before;
      passed += valid;
      failed += !valid;
      std::printf("%s %s: %s (millis=%08X, level_at=%08X, attempts=%u)\n", valid ? "PASS" : "FAIL", sample.name,
                  boost ? "boost" : "balance", millis(), component.level_written_at_, goal.attempts);
    }
  }
  // Exercise an actual UI boost request and the driver's existing key
  // lifecycle, not only the counter in start_key_goal_. Here the level
  // timestamp was never written and remains zero. The first 0x37 press is
  // allowed; asking for the same boost again must not issue another one.
  for (const uint64_t boot : {0x80000010ULL - 2000, 0xFFFFFF90ULL - 2000})
  {
    test_clock::now_ms = boot;
    KeyRig rig;
    test_clock::advance(2000);
    bool valid = rig.sent() == KeyRig::releases();
    rig.show(0x06);
    rig.level(2);
    valid = valid && rig.sent().empty() && rig.component.level_written_at_ == 0;
    rig.boost.turn_on();
    test_clock::advance(10);
    rig.level_polls = 0;
    valid = valid && rig.sent() == KeyRig::release() && rig.level_polls == 1;
    rig.show(0x06);
    valid = valid && rig.sent() == KeyRig::press(0xC0, 0) && rig.component.boost_goal_.attempts == 1;
    test_clock::advance(1500);
    rig.show(0x06);
    rig.boost.turn_on();
    valid = valid && rig.sent().empty() && rig.component.boost_goal_.active &&
            rig.component.boost_goal_.attempts == 1 && rig.component.level_written_at_ == 0;
    passed += valid;
    failed += !valid;
    std::printf("%s actual repeated boost UART at millis=%08X, attempts=%u\n", valid ? "PASS" : "FAIL", millis(),
                rig.component.boost_goal_.attempts);
  }
  // A fan-selection goal waits for boost; the existing code refreshes its
  // anchor while it waits. That anchor must forget the prior level event,
  // not forget the independent boost goal's later-level evidence.
  {
    test_clock::now_ms = 0xFFFFFFF0ULL;
    TestUART uart;
    TestComfoAir component;
    component.set_uart_parent(&uart);
    component.setup();
    component.start_key_goal_(component.boost_goal_, 1);
    component.start_key_goal_(component.fans_goal_, 2);
    component.boost_goal_.attempts = component.fans_goal_.attempts = 1;
    component.key_releases_ = 0;
    component.refresh_level_ = false;
    component.update_deferred_ = false;
    test_clock::advance(5);
    component.set_level(2);
    bool valid = uart.output == expected_frame(CMD_SET_LEVEL, {2}) && component.boost_goal_.level_written_since &&
                 component.fans_goal_.level_written_since;
    uart.output.clear();
    test_clock::advance(5);
    component.check_key_goals_();
    const uint32_t fan_anchor = millis();
    valid = valid && component.fans_goal_.since == fan_anchor && !component.fans_goal_.level_written_since &&
            component.boost_goal_.level_written_since;
    test_clock::advance(20); // Both requests are then repeated after wrap.
    component.start_key_goal_(component.fans_goal_, 2);
    valid = valid && component.fans_goal_.attempts == 1 && component.fans_goal_.since == fan_anchor;
    component.start_key_goal_(component.boost_goal_, 1);
    valid = valid && component.boost_goal_.attempts == 0 && component.boost_goal_.since == millis() &&
            !component.boost_goal_.level_written_since && uart.output.empty();
    passed += valid;
    failed += !valid;
    std::printf("%s independent waiting-goal anchor reset across rollover\n", valid ? "PASS" : "FAIL");
  }
  std::printf("UPTIME %u passed, %u failed\n", passed, failed);
  return failed ? 1 : 0;
}
