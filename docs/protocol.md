# Protocol and command contract

Use RESP2 over TCP, default `127.0.0.1:6380`. Requests are arrays of bulk strings; keys and values are binary-safe. For example, GET k is `*2\r\n$3\r\nGET\r\n$1\r\nk\r\n`.

| Command | Supported form | Result and behavior |
|---|---|---|
| PING | `PING [message]` | Simple PONG, or bulk message |
| ECHO | `ECHO message` | Bulk message |
| SET | `SET key value` | OK, overwrite and clear TTL |
| GET | `GET key` | Bulk value or null bulk |
| DEL | `DEL key [key ...]` | Deleted count; duplicate keys counted once |
| EXISTS | `EXISTS key [key ...]` | Existing count; duplicates counted repeatedly |
| INCR / DECR | `INCR key`, `DECR key` | Signed 64-bit result; absent starts at zero; preserve TTL |
| MGET | `MGET key [key ...]` | Ordered bulk/null array |
| MSET | `MSET key value [key value ...]` | OK; validate all pairs/capacity first; clear TTLs |
| EXPIRE | `EXPIRE key seconds` | 0 absent / 1 changed; nonpositive deletes |
| TTL | `TTL key` | Seconds, -1 no expiry, -2 absent |
| PERSIST | `PERSIST key` | 1 if an expiry was removed, otherwise 0 |
| DBSIZE | `DBSIZE` | Exact count after due-expiry cleanup |
| FLUSHDB | `FLUSHDB` | Synchronously clear all entries; OK |

All command names are ASCII case-insensitive. Keys and values are case-sensitive bytes. SET options (EX/PX/NX/XX/GET/KEEPTTL and others) are rejected. EXPIRE condition options and FLUSHDB ASYNC are unsupported. Wrong arity is an error without mutation. Unknown commands return a generic error; the connection stays open.

## Client negotiation

| Request | Behavior |
|---|---|
| `HELLO`, `HELLO 2` | RESP2 metadata for MiniRedis; connection ID field is a fixed compatibility placeholder 0 |
| `HELLO 3` or HELLO options | Explicit error; RESP3/auth negotiation unavailable |
| `SELECT 0` | OK |
| Other SELECT indices | Error; one database only |
| `CLIENT SETINFO LIB-NAME value` / `LIB-VER value` | OK; metadata accepted and ignored |
| Other CLIENT subcommands | Error |
| `COMMAND` | Explicit unsupported introspection error |
| `INFO`, `CONFIG`, `AUTH` | Unsupported command errors |

The compatibility suite uses `redis-cli -2 --raw`. Clients requiring COMMAND introspection, authentication, RESP3 or other extensions need different configuration or are unsupported. This is a documented Redis-compatible subset, not full Redis compatibility.

## Limits and errors

Maximum request argument count is 4,096. Length fields use canonical unsigned decimal: leading zeroes, signs, and whitespace are rejected (a single zero is valid for an empty bulk string). Null, nested, negative, overflowed or oversized request lengths are rejected. Malformed protocol closes the connection after a protocol error when space allows. A command semantic error leaves the connection open. Empty strings are valid; a missing value is `$-1\r\n`, while an empty value is `$0\r\n\r\n`.

Responses that cannot fit the remaining output cap disconnect the client. MGET computes its exact encoded aggregate size, including array/bulk headers and null values. An oversized MGET aggregate may return `ERR response exceeds output limit` before encoding. A very long pipeline can hit the output cap even when each response is small; clients should read replies while submitting large workloads.

TTL uses monotonic milliseconds and nearest-second rounding. EXPIRE rejects values that overflow its millisecond deadline representation. Replication and persisted expiry across restart are outside scope.
