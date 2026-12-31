# Build from the repository root: docker build -f e2e/Dockerfile .
FROM debian:bookworm-slim AS build
RUN apt-get update && apt-get install -y --no-install-recommends \
    ca-certificates curl clang-16 lld-16 llvm-16 libc6-dev && rm -rf /var/lib/apt/lists/*
ENV PATH=/root/.blood/bin:/usr/lib/llvm-16/bin:$PATH BLOOD_LLVM_BIN=/usr/lib/llvm-16/bin
RUN curl -fsSL https://raw.githubusercontent.com/anomalyco/blood/v0.0.26/tools/install/install.sh -o /tmp/install.sh \
    && sh /tmp/install.sh --version 0.0.26
# The shim is compiled against the header of the Envoy version it runs in.
RUN mkdir /abi && curl -fsSL -o /abi/abi.h \
    https://raw.githubusercontent.com/envoyproxy/envoy/v1.40.2/source/extensions/dynamic_modules/abi/abi.h \
    && echo "5c004204a634b5a07c3f2af63d3b4117a5bb8ce5a53bca4a98fb41cf86a1f0a7  /abi/abi.h" | sha256sum -c
WORKDIR /src
COPY . .
# `--emit cdylib` rejects Envoy's callbacks, which exist only in the Envoy binary. Build an archive
# and link it here, where they may stay undefined.
# This is one RUN because blood cannot reuse a cache from an earlier image layer.
RUN blood check && blood lint && blood test && mkdir /modules && for package in hello apikey e2efilters; do \
        mkdir -p "build/$package" \
        && blood build "$package" --release --emit staticlib \
            --emit-header "build/$package/blood_hooks.h" -o "build/$package/filter.a" \
        && clang -shared -fPIC -O2 -Wall -Werror -fuse-ld=lld -I/abi -I"build/$package" \
            -o "/modules/lib$package.so" shim/http_filter.c \
            -Wl,--whole-archive "build/$package/filter.a" -Wl,--no-whole-archive \
            -Wl,--version-script=shim/exports.map -lpthread -lm -ldl || exit 1; \
    done

FROM envoyproxy/envoy:v1.40.2
ENV ENVOY_DYNAMIC_MODULES_SEARCH_PATH=/modules
COPY --from=build /modules /modules
COPY e2e/envoy.yaml /etc/envoy/envoy.yaml
