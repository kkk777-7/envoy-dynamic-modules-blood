# D5. Sharing the config

**Decided (2026-12-31)**: `config_new` parses the config once. When a filter is created, the user's `create` function reads the parsed config and copies the fields that the filter needs.

## Why

Envoy creates the config once and then creates a filter for each request, on several worker threads. Go and Rust SDKs give Envoy a pointer to the config, and all workers read it at the same time.

Blood can also share a value between threads, with `std.sync.Shared`. But Envoy only keeps one pointer-sized value for the module, and Blood 0.0.26 cannot borrow a config through a raw pointer. The config therefore has to be stored in `std.hot`, like the filter in [D4](d4-filter-state.md), and only one thread at a time can open a `std.hot` handle. Other threads are refused, not queued.

So the handle is opened only while a filter is created, and never in the other hooks.

These alternatives were rejected:

- **Give each filter its own `Shared` reference**: avoids the copy, but `Shared` is `linear`. Every filter would become `linear` too, and users would have to write the code that releases it.
- **Keep the config bytes in C and parse them for each filter**: needs no `std.hot`, but repeats the parsing for every request.

## Shape

```rust
pub struct Config { key: str }
pub struct Auth { key: str }

fn create(c: Config) -> Option<Filter> {
    .Some(Filter.Auth(Auth { key: c.key.clone() }))
}
```

| Hook | What happens to the config |
|---|---|
| `config_new` | The user's code parses it. SDK wraps it in `Shared`, stores that in `std.hot` and gives Envoy the handle. An invalid config returns `0` (null), which rejects the configuration |
| `filter_new` | SDK opens the handle, takes a reference and closes the handle. Then it calls `create` and releases the reference |
| `config_destroy` | SDK frees the handle and releases its reference |

- The handle must be closed before `create` runs. If `create` traps while the handle is open, the handle stays in use and no more filters can be created from that config.
- The shim holds a mutex around `filter_new`, so that no thread is refused. A trap returns to C as usual, so the mutex is always unlocked.
- `Shared` stays inside SDK. Users only write plain `struct` types.

## Constraints

- `create` runs for one filter at a time, across all configs, because the mutex covers all of `filter_new`. It should be cheap.
- `Config` can only hold types that threads can share (`Portable` and `Shareable`).
- An atomic inside `Config` must be a field of a `struct`. Blood cannot use one that a `match` takes out of an `enum`.
- A hook cannot update state that is shared between requests, such as a counter or a rate limit. It only has the filter, which holds copies, and only `create` can reach an atomic in `Config`. In Rust the filter would hold an `Arc`, but `Shared` is linear, and SDK rejects a filter or a config that contains a linear value. To count something, use a counter of Envoy: the filter only holds its number.
- If `create` traps, its reference is never released, so the memory of that config is not freed. This is the same kind of leak that [D3](d3-trap-handling.md) accepts.

## Tested

A prototype in a real Envoy on Linux arm64:

- Two listeners with different keys answered 240,000 parallel requests correctly.
- After a trap in `create`, only that request failed. With the handle left open during `create`, every later request to that listener failed.
- Updating one listener did not affect requests to another, and the new key took effect.
- Envoy rejected an invalid config and kept using the previous one.
- Memory stayed flat over 20 updates with a 1 MB key.

## When to revisit

- If `create` has to do slow work, hold the mutex only while the reference is taken.
- If large values are copied for every request, let filters share them.
- If Blood can borrow a value through a pointer, give Envoy a pointer to the config, like Go and Rust. Neither `std.hot` nor the mutex would be needed.
