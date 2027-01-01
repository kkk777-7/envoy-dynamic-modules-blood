# D2. How hooks reach the user's functions

**Decided (2026-12-30)**: put a thin `hooks.blood` in the user's package, and keep the logic in generic SDK functions. List the filters in an `enum`, so that one `.so` can hold several.

## Why

Go and Rust SDKs register the user's factory and call it through interface or `dyn`. Blood 0.0.26 cannot do the same:

- Blood code has no mutable globals to register the factory in.
- `dyn` is not implemented yet (`Blood has no trait objects yet`).
- An `@export` in the SDK package is left out when the user's package is built, and the user's package cannot call it either.

The entry points therefore live in the user's package, which knows the filter's type and function names, and are connected at compile time.

## Shape

The SDK does the error-prone work, such as taking the state out and putting it back.

```rust
pub fn with_filter<T: std.Storable>(filter: u64, run: |mut T| -> HeadersStatus from { run }) -> u32
```

The user's package lists its filters in `enum`, which takes the place of `dyn`. The SDK only ever sees one type, `Filter`, so it works the same for one filter or many.

```rust
pub enum Filter { Hello(Hello), Auth(Auth) }
```

`hooks.blood` then has three jobs:

1. **Choose a filter by name.** `config_new` compares `filter_name` with the known names. An unknown name returns `0` (null), which rejects the configuration.
2. **Create the filter.** `filter_new` builds the matching `Filter` variant for each request.
3. **Dispatch each hook.** One function per hook calls the right filter.

```rust
// One per filter and hook: provides the filter's layer (see D1).
pub fn Hello.request_headers(f: view Hello, mut stream: envoysdk.Stream, end: bool) -> envoysdk.HeadersStatus
    needs { envoysdk.Ops } {
    provide { Hello.HttpFilter(f) } { envoysdk.HttpFilter.on_request_headers(mut stream, end) }
}

fn dispatch_request_headers(f: view Filter, mut stream: envoysdk.Stream, end: bool) -> envoysdk.HeadersStatus
    needs { envoysdk.Ops } {
    match f {
        .Hello(h) => h.request_headers(mut stream, end),
        .Auth(a) => a.request_headers(mut stream, end),
    }
}

@export("blood_on_request_headers")
pub fn hook_request_headers(envoy: u64, filter: u64, end: bool) -> u32 {
    provide { std.Unsafe } {
        provide { envoysdk.abi.Live } {
            let stream = envoysdk.Stream.new(envoy)
            envoysdk.abi.with_filter<Filter>(filter) { f => dispatch_request_headers(f, mut stream, end) }
        }
    }
}
```

`envoysdk.Ops` and `envoysdk.abi.Live` are a `bundle` of every service that a filter can need, and of the layers behind them. `hooks.blood` uses them so that it does not change when a filter starts to use another service. The layer of a filter still lists only what it uses, which shows what the filter does and keeps its tests small.

`Hello.request_headers` takes `view Hello` because `Hello` contains a `Cell`. A filter without one, such as `Auth` in the prototype, takes the plain type.

The small function per filter is needed because Blood does not let a `match` arm provide the layer of a filter that contains a `Cell`.

Forgetting a filter in the `match` is a compile error.

This is tested with two filters in a real Envoy: state stays separate per request, and an unknown name rejects the configuration.

## Scope and when to revisit

- One `.so` can hold several filters from the start. A module with one filter uses the same shape, with one variant.
- Dispatch code grows with the number of filters times the number of hooks. Users copy it from the example at first. Consider generating it with a tool once the hooks are stable.
- Whether `@derive` can generate the `@export` functions is not tested. If it can, it could replace that tool.
- `config_new` returns a handle to the parsed config, as decided in [D5](d5-config-sharing.md). The prototype returned a number for each filter and ignored the configuration.
- If Blood gains `dyn`, it could replace the `enum`. The entry points stay in the user's package as long as the limits on globals and `@export` remain.
