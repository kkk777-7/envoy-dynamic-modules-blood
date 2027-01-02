# envoy-dynamic-modules-blood

SDK for writing [Envoy dynamic modules](https://www.envoyproxy.io/docs/envoy/latest/intro/arch_overview/advanced/dynamic_modules) in [Blood](https://github.com/anomalyco/blood).

This is a hobby project to learn Blood. It supports HTTP filters only, and is tested with Blood 0.0.26 and Envoy v1.40.2 on Linux (x86-64 and arm64).

## What works

| | Feature | API |
|---|---|---|
| ✅ | Read and change request and response headers | `get`, `set`, `add` and `remove` functions of `Stream` |
| ✅ | Answer a request without the upstream | `Stream.send_response` |
| ✅ | Write to Envoy's log | `log` |
| ✅ | Counters in Envoy's stats | `Setup.define_counter`, `Stream.increment` |
| 🔜 | Bodies and trailers | |
| 🔜 | HTTP callouts, and pausing a request until the answer arrives | |
| – | Gauges, histograms and labels | |
| – | Dynamic metadata, filter state and attributes | |
| – | Per-route config, routing and tracing | |

✅ works, 🔜 is next, – is not planned yet.

## Try it

This builds the example filters and runs them in Envoy. It needs Docker.

```sh
docker build -t envoy-blood -f e2e/Dockerfile .
docker run --rm --name envoy-blood -p 10000:10000 -p 10006:10006 envoy-blood
```

In another terminal:

```sh
# hello adds a request header. The upstream returns what it received in x-upstream-saw.
curl -i http://localhost:10000/

# api-key answers 401 without the key, and 200 with it.
curl -i http://localhost:10006/
curl -i -H "x-api-key: secret" http://localhost:10006/
```

Both filters also write to Envoy's log in the first terminal. `docker stop envoy-blood` stops it.

## Writing a filter

```rust
pub struct Hello { value: str }

pub layer Hello.HttpFilter(f: Hello): envoysdk.HttpFilter needs { envoysdk.HeaderOps } {
    fn on_request_headers(mut stream: envoysdk.Stream, end: bool) -> envoysdk.HeadersStatus {
        if stream.set_request_header("x-blood", f.value) { .Continue } else { .StopIteration }
    }
}
```

- Envoy gets one `Hello` for each request, so its fields can keep state until the response.
- `needs` lists what the filter can do. This one can use headers, but cannot send a response or log.
- Header values are not copied. Using one after the headers changed is a compile error.
- If a filter traps, the request fails instead of passing through: the client gets a 500, or a reset if the response already arrived.

The [examples](examples) are whole packages. In each, `hooks.blood` connects the filter to the SDK.

- [hello](examples/hello): sets a request header to a value from the config, and logs it when the response arrives
- [api-key](examples/api-key): answers 401 unless the request has the configured API key, and logs and counts the denied requests

## How it fits together

```text
┌──────────────────────────────────────────────────────────────┐
│                            Envoy                             │
└─────────┬──────────────────────────────────────────▲─────────┘
          │ 1. calls a hook                          │ 5. calls Envoy
┌─────────┼───────────── lib<name>.so ───────────────┼─────────┐
│         ▼                                          │         │
│ ┌────────────────────┐                   ┌─────────┴───────┐ │
│ │ shim/http_filter.c │                   │ sdk/            │ │
│ └───────┬────────────┘                   └─────────▲───────┘ │
│         │ 2. calls Blood                4. uses    │         │
│         ▼                                  Stream  │         │
│ ┌────────────────────┐  3. runs the      ┌─────────┴───────┐ │
│ │ hooks.blood        ├──────────────────►│ your filter     │ │
│ └────────────────────┘     layer         └─────────────────┘ │
└──────────────────────────────────────────────────────────────┘
```

The status that the filter returns, such as `.Continue`, goes back through `hooks.blood` and the shim to Envoy.

| Part | Written in | Comes from | What it does |
|---|---|---|---|
| `shim/http_filter.c` | C | This repository | Has the functions that Envoy looks for, and fails the request if Blood traps |
| `hooks.blood` | Blood | Your package | Chooses the filter by name, and gives it the layers that call Envoy |
| Your filter | Blood | Your package | Decides what to do with a request |
| `sdk/` | Blood | This repository | Keeps the filter between hooks, and turns `Stream` calls into calls to Envoy |

`hooks.blood` is mostly the same in every package, so copy it from an example. [layout.md](design/layout.md#call-flow) follows one call through every function.

## Testing

```sh
blood test     # unit tests, without Envoy
e2e/run.sh     # builds the modules and runs them in Envoy, needs Docker
```

The [design documents](design/README.md) explain how it works and why.
