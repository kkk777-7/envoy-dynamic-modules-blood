# Directory layout and build

## Layout

```text
envoy-dynamic-modules-blood/
├── workspace.blood
├── sdk/                     # package envoysdk
│   ├── package.blood
│   ├── http.blood           # the hooks: HeadersStatus, service HttpFilter
│   ├── stream.blood         # what a filter can do: Stream, HeaderValue, services HeaderOps and ReplyOps
│   ├── log.blood            # log, LogLevel, service LogOps
│   ├── metrics.blood        # counters: Setup, Counter, service MetricOps
│   ├── testing/
│   │   └── fake.blood       # a request in memory, and the layers that use it
│   └── abi/
│       ├── envoy.blood      # extern service Envoy, types shared with C
│       ├── live.blood       # layers that call Envoy
│       ├── config.blood     # create_config, create_filter, destroy_config
│       └── state.blood      # with_filter, destroy_filter
├── shim/
│   ├── http_filter.c        # entry points for Envoy, empty hooks
│   ├── trap.h               # trap check, log and 500
│   └── exports.map          # exports only envoy_dynamic_module_on_*
├── examples/hello/          # example of user code
│   ├── package.blood
│   ├── hello.blood          # filter logic
│   ├── hello_tests.blood    # its tests
│   └── hooks.blood          # connects hello.blood to the SDK
├── examples/api-key/        # a filter that also sends responses and logs
├── e2e/                     # Dockerfile, envoy.yaml, run.sh
│   └── filters/             # filters that only the e2e test uses, including one that traps
└── design/
```

Each folder of the SDK has its own namespace, similar to the packages of Go SDK:

| Namespace | Go SDK | Used by |
|---|---|---|
| `envoysdk` | `shared` | Filters |
| `envoysdk.testing` | `shared/mocks` | Unit tests of filters |
| `envoysdk.abi` | `abi` | `hooks.blood` only. Filters should not use it, and it can change at any time |

Blood 0.0.26 cannot restrict `envoysdk.abi` to `hooks.blood`, so this is a convention. Items without `pub` are still visible to other packages, so anything that only the SDK uses is marked `priv`.

## Call flow

```text
Envoy
  → shim/http_filter.c    envoy_dynamic_module_on_http_filter_request_headers
  → hooks.blood           blood_on_request_headers (provides the layers)
  → sdk/abi/state.blood   with_filter (takes the state out)
  → hooks.blood           dispatch_request_headers (picks the filter)
  → hooks.blood           Hello.request_headers (provides the filter's layer)
  → hello.blood           Hello.HttpFilter layer, on_request_headers
  → sdk/stream.blood      Stream.set_request_header
  → sdk/abi/live.blood    LiveHeaderOps, set
  → Envoy                 envoy_dynamic_module_callback_http_set_header
```

On the way back, `with_filter` puts the state back and `http_filter.c` checks for a trap.

The other hooks manage the filter's lifetime (see [D4](decisions/d4-filter-state.md) and [D5](decisions/d5-config-sharing.md)):

| Hook | What `hooks.blood` does |
|---|---|
| `config_new` | Chooses a filter by name, parses its config, defines its counters and stores them in `std.hot` |
| `config_destroy` | Frees the config |
| `filter_new` | Creates the filter from the config and stores it in `std.hot` |
| `filter_destroy` | Frees it from `std.hot` |

## Build

```sh
blood build hello --release --emit staticlib --emit-header build/blood_hooks.h -o build/libhello.a
clang -shared -fPIC -O2 -fuse-ld=lld -I<directory of abi.h> -Ibuild -o libhello.so shim/http_filter.c \
  -Wl,--whole-archive build/libhello.a -Wl,--no-whole-archive \
  -Wl,--version-script=shim/exports.map -lpthread -lm -ldl
```

- The shim includes `abi.h` from the Envoy version it runs in, so a wrong hook signature is a compile error. `e2e/Dockerfile` downloads it and checks its hash.
- The shim also includes `blood_hooks.h`, which `blood build` generates from the `@export` functions. A signature in `hooks.blood` that does not match the shim is a compile error.
- Envoy's callbacks exist only in the Envoy binary, so the final link leaves them undefined.
- The e2e build uses `clang-16`, `lld-16` and `llvm-16` on `debian:bookworm-slim`. Building the static library needs `llvm-ar`, so set `BLOOD_LLVM_BIN=/usr/lib/llvm-16/bin`.
- Copy the `.so` into `envoyproxy/envoy:v1.40.2` and set `ENVOY_DYNAMIC_MODULES_SEARCH_PATH` to its directory. The file must be named `lib<name>.so`.
- `ffi.symbols` in `package.blood` must list the `@export` names as well as the callbacks.
- A package outside this repository needs `allow_ffi: true` on its SDK dependency.

## Tests

| Level | Method | Checks |
|---|---|---|
| Unit | `blood test` with fake layers | Filter logic |
| e2e | Envoy in Docker | ABI, linking, 500 on a trap |

Run `blood test` for the unit tests and `e2e/run.sh` for e2e.

For e2e, the same Envoy runs another listener without a filter as the upstream. Setting `%REQ(x-blood)%` in its `response_headers_to_add` shows which header the upstream received.

## Use outside this repository

See [D8](decisions/d8-distribution.md).
