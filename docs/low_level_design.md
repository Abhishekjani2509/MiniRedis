# Low-level design

| Module | Responsibility | Ownership / invariant |
|---|---|---|
| `config` | Validate flags, numeric limits, IPv4 bind opt-in | Invalid input fails before listening |
| `Socket` | RAII file descriptor | Move-only, one close, no copy |
| `Buffer` | Capped byte string and consumed offset | Never consume beyond readable bytes |
| `RespParser` | Parse array-of-bulk requests | NeedMoreData / Complete / ProtocolError |
| `Reply`, encoder | Typed replies and bounded RESP2 output | Empty bulk differs from missing key |
| `Database` | String store, numeric operations, TTL | Owns data; not copyable or movable |
| `CommandDispatcher` | Arity, options, command semantics | Case-insensitive command names |
| `EventLoop` | Listener, client lifetime, fairness and I/O | One command-execution thread |
| `IClock` | Monotonic runtime time / fake test time | Deadlines do not depend on wall-clock changes |

## Database

`unordered_map<string, Entry, StringHash, equal_to<>>` supports heterogeneous string_view lookup without constructing a temporary key. Entry owns a string value and an optional iterator into `multimap<int64_t, string>`. Map keys are copied into the expiry index; total expiry-index records never exceed the number of live stored entries.

SET updates an existing entry in place after removing its expiry record; it does not erase and recreate the hash-table node. Public arguments and stored values remain owning strings.

Average hash lookup is O(1), with O(n) worst-case collision behavior. Expiry insertion/removal is O(log n). MGET is O(m) expected lookups plus returned bytes. MSET validates key/value pairing and unique new-key capacity before applying updates. It is atomic with respect to other clients because execution is single-threaded; it is not a transactional rollback guarantee under process-wide allocation failure.

A 100,000-key limit is fixed in the server's Database instance. Reaching it rejects new keys; existing keys can still be updated. Expired entries are reclaimed lazily and in bounded maintenance, so a key-cap rejection can precede cleanup of unrelated expired entries. DBSIZE forces due cleanup. FLUSHDB is O(n); exact DBSIZE is O(e log n) for e expired keys.

Integer parsing uses checked `from_chars` and canonical decimal validation. Whitespace, leading plus, leading zeroes, negative zero, non-decimal text and out-of-range values are rejected. Overflow is checked before adding or subtracting, preserving the prior value and TTL on errors.

## Parsing and encoding

Requests must be nonempty arrays of at most 4,096 non-null bulk strings. Nested arrays and inline commands are unsupported. Bulk lengths and header sizes are checked before allocating argument strings. The configured input cap bounds an entire request frame, including RESP overhead. A pipeline can exceed that cap over time as complete frames are consumed.

The parser first validates a complete buffered frame without allocating argument strings. Only then does a second pass reserve the argument vector and copy the payloads. This avoids repeatedly copying completed arguments while waiting for a later fragment. Header validation can still repeat under heavy fragmentation; a stateful streaming parser remains a possible future optimization requiring the same segmentation tests. Parser allocations and string capacity overhead are additional to logical input/output byte counts.

Bulk replies carry a byte length; errors and simple replies reject embedded CR/LF to avoid response injection. MGET accounts exactly for encoded reply overhead and rejects an oversized aggregate response before copying every value. Generic encoding independently enforces remaining output capacity.

## Event scheduling

The listener uses epoll token zero; connections receive increasing nonzero tokens. The map is keyed by token, not fd. Stale events and queued IDs are ignored after destruction. One queued flag prevents duplicate runnable-queue entries.

Per-client limits are 64 commands per runnable-queue turn and 64 KiB per read/write handler invocation. A writable readiness event can flush once before command execution and again afterward, so a loop iteration may write up to 128 KiB for that client. A large buffered pipeline returns to the ready queue. Partial input waits for another readable event instead of spinning. Read EOF stops input but permits complete buffered requests and pending replies to finish. A partial trailing request at EOF is discarded when the connection closes.

The loop handles EINTR, EAGAIN/EWOULDBLOCK, partial send/recv, reset and half-close. MSG_NOSIGNAL prevents a disconnected reader from delivering SIGPIPE. Listener accepts are bounded to 64 per turn; failures are isolated to connection acceptance. There is no idle timeout or adaptive memory-pressure eviction in v1.

## Resource defaults

| Resource | Default | Allowed CLI range |
|---|---:|---:|
| Port | 6380 | 1–65535 |
| Clients | 10,000 | 1–100,000 |
| Input bytes per client | 1,048,576 | 64–67,108,864 |
| Output bytes per client | 4,194,304 | 64–67,108,864 |
| Database keys | 100,000 | Fixed server limit |

Limits refer to logical buffered bytes, not exact process RSS. The database has no global byte quota. Use lower client limits and external container memory limits for constrained environments.
