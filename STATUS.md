# MiniRedis status

Implementation and local release validation are complete for all 11 milestones.

| Milestone | Delivered and verified |
|---|---|
| M1 | C++23/CMake foundation, Docker dev/runtime targets, Linux CI |
| M2 | Owning string storage and core key operations |
| M3 | Nonblocking listener, RAII sockets and bounded buffers |
| M4 | Binary-safe RESP2 parser/encoder and malformed-input tests |
| M5 | Dispatcher, checked integer operations and Redis differential tests |
| M6 | epoll loop, partial I/O, concurrency and disconnect handling |
| M7 | Monotonic TTL, lazy expiration and bounded ordered-index cleanup |
| M8 | Fair runnable pipeline queue, MGET/MSET and output caps |
| M9 | redis-cli compatibility, ASan/UBSan and edge-case regressions |
| M10 | Allocation/TCP latency improvements and completed matched benchmarks |
| M11 | Architecture, protocol, limitations, walkthrough, quick start and validation report |

## Original delivery validation

- Debug: all 7 CTest groups passed.
- Release: all 7 CTest groups passed.
- ASan + UBSan: all 7 CTest groups passed with leak detection and halt-on-UB enabled.
- Unit coverage: 16 GoogleTest cases; differential coverage: 44 commands matched Redis exactly.
- Integration: 100 simultaneous clients, fragmentation, large replies, long pipelines, slow readers, malformed frames and half-close/reset.
- Final Docker image built from a clean image-stage source tree and passed all 7 Release CTest groups.
- Runtime image answered redis-cli PING with PONG and ran as UID 65534.
- All 1,440 final benchmark repetitions completed, with no protocol-error or output-limit disconnect counters in the 48 MiniRedis server logs.
- Original full-matrix benchmark source digest matches the pre-audit implementation source. Raw data, environment details and comparison CSV are retained.
- Python syntax, relative documentation links and whitespace checks passed.

Test transcripts: `docs/test-results/`. Detailed acceptance report: `docs/validation.md`.
Performance measurements and limitations: `docs/performance.md`.

## Delivery checks

Target: https://github.com/Abhishekjani2509/MiniRedis (`main`, existing public visibility).
The original release history contains 146 commits plus one README update; three subsequent audit commits remain local and preserve that history. `python3 scripts/verify_history.py` verifies messages, dates and attribution.
The README CI badge and repository Actions page report hosted CI independently of local checks.
Local `instructions.md` and the design PDF are ignored, excluded from Docker context and removed from every published commit tree.

## Deliberate limitations and future work

Persistence, replication, authentication/TLS, RESP3, global byte quotas and native macOS networking are outside v1. Exact DBSIZE and FLUSHDB can block the event loop; short-run timing comparisons are noisy. See `docs/limitations.md` and `docs/design_decisions.md`.

The initial full performance attempt exposed a TCP latency problem. Completed and interrupted diagnostic evidence is preserved separately from the successful final matrix; TCP_NODELAY fixed the exercised workload. Negative EXPIRE conversion overflow is covered by a final parity regression test.

The existing delivery was reorganized into irregularly dated commits. This changes commit organization, not the amount of implemented work. Original milestone validation and benchmark evidence remain unchanged.

## README documentation update

Expanded README.md with a full project overview, command reference, request-flow diagram, storage/TTL design, networking and failure behavior, resource defaults, test coverage, benchmark methodology/results, repository layout, and limitations. Content was checked against the complete private design brief, public design documents, implementation, and retained benchmark evidence. No server behavior or benchmark data changed.

The user requested a follow-up documentation commit dated July 14, 2026. The history schedule includes that entry, and the verifier accepts the established May 4–July 20 window while continuing to require every exact scheduled timestamp, message, and author email.

Executed checks for this update:

- Linux development Docker target: Release configure/build succeeded; all 7 CTest groups passed.
- The built server's `--help` output matched the documented flags and defaults.
- All 35 README links resolved to local paths/anchors or existing project web destinations; local links and anchors were checked programmatically.
- Markdown code fences were balanced; `git diff --check` passed.
- History verifier Python syntax and the unchanged 146-commit history matched the schedule before the additional commit.
- Both local planning files remained ignored. Existing measurements were reused; no benchmarks were rerun for this documentation change.


## Final engineering audit: correctness

Reviewed all runtime modules, public headers, CMake/presets, Docker/CI, tests, benchmark scripts, and engineering documents against the design. Existing Debug, Release, and ASan/UBSan suites passed before changes.

Confirmed and fixed two defects:

- RESP accepted leading-zero array/bulk lengths that Redis 7.0.15 rejects. Canonical length validation now rejects them, including fragmented arrival.
- MGET used a conservative 32-byte allowance per header and rejected valid replies under small output caps. Exact RESP encoding sizes now accept a 64-byte reply at a 64-byte cap while rejecting a 65-byte reply; connection recovery is covered.

Both new unit regressions failed on the original implementation before the fixes. All seven existing CTest groups passed after the fixes in Debug, Release, and ASan/UBSan. Added a lifecycle group covering 32,768 ordered pipeline replies alongside another client's PINGs, descriptor-count recovery after 200 clients, connection-limit recovery, and bounded shutdown with a slow reader. It passed in all three configurations. The new lifecycle test's initial 15-second future timeout was too short for the observed sanitizer overhead; the identical workload passed in 26.05 seconds after setting a 45-second future timeout and 60-second CTest timeout. No behavior assertions were removed.

DBSIZE/FLUSHDB remain deliberate synchronous administrative operations. The expiry index retains owned key copies and one record per expiring key; no ownership redesign or multithreading was introduced. New audit commits use the user's requested July 25 metadata date, extending the earlier schedule; existing commits are unchanged. Publishing and GitHub metadata edits remain pending user approval.

Evidence: `docs/test-results/audit/` (baseline, failing regressions, corrected suites, and lifecycle runs).


## Final engineering audit: measured improvements

Kept two measured changes: SET replaces an existing value in its current map node, and RESP validates complete framing before allocating/copying arguments. Added overwrite-at-capacity/expiry-index and fragmented multi-bulk ownership/boundary regressions. Public interfaces and expiry-index key ownership remain intact.

Isolated probes (14 repetitions per variant, reversed order in a second batch): SET overwrite median 53.78 → 23.53 ns, allocations 3 → 2; fragmented MSET median 23.23 → 10.04 microseconds per assembled request, allocations 911 → 10. The unchanged GET control's timing varies and is retained. Fresh network comparisons include 480 measured runs, five repetitions per pass and two passes in reversed code-variant order. Selected pipelined SET medians improve 37.9% and 9.5%; one unpipelined SET case declines 1.3%. No universal improvement is claimed. All results/ranges are in `benchmarks/results/audit/` and `docs/engineering_audit.md`.

The benchmark harness now refuses to overwrite existing evidence, records executable hashes independently from working-tree source, avoids guessing custom-binary compiler flags, and rejects keyspaces above supported capacity. A CTest regression checks preservation and bounds. Verified all 480 raw records and all 16 MiniRedis server shutdown logs; no protocol-error or output-limit disconnect counters were reported. Both baseline passes used the same saved executable, both optimized passes used the same tested Release executable, and the optimized source digest matches the working tree.

Validation after these changes: all nine CTest groups passed in Debug, Release and ASan/UBSan; 20 unit cases and 44 exact Redis comparisons passed. Leak detection and halt-on-UB were enabled. A clean Docker runtime build passed all nine Release groups; a separate `BUILD_TESTING=OFF` build succeeded. Runtime smoke verified loopback port publishing, binary SET/GET, EXPIRE and UID 65534, then removed the temporary container. No compiler warnings were found in retained build logs. Python syntax and whitespace checks passed. Hosted CI has not run for these local commits.


## Final audit delivery record

Consolidated the README, validation report and interview walkthrough around the tested implementation. `docs/engineering_audit.md` lists confirmed issues, files changed, test/build results, complete before/after comparisons with variability, remaining limitations, and proposed GitHub description/topics. Clarified that the original full benchmark matrix describes the pre-audit release and that current scheduling limits apply per handler invocation.

Documentation verification checked 16 Markdown files, 40 relative links/anchors, and balanced code fences. Final whitespace checks passed. The final source was already verified by nine CTest groups in each of Debug, Release and sanitizer builds, a clean runtime image, a tests-disabled build, and runtime smoke; subsequent edits only consolidate documentation/history metadata. Three local audit commits are scheduled for July 25, 2026. Nothing was pushed, no release was published, and remote description/topics/visibility remain unchanged. Hosted CI for the audit is pending an approved push.
