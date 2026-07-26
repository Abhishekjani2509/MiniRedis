# MiniRedis

[![Linux CI](https://github.com/Abhishekjani2509/MiniRedis/actions/workflows/ci.yml/badge.svg)](https://github.com/Abhishekjani2509/MiniRedis/actions/workflows/ci.yml)

**A standalone C++23 in-memory key-value server with a tested Redis-compatible RESP2 subset.** MiniRedis implements its own storage, TCP networking, protocol parser, command execution, expiration, and pipelining. It runs on Linux and accepts clients such as `redis-cli` on port **6380**.

As a C++23 systems-engineering project, it demonstrates RAII ownership, checked integer arithmetic, nonblocking I/O, protocol validation, deterministic expiration tests, and measurement-driven optimization.

The project explores how a database server works from the socket to the storage engine: handling arbitrary TCP fragments, keeping responses ordered across partial writes, scheduling concurrent clients fairly, and expiring keys without an unbounded background scan. Redis is used only as a behavior reference in tests and as a benchmark comparison. The runtime neither embeds Redis nor forwards requests to it.

The implemented v1 scope covers 15 string/key commands, one logical database, bounded client buffers, automated compatibility and network tests, sanitizer checks, and reproducible performance measurements. Storage is volatile: **all data is lost when the process stops**. There is no authentication or TLS, so use it locally or within a trusted, controlled network.

## Contents

- [Quick start](#quick-start)
- [Build on Linux](#build-on-linux)
- [Command reference](#command-reference)
- [Architecture and request flow](#architecture-and-request-flow)
- [Storage and expiration](#storage-and-expiration)
- [Networking, fairness, and failure handling](#networking-fairness-and-failure-handling)
- [Configuration](#configuration)
- [Testing and verification](#testing-and-verification)
- [Performance and reproduction](#performance-and-reproduction)
- [Repository layout](#repository-layout)
- [Scope and limitations](#scope-and-limitations)
- [Further reading](#further-reading)

## Quick start

Clone the repository and build the Docker development image. Docker provides the Linux environment required by `epoll`, including when developing on macOS.

```sh
git clone https://github.com/Abhishekjani2509/MiniRedis.git
cd MiniRedis

docker build --target dev -t miniredis-dev .
docker run --rm -v "$PWD:/workspace" miniredis-dev sh -c \
  'cmake --preset release && cmake --build --preset release && ctest --preset release'
```

Build and start the runtime image:

```sh
docker build -t miniredis .
docker run --rm --name miniredis -p 127.0.0.1:6380:6380 miniredis \
  --bind 0.0.0.0 --allow-external-bind --port 6380
```

The runtime image runs as UID/GID `65534:65534`. The external bind flag allows the server to receive traffic through the container's network interface; the published **host port remains bound to loopback**. Keep that host mapping unless you deliberately configure a trusted deployment network.

In another terminal, use an installed `redis-cli`:

```sh
redis-cli -2 -p 6380 PING                    # PONG
redis-cli -2 -p 6380 SET greeting hello      # OK
redis-cli -2 -p 6380 GET greeting            # "hello"
redis-cli -2 -p 6380 INCR visits             # 1 on a fresh database
redis-cli -2 -p 6380 MSET first Ada last Lovelace
redis-cli -2 -p 6380 MGET first last missing
redis-cli -2 -p 6380 EXPIRE greeting 30      # 1 while the key exists
redis-cli -2 -p 6380 TTL greeting           # remaining seconds
redis-cli -2 -p 6380 PERSIST greeting       # 1 if the expiry is removed
```

If the host has no Redis client, run one in the server's container network namespace:

```sh
docker run --rm --network container:miniredis redis:7-alpine \
  redis-cli -2 -p 6380 PING
```

Stop the foreground server with Ctrl-C, or run `docker stop miniredis` from another terminal. SIGINT and SIGTERM initiate bounded shutdown; they do not save the keyspace.

## Build on Linux

The tested toolchain is Ubuntu 24.04, GCC 13.3, CMake, Ninja, and GoogleTest 1.14.0. CMake 3.25 or newer and a C++23 standard library with `std::expected` are required. The build requires GoogleTest 1.14.0 exactly when tests are enabled.

```sh
sudo apt-get update
sudo apt-get install g++ cmake ninja-build libgtest-dev python3 redis-server redis-tools

cmake --preset debug
cmake --build --preset debug
ctest --preset debug
./build/debug/miniredis-server --port 6380
```

The Redis packages provide the reference server and client tools for verification. They are not runtime storage dependencies. CMake produces a reusable `miniredis_core` library, the `miniredis-server` executable, test programs, and an allocation probe. Compiler warnings include `-Wall -Wextra -Wpedantic`.

| Preset | Purpose | Output directory |
|---|---|---|
| `debug` | Development and correctness checks | `build/debug/` |
| `release` | Optimized execution and benchmarks | `build/release/` |
| `sanitize` | Debug build with AddressSanitizer and UndefinedBehaviorSanitizer | `build/sanitize/` |

Native macOS and Windows networking backends are not implemented. Use the Docker development target for the documented build and test workflow on macOS.

## Command reference

Command names are ASCII case-insensitive. Keys and values are case-sensitive, binary-safe byte strings, including empty strings, embedded NUL bytes, and CRLF. Requests use RESP2 arrays of bulk strings; replies use simple strings, errors, integers, bulk strings, null bulk values, or arrays.

| Command | Supported syntax | Behavior |
|---|---|---|
| `PING` | `PING [message]` | Returns `PONG`, or echoes the message as a bulk string. |
| `ECHO` | `ECHO message` | Returns the supplied bytes. |
| `SET` | `SET key value` | Inserts or overwrites a value and removes its existing TTL. |
| `GET` | `GET key` | Returns the value, or null bulk if absent or expired. |
| `DEL` | `DEL key [key ...]` | Deletes keys and returns the number removed; duplicates count once. |
| `EXISTS` | `EXISTS key [key ...]` | Counts existing keys; repeated existing keys count repeatedly. |
| `INCR` | `INCR key` | Adds one to a signed 64-bit integer; a missing key starts at zero. |
| `DECR` | `DECR key` | Subtracts one with the same integer validation and overflow checks. |
| `MGET` | `MGET key [key ...]` | Returns an ordered array of values and nulls. |
| `MSET` | `MSET key value [key value ...]` | Validates pairs and key capacity before updating values; clears their TTLs. |
| `EXPIRE` | `EXPIRE key seconds` | Sets expiration; returns 0 for an absent key and 1 on success. Nonpositive seconds delete immediately. |
| `TTL` | `TTL key` | Returns remaining seconds, -1 without expiry, or -2 for an absent/expired key. |
| `PERSIST` | `PERSIST key` | Removes expiration; returns 1 if removed, otherwise 0. |
| `DBSIZE` | `DBSIZE` | Removes due expired entries and returns the exact live-key count. |
| `FLUSHDB` | `FLUSHDB` | Synchronously clears the database and returns `OK`. |

Integer operations preserve an existing TTL. Invalid integer text or signed 64-bit overflow returns an error without changing the value. Missing and empty values remain distinct: `$-1\r\n` is null, while `$0\r\n\r\n` is an empty bulk string.

Basic `SET` is supported; options such as `EX`, `PX`, `NX`, `XX`, `GET`, and `KEEPTTL` are rejected. Set an expiration with a separate `EXPIRE` command. Conditional EXPIRE options and `FLUSHDB ASYNC` are also unsupported.

For client negotiation, `HELLO`/`HELLO 2`, `SELECT 0`, and `CLIENT SETINFO LIB-NAME`/`LIB-VER` have limited compatibility handling. RESP3, other database indices, and `COMMAND` introspection are unavailable. Clients that require these features, `AUTH`, `INFO`, or `CONFIG` are not covered by this subset. See the [complete protocol contract](docs/protocol.md) for details.

## Architecture and request flow

```mermaid
flowchart TD
    Client[redis-cli or RESP2 client] -->|TCP bytes| Loop[Nonblocking listener and epoll loop]
    Loop --> Input[Per-client input buffer]
    Input --> Parser[RESP2 parser]
    Parser --> Dispatch[Command validation and dispatch]
    Dispatch --> Store[Owning string hash table]
    Store <--> Expiry[Ordered expiration index]
    Dispatch --> Encoder[RESP2 reply encoder]
    Encoder --> Output[Per-client output buffer]
    Output -->|Partial writes| Client
```

For `SET greeting hello`, the server follows this path:

1. The listener accepts a nonblocking socket and assigns a monotonically increasing connection ID. The event loop owns the connection and its buffers.
2. `epoll` reports readable bytes. The server appends them to the input buffer; one TCP read can contain part of a command, one command, or several commands.
3. The parser waits until a complete RESP2 array is available, checks lengths and framing, then returns owning argument strings and the exact number of consumed bytes. Arguments stay valid when the input buffer is compacted.
4. The dispatcher validates the command and its arguments. The database stores its own key/value strings and removes any old expiration for `greeting`.
5. The encoder produces `+OK\r\n` and appends it to the connection's output buffer. Replies preserve request order.
6. Nonblocking sends advance a write offset. If only part of the reply is sent, the remainder stays queued until the socket is writable again.

All command execution occurs on one event-loop thread, so clients do not concurrently mutate the keyspace. Pipelining reduces request/response round trips; it does not execute commands in parallel. Large individual commands can still delay other clients.

The [architecture](docs/architecture.md) and [low-level design](docs/low_level_design.md) explain ownership, module interfaces, and scheduling in more detail.

## Storage and expiration

The database uses an `unordered_map` with owned strings and transparent string lookup. Reads can search with `string_view` without allocating a temporary key, while returned values remain owned for lifetime safety. Hash lookup is expected O(1), with O(n) worst-case collision behavior.

Expiration uses a separate ordered `multimap` of monotonic deadlines. Each expiring entry retains an iterator to exactly one expiration record. Repeated `EXPIRE`, `SET`, `DEL`, and `PERSIST` operations replace or remove that record instead of accumulating stale expiry entries. Index updates cost O(log n), and the index copies keys as an explicit memory tradeoff.

Cleanup has two paths:

- **Lazy expiration:** access to an expired key removes it and treats it as absent.
- **Active expiration:** each event-loop turn removes at most 64 due entries from the ordered index.

A monotonic clock keeps TTL behavior independent of wall-clock adjustments. Tests inject a fake clock to check boundaries deterministically. TTL rounds to the nearest second to match the tested Redis behavior; the decision is recorded in [design decisions](docs/design_decisions.md).

`DBSIZE` deliberately performs all due cleanup to return an exact live count, and `FLUSHDB` clears the entire store synchronously. These are exceptions to bounded per-turn work. MSET cannot interleave with another client's command, but it does not promise transactional rollback after process-wide allocation failure.

## Networking, fairness, and failure handling

The server uses level-triggered Linux `epoll`. Readiness means an I/O operation can make progress; it does not imply a whole request or reply fits in one transfer. The loop handles short reads/writes, `EINTR`, `EAGAIN`, resets, and half-closes. Move-only RAII sockets close descriptors through ownership, while connection IDs prevent stale events from addressing a newly reused descriptor.

Each client gets up to 64 commands per runnable turn and 64 KiB per read/write handler invocation. A writable client can flush before and after execution, for up to 128 KiB in a loop iteration. A runnable queue reschedules buffered pipelines after their command budget, even when no more bytes are waiting in the kernel. Listener accepts are also bounded to 64 per turn. Write readiness is registered only when output is pending, avoiding an always-writable busy loop. Accepted sockets enable `TCP_NODELAY`.

| Situation | Server behavior |
|---|---|
| Incomplete request | Retains buffered bytes and waits for more input. |
| Unknown command or invalid arguments | Returns an error and keeps the connection usable. |
| Malformed RESP | Sends a protocol error when space permits, then closes the connection. |
| Slow reader or output-cap overflow | Closes the affected connection rather than allowing unbounded queued output. |
| Client half-close | Processes complete buffered requests and attempts to drain replies; an incomplete trailing request is discarded. |
| SIGINT or SIGTERM | Stops accepting, gives queued replies up to 100 ms to drain, and closes connections. |

Shutdown does not guarantee completion of unexecuted requests or delivery beyond the drain deadline. At info/debug log levels, startup reports the bind address and resource caps; shutdown reports aggregate connection, command, byte, expiration, and error counters. There is no per-command synchronous logging in the benchmark path.

## Configuration

```sh
./build/release/miniredis-server --help
./build/release/miniredis-server --bind 127.0.0.1 --port 6380 \
  --max-clients 1000 --max-input-bytes 1048576 --max-output-bytes 4194304
```

| Setting | Default | Supported range or meaning |
|---|---:|---|
| `--bind` | `127.0.0.1` | IPv4 address; a non-loopback address requires `--allow-external-bind`. |
| `--port` | `6380` | 1–65535 |
| `--max-clients` | `10000` | 1–100000 |
| `--max-input-bytes` | `1048576` | 64–67108864 bytes per client |
| `--max-output-bytes` | `4194304` | 64–67108864 bytes per client |
| `--log-level` | `info` | `info`, `debug`, `warn`, or `error` |
| Database capacity | 100000 keys | Fixed server limit; no eviction policy |
| Request argument count | 4096 | Maximum arguments in a RESP2 request |

The input limit includes the complete frame's protocol overhead. A pipeline can exceed that total over time as complete requests are consumed. Oversized aggregate replies and long pipelines can reach the output limit; clients should read replies while sending substantial workloads.

These are logical byte and cardinality limits, **not a global memory quota or exact RSS bound**. Stored value bytes, string capacity, parser arguments, reply copies, and index nodes add memory overhead. Allocation failure is fail-stop; the server does not guarantee continued availability under OOM.

## Testing and verification

The final audit Linux runs passed all nine CTest groups in Debug, Release, and ASan/UBSan configurations, using GCC 13.3.0, GoogleTest 1.14.0, and Redis 7.0.15 as the behavior reference.

| CTest group | What it verifies |
|---|---|
| `unit` | 20 GoogleTest cases covering storage, buffers/sockets, RESP, commands, and deterministic TTL behavior. |
| `differential` | 44 exact-response comparisons with Redis, including integer and expiration-conversion overflow. |
| `networking` | 100 simultaneous clients, fragmented binary frames, large transfers, partial connections, and half-close. |
| `pipeline` | 513 ordered replies, rescheduling beyond the 64-command budget, MGET/MSET, and output-limit handling. |
| `cli_compatibility` | `redis-cli` operation and supported/rejected HELLO, CLIENT, SELECT, and COMMAND behavior. |
| `safety` | Slow readers, malformed input, capped output, reset storms, and subsequent server responsiveness. |
| `edge_cases` | Invalid CLI options, every two-part split of exercised frames, seeded fragmentation, and trailing incomplete/error requests. |
| `lifecycle` | Competing pipeline/PING clients, descriptor cleanup, client-limit recovery, and bounded shutdown with a slow reader. |
| `benchmark_contract` | Existing measurement files remain intact and unsupported benchmark key counts are rejected. |

Run any preset in the Linux development container. For sanitizer checks:

```sh
docker run --rm -v "$PWD:/workspace" \
  -e ASAN_OPTIONS=detect_leaks=1 -e UBSAN_OPTIONS=halt_on_error=1 \
  miniredis-dev sh -c \
  'cmake --preset sanitize && cmake --build --preset sanitize && ctest --preset sanitize'
```

[GitHub Actions](https://github.com/Abhishekjani2509/MiniRedis/actions/workflows/ci.yml) runs the Debug, Release, and sanitizer presets in Linux containers on pushes and pull requests. Saved local transcripts are in [docs/test-results](docs/test-results), with coverage and qualifications in the [validation report](docs/validation.md). Passing these scenarios is evidence for the tested behavior, not proof that every possible defect is absent.

## Performance and reproduction

The original release benchmark matrix (before the final audit optimizations) contains **1,440 measured repetitions**: 48 combinations of client count, value size, and pipeline depth, multiplied by three workloads, two servers, and five repetitions. Each repetition requests 100,000 operations after a 2,000-operation warmup.

| Dimension | Values |
|---|---|
| Workloads | SET, GET with verified preloaded keys, GET misses |
| Concurrent clients | 1, 10, 50, 100 |
| Value sizes | 0, 16, 64, 1024 bytes |
| Pipeline depths | 1, 16, 64 |
| Servers | MiniRedis and Redis 7.0.15, run sequentially with alternating engine order |
| Redis persistence | AOF and RDB disabled for the volatile-storage comparison |

The recorded environment was Linux ARM64 in Docker on an Apple M4 host with 16 GiB RAM, 10 Docker VM CPUs, and approximately 7.7 GiB VM memory. MiniRedis used GCC 13.3.0 with Release `-O3 -DNDEBUG`. The shared host had no CPU pinning.

Original release throughput medians from five repetitions:

| Workload | Clients | Value bytes | Pipeline | MiniRedis req/s | Redis req/s | Ratio |
|---|---:|---:|---:|---:|---:|---:|
| SET | 1 | 64 | 1 | 35,778 | 36,350 | 0.98x |
| GET hit | 50 | 64 | 1 | 325,733 | 323,625 | 1.01x |
| SET | 50 | 64 | 16 | 2,631,579 | 2,380,952 | 1.11x |
| GET miss | 50 | 64 | 16 | 2,439,024 | 3,846,154 | 0.63x |
| GET hit | 100 | 1024 | 64 | 2,381,667 | 2,500,800 | 0.95x |

Across all 144 matched workload configurations, the median-throughput ratio ranges from **0.63x to 1.27x Redis**; 13 configurations fall below 0.90x. These measurements do not establish a universal Redis performance ratio or production capacity. Redis also provides many capabilities outside this implementation's scope.

The [performance report](docs/performance.md) includes latency percentiles, underperforming cases, method details, and limitations. [Raw final results](benchmarks/results/final) retain benchmark stdout/stderr, commands, environment metadata, server logs, CPU observations, sampled RSS, and comparison CSVs. Earlier interrupted diagnostics are documented separately and are not counted as successful final measurements.

The [final engineering audit](docs/engineering_audit.md) records additional correctness regressions, allocation/timing probes, and a fresh before/after comparison over four representative configurations. The original full matrix above is retained as historical evidence; it is not a rerun of all configurations on the optimized code.

Two earlier changes have specific supporting evidence: transparent lookup reduced counted allocations for 10,000 long-key GETs from 20,000 to 10,000, and `TCP_NODELAY` resolved the exercised single-client pipeline latency problem. The allocation result alone does not demonstrate a general throughput improvement.

To reproduce the full matrix in the development container:

```sh
docker run --rm -v "$PWD:/workspace" miniredis-dev sh -c \
  'cmake --preset release && cmake --build --preset release &&
   sh benchmarks/run_benchmark.sh --matrix full --requests 100000 --output benchmarks/results/reproduction &&
   python3 benchmarks/compare_results.py benchmarks/results/reproduction'
```

This runs the full workload rather than a quick smoke test. The harness refuses to overwrite a nonempty output directory. Use a fresh output directory for each comparison and retain its environment metadata. Pipeline latency samples are correlated; reported summaries contain medians of per-run percentiles, not pooled percentiles. RSS sampling can miss short peaks, and shared-host scheduling introduces variability.

## Repository layout

```text
MiniRedis/
├── include/miniredis/       Core interfaces, buffers, replies, clock, and ownership types
├── src/                    Database, protocol, dispatcher, sockets, configuration, event loop
├── tests/                  GoogleTest unit tests and command driver
│   └── integration/        Python differential, networking, pipeline, and safety suites
├── benchmarks/             Matched benchmark runner, comparison tool, allocation probe
│   └── results/            Raw measurements, summaries, logs, and environment records
├── docs/                   Architecture, protocol, performance, limitations, validation
├── scripts/                Commit-history metadata verification
├── .github/workflows/      Linux Debug, Release, and sanitizer CI
├── CMakeLists.txt          Core library, executable, and test targets
├── CMakePresets.json       Debug, Release, and sanitizer presets
├── Dockerfile              Development, builder, and non-root runtime stages
├── STATUS.md               Delivered milestones and executed checks
└── LICENSE                 MIT license
```

Start with `src/main.cpp` for startup, `src/event_loop.cpp` for the request lifecycle, `src/resp_parser.cpp` for framing, `src/command_dispatcher.cpp` for command semantics, and `src/database.cpp` for storage and expiration.

## Scope and limitations

MiniRedis v1 is an implemented and tested systems project with an explicit compatibility boundary. It does not include persistence or restart recovery, replication, clustering, transactions, pub/sub, scripting, Redis collection types, RESP3, authentication, or TLS.

One execution thread simplifies ownership and command ordering but limits CPU parallelism. Large commands, hash-table rehashes, exact DBSIZE, and FLUSHDB can increase latency for other clients. The buffer-based parser can repeat work when a frame arrives in many fragments. There is no eviction policy, global database byte quota, or native macOS/Windows networking backend.

Possible extensions include persistence, stronger memory accounting, a stateful streaming parser, and additional commands. These are future work, not delivered capabilities. Read [limitations](docs/limitations.md) before selecting workloads or exposing the service beyond localhost.

## Further reading

| Document | Purpose |
|---|---|
| [Architecture](docs/architecture.md) | Request lifecycle, expiration, and shutdown boundaries |
| [Low-level design](docs/low_level_design.md) | Module responsibilities, ownership, complexity, and budgets |
| [Design decisions](docs/design_decisions.md) | Implemented tradeoffs and specification deviations |
| [Protocol](docs/protocol.md) | Exact command forms, response semantics, and negotiation support |
| [Performance](docs/performance.md) | Recorded measurements, reproduction, and caveats |
| [Validation](docs/validation.md) | Executed checks and supporting evidence |
| [Limitations](docs/limitations.md) | Unsupported features and operational boundaries |
| [Troubleshooting](docs/troubleshooting.md) | Build, connectivity, protocol, and resource issues |
| [Interview walkthrough](docs/interview_walkthrough.md) | Short and detailed explanations with 20 technical questions |
| [Project status](STATUS.md) | Milestone completion and verification record |

Licensed under the [MIT License](LICENSE). MiniRedis is an independent project.
