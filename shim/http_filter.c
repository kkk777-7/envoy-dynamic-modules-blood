// Entry points that Envoy v1.40.2 looks up in an HTTP filter module.
//
// Each one calls the function in the user's hooks.blood and then checks for a trap (see trap.h).

#include "abi.h"
// Generated from the user's package with `blood build --emit-header`. It declares the @export
// functions in hooks.blood, so a wrong signature there is a compile error here.
#include "blood_hooks.h"
#include "trap.h"

#include <pthread.h>

#define CONFIG_PTR envoy_dynamic_module_type_http_filter_config_module_ptr
#define CONFIG_ENVOY_PTR envoy_dynamic_module_type_http_filter_config_envoy_ptr
#define ENVOY_PTR envoy_dynamic_module_type_http_filter_envoy_ptr
#define FILTER_PTR envoy_dynamic_module_type_http_filter_module_ptr
#define STATUS(hook, value) envoy_dynamic_module_type_on_http_filter_##hook##_status_##value

envoy_dynamic_module_type_abi_version_module_ptr envoy_dynamic_module_on_program_init(void) {
  return envoy_dynamic_modules_abi_version;
}

// A trap in the two constructors returns null, which Envoy already treats as a failure.

CONFIG_PTR envoy_dynamic_module_on_http_filter_config_new(
    CONFIG_ENVOY_PTR config_envoy, envoy_dynamic_module_type_envoy_buffer name,
    envoy_dynamic_module_type_envoy_buffer config) {
  uint64_t handle = blood_on_config_new((uint64_t)(uintptr_t)config_envoy,
                                        (const uint8_t*)name.ptr, name.length,
                                        (const uint8_t*)config.ptr, config.length);
  TRAPPED("config_new");
  return (CONFIG_PTR)(uintptr_t)handle;
}

void envoy_dynamic_module_on_http_filter_config_destroy(CONFIG_PTR config) {
  blood_on_config_destroy((uint64_t)(uintptr_t)config);
  TRAPPED("config_destroy");
}

// Worker threads create filters at the same time, but Blood lets only one of them open the config
// and refuses the others. A trap returns here like any other call, so the mutex is always unlocked.
static pthread_mutex_t filter_new_mutex = PTHREAD_MUTEX_INITIALIZER;

FILTER_PTR envoy_dynamic_module_on_http_filter_new(CONFIG_PTR config, ENVOY_PTR envoy) {
  pthread_mutex_lock(&filter_new_mutex);
  uint64_t handle = blood_on_filter_new((uint64_t)(uintptr_t)config);
  pthread_mutex_unlock(&filter_new_mutex);
  TRAPPED("filter_new");
  return (FILTER_PTR)(uintptr_t)handle;
}

void envoy_dynamic_module_on_http_filter_destroy(FILTER_PTR filter) {
  blood_on_filter_destroy((uint64_t)(uintptr_t)filter);
  TRAPPED("filter_destroy");
}

envoy_dynamic_module_type_on_http_filter_request_headers_status
envoy_dynamic_module_on_http_filter_request_headers(ENVOY_PTR envoy, FILTER_PTR filter, bool end_of_stream) {
  uint32_t status = blood_on_request_headers((uint64_t)(uintptr_t)envoy,
                                             (uint64_t)(uintptr_t)filter, end_of_stream);
  if (TRAPPED("request_headers")) {
    send_trap_response(envoy);
    return STATUS(request_headers, StopIteration);
  }
  return (envoy_dynamic_module_type_on_http_filter_request_headers_status)status;
}

envoy_dynamic_module_type_on_http_filter_response_headers_status
envoy_dynamic_module_on_http_filter_response_headers(ENVOY_PTR envoy, FILTER_PTR filter, bool end_of_stream) {
  uint32_t status = blood_on_response_headers((uint64_t)(uintptr_t)envoy,
                                              (uint64_t)(uintptr_t)filter, end_of_stream);
  if (TRAPPED("response_headers")) {
    reset_after_trap(envoy);
    return STATUS(response_headers, StopIteration);
  }
  return (envoy_dynamic_module_type_on_http_filter_response_headers_status)status;
}

// Hooks that Blood filters cannot use yet. Envoy refuses to load a module that lacks any of them.

envoy_dynamic_module_type_on_http_filter_request_body_status
envoy_dynamic_module_on_http_filter_request_body(ENVOY_PTR envoy, FILTER_PTR filter, bool end_of_stream) {
  return STATUS(request_body, Continue);
}

envoy_dynamic_module_type_on_http_filter_request_trailers_status
envoy_dynamic_module_on_http_filter_request_trailers(ENVOY_PTR envoy, FILTER_PTR filter) {
  return STATUS(request_trailers, Continue);
}

envoy_dynamic_module_type_on_http_filter_response_body_status
envoy_dynamic_module_on_http_filter_response_body(ENVOY_PTR envoy, FILTER_PTR filter, bool end_of_stream) {
  return STATUS(response_body, Continue);
}

envoy_dynamic_module_type_on_http_filter_response_trailers_status
envoy_dynamic_module_on_http_filter_response_trailers(ENVOY_PTR envoy, FILTER_PTR filter) {
  return STATUS(response_trailers, Continue);
}

void envoy_dynamic_module_on_http_filter_stream_complete(ENVOY_PTR envoy, FILTER_PTR filter) {}

void envoy_dynamic_module_on_http_filter_http_callout_done(
    ENVOY_PTR envoy, FILTER_PTR filter, uint64_t callout_id,
    envoy_dynamic_module_type_http_callout_result result,
    envoy_dynamic_module_type_envoy_http_header* headers, size_t headers_size,
    envoy_dynamic_module_type_envoy_buffer* body_chunks, size_t body_chunks_size) {}

void envoy_dynamic_module_on_http_filter_http_stream_headers(
    ENVOY_PTR envoy, FILTER_PTR filter, uint64_t stream_id,
    envoy_dynamic_module_type_envoy_http_header* headers, size_t headers_size, bool end_stream) {}

void envoy_dynamic_module_on_http_filter_http_stream_data(
    ENVOY_PTR envoy, FILTER_PTR filter, uint64_t stream_id,
    const envoy_dynamic_module_type_envoy_buffer* data, size_t data_count, bool end_stream) {}

void envoy_dynamic_module_on_http_filter_http_stream_trailers(
    ENVOY_PTR envoy, FILTER_PTR filter, uint64_t stream_id,
    envoy_dynamic_module_type_envoy_http_header* trailers, size_t trailers_size) {}

void envoy_dynamic_module_on_http_filter_http_stream_complete(ENVOY_PTR envoy, FILTER_PTR filter, uint64_t stream_id) {}

void envoy_dynamic_module_on_http_filter_http_stream_reset(
    ENVOY_PTR envoy, FILTER_PTR filter, uint64_t stream_id,
    envoy_dynamic_module_type_http_stream_reset_reason reason) {}

void envoy_dynamic_module_on_http_filter_scheduled(ENVOY_PTR envoy, FILTER_PTR filter, uint64_t event_id) {}

void envoy_dynamic_module_on_http_filter_downstream_above_write_buffer_high_watermark(ENVOY_PTR envoy, FILTER_PTR filter) {}

void envoy_dynamic_module_on_http_filter_downstream_below_write_buffer_low_watermark(ENVOY_PTR envoy, FILTER_PTR filter) {}
