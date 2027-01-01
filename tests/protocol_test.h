#pragma once

#include "protocol_ccease.h"
#include "protocol_controls.h"
#include "protocol_decoders.h"
#include "protocol_efficiencies.h"
#include "protocol_frames.h"
#include "protocol_proxy.h"

inline void check_generated_climate_registration(const esphome::comfoair::ComfoAirComponent &component)
{
  CHECK(esphome::App.get_climates().size() == 1);
  CHECK(*esphome::App.get_climates().begin() == &component);
  CHECK(component.get_name() == "ComfoAir" && !component.is_internal());
#if ESPHOME_VERSION_CODE < VERSION_CODE(2026, 12, 0)
  // The legacy runtime registration hash for this named fixture must not change.
  CHECK(component.get_object_id_hash() == 1682560679UL);
#endif
#ifdef USE_SELECT
  CHECK(esphome::App.get_selects().size() == 0); // No installer select unless explicitly requested.
#endif
}

inline void check_generated_component_version(esphome::comfoair::ComfoAirComponent &component,
                                              esphome::text_sensor::TextSensor &version,
                                              esphome::text_sensor::TextSensor &raw,
                                              esphome::text_sensor::TextSensor &decoded)
{
  const auto &sensors = esphome::App.get_text_sensors();
  CHECK(sensors.size() == 3);
  for (auto *expected : {&version, &raw, &decoded})
    CHECK(std::find(sensors.begin(), sensors.end(), expected) != sensors.end());
  CHECK(!version.has_state());
  // on_boot runs this suite before ComfoAir setup. Test the real generated
  // component setup against a UART with no connected device.
  static TestUART uart;
  component.set_uart_parent(&uart);
  component.setup();
  CHECK(uart.input.empty() && uart.output.empty());
  CHECK(version.has_state() && version.state == esphome::comfoair::COMFOAIR_COMPONENT_VERSION);
  CHECK(version.state != "99.99.99" && version.state != ESPHOME_VERSION);
  CHECK(!raw.has_state() && !decoded.has_state());
  auto frame = wire_frame(0x3C, {0x82, 0x0E, 0xE6, 0x66, 0x07, 0x5B, 0, 0, 0, 0xE0});
  uart.input.assign(frame.begin(), frame.end());
  component.loop();
  CHECK(uart.output == wire_ack); // The normal direct-UART ACK only.
  CHECK(raw.state == "820EE666075B000000E0");
  CHECK(decoded.state == "Sun 14:47, level 2, AUTO, fan, house, supply air, exhaust air");
}

#include "protocol_deferred_poll.h"
#include "protocol_panel_ack.h"
#include "protocol_panel_owner.h"

inline void run_protocol_tests()
{
  run_case("CC Ease display adds no polls", check_ccease_poll_parity);
  run_case("CC Ease passive display path", check_passive_ccease);
  run_case("CC Ease ComfoAir 200 captured payloads", check_ccease_comfoair_200_captures);
  run_case("CC Ease synthetic interrupted frames recover safely", check_ccease_interrupted_frame_recovery);
  run_case("CC Ease callback waits for display ACK", check_ccease_callback_mirror);
  run_case("CC Ease preserves proxy ACK characterization", run_ccease_characterization);
  run_case("CA350 panel reply shapes, checksums and ACK", ca350_panel_data_rotation);
  run_case("CA350 replies cannot complete other transactions", ca350_panel_wrong_owner);
  run_case("panel owner releases on observed replies and polls normally", panel_owner_known_replies_and_own_poll);
  run_case("panel owner rejects unrelated and malformed reply matches", panel_owner_unrelated_reply_does_not_finish);
  run_case("panel nested ACK exact replay of all 85 captures", panel_nested_real_captures_forward_both_events);
  run_case("panel nested ACK rejects corrupted captures and recovers", panel_nested_invalid_and_clean_recovery);
  run_case("panel escaped data and resynchronization", panel_keep_escaped_data_and_resume_partial);
  run_case("panel nested ACK and frame wait for current owner", panel_nested_waits_for_current_owner);
  run_case("panel ordinary framing prefix suffix and size parity", panel_framing_keeps_ordinary_prefixes_and_bounds);
  run_case("nested panel ACK before a queued control retains frame",
           panel_nested_ack_precedes_queued_control_without_losing_frame);
  run_case("escape framing across all 256 suffix bytes", wire_escapes_all_prefix_suffix_pairs);
  run_case("escaped and raw checksums", wire_accepts_escaped_and_legacy_raw_checksum);
  run_case("bad frames and resynchronization", wire_rejects_bad_frames_and_resynchronizes);
  run_case("largest fully escaped payload", wire_maximum_payload_fits_even_when_fully_escaped);
  run_case("unit ACKs complete valid frames only", wire_receive_loop_only_acks_complete_valid_messages);
  run_case("proxy poll retries partial frame", proxy_poll_retries_partial_frame);
  run_case("proxy timeout recovers polled partial frame",
           [] { proxy_timed_out_frame_does_not_block_next_command(true); });
  run_case("proxy timeout recovers idle partial frame",
           [] { proxy_timed_out_frame_does_not_block_next_command(false); });
  run_case("proxy display acks its own reply", proxy_display_acks_its_own_reply);
  run_case("proxy quiet window waits for panel ack", proxy_quiet_window_waits_for_panel_ack);
  run_case("proxy prioritizes queued control over panel poll", proxy_prioritizes_queued_control_over_panel_poll);
  run_case("proxy queue is ordered deduplicated and bounded", proxy_queue_is_ordered_deduplicated_and_bounded);
  run_case("proxy drops expired commands and recovers", proxy_drops_expired_commands_and_recovers);
  run_case("proxy intermediate ack preserves read owner", proxy_intermediate_ack_preserves_read_owner);
  run_case("decoder rejects all short payloads", decoder_rejects_all_short_payloads);
  run_case("decoder reads versions", decoder_reads_versions);
  run_case("diagnostics mirror and ACK before control callbacks", diagnostics_forward_before_callbacks);
  run_case("diagnostics wait for incomplete panel frames", diagnostics_waits_for_partial_panel_frame);
  run_case("decoder reads fans and zero period", decoder_reads_fans_and_zero_period);
  run_case("decoder restores bypass after undefined", decoder_restores_bypass_after_undefined);
  run_case("decoder reads bypass controller", decoder_reads_bypass_controller);
  run_case("decoder reads temperatures and presence", decoder_reads_temperatures_and_presence);
  run_case("decoder reads and controls ventilation modes", decoder_reads_and_controls_ventilation_modes);
  run_case("decoder reads faults and filter status", decoder_reads_faults_and_filter_status);
  run_case("decoder resets and polls faults", decoder_resets_and_polls_faults);
  run_case("decoder reads function bits", decoder_reads_function_bits);
  run_case("efficiency waits for all required observations", efficiencies_requires_all_inputs);
  run_case("efficiency rejects invalid values and unsafe operating states", efficiencies_rejects_bad_inputs);
  run_case("efficiency expires each independent input", efficiencies_expires_each_input);
  run_case("efficiency handles clock wrap without changing polls", efficiencies_clock_wrap_and_poll_schedule);
  run_case("efficiency callbacks cannot race a mirrored reply ACK", efficiencies_proxy_callbacks_preserve_ack);
  run_case("efficiency expires while proxy transaction remains active", efficiencies_expire_during_busy_proxy);
  run_case("efficiency slow callback preserves already-buffered proxy reply",
           efficiencies_slow_busy_callback_never_loses_buffered_reply);
  run_case("deferred poll sustains phase-aligned owner traffic", [] { deferred_poll_sustained_panel(false); });
  run_case("deferred poll sustains phase-aligned quiet traffic", [] { deferred_poll_sustained_panel(true); });
  run_case("deferred poll waits for buffered and partial frames", deferred_poll_waits_for_buffered_and_partial_frames);
  run_case("deferred poll coalesces many missed ticks", deferred_poll_coalesces_many_ticks);
  run_case("deferred poll timeout and lost ACK recovery", deferred_poll_timeout_and_lost_ack_recovery);
  run_case("deferred poll does not alter direct UART ticks", deferred_poll_direct_uart_has_no_implicit_ticks);
  run_case("deferred poll preserves next nested panel transaction",
           deferred_poll_finishes_before_next_nested_panel_request);
  run_case("decoder reads hours", decoder_reads_hours);
  run_case("decoder reads preheating and frost", decoder_reads_preheating_and_frost);
  run_case("decoder reads delays", decoder_reads_delays);
  run_case("control climate temperature source", control_climate_temperature_source);
  run_case("control single fan number requires confirmation", control_single_fan_number_requires_confirmation);
  run_case("control size select requires readback", control_size_select_requires_readback);
  run_case("control outage clears live state and blocks writes", control_outage_clears_live_state_and_blocks_writes);
  run_case("control motor reading enables valve poll", control_motor_reading_enables_valve_poll);
  run_case("lost boot status recovers", [] { status_recovery_restores_baseline(false); });
  run_case("status recovers after timeout", [] { status_recovery_restores_baseline(true); });
  run_case("control fan calibration requires device readback", control_fan_calibration_requires_device_readback);
  run_case("control fan calibration combines unsent edits", control_fan_calibration_combines_unsent_edits);
  run_case("control expired fan edit cannot ride new edit", control_expired_fan_edit_cannot_ride_new_edit);
  run_case("control fan calibration drops queued edits at timeout",
           control_fan_calibration_drops_queued_edits_at_timeout);
  std::puts("ComfoAir protocol and decoder tests passed");
}
