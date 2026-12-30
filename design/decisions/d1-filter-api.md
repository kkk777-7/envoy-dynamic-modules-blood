# D1. How users write a filter

**Decided (2026-12-30)**: SDK declares `HttpFilter` as `service`, and users implement it with `layer`.

## Why

Go models `HttpFilter` as interface and Rust as trait. In Blood, code that changes headers must declare `needs`, but trait methods cannot: traits are strictly pure. For operations with effects, the compiler and the official guide point to `service` and `layer`.

`service` also keeps what interface gives users:

- The SDK shows which hooks exist.
- A hook that the user leaves out keeps the default body, which returns `.Continue`.
- A misspelled hook name or a wrong signature is a compile error.

## Shape

SDK declares the hooks.

```rust
pub service HttpFilter {
    fn on_request_headers(end: bool) -> HeadersStatus { .Continue }
    fn on_response_headers(end: bool) -> HeadersStatus { .Continue }
}
```

The user writes the state and the layer.

```rust
pub struct Hello { seen: std.cell.Cell<u64> }

pub layer Hello.Filter(f: Hello): envoysdk.HttpFilter needs { envoysdk.RequestHeaders } {
    fn on_request_headers(end: bool) -> envoysdk.HeadersStatus {
        f.seen.set(f.seen.get() + 1)
        if envoysdk.RequestHeaders.set("x-blood", "hello") { .Continue } else { .StopIteration }
    }
}
```

Tests provide a fake `RequestHeaders` layer, so they run without Envoy.

This was tested with `blood test` and with two filters on the macOS arm64 mock host. It has not been tested with a real Envoy.

## Constraints

- A layer cannot take `mut` state, so state that changes goes in `std.cell.Cell`. `Cell` only holds `Copy` values such as numbers. How to change strings and lists is not tested.
- A `service` cannot be generic, so the SDK cannot pass the user's state type to a hook. The layer receives the state as a parameter instead.
- Each filter needs a small function per hook that provides its layer. See [D2](d2-hook-dispatch.md).
