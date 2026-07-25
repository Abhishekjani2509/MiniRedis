# Architecture

MiniRedis is a single-process, volatile string database. The executable never invokes Redis or connects to it. Redis runs only as a differential-test and benchmark reference.

```mermaid
flowchart LR
    Client[RESP2 TCP client] --> Listener[Nonblocking listener]
    Listener --> Loop[Level-triggered epoll]
    Loop --> Buffers[Connection input and output buffers]
    Buffers --> Parser[Bounded RESP2 parser]
    Parser --> Dispatcher[Command validation and dispatch]
    Dispatcher --> Store[Owning string hash table]
    Store --> Expiry[Ordered expiration index]
    Dispatcher --> Encoder[Bounded RESP2 encoder]
    Encoder --> Buffers
    Buffers --> Client
```

## Request lifecycle

1. Accept at most 64 connections in one listener turn. Each accepted socket is nonblocking and close-on-exec, with TCP_NODELAY to avoid delayed small replies during budgeted pipeline processing.
2. Store the socket in a connection object owned by the event loop. The epoll event carries a monotonically increasing connection ID, so a reused file descriptor cannot accidentally address an old connection.
3. Read at most 64 KiB per readiness event into a capped input buffer. TCP boundaries do not define command boundaries.
4. Parse one complete array of bulk strings. An incomplete frame leaves its bytes in the buffer. Argument strings are allocated only after the entire frame validates. Complete arguments own their bytes and survive buffer compaction.
5. Validate command arity and supported options before mutation. All commands execute on the same event-loop thread.
6. Encode a RESP2 reply into the available output budget. Preserve response order and retain the unsent suffix after a partial send.
7. Run at most 64 commands for one client before yielding. If complete commands remain in user-space buffers, place the connection on a runnable queue even when the kernel has no new readable bytes.
8. Register EPOLLOUT only while output remains. Disconnect when a response cannot fit the output cap; never silently drop part of a reply while retaining the connection.

## Expiration

The hash table owns keys and values. An expiring entry also holds an iterator into an ordered multimap of monotonic millisecond deadlines. There is exactly one index record per expiring key. SET, DEL and PERSIST remove it immediately; EXPIRE replaces it. This avoids the stale-record growth of a lazy heap.

Every lookup treats an expired entry as missing. Each event-loop turn removes at most 64 expired entries. TTL uses an injectable clock for deterministic tests and rounds to the nearest second to match Redis. Exact DBSIZE may remove all due entries; this documented administrative exception and FLUSHDB can delay other clients.

## Shutdown and failure boundaries

SIGINT/SIGTERM set a signal-safe flag. The epoll timeout is at most 20 ms when idle. Shutdown stops accepting, drains already queued replies for up to 100 ms, closes clients, and emits aggregate counters. Queued replies may be truncated if that deadline expires; unexecuted requests are not promised completion.

Protocol violations close one connection after an error when output space permits. Unknown commands and invalid command arguments leave the connection usable. Initialization failures return a nonzero process status. Global allocation failure is fail-stop; v1 does not promise availability under OOM.

## Scope

The server supports one database and string values only. Persistence, replication, clustering, authentication, TLS, RESP3 and Redis collection types are outside v1. All data is lost on restart.
