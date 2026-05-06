FROM ubuntu:24.04 AS dev
RUN apt-get update && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends g++ cmake ninja-build libgtest-dev python3 redis-server redis-tools procps time ca-certificates && rm -rf /var/lib/apt/lists/*
WORKDIR /workspace
FROM dev AS builder
COPY . .
RUN cmake --preset release && cmake --build --preset release && ctest --preset release
FROM ubuntu:24.04 AS runtime
RUN apt-get update && apt-get install -y --no-install-recommends libstdc++6 && rm -rf /var/lib/apt/lists/*
COPY --from=builder /workspace/build/release/miniredis-server /usr/local/bin/miniredis-server
USER 65534:65534
EXPOSE 6380
ENTRYPOINT ["miniredis-server"]
