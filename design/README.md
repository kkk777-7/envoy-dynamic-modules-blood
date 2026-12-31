# Design

| Document | Contents |
|---|---|
| [decisions/](decisions/README.md) | Decisions to make, options and recommendations |
| [layout.md](layout.md) | Directory layout, dependency direction and build steps |
| [blood-gaps.md](blood-gaps.md) | Notes on what the SDK works around in Blood |

## Goals

- Write Envoy HTTP filters in Blood.
- Keep the C ABI, pointers and `std.Unsafe` out of filter code.
- Unit test filters without running Envoy.
- Never let a request through unfiltered because a filter broke.

## Assumptions

- Envoy v1.40.2 and Blood 0.0.26 are pinned. Blood is pre-alpha and makes breaking changes.
- Linux arm64 is the first supported platform.
