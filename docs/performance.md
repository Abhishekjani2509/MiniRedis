# Measured performance

## Environment and method

The original release matrix, before the final-audit optimizations, contains **1,440 measured repetitions**: 48 combinations of client count (1/10/50/100), value size (0/16/64/1024 bytes) and pipeline depth (1/16/64), multiplied by three workloads, two servers and five repetitions. Each repetition requests 100,000 operations after a 2,000-operation warmup. Pipelining may round the number of completed operations up to a full batch.

Workloads are SET, GET against a fully verified 1,000-key preload, and GET misses in a separate key namespace. Redis AOF and RDB persistence are disabled. Servers run sequentially in the same Linux ARM64 Docker environment, alternating engine order by configuration. Both receive the same client count, payload and pipeline settings.

Hardware: Apple M4 host with 16 GiB RAM. Docker Desktop provides 10 virtual CPUs and 8,218,034,176 bytes of VM memory. The container has no extra CPU quota, memory quota or pinned CPU set. Compiler: GCC 13.3.0, C++23 Release `-O3 -DNDEBUG`. Reference server and client: Redis 7.0.15.

Raw tool stdout/stderr, exact commands, server logs, per-run CPU deltas and sampled RSS are retained in `benchmarks/results/final/`. `environment.json` records the source digest, compiler, operating system and run settings; `host.json` records host/VM resources. `summary.csv` reports median/min/max throughput and the median of each per-run latency percentile. These are medians of percentiles, not percentiles pooled across runs.

## Representative results

Values below are medians of five repetitions. Latencies are MiniRedis p50/p95/p99 in milliseconds.

| Workload | Clients | Bytes | Pipeline | MiniRedis req/s | Redis req/s | Ratio | p50 / p95 / p99 ms |
|---|---:|---:|---:|---:|---:|---:|---|
| SET | 1 | 64 | 1 | 35,778 | 36,350 | 0.98x | 0.031 / 0.031 / 0.039 |
| GET_HIT | 1 | 64 | 1 | 35,524 | 35,026 | 1.01x | 0.031 / 0.031 / 0.039 |
| SET | 50 | 64 | 1 | 327,869 | 325,733 | 1.01x | 0.079 / 0.087 / 0.103 |
| GET_HIT | 50 | 64 | 1 | 325,733 | 323,625 | 1.01x | 0.079 / 0.095 / 0.103 |
| SET | 50 | 64 | 16 | 2,631,579 | 2,380,952 | 1.11x | 0.295 / 0.327 / 0.591 |
| GET_HIT | 50 | 64 | 16 | 3,333,334 | 3,448,276 | 0.97x | 0.215 / 0.431 / 0.463 |
| GET_MISS | 50 | 64 | 16 | 2,439,024 | 3,846,154 | 0.63x | 0.223 / 0.551 / 0.695 |
| SET | 1 | 1024 | 64 | 1,010,424 | 917,725 | 1.10x | 0.055 / 0.063 / 0.071 |
| GET_HIT | 100 | 1024 | 64 | 2,381,667 | 2,500,800 | 0.95x | 1.655 / 2.583 / 3.535 |

Across all 144 matched workload configurations, the median-throughput ratio ranges from **0.63x to 1.27x Redis**. 13 configurations fall below the aspirational 90% threshold. This is a workload-specific observation, not a universal performance guarantee.

### Cases where MiniRedis underperforms

| Workload | Clients | Bytes | Pipeline | MiniRedis / Redis |
|---|---:|---:|---:|---:|
| GET_MISS | 50 | 64 | 16 | 0.63x |
| SET | 10 | 0 | 16 | 0.76x |
| SET | 50 | 0 | 16 | 0.76x |
| GET_MISS | 100 | 1024 | 64 | 0.77x |
| SET | 50 | 16 | 16 | 0.82x |

The implementation copies parsed arguments and returned values, constructs typed replies, uses a general-purpose hash table and ordered expiry index, and checks bounded buffers. These are plausible contributors to CPU/allocation overhead; the benchmark alone does not attribute each throughput gap to one cause. Single-client unpipelined cases are heavily influenced by network round trips and scheduling.

## Optimization evidence

The allocation probe executes 10,000 GETs with 64-byte keys and values. Heterogeneous string_view lookup reduces counted allocations from **20,000 to 10,000**. The returned value remains owned for lifetime safety. `allocations-before.json` and `allocations-after.json` preserve the results.

The initial 5,000-request before/after timing runs (`baseline/` and `optimized/`) overlap substantially and have coarse millisecond timing at high pipeline depths. They do not establish a general throughput gain from removing lookup allocations.

A later full-matrix attempt exposed severe single-client SET latency with 1 KiB values and pipeline depth 64. A 2,000-request controlled probe measured a MiniRedis median of 1,576.60 requests/s before TCP_NODELAY and 1,023,999.94 requests/s after it. The short after result is timer-resolution-sensitive; use the final 100,000-request matrix for capacity comparisons. The before/after change supports the diagnosis that Nagle/delayed ACK interacted poorly with budgeted reads and small replies.

`pre-tcp-nodelay/` contains 330 completed repetitions from an interrupted run. `latency-before-long/` contains an aborted diagnostic where redis-benchmark reported disconnected clients. Neither directory is a successful final matrix. The corrected isolated 10,000-request test and complete final matrix are retained separately.

## Caveats

- Shared macOS/Docker host, no CPU pinning, and no claim of production capacity. Repeat on your target hardware.
- redis-benchmark pipeline latency has correlated samples; avoid comparing it as if every request were independently timed.
- RSS is sampled every 10 ms and can miss a brief peak. CPU deltas use process clock ticks and are coarse for short repetitions.
- Client process startup affects recorded wall time/CPU percentage; benchmark req/s comes from the tool itself.
- GET-hit preload is verified before each configuration; GET-miss is reported separately.
- These are volatile, string-only workloads. Redis offers many capabilities MiniRedis does not implement.
- No per-command synchronous logging is enabled; start/stop logs and counters are captured.

## Reproduce

```sh
cmake --preset release && cmake --build --preset release
sh benchmarks/run_benchmark.sh --matrix full --requests 100000 --output benchmarks/results/reproduction
python3 benchmarks/compare_results.py benchmarks/results/reproduction
```


## Final-audit comparison

The [engineering audit](engineering_audit.md) adds 480 fresh network measurements over four representative configurations, with before/after and reversed-order passes, plus isolated allocation/timing probes. In the clearest selected case (50 clients, 64-byte SET values, pipeline depth 16), median throughput increased from 2.50M to 3.45M req/s (+37.9%). Other cases include overlapping ranges and a 1.3% median regression; no universal speedup is claimed. The full original 1,440-run matrix above remains historical evidence and was not rerun on the optimized source.

SET overwrite allocations fell from three to two per probe operation. The fragmented MSET probe fell from 911 to 10 allocations per assembled request and from 23.23 to 10.04 microseconds by median. The parser still repeats header validation across fragments. See the audit for exact workload definitions, all results (including controls), and raw data paths.
