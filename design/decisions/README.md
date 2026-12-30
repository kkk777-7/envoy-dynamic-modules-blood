# Decisions

| # | Decision | Summary |
|---|---|---|
| D1 | [How users write a filter](d1-filter-api.md) | `HttpFilter` is `service`, and users implement it with `layer` |
| D2 | [How hooks reach the user's functions](d2-hook-dispatch.md) | A thin `hooks.blood` in the user's package, with the logic in the SDK and `enum` of filters |
| D3 | [What happens on a trap](d3-trap-handling.md) | A C shim checks for a trap after every call, and always fails closed |
| D4 | [Filter state and reentrancy](d4-filter-state.md) | State lives in the filter's fields, and SDK stores the filter in `std.hot`. `send_response` calls Envoy directly |
| D5 | [Sharing the config](d5-config-sharing.md) | The config is parsed once, and each filter copies the fields it needs when it is created |
| D6 | [How to expose Envoy's buffers](d6-envoy-buffers.md) | `Stream` is `struct` that lends header values without copying, and the compiler rejects stale ones |
| D7 | [Where the ABI definitions come from](d7-abi-definitions.md) | Written by hand, only for what SDK uses. The e2e test must call every callback |
| D8 | [How users get the SDK](d8-distribution.md) | From a template project whose Docker build fetches the shim |
