# Design decisions

- Linux-first runtime; macOS development uses the Linux Docker image.
- Level-triggered epoll, monotonic connection IDs and RAII sockets avoid stale-fd events.
- Expiration uses a `std::multimap` ordered index with one removable iterator per expiring entry. Repeated EXPIRE/SET/PERSIST cannot accumulate stale heap records. Maintenance removes at most 64 keys per loop. Index mutations cost O(log n).
- Exact DBSIZE removes all due expiry entries, costing O(e log n). This and synchronous FLUSHDB are documented exceptions to bounded event-loop work. They are administrative operations and can increase latency.
- The PDF says TTL rounds down, but Redis rounds to the nearest second; use tested Redis behavior. Reference: https://github.com/redis/redis/blob/7.0/src/expire.c (`ttlGenericCommand`).
- GTest 1.14.0 is supplied by the Ubuntu 24.04 development image and required exactly by CMake, avoiding a separate build-time FetchContent download.
