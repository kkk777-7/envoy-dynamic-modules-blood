# D6. How to expose Envoy's buffers

**Decided (2026-12-31)**: SDK lends header values without copying them. They come from `Stream`, a `struct` that is passed to the hook, so the compiler rejects a value that is used after a setter.

## Why

A header value from Envoy points into Envoy's memory. It is valid only until the hook ends or a setter is called.

Go SDK returns `UnsafeEnvoyBuffer` and leaves this to the user. Rust SDK returns `EnvoyBuffer<'a>`, which borrows the filter, so calling a setter too early is a compile error. Blood can do the same, but only with `struct`:

- An operation of `service` has no receiver, so there is nothing for the value to borrow from.
- A function of `struct` takes the `struct` as a parameter, and its result can borrow from it.

Copying every value would also be safe, and would allow the headers to be a `service`. But changing to `struct` later would break every filter, and users can still copy with `to_vec`.

## Shape

```rust
pub struct Stream { priv envoy: u64, priv epoch: u64, priv unique: std.sync.Atomic<bool> }
pub struct HeaderValue { priv owner: view Stream, priv buffer: EnvoyBuffer }
pub struct Header { name: HeaderValue, value: HeaderValue }

pub fn Stream.get_request_header(s: view Stream, key: str) -> Option<HeaderValue> needs { HeaderOps }
pub fn Stream.get_request_header_values(s: view Stream, key: str) -> Vec<HeaderValue> needs { HeaderOps }
pub fn Stream.get_request_headers(s: view Stream) -> Vec<Header> needs { HeaderOps }
pub fn Stream.add_request_header(mut s: Stream, key: str, value: str) -> bool needs { HeaderOps }
pub fn Stream.set_request_header(mut s: Stream, key: str, value: str) -> bool needs { HeaderOps }
pub fn Stream.remove_request_header(mut s: Stream, key: str) -> bool needs { HeaderOps }
pub fn Stream.send_response(mut s: Stream, status: u32, body: str, headers: [(str, str)] = []) needs { ReplyOps }

pub fn HeaderValue.len(v: view HeaderValue) -> u64
pub fn HeaderValue.equals(v: view HeaderValue, other: str) -> bool needs { HeaderOps }
pub fn HeaderValue.to_vec(v: view HeaderValue) -> Vec<u8> needs { HeaderOps }
```

- `owner` keeps `Stream` borrowed for as long as the value is in use.
- `HeaderOps` and `ReplyOps` are small services behind `Stream`. Each has a layer that calls Envoy and a fake one for tests, and `needs` shows whether a filter touches headers or sends responses.
- Values are bytes, because Envoy does not guarantee UTF-8.
- A missing header is `.None`, and an empty one is a value of length 0.

## Constraints

- Every setter must change a field of `Stream`. Blood checks what a function really writes, not that it takes `mut`, and Envoy changes the header where Blood cannot see it. `set_request_header` therefore increments `epoch`. Without this, a stale value compiles.
- `Stream` must not be cloneable. Otherwise a value borrowed from a clone could be used after a setter was called on the original. `unique` is only there to prevent this, because an atomic cannot be cloned.
- Any operation that may make values invalid must also go through `Stream`. `send_response` does, because it is not known whether values stay valid after it.
- Blood 0.0.26 cannot turn a raw pointer into `[u8]` outside its standard library. Users only get the operations that SDK provides, or a copy.
- To pass a list of headers to Envoy, SDK copies them into one buffer and calculates the address of each name and value. Blood 0.0.26 refuses a struct that contains a slice. SDK gets the address of the buffer from the return value of `memcpy`, and keeps the buffer alive until Envoy has read it.
- Setting an empty value removes the header. Envoy v1.40.2 does this, although `abi.h` only says so for a null value. Adding an empty value is refused.
- `get_request_header` returns the first value of a header. A filter that checks credentials must not ignore the others, and should use `get_request_header_values`.

## Tested

A prototype in a real Envoy on Linux arm64 read values that were correct, wrong, empty, missing, 5,000 bytes long and not UTF-8.

These are compile errors:

- Using a value after `set_request_header`, `remove_request_header` or `send_response`
- Returning a value from the function that owns its `Stream`

## When to revisit

- Bodies are larger and come in chunks. Decide how to lend them when body hooks are added.
- If Blood can turn a raw pointer into a slice, `HeaderValue` could lend `[u8]` directly.
