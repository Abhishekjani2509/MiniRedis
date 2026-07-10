# MiniRedis

[![Linux CI](https://github.com/Abhishekjani2509/MiniRedis/actions/workflows/ci.yml/badge.svg)](https://github.com/Abhishekjani2509/MiniRedis/actions/workflows/ci.yml)

A standalone **C++23 in-memory string database** with a tested Redis-compatible RESP2 subset. It owns its storage and implements Linux nonblocking TCP/epoll, incremental parsing, expiration and ordered pipelines.

Redis is used for compatibility testing and comparative benchmarks only. The MiniRedis runtime does not depend on a Redis server or Redis library.

## Quick start with Docker

From the repository root:

```sh
docker build --target dev -t miniredis-dev .
docker run --rm -v "$PWD:/workspace" miniredis-dev sh -c \
  'cmake --preset release && cmake --build --preset release && ctest --preset release'
```

Build the small runtime image and publish its port on host loopback:

```sh
docker build -t miniredis .
docker run --rm --name miniredis -p 127.0.0.1:6380:6380 miniredis \
  --bind 0.0.0.0 --allow-external-bind --port 6380
```

The explicit external bind is needed inside the container for host-port publishing. The host mapping remains on loopback. There is **no authentication or TLS**; do not expose v1 to an untrusted network.

With `redis-cli` installed on the host:

```sh
redis-cli -2 -p 6380 PING
redis-cli -2 -p 6380 SET greeting hello
redis-cli -2 -p 6380 GET greeting
redis-cli -2 -p 6380 EXPIRE greeting 30
redis-cli -2 -p 6380 TTL greeting
```

Or use the reference client image on the same container network namespace:

```sh
docker run --rm --network container:miniredis redis:7-alpine redis-cli -2 -p 6380 PING
```

The expected PING response is `PONG`. Stop with Ctrl-C or `docker stop miniredis`. **All data is lost when the server stops.**

## Build on Linux

Ubuntu 24.04 dependencies:

```sh
sudo apt-get update
sudo apt-get install g++ cmake ninja-build libgtest-dev python3 redis-server redis-tools
cmake --preset debug
cmake --build --preset debug
ctest --preset debug
./build/debug/miniredis-server --port 6380
```

Requires CMake 3.25+, a C++23 compiler/standard library with `std::expected` (tested GCC 13.3), Ninja and GoogleTest 1.14.0. `miniredis_core` is separate from the executable. macOS development uses Docker; native macOS networking is not implemented.

## Supported commands

`PING`, `ECHO`, basic `SET`, `GET`, `DEL`, `EXISTS`, `INCR`, `DECR`, `MGET`, `MSET`, `EXPIRE`, `TTL`, `PERSIST`, `DBSIZE`, `FLUSHDB`.

Keys and values are binary-safe. Plain SET/MSET clear TTL; integer operations preserve it. One logical database is available. HELLO 2, SELECT 0 and CLIENT SETINFO have limited compatibility handling; COMMAND introspection and RESP3 are unsupported. See [the exact protocol contract](docs/protocol.md).

## Design

- One event-loop thread, level-triggered epoll, move-only socket ownership.
- Incremental RESP2 framing with bounded lengths and owning arguments.
- Per-client input/output buffers with partial-transfer offsets.
- Runnable queue for pipelines that exceed a per-turn command budget.
- Hash table with transparent string lookup and a removable ordered expiry index.
- Lazy expiration plus bounded background cleanup using a monotonic clock.
- Configurable connection/buffer limits, localhost default and bounded shutdown drain.

Defaults are 10,000 clients, 1 MiB input and 4 MiB output per client, and a fixed 100,000-key database cap. These are logical limits, not an exact RSS bound. Run `miniredis-server --help` for options and read [limitations](docs/limitations.md) before changing resource limits.

## Tests

```sh
cmake --preset release && cmake --build --preset release && ctest --preset release
cmake --preset sanitize && cmake --build --preset sanitize
ASAN_OPTIONS=detect_leaks=1 UBSAN_OPTIONS=halt_on_error=1 ctest --preset sanitize
```

CTest covers storage/TTL/RESP unit tests, exact Redis differential replies, 100 simultaneous clients, fragmented binary frames, large transfers, pipelines beyond scheduling budgets, half-close/reset, slow readers, malformed requests and redis-cli negotiation. The CI workflow runs Debug, Release and ASan/UBSan in Linux containers. The Redis reference used in the recorded local runs is 7.0.15.

## Benchmarks

Build Release, then run inside the development container or a Linux environment with Redis tools:

```sh
sh benchmarks/run_benchmark.sh --matrix full --requests 100000 --output benchmarks/results/reproduction
python3 benchmarks/compare_results.py benchmarks/results/reproduction
```

The full matrix compares SET, preloaded GET hits and GET misses at 1/10/50/100 clients, 0/16/64/1024-byte values and pipeline depths 1/16/64, with five measured repetitions after warmup. Both servers use the same environment; Redis persistence is disabled. Raw replies and benchmark tool output, environment details, CPU/RSS observations and latency percentiles are retained in [results](benchmarks/results).

Read [performance and caveats](docs/performance.md) for measured results. A separate allocation probe shows 10,000 long-key GETs dropping from 20,000 counted allocations to 10,000 after transparent lookup; that does not by itself establish a throughput improvement.

## Documentation

- [Architecture and request flow](docs/architecture.md)
- [Low-level design and resource budgets](docs/low_level_design.md)
- [Design decisions and specification deviations](docs/design_decisions.md)
- [Protocol and client compatibility](docs/protocol.md)
- [Measured performance](docs/performance.md)
- [Limitations](docs/limitations.md)
- [Troubleshooting](docs/troubleshooting.md)
- [Interview walkthrough and 20 technical questions](docs/interview_walkthrough.md)
- [Validation report](docs/validation.md)
- [Project status](STATUS.md)

MIT licensed. This project is independent of Redis.
