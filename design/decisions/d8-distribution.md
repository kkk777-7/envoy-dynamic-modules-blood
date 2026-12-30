# D8. How users get the SDK

**Decided (2026-12-31)**: users start from a template project and build it with Docker. The build fetches the shim from the SDK repository, so users never copy it.

The template does not exist yet. It comes after the SDK implements [D4](d4-filter-state.md), [D5](d5-config-sharing.md) and [D6](d6-envoy-buffers.md), because they change how a filter is written.

## Why

A project outside this repository can already use `sdk/` as a Git dependency, and `blood check`, `blood test` and `blood build` work. But that only produces a static library. To get a `.so`, users also need:

- The files in `shim/`, which are not part of the `envoysdk` package
- `abi.h` from the matching Envoy version
- `clang`, `lld` and a long link command

The template hides these steps in its Dockerfile, so that trying a filter only needs Docker.

## Shape

```text
template/
├── package.blood     # depends on a tag of the SDK
├── filter.blood      # the filter and its tests, the main file to edit
├── hooks.blood       # connects the filter to the SDK
├── Dockerfile
├── envoy.yaml
└── README.md
```

The Dockerfile has two stages:

1. **Build**: fetches the SDK repository and `abi.h`, builds the user's package as a static library, and links it with the shim into a `.so`.
2. **Run**: copies only the `.so` and `envoy.yaml` into the Envoy image.

The shim is fetched as source, not as a compiled file. It includes `blood_hooks.h`, which is generated from the user's `hooks.blood`, so it has to be compiled for each project.

The template stays in this repository while the SDK is still changing, so that both can be updated and tested together. It also serves as the example for people who only want to try the SDK.

## Constraints

- The SDK needs version tags.
- The SDK version is written in both `package.blood` and the Dockerfile, and the two must match. The build should check this.
- `hooks.blood` belongs to the user's project ([D2](d2-hook-dispatch.md)), so users have to update it by hand when its shape changes.

## Tested

A project outside this repository, with only the `hello` filter, a Dockerfile and `envoy.yaml`, was built with one `docker build` on Linux arm64. It fetched the SDK and the shim from GitHub by branch and commit, as there are no tags yet. The filter worked in Envoy v1.40.2, and the final image did not contain the shim's source.

## When to revisit

- Once the SDK is stable, consider a separate repository that GitHub can offer as a template.
- If the build is too slow or the Dockerfile too long for users, publish an image with the build tools, the shim and `abi.h`. It would have to be updated for each release.
