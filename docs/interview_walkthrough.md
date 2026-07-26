# Interview walkthrough

## Two-minute explanation

MiniRedis is a standalone C++23 string database that speaks a tested subset of RESP2. It owns its storage and implements TCP handling, command dispatch and expiration itself. Redis is used only to check behavior and benchmark comparable workloads.

The core is one Linux epoll loop. Each connection owns input/output buffers, and a parser reconstructs commands across arbitrary TCP boundaries. Commands run sequentially against a hash table, so per-client order and mutation atomicity are straightforward. Replies preserve their unsent suffix across partial writes. A runnable queue keeps long pipelines progressing even after the socket becomes quiet.

TTL combines lookup-time expiration with bounded maintenance in an ordered index. There is one index record per expiring key, avoiding stale-heap memory growth. I verified binary strings, overflow, fragmented frames, concurrent clients, slow readers and disconnects with unit/integration tests and ASan/UBSan. Performance claims are limited to the recorded benchmark matrix; the first optimization removes temporary key allocations during GET.

## Ten-minute walkthrough

1. **Scope and compatibility (1 minute):** Explain the 15 commands, string-only database and explicit unsupported negotiation/options.
2. **Wire flow (2 minutes):** Walk SET through epoll, bounded recv, RESP parsing, dispatch, owned storage, encoding, send and partial-write retention.
3. **Ownership (1 minute):** Show Socket move-only semantics, connection IDs, owning parsed arguments and noncopyable Database expiry iterators.
4. **Fairness and pipelines (2 minutes):** Explain budgets, the ready queue, EPOLLOUT registration, EOF handling and output-limit disconnects.
5. **Expiration (1 minute):** Show FakeClock tests, index replacement, lazy removal, bounded active expiry and DBSIZE's tradeoff.
6. **Evidence (2 minutes):** Run CTest, inspect differential.py and sanitizer logs, then read benchmark raw data and measured allocation counts.
7. **Limitations (1 minute):** Describe volatility, no auth/TLS, global-memory limits and future work without claiming features that are absent.

## Twenty technical questions and answers

1. **Why not wrap Redis?** The purpose is to implement and explain the database/networking mechanics. Runtime source calls only MiniRedis code and operating-system APIs; Redis is a test dependency.
2. **What is SET a b on the wire?** `*3\r\n$3\r\nSET\r\n$1\r\na\r\n$1\r\nb\r\n`. The parser returns three owning strings; successful dispatch produces `+OK\r\n`.
3. **Why incremental parsing?** TCP delivers a byte stream, so one command may span reads and one read may contain many commands. Tests split a frame at every boundary.
4. **How is binary safety achieved?** Length-delimited `std::string`/`string_view` operations preserve NUL and CRLF in bulk payloads. Payload handling does not use strlen.
5. **Why a hash table?** Expected O(1) lookup is appropriate for strings. Rehash latency, collision worst cases and allocation overhead remain limitations.
6. **Why one execution thread?** Commands observe a simple serial order without storage locks. CPU-heavy commands cannot be parallelized in the existing model.
7. **What does epoll provide?** Readiness notifications for many nonblocking sockets. It does not supply message boundaries, execute commands or guarantee a full transfer.
8. **Why level-triggered mode?** Budgeted handlers can leave work in the socket and receive readiness again. Edge-triggered mode would require stricter drain/rearm handling.
9. **How are partial writes handled?** Output retains a consumed offset; successful sends advance it, EAGAIN retains the suffix, and EPOLLOUT stays enabled until empty.
10. **Why a separate ready queue?** A command-budget yield may leave complete frames in user memory while the kernel socket is empty. Waiting only on epoll would stall that pipeline.
11. **How are stale fd events prevented?** Events contain increasing connection IDs, and lookup ignores IDs already removed. New connections never inherit an old ID solely because the OS reused an fd.
12. **How does a half-close differ from a reset?** Read EOF can still permit replies to be sent. Reset closes the affected socket. Tests cover both plus partial trailing requests.
13. **How does TTL avoid wall-clock jumps?** Runtime deadlines use steady-clock milliseconds. FakeClock supplies deterministic boundary values in tests.
14. **Why not a naive lazy expiry heap?** Repeated EXPIRE can accumulate stale records. The ordered index stores one removable record per expiring key, at O(log n) mutation cost.
15. **What happens on SET versus INCR with TTL?** SET removes expiry; INCR/DECR preserve it. Expired entries are treated as missing before either operation.
16. **Is MSET atomic?** Arity and capacity are validated before writes, and no other command interleaves. Global allocation failure is fail-stop; rollback under OOM is not promised.
17. **How is integer overflow handled?** Canonical signed-decimal parsing and boundary checks precede arithmetic. Failure returns an error and preserves value/TTL.
18. **How are slow clients bounded?** Logical input/output caps limit buffered bytes. A response that cannot fit causes disconnection. Total database memory still needs external controls.
19. **What optimization was measured?** Transparent string_view hash lookup reduces 10,000 long-key GETs from 20,000 counted allocations to 10,000. Network timing gains are not inferred from that count; see performance.md.
20. **How would you add persistence or replication?** Define durability, ordering, restart expiry semantics and backpressure first. AOF must avoid blocking the command loop and needs recovery tests; none of those features exists in v1.


## Final-audit discussion exercise

Use `engineering_audit.md` and its raw evidence to explain two concrete bugs: noncanonical RESP lengths accepted as valid, and MGET rejecting replies that fit the configured output cap. Show the failing-before regression logs, then the boundary tests that now pass.

Explain the measured SET overwrite and parser changes without claiming all workloads became faster. The expiry index still owns duplicate key bytes; removing those copies would introduce lifetime constraints and was not justified by the measurements. The parser still rescans headers under fragmentation, but defers allocating/copying arguments until a whole frame is valid.

For a systems/database interview, be ready to trace `SET` from bytes to storage, identify ownership and iterator invariants, distinguish pipelining from parallel execution, and explain why DBSIZE/FLUSHDB can affect tail latency. Contrast this volatile string server with the durability, query execution, indexing, and distributed coordination that a larger database would need; those features are not implemented here.

Demonstrate the project and describe your own contribution and any assistance accurately. Git commit dates are metadata, not execution evidence; use reproducible commands and retained results to substantiate technical claims.
