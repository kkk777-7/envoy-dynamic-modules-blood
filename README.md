# envoy-dynamic-modules-blood

SDK for writing [Envoy dynamic modules](https://www.envoyproxy.io/docs/envoy/latest/intro/arch_overview/advanced/dynamic_modules) in [Blood](https://github.com/anomalyco/blood).

## Writing a filter

```rust
pub struct Hello { value: str }

pub layer Hello.HttpFilter(f: Hello): envoysdk.HttpFilter needs { envoysdk.HeaderOps } {
    fn on_request_headers(mut stream: envoysdk.Stream, end: bool) -> envoysdk.HeadersStatus {
        if stream.set_request_header("x-blood", f.value) { .Continue } else { .StopIteration }
    }
}
```

The [examples](examples) are whole packages. In each, `hooks.blood` connects the filter to the SDK.

- [hello](examples/hello): sets a request header to a value from the config
- [api-key](examples/api-key): answers 401 unless the request has the configured API key, and writes to Envoy's log

## Testing

```sh
blood test     # unit tests, without Envoy
e2e/run.sh     # builds the modules and runs them in Envoy, needs Docker
```

The [design documents](design/README.md) explain how it works and why.
