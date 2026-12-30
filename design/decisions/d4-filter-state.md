# D4. Filter state and reentrancy

**Decided (2026-12-30)**: users keep state in the fields of their filter. SDK stores the filter in `std.hot` and gives Envoy its handle. `send_response` calls Envoy directly from the hook.

## Why

Envoy calls each hook separately, so a filter has to outlive the hook that created it. Go SDK keeps filters in a global map and Rust SDK on the heap, and both give Envoy a pointer. Blood 0.0.26 cannot do the same:

- Blood code has no mutable globals to build such a map.
- Reading through a raw pointer copies the value, so it only works for `Copy` types. A filter with a string or a `Cell` is a compile error.

`std.hot` is the way the official guide suggests to keep state between calls. It needs no `std.Unsafe`, and a stale handle or a wrong type is refused instead of corrupting memory.

## Shape

| Hook | What happens to the filter |
|---|---|
| `filter_new` | `try_box_new` stores it, and Envoy receives the handle as the module pointer |
| Other hooks | `with_filter` takes it out, runs the hook and puts it back |
| `filter_destroy` | `destroy_filter` frees it, also if the filter trapped |

Taking the filter out also gives [D3](d3-trap-handling.md) its guarantee: after a trap the filter is never put back, so it is not called again.

A handle whose value is taken out cannot be dropped, so a trap would leak its handle for good. SDK therefore stores an `Option`, and `destroy_filter` puts `.None` back before it drops the handle.

## Reentrancy

While a hook runs, the filter is taken out. If Envoy called another hook of the same filter before the first one returned, the inner hook would not find it, and `with_filter` would stop the request.

`send_response` does not cause this. Envoy v1.40.2 skips the response hooks of the filter that sent the response, to avoid reentering the module. SDK can therefore call Envoy directly, as Go and Rust SDKs do, and does not need to defer the call until the filter is put back.

This was tested in a real Envoy on Linux arm64. A prototype that sent a 401 from the request headers hook answered 70,000 requests without a trap, and none of the ones checked reached the upstream. That was also the case when the hook returned `Continue` afterwards.

Other callbacks have to be checked before SDK adds them:

- The optional `local_reply` hook does run inside `send_response`. The shim does not export it.
- `continue_decoding` and `continue_encoding` resume the filter chain from inside the call. Whether they can call the same filter again is not tested.

## Constraints

- A process can hold about 65,000 handles at once. Beyond that, `filter_new` returns null and Envoy fails that stream.
- Blood has no garbage collector, so `filter_destroy` must free the handle.
- Response hooks can run even if the request hooks never did.

## When to revisit

If Blood can borrow a value through a pointer, use the filter in place like Go and Rust. The inner hook could then reach the state, but D3 would need its own flag for filters that trapped.
