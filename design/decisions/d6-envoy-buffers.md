# D6. How to expose Envoy's buffers

**Decided (2026-12-31)**: SDK lends header values without copying them. Headers are `struct` that is passed to the hook, so the compiler rejects a value that is used after a setter.

This is not implemented in the SDK yet.

## Why

A header value from Envoy points into Envoy's memory. It is valid only until the hook ends or a setter is called.

Go SDK returns `UnsafeEnvoyBuffer` and leaves this to the user. Rust SDK returns `EnvoyBuffer<'a>`, which borrows the filter, so calling a setter too early is a compile error. Blood can do the same, but only with `struct`:

- An operation of `service` has no receiver, so there is nothing for the value to borrow from.
- A function of `struct` takes the `struct` as a parameter, and its result can borrow from it.

Copying every value would also be safe, and would keep the headers a `service`. But changing to `struct` later would break every filter, and users can still copy with `to_vec`.

## Shape

```rust
pub struct Headers { priv envoy: u64, priv epoch: u64 }
pub struct HeaderValue { priv owner: view Headers, priv buffer: EnvoyBuffer }

pub fn Headers.get(h: view Headers, key: str) -> Option<HeaderValue> needs { HeaderOps }
pub fn Headers.set(mut h: Headers, key: str, value: str) -> bool needs { HeaderOps }

pub fn HeaderValue.len(v: view HeaderValue) -> u64
pub fn HeaderValue.equals(v: view HeaderValue, other: str) -> bool needs { HeaderOps }
pub fn HeaderValue.to_vec(v: view HeaderValue) -> Vec<u8> needs { HeaderOps }
```

- `owner` keeps `Headers` borrowed for as long as the value is in use.
- `HeaderOps` is a small `service` behind `Headers`. It has a layer that calls Envoy and a fake one for tests, and shows in `needs` that a filter touches headers.
- Values are bytes, because Envoy does not guarantee UTF-8.
- A missing header is `.None`, and an empty one is a value of length 0.

## Constraints

- Every setter must change a field of `Headers`. Blood checks what a function really writes, not that it takes `mut`, and Envoy changes the header where Blood cannot see it. `set` therefore increments `epoch`. Without this, a stale value compiles.
- Any later operation that makes values invalid must also go through `Headers`.
- Blood 0.0.26 cannot turn a raw pointer into `[u8]` outside its standard library. Users only get the operations that SDK provides, or a copy.
- `get` returns the first value of a header. A filter that checks credentials must not ignore the others, so reading all values has to be added.

## Tested

A prototype in a real Envoy on Linux arm64 read values that were correct, wrong, empty, missing, 5,000 bytes long and not UTF-8.

These are compile errors:

- Using a value after `set`
- Returning a value from the function that owns its `Headers`

## When to revisit

- Bodies are larger and come in chunks. Decide how to lend them when body hooks are added.
- If Blood can turn a raw pointer into a slice, `HeaderValue` could lend `[u8]` directly.
