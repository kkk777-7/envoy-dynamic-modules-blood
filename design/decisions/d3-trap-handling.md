# D3. What happens on a trap

**Decided (2026-12-30)**: C shim checks for a trap after every call into Blood, and always fails closed.

## Why

When Blood code called from C traps, the call returns `0`. For most Envoy hooks, `0` means `Continue`, so a bug in auth filter would let the request through. This happened in the prototype with a real Envoy.

Go and Rust SDKs stop a panic inside the language, with `recover` and `catch_unwind`. Blood 0.0.26 cannot do the same: a trap skips `defer`, and there is no way to catch it. The official guide tells the C caller to check `blood_last_trap_code()` right after the call, on the same thread.

## Shape

The functions that Envoy calls live in the shim, which ships with the SDK. Users do not write C.

```text
Envoy → shim/http_filter.c → hooks.blood
              ↑ checks blood_last_trap_code() when the call returns
```

| Hook | On a trap |
|---|---|
| `program_init`, `config_new`, `filter_new` | Return the `0` as is. It is null, which Envoy treats as a failure |
| Request hooks | Log, send a 500 and stop iteration |
| Response hooks | Log and reset the stream, because the response may have started |
| Hooks without a return value | Log only |

A filter that trapped is not called again. Otherwise a later hook could return `Continue` and release the request that was stopped. `with_filter` already ensures this: the trap leaves the state taken out, so later hooks find no state and return `StopIteration`.

## Constraints

- Log before sending the 500. Sending it can run another hook, which may overwrite the trap record.
- A trap leaks the memory that the call still held. Use `fails` for expected errors, and treat every trap as a bug to fix.
- Some traps still end the process, such as one in a callback passed to C. The shim cannot prevent that.

## Tested

- Real Envoy: a trap in the request headers hook returns a 500, and other requests are not affected. 80,000 traps in a row did not run out of handles.
- Mock host on macOS arm64: a filter that trapped is not called again, and other filters keep working.
- Real Envoy on Linux arm64: a trap in the response headers hook resets the stream. An HTTP/1.1 client gets no response, an HTTP/2 client gets a stream error, and the next request works.

## When to revisit

The response headers hook runs before the response is sent, and `send_response` can still replace it there. If a dropped connection is too hard to debug, that hook could send a 500 instead, and only later hooks would reset the stream. A 500 after a trap in that hook is not tested.

Failing closed also stops requests when a less important filter breaks, such as one that only logs. If that becomes a problem, let a filter opt out. Keep failing closed as the default.
