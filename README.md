# envoy-dynamic-modules-blood

SDK for writing [Envoy dynamic modules](https://www.envoyproxy.io/docs/envoy/latest/intro/arch_overview/advanced/dynamic_modules) in [Blood](https://github.com/anomalyco/blood).

## Writing a filter

```rust
pub struct Hello { value: str }

pub layer Hello.Filter(f: Hello): envoysdk.HttpFilter needs { envoysdk.HeaderOps } {
    fn on_request_headers(mut stream: envoysdk.Stream, end: bool) -> envoysdk.HeadersStatus {
        if stream.set_request_header("x-blood", f.value) { .Continue } else { .StopIteration }
    }
}
```

See [examples/hello](examples/hello) for the whole package. `hello.blood` is the filter and its tests, and `hooks.blood` connects it to the SDK.

## Testing

```sh
blood test     # unit tests, without Envoy
e2e/run.sh     # builds the modules and runs them in Envoy, needs Docker
```

The [design documents](design/README.md) explain how it works and why.
