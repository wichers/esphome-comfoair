#pragma once

#include "protocol_test.h"

// Hardware-free acceptance checks, opt-in while the documented behaviors are broken.
inline bool check_status_recovery(bool reconnect)
{
  using namespace esphome;
  TestUART uart;
  TestComfoAir component;
  comfoair::ComfoAirSizeSelect size;
  binary_sensor::BinarySensor connected;
  size.traits.set_options({"Large", "Small"});
  component.set_size_select(&size);
  component.set_connected(&connected);
  component.set_uart_parent(&uart);
  component.set_communication_timeout(1000);
  component.setup();
  uint8_t status[]{0, RES_GET_STATUS, 11, 1, 1, 1, 1, 0x47, 0, 0, 0, 0, 0, 0};
  uint8_t temps[]{0, RES_GET_TEMPERATURES, 9, 82, 42, 62, 84, 86, 0x0F, 88, 90, 92};
  auto poll = [&]()
  {
    uart.output.clear();
    component.update();
    return uart.output.size() >= 4 ? int(uart.output[3]) : -1;
  };
  bool initial_request = false;
  for (int i = 0; i < 20 && !initial_request; ++i)
    initial_request = poll() == CMD_GET_STATUS;
  if (!initial_request)
    return false;
  if (reconnect)
  {
    // Start from confirmed status, then simulate a real silence timeout.
    if (!component.parseRxMessage_(status) || size.active_index().value_or(9) != 0)
      return false;
    component.last_valid_response_ = millis() - 2000;
    component.last_health_check_ = millis() - 1000;
    component.check_communication_();
    if (connected.state || component.set_unit_size(2))
      return false;
  }
  // In the other scenario the initial status reply is simply lost. In both
  // cases good temperature data demonstrates that the transport is online.
  if (!component.parseRxMessage_(temps))
    return false;
  component.last_health_check_ = millis() - 1000;
  component.check_communication_();
  if (!connected.state)
    return false;
  int status_requests = 0;
  for (int i = 0; i < 30; ++i)
  {
    const int cmd = poll();
    if (cmd == CMD_GET_STATUS)
    {
      ++status_requests;
      if (!component.parseRxMessage_(status))
        return false;
    }
    else if (cmd == CMD_GET_TEMPERATURES && !component.parseRxMessage_(temps))
      return false;
  }
  const bool writable = component.set_unit_size(2);
  const bool ok = status_requests > 0 && writable;
  std::printf("%s %s: online=%d, status reads in 30 polls=%d, simulated size write accepted=%d\n", ok ? "PASS" : "FAIL",
              reconnect ? "status after reconnect" : "missed boot status", connected.state, status_requests, writable);
  return ok;
}

inline bool check_undefined_bypass()
{
  TestComfoAir component;
  esphome::sensor::Sensor percent;
  esphome::binary_sensor::BinarySensor open;
  component.set_bypass_valve(&percent);
  component.set_bypass_valve_open(&open);
  uint8_t valve[]{0, RES_GET_VALVE_STATUS, 4, 0, 0, 0, 0};
  if (!component.parseRxMessage_(valve) || percent.state != 0 || !open.has_state() || open.state)
    return false;
  valve[3] = 0xFF; // registers.h: undefined, not 255% or open.
  if (!component.parseRxMessage_(valve))
    return false;
  const bool ok = std::isnan(percent.state) && !open.has_state();
  std::printf("%s undefined bypass: percent=%.1f, binary=%s\n", ok ? "PASS" : "FAIL", percent.state,
              open.has_state() ? (open.state ? "open" : "closed") : "unknown");
  return ok;
}

inline int run_protocol_diagnostics()
{
  const bool boot = check_status_recovery(false);
  const bool reconnect = check_status_recovery(true);
  const bool bypass = check_undefined_bypass();
  return boot && reconnect && bypass ? EXIT_SUCCESS : EXIT_FAILURE;
}
