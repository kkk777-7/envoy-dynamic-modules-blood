# Notes: what we would like from Blood

A memo of what the SDK works around, as of Blood 0.0.28. It is not a plan, and nothing here has been requested from Blood.

| We would like | Today the SDK | See |
|---|---|---|
| Give an owned value to C as a pointer and borrow it again, like `Box::into_raw` in Rust | Keeps filters and configs in `std.hot` | [D4](decisions/d4-filter-state.md), [D5](decisions/d5-config-sharing.md) |
| Open a `std.hot` handle from several threads to read it | Holds a mutex around `filter_new` | [D5](decisions/d5-config-sharing.md) |
| A reference count that is released automatically, like `Arc` in Rust | Copies the config into each filter, and hooks cannot update shared state | [D5](decisions/d5-config-sharing.md) |
| Choose what an `@export` returns on a trap | Checks for a trap in the C shim | [D3](decisions/d3-trap-handling.md) |
| `dyn` | Lists the filters in an `enum` | [D2](decisions/d2-hook-dispatch.md) |
| Keep the `@export` functions of a dependency | Has them in every project's `hooks.blood` | [D2](decisions/d2-hook-dispatch.md) |
| Declare that a function changes its parameter | Increments `Stream.epoch` in setters | [D6](decisions/d6-envoy-buffers.md) |
| Declare that a type cannot be cloned | Has an unused atomic, `Stream.unique` | [D6](decisions/d6-envoy-buffers.md) |
| Borrow bytes that C owns as `[u8]` | Calls `memcmp` and `memcpy` | [D6](decisions/d6-envoy-buffers.md) |
| Generate or check `extern service` from a C header | Is written by hand and tested in e2e | [D7](decisions/d7-abi-definitions.md) |
| Allow undefined symbols in `--emit cdylib` | Links a static library with `clang` | [Layout](layout.md) |
| Limit visibility to a package | Uses `priv`, and a convention for `envoysdk.abi` | [Layout](layout.md) |
| Use an atomic that a `match` takes out of an `enum` | Puts it in a `struct` | [D5](decisions/d5-config-sharing.md) |
| `mut` state in a layer | Uses `Cell` | [D1](decisions/d1-filter-api.md) |
| Pass a struct that contains slices to C, or take the address of a slice | Copies the headers into one buffer and gets its address from `memcpy` | [D6](decisions/d6-envoy-buffers.md) |
| Know the file and line of the caller, like `file!()` in Rust | Logs without a source location | |
