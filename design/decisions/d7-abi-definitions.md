# D7. Where the ABI definitions come from

**Decided (2026-12-31)**: the ABI definitions are written by hand, and only for what SDK uses. Every callback that SDK declares must be called in the e2e test.

## Why

Go SDK reads `abi.h` through cgo, and Rust SDK checks in bindings generated from it. The official guide for Blood 0.0.26 describes no way to read a C header, so SDK would need its own generator.

`abi.h` in Envoy v1.40.2 declares 205 hooks and 781 callbacks, but SDK needs only a few callbacks at first: reading and changing request headers, sending a response and logging. A generator would be more work than the definitions themselves.

## What checks the definitions

| Direction | Written in | A mismatch with `abi.h` |
|---|---|---|
| Envoy calls the module (hooks) | `shim/http_filter.c` | Is a compile error, because the shim includes the real `abi.h` |
| The module calls Envoy (callbacks) | `sdk/abi/envoy.blood` | Is not detected |

In an experiment, a callback declared without one of its parameters passed `blood check` and the build, and the C side received garbage. This is why each callback needs an e2e test.

## Constraints

- `abi.h` passes strings as a struct of a pointer and a length, and `envoy.blood` declares them as `[u8]`. Both are passed the same way, except when only one argument register is left for the struct.
- By the calling conventions, this affects 14 callbacks on Linux x86-64, such as `http_set_dynamic_metadata_string`, and none on Linux arm64. SDK uses none of them yet. Call them through a small C function in the shim that builds the struct.
- When the Envoy version changes, compare `envoy.blood` with the new `abi.h` by hand.

## When to revisit

Consider generating `envoy.blood` when SDK covers many more callbacks, or when updating the Envoy version takes too much work.
