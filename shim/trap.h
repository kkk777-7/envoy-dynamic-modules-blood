// Trap handling for the entry points in http_filter.c.
//
// A trap in Blood code returns 0 to its C caller, and Envoy reads 0 as "continue". Every call into
// Blood is therefore followed by a check for a trap, and a trap always fails closed.

#pragma once

#include "abi.h"
#include "blood_hooks.h"

#define TEXT(s) ((envoy_dynamic_module_type_module_buffer){s, sizeof(s) - 1})

// Logs and returns true if the Blood call that just returned trapped.
#define TRAPPED(hook) trapped(TEXT("Blood trapped in " hook))

// The record of the last trap is per thread, and the next call into Blood clears it.
static inline bool trapped(envoy_dynamic_module_type_module_buffer message) {
  if (blood_last_trap_code() == 0) {
    return false;
  }
  envoy_dynamic_module_callback_log(envoy_dynamic_module_type_log_level_Error, message);
  return true;
}

// Answers the request with a 500. Call it after TRAPPED, because sending the response can run other
// hooks, which may overwrite the trap record.
static inline void send_trap_response(envoy_dynamic_module_type_http_filter_envoy_ptr envoy) {
  envoy_dynamic_module_callback_http_send_response(envoy, 500, NULL, 0, TEXT(""),
                                                   TEXT("blood_trap"));
}

// Ends the stream after a trap in a response hook. Once the response has started, it is too late for a
// 500, so every response hook does this.
static inline void reset_after_trap(envoy_dynamic_module_type_http_filter_envoy_ptr envoy) {
  envoy_dynamic_module_callback_http_filter_reset_stream(
      envoy, envoy_dynamic_module_type_http_filter_stream_reset_reason_LocalReset, TEXT("blood_trap"));
}
