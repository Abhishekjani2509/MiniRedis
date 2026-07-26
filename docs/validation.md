# Validation report

## Implemented scope

All 15 required string/key/TTL commands, binary-safe RESP2 framing/encoding, nonblocking Linux epoll, concurrent clients, ordered pipelines, bounded buffers, half-close/reset handling and signal shutdown are implemented. See protocol.md for exact supported forms and limitations.md for exclusions.

## Executed checks

The recorded Linux ARM64 environment uses GCC 13.3.0, GoogleTest 1.14.0 and Redis 7.0.15. Debug, Release and ASan/UBSan runs pass all nine CTest groups:

| CTest group | Coverage |
|---|---|
| unit | 20 GoogleTest cases across build, storage, socket/buffer, RESP, command and expiry suites |
| differential | 44 exact-response comparisons with an isolated Redis process, including integer and EXPIRE conversion overflow |
| networking | 100 simultaneously connected clients, binary fragmentation, large responses, partial connections and half-close |
| pipeline | 513 ordered replies, rescheduling beyond 64 commands, half-close draining, MGET/MSET and output-limit enforcement |
| cli_compatibility | redis-cli and supported/rejected HELLO, CLIENT, SELECT and COMMAND behavior |
| safety | Slow reader, capped output, malformed input, reset storm and subsequent responsiveness |
| edge_cases | Invalid CLI arguments, every two-part TCP frame split, seeded fragmentation and trailing incomplete/error requests |
| lifecycle | Competing pipelines/PINGs, descriptor cleanup, connection admission recovery and bounded slow-reader shutdown |
| benchmark_contract | Preserve existing results and reject keyspaces above supported capacity |

Sanitizers run with `ASAN_OPTIONS=detect_leaks=1` and `UBSAN_OPTIONS=halt_on_error=1`. These checks cover the executed scenarios and do not prove absence of every possible bug.

Commands:

```sh
cmake --preset debug && cmake --build --preset debug && ctest --preset debug
cmake --preset release && cmake --build --preset release && ctest --preset release
cmake --preset sanitize && cmake --build --preset sanitize
ASAN_OPTIONS=detect_leaks=1 UBSAN_OPTIONS=halt_on_error=1 ctest --preset sanitize
```

Final-audit Debug/Release/sanitizer logs and packaging checks are retained under `docs/test-results/audit/` and summarized in STATUS.md. Hosted CI results are available from the repository Actions page; local results are not a substitute for a completed hosted run.

## Performance evidence

The original full benchmark matrix and environment metadata are in `benchmarks/results/final/`. The final-audit before/after measurements are in `benchmarks/results/audit/`; see [the engineering audit](engineering_audit.md) for the distinction and results. Before/after allocation probes, controlled TCP latency diagnostics and incomplete diagnostic runs are retained in separate directories. See performance.md for measurements and qualifications.

## Source and history

Repository: https://github.com/Abhishekjani2509/MiniRedis

The original release history contains 146 commits plus one README update. The final engineering audit adds three local commits without rewriting that history. Run `python3 scripts/verify_history.py` to check exact messages, author/committer dates and the account-specific noreply email. This is a metadata check, separate from the test and benchmark checks above.

The local implementation briefs are excluded from Git and from all published commit trees. Public engineering documentation is sufficient to build and understand the server.

## Remaining limitations

No persistence, replication, clustering, TLS/authentication, Redis collections or RESP3. Exact DBSIZE and FLUSHDB can block the event loop. There is a key-count cap but no global byte quota. The standalone parser may repeat work under extreme fragmentation. Performance depends on workload and machine; consult the measured matrix instead of assuming a universal Redis throughput ratio.

## Technical walkthrough

The two-minute overview, ten-minute walkthrough and 20 technical questions/answers are in interview_walkthrough.md.

## Original delivery checkpoints

| # | Milestone | Original checkpoint message |
|---:|---|---|
| 1 | M1 | build: initialize C++23 and CMake project |
| 2 | M1 | ci: add Docker and Linux build workflow |
| 3 | M2 | feat(storage): introduce entry model and hash table |
| 4 | M2 | feat(storage): implement set get del and exists |
| 5 | M2 | test(storage): cover overwrites and missing keys |
| 6 | M3 | feat(network): add TCP listener and socket lifecycle |
| 7 | M3 | feat(network): manage client connection buffers |
| 8 | M3 | test(network): add connection lifecycle tests |
| 9 | M4 | feat(resp): parse RESP2 arrays and bulk strings |
| 10 | M4 | feat(resp): encode replies and errors |
| 11 | M4 | test(resp): handle partial frames and binary payloads |
| 12 | M5 | feat(commands): add dispatcher and argument validation |
| 13 | M5 | feat(commands): implement integer and key operations |
| 14 | M5 | test(commands): compare core replies with Redis |
| 15 | M6 | feat(io): introduce nonblocking epoll loop |
| 16 | M6 | feat(io): support partial reads and writes |
| 17 | M6 | test(io): exercise multiple clients and disconnects |
| 18 | M7 | feat(ttl): implement expire ttl and persist |
| 19 | M7 | test(ttl): add lazy and bounded expiration cases |
| 20 | M8 | feat(pipeline): process multiple commands per buffer |
| 21 | M8 | feat(pipeline): add mget mset and backpressure |
| 22 | M9 | test(integration): add Redis CLI compatibility suite |
| 23 | M9 | test(safety): enable sanitizers and memory tests |
| 24 | M9 | fix: resolve protocol and socket edge cases |
| 25 | M10 | bench: add comparable Redis performance harness |
| 26 | M10 | perf: reduce avoidable allocations in hot paths |
| 27 | M10 | docs(perf): record measured benchmarks and caveats |
| 28 | M11 | docs: write architecture and design decisions |
| 29 | M11 | docs: finalize quick start and release checklist |
