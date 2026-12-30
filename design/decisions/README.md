# Decisions

| # | Decision | Summary |
|---|---|---|
| D1 | [How users write a filter](d1-filter-api.md) | `HttpFilter` is `service`, and users implement it with `layer` |
| D2 | [How hooks reach the user's functions](d2-hook-dispatch.md) | A thin `hooks.blood` in the user's package, with the logic in the SDK and `enum` of filters |
