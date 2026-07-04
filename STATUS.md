# MiniRedis status

M1: C++23 core library, server executable, CMake presets and GoogleTest foundation prepared.
Validation: GCC 13.3/Linux ARM64 Debug configure/build and GoogleTest smoke test passed. Remaining: M2–M11.

M1 complete: Docker dev/runtime stages and Linux CI matrix added. Local Linux Debug build/test passed; hosted CI pending push.

M2: owning string Entry and hash-table database introduced.
M2 complete: SET/GET/DEL/EXISTS, binary keys/values, duplicate semantics and overwrites. Linux Debug storage tests passed.

M3 complete: nonblocking IPv4 listener, move-only RAII sockets and capped offset buffers. Socket flags, closure, invalid address and buffer bounds tested in Linux.

M4 complete: bounded RESP2 array/bulk parser and all reply types. Every prefix of a binary frame, invalid lengths, exact bytes and seeded malformed corpus tested.

M5: dispatcher, arity validation and overflow-safe integer operations. Differential test compares core replies to an isolated Redis process; networking integration follows in M6.

M6: epoll multiplexing, generation-safe connection IDs, partial I/O, configurable caps, SIGINT/SIGTERM, 100 simultaneous client integration and half-close tests.

M7 complete: monotonic TTL, lazy expiry and bounded indexed cleanup. Fake-clock boundary, 10,000 expiry resets, overwrite/persist, dense cleanup and Redis TTL differential tests added.

M8 complete: 64-command fair scheduling with runnable queue, ordered pipelines, half-close drain, MGET/MSET, capped reply encoding, and 100,000-key storage limit. Atomic MSET validation and overflow disconnect integration tests added.

M9: redis-cli compatibility, sanitizer CI preset and hostile-client integration. Supported handshake: HELLO 2, SELECT 0 and CLIENT SETINFO; COMMAND and RESP3 explicitly rejected.
M9 validation: full ASan/UBSan suite passed. Added shutdown drain deadline, noncopyable expiry-index ownership, parser EOF/error ordering and CLI boundary regressions.

M10 follow-up: the full benchmark exposed a large-pipeline SET slowdown and a failed diagnostic run. Enabled TCP_NODELAY on accepted sockets; the isolated 10,000-request workload now completes without disconnects. Completed and interrupted diagnostic data are retained separately. Final numeric review also added negative EXPIRE conversion-overflow parity coverage.

M10 complete: all 1,440 final benchmark repetitions finished (100,000 requests each; five repetitions per workload/server/configuration). Source digest matches the tested source. Raw logs, host/VM metadata and summary CSV retained; performance.md reports measured results and limitations.

M11 documentation: architecture, low-level design, protocol, limitations, troubleshooting and the 2-minute/10-minute walkthrough with 20 technical questions completed.
