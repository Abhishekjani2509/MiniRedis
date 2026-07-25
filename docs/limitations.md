# Limitations

- Volatile storage: restart loses everything. There is no AOF, snapshot, backup or recovery layer.
- String values, one DB, RESP2 array-of-bulk requests only. No lists, hashes, sets, transactions, pub/sub, scripts, streams or RESP3.
- No authentication, TLS or authorization. Default bind is loopback. External bind requires an explicit flag; keep deployments on a trusted private network.
- Linux epoll is required. Native macOS and Windows networking backends are not implemented.
- One command thread. Large commands, hash-table rehashes, FLUSHDB and exact DBSIZE may delay other clients. Fairness is per command/buffer budget, not preemption inside a command.
- Logical buffers and key cardinality are capped, but total key/value bytes and exact RSS are not. String capacity, parser arguments, reply copies and index nodes add overhead. No eviction policy; OOM is fail-stop.
- Slow readers and oversized replies can be disconnected. Pending replies have a 100 ms drain deadline on shutdown.
- Incomplete-frame parsing can repeat header validation after each fragment, although argument allocation/copying is deferred until the complete frame is validated. No custom zero-copy streaming parser, custom allocator, SIMD parser or specialized hash table is claimed.
- The expiration index copies keys and costs O(log n) to mutate. Exact DBSIZE is intentionally more eager than Redis's physical-key-count behavior around expiry; parity tests avoid nondeterministic cleanup timing.
- CLIENT SETINFO is acknowledged without retaining metadata. HELLO reports a placeholder connection ID. COMMAND introspection and Redis INFO/CONFIG are unsupported.
- Benchmarks are local container measurements on a shared host. They do not establish production capacity, durability, cross-platform performance, or a universal percentage of Redis throughput. Short allocation-comparison timing runs are especially noisy.

- Ubuntu image tags and apt package repositories are mutable. The recorded environment and exact GoogleTest requirement aid reproduction, but this is not a fully hermetic, byte-identical build system.
