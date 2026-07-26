# Final engineering audit

## Outcome and scope

The audited MiniRedis is suitable as a C++23 systems/database project for technical interview preparation. Its public interfaces, single-threaded architecture, 15-command scope, and existing history are preserved. This is a volatile Redis-compatible subset, not a production replacement for Redis or a distributed SQL database.

Reviewed every runtime source/header, the complete tests and benchmark harness, CMake/presets, Docker stages, GitHub Actions, README, and engineering documents against the local design brief. Source changes were driven by reproduced defects or measured costs. No multithreading, persistence, new commands, or ownership redesign was introduced.

## Confirmed defects and fixes

1. **Noncanonical RESP lengths:** `*01` and `$04` were accepted although the Redis 7.0.15 reference rejected them. The parser now rejects leading-zero lengths. Tests include every TCP split of the reproduced requests and signed/zero-length boundary cases.
2. **MGET output budget:** conservative per-element header allowances rejected replies that actually fit. MGET now calculates exact RESP array, bulk-string, and null sizes. A 64-byte reply succeeds at a 64-byte cap; the next byte is rejected without breaking subsequent PINGs.
3. **Measurement preservation/provenance:** the runner previously opened result files for replacement and labeled arbitrary `--binary` inputs with hardcoded Release flags. It now refuses a nonempty destination, records the binary SHA-256 separately from working-tree source, and avoids inferring flags. Keyspaces above the server's 100,000-key capacity are rejected before benchmarking.

The first two new unit regressions failed on the original implementation. The failing output and exact Redis comparisons are retained in [audit test evidence](test-results/audit).

## Measured changes

SET now updates an existing hash-table entry in place after removing its expiry record. This avoids node erase/reallocation while keeping the public owning-string interface. The expiration index still owns copied keys; no measured benefit justified changing its lifetime rules.

The stateless RESP parser validates a complete frame before allocating/copying arguments, then reserves and materializes the argument vector. This avoids repeated payload copies while waiting for a later bulk string. Repeated header validation is still possible; this is not a stateful or zero-copy parser.

### Isolated core probes

Four probes, 14 repetitions per variant, with reversed variant order in the second batch. SET/GET use 64-byte keys and values. `parse_complete` parses one SET frame. One `parse_fragmented` operation parses 64 incomplete prefixes followed by a complete MSET frame containing nine 1-KiB values. The allocation metric counts scalar `operator new` calls inside the measured loop, not RSS or all possible allocation mechanisms.

| Probe | Before ns/op (min–max) | After ns/op (min–max) | Allocations before → after |
|---|---:|---:|---:|
| set_overwrite | 53.78 (52.30–56.83) | 23.53 (21.56–26.57) | 3 → 2 |
| parse_complete | 60.18 (57.83–62.19) | 55.88 (55.11–56.32) | 5 → 3 |
| parse_fragmented | 23,225.10 (22,755.62–23,615.00) | 10,043.21 (9,712.54–10,153.54) | 911 → 10 |
| get | 15.09 (15.03–16.27) | 17.11 (14.84–19.15) | 1 → 1 |

These observations support the targeted SET/parser changes, not a universal server speedup. GET is unchanged and its timing ranges overlap; its higher probe median is retained rather than hidden. Probe sources, all raw repetitions, executable digests, and summary are in [the audit dataset](../benchmarks/results/audit).

### Matched network comparisons

**480 measured repetitions:** four client/value/pipeline configurations × three workloads × two servers × five repetitions × two code variants × two passes. Each repetition requests 100,000 operations after a 2,000-operation warmup. Every pass uses the same verified 1,000-key preload and separate GET-miss namespace. Redis persistence is disabled. Engines alternate by configuration; code variants run in before/after then after/before order.

An initial unpipelined SET decline prompted the reversed-order pass. The table aggregates ten repetitions for each variant/engine/workload/configuration. Values are median request rates with the observed min–max range, not confidence intervals.

| Workload | Clients / bytes / pipeline | Before req/s (min–max) | After req/s (min–max) | Change | After / Redis |
|---|---|---:|---:|---:|---:|
| GET_HIT | 1 / 64 / 1 | 38,794 (31,939–40,502) | 38,737 (36,523–41,068) | -0.1% | 0.98x |
| GET_HIT | 50 / 64 / 1 | 330,037 (276,243–336,700) | 331,676 (325,733–335,570) | +0.5% | 1.03x |
| GET_HIT | 50 / 64 / 16 | 3,175,403 (1,851,852–3,333,334) | 3,333,334 (3,125,000–3,448,276) | +5.0% | 1.00x |
| GET_HIT | 100 / 1024 / 64 | 2,381,440 (2,083,625–2,439,390) | 2,381,298 (1,960,784–2,703,108) | -0.0% | 0.93x |
| GET_MISS | 1 / 64 / 1 | 37,545 (29,061–41,649) | 38,782 (34,435–41,017) | +3.3% | 0.96x |
| GET_MISS | 50 / 64 / 1 | 324,157 (194,932–337,838) | 332,780 (322,581–336,700) | +2.7% | 1.01x |
| GET_MISS | 50 / 64 / 16 | 3,923,077 (3,333,334–4,166,667) | 4,083,333 (4,000,000–4,166,667) | +4.1% | 1.15x |
| GET_MISS | 100 / 1024 / 64 | 3,847,384 (3,704,889–4,546,909) | 3,924,332 (3,572,571–4,168,000) | +2.0% | 1.10x |
| SET | 1 / 64 / 1 | 38,442 (35,549–40,453) | 38,892 (34,916–42,034) | +1.2% | 0.97x |
| SET | 50 / 64 / 1 | 334,448 (326,797–340,136) | 330,037 (232,558–334,448) | -1.3% | 1.02x |
| SET | 50 / 64 / 16 | 2,500,000 (2,173,913–2,564,102) | 3,448,276 (3,333,334–3,571,428) | +37.9% | 1.21x |
| SET | 100 / 1024 / 64 | 2,174,054 (1,786,125–2,272,841) | 2,381,214 (2,128,021–2,500,575) | +9.5% | 1.15x |

The strongest network improvement is SET at 50 clients, 64-byte values and pipeline depth 16: **2.50M → 3.45M req/s (+37.9%)**, with separated measured ranges. SET at 100 clients/1 KiB/pipeline 64 improves 9.5% by median but has overlapping ranges. Unpipelined SET at 50 clients declines 1.3%; small changes and overlapping ranges should not be treated as established causal improvements. The optimized medians span **0.93x–1.21x Redis on these 12 selected cases**. This does not supersede or extend the original 144-case full-matrix claim.

Measurements use GCC 13.3.0 Release (`-O3 -DNDEBUG -std=c++23`) and Redis 7.0.15 in Linux ARM64 Docker on a 16-GiB Mac16,12 host. Exact environment metadata and build provenance are retained. The host is shared and CPUs are not pinned. Pipeline timing is correlated and coarse at high request rates; CPU clock ticks and RSS sampling have limited resolution. No project builds or tests ran concurrently with these network measurements.

Raw stdout/stderr, CPU/RSS observations, p50/p95/p99 latency, server logs, per-pass summaries and combined [comparison.csv](../benchmarks/results/audit/comparison.csv) are retained. All 16 MiniRedis server runs completed with zero protocol-error and output-limit disconnect counters. Historical full-matrix files in `benchmarks/results/final/` are unchanged and predate these source optimizations.

## Verification

| Check | Observed result |
|---|---|
| Baseline Debug / Release / ASan+UBSan | All original seven CTest groups passed before fixes |
| Final Debug / Release / ASan+UBSan | All nine CTest groups passed in each configuration |
| Unit tests | 20 cases passed |
| Redis differential tests | 44 exact command-response comparisons passed |
| Fragmentation and output boundaries | Original coverage plus strict-length and exact-MGET regressions passed |
| Lifecycle | 32,768 ordered replies with a competing PING client; 200-client descriptor cleanup; admission-limit recovery; slow-reader shutdown passed |
| Sanitizers | Leak detection enabled; UBSan halts on error; no reported violations in executed scenarios |
| Runtime Docker build | Clean builder-stage Release build and all nine CTest groups passed |
| Tests-disabled configuration | Separate Release configure/build with `BUILD_TESTING=OFF` passed |
| Packaged runtime | Loopback port publishing, binary SET/GET, expiration, PING and UID 65534 verified; temporary container removed |
| Compiler warnings | No compiler warnings found in the retained audit build logs |
| Hosted CI | Existing workflow reviewed; new commits remain local, so hosted CI has not run on them |

The newly added lifecycle test initially exceeded a 15-second future timeout under ASan; the same workload and assertions passed after allocating 45 seconds (60-second CTest cap). The failed calibration run and successful rerun remain in the evidence. This was test timing overhead, not a hidden functional assertion failure.

## Event-loop and resource review

No event-loop implementation change was justified by the exercised scenarios. Nonblocking reads/writes, EOF/reset behavior, connection IDs, bounded buffers, and runnable-queue scheduling retain their existing design. The documentation now states the actual budget: 64 KiB per handler invocation, with up to two write passes per client in a loop iteration.

DBSIZE synchronously removes all due entries and FLUSHDB clears the whole map. Both can delay peers; fairness is not preemption inside a command. There is still no global byte quota, eviction, authentication/TLS, persistence, replication, RESP3, idle-client timeout, or native macOS networking. Global OOM remains fail-stop. The Docker/apt inputs are version-based rather than fully hermetic; hosted x86-64 CI still needs to run after an approved push.

## Interview preparation

Use the [walkthrough](interview_walkthrough.md) to explain socket ownership, byte-stream framing, checked integer arithmetic, TTL indexing, pipelining versus parallelism, backpressure, and performance measurement. The audit offers concrete bug reproductions and before/after evidence suitable for a SingleStore systems-engineering discussion. It does not establish experience implementing SQL execution, columnar storage, durability, or distributed transactions.

Suggested GitHub description (prepared only):

> Standalone C++23 Redis-compatible string database with RESP2, Linux epoll, TTL expiration, pipelining, differential tests, and reproducible benchmarks.

Suggested topics (prepared only): `cpp23`, `redis`, `key-value-store`, `in-memory-database`, `epoll`, `resp`, `systems-programming`, `network-programming`.

No GitHub metadata changes, pushes, releases, or history rewrites were performed. New commits use the user's requested July 25, 2026 metadata date; benchmark/test evidence is independent of commit dates.


## Changed files and local commits

- Runtime: `src/command_dispatcher.cpp`, `src/database.cpp`, `src/resp_parser.cpp`. No public headers or event-loop implementation changed.
- Test/build coverage: `CMakeLists.txt`; `tests/command_test.cpp`, `tests/expiration_test.cpp`, `tests/resp_parser_test.cpp`; `tests/integration/edge_cases.py`, `pipeline.py`, new `lifecycle.py` and `benchmark_contract.py`.
- Measurement tooling/evidence: `benchmarks/run_benchmark.py`, new `core_probe.cpp` and `run_core_probe.py`, and `benchmarks/results/audit/`. Existing benchmark datasets remain unchanged.
- Documentation: `README.md`, `STATUS.md`, and architecture, protocol, low-level design, design decisions, limitations, performance, validation, interview walkthrough, this report, and retained audit test logs under `docs/`.
- History checks: `scripts/history_schedule.json` and `scripts/verify_history.py` include the authorized July 25 additions. The private briefs remain ignored.

Local audit commits, all dated July 25, 2026:

1. `8b80b59` — `fix: enforce RESP lengths and exact MGET output budgets`.
2. `0e3ee2f` — `perf: reduce overwrite and fragmented-request allocations`.
3. `docs: finalize engineering audit and interview guide` — documentation consolidation and final delivery record (this commit).

GitHub description/topics above are proposals only. Approval is required before publishing these commits or updating remote metadata.
