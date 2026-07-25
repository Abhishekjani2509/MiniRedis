# Design decisions

- Linux-first runtime; macOS development uses the Linux Docker image.
- Level-triggered epoll, monotonic connection IDs and RAII sockets avoid stale-fd events.
- Expiration uses a `std::multimap` ordered index with one removable iterator per expiring entry. Repeated EXPIRE/SET/PERSIST cannot accumulate stale heap records. Maintenance removes at most 64 keys per loop. Index mutations cost O(log n).
- Exact DBSIZE removes all due expiry entries, costing O(e log n). This and synchronous FLUSHDB are documented exceptions to bounded event-loop work. They are administrative operations and can increase latency.
- The PDF says TTL rounds down, but Redis rounds to the nearest second; use tested Redis behavior. Reference: https://github.com/redis/redis/blob/7.0/src/expire.c (`ttlGenericCommand`).
- GTest 1.14.0 is supplied by the Ubuntu 24.04 development image and required exactly by CMake, avoiding a separate build-time FetchContent download.
- Networking budgets are 64 commands and 64 KiB per read/write handler invocation; accept budget is 64. Runnable clients are explicitly rescheduled after their command budget. Shutdown flushes queued output for at most 100 ms.
- A 100,000-key hard storage limit bounds cardinality, not total database bytes. Global OOM remains fail-stop; there is no eviction policy.
- Allocation probe measured 20,000 allocations for 10,000 GETs with a 64-byte key/value. Transparent string hashing removes the temporary lookup key; returned values remain owned for lifetime safety.
- Accepted sockets enable TCP_NODELAY. Large request pipelines split by the read budget otherwise interacted with Nagle/delayed ACK and caused severe single-client SET latency; controlled before/after benchmark results are retained.
- Server orchestration lives directly in EventLoop; buffers are header-only, and expiration is part of Database. The illustrative separate server/connection/expiration source wrappers were omitted to keep ownership explicit and avoid pass-through abstractions.
- Local instructions.md and the design PDF are ignored and removed from every published commit tree. Public docs are sufficient for fresh clones.


## Final audit decisions

- Retain the single-threaded event loop and its synchronous DBSIZE/FLUSHDB contract. New lifecycle tests exercise competing pipeline/PING clients, descriptor cleanup, admission-limit recovery, and bounded slow-reader shutdown. This is a functional fairness check, not a strict latency guarantee or preemption of individual commands.
- Update existing SET entries in place, removing their expiry record before replacing the owned value. Retain the public by-value interface and the expiry index's owned key copies; the measured improvement does not require changing lifetime rules.
- Validate an entire RESP frame before allocating argument strings, then reserve the vector and materialize owned arguments. This avoids repeated payload copying for fragmented multi-bulk requests while preserving the stateless parser interface. Header rescanning remains a limitation.
- Compute exact RESP sizes for MGET output budgeting and reject noncanonical leading-zero length fields, matching the tested protocol boundary.
- Preserve existing benchmark directories. New runs require an empty destination and record an executable digest separately from the working-tree source digest. Compiler flags are not guessed from a user-supplied binary; the audit records its actual build command separately.
