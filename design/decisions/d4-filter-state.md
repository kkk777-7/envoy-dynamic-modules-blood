# D4. Filter state and reentrancy

**Decided (2026-12-30)**: users keep state in the fields of their filter. SDK stores the filter in `std.hot` and gives Envoy its handle.

How to handle reentrancy is open. It will be decided together with `send_response`.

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
| `filter_destroy` | `try_box_drop` frees it |

Taking the filter out also gives [D3](d3-trap-handling.md) its guarantee: after a trap the filter is never put back, so it is not called again.

## Open: reentrancy

Some callbacks, such as `send_response`, make Envoy call another hook of the same filter before the current one returns. The filter is still taken out, so the inner hook cannot reach it, and `with_filter` returns `StopIteration`. That may stall the response that the filter just sent.

The candidate is to defer: record the call, put the filter back, then let SDK run the real `send_response`. The callbacks that cause reentrancy still need to be listed.

The first version only adds request headers, so users cannot trigger this yet.

## Constraints

- A process can hold about 65,000 handles at once. Beyond that, `filter_new` returns null and Envoy fails that stream.
- Blood has no garbage collector, so `filter_destroy` must free the handle.
- Whether the handle of a filter that trapped can be freed is not tested.
- Response hooks can run even if the request hooks never did.

## When to revisit

If Blood can borrow a value through a pointer, use the filter in place like Go and Rust. The inner hook could then reach the state, but D3 would need its own flag for filters that trapped.
