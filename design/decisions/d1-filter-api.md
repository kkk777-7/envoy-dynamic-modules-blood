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
    fn on_request_headers(mut stream: Stream, end: bool) -> HeadersStatus { .Continue }
    fn on_response_headers(mut stream: Stream, end: bool) -> HeadersStatus { .Continue }
}
```

The user writes the state and the layer.

```rust
pub struct Hello { seen: std.cell.Cell<u64> }

pub layer Hello.HttpFilter(f: Hello): envoysdk.HttpFilter needs { envoysdk.HeaderOps } {
    fn on_request_headers(mut stream: envoysdk.Stream, end: bool) -> envoysdk.HeadersStatus {
        f.seen.set(f.seen.get() + 1)
        if stream.set_request_header("x-blood", "hello") { .Continue } else { .StopIteration }
    }
}
```

`Stream` is `struct` that holds everything a filter can do to the request, as `envoy_filter` does in Rust SDK. It is not a `service`, so that it can lend header values (see [D6](d6-envoy-buffers.md)). Tests provide a fake `HeaderOps` layer, so they run without Envoy.

This is tested with `blood test` and in a real Envoy.

## Constraints

- A layer cannot take `mut` state, so state that changes goes in `std.cell.Cell`. `Cell` only holds `Copy` values such as numbers. How to change strings and lists is not tested.
- A `service` cannot be generic, so the SDK cannot pass the user's state type to a hook. The layer receives the state as a parameter instead.
- Each filter needs a small function per hook that provides its layer. See [D2](d2-hook-dispatch.md).
