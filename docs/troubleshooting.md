# Troubleshooting

**CMake rejects macOS:** build inside the Docker `dev` target. The runtime requires Linux epoll.

**Docker connection fails:** start Docker Desktop and confirm `docker info` works.

**Port already used:** run `miniredis-server --port 6381` and point the client at that port.

**Cannot reach a published Docker port:** loopback inside a container differs from host loopback. For host access, bind the server to `0.0.0.0 --allow-external-bind` inside the container and publish only `127.0.0.1:6380:6380` on the host.

**Client handshake fails:** use RESP2, e.g. `redis-cli -2`. HELLO 3, COMMAND introspection, AUTH and most CLIENT commands are unsupported.

**Output-limit disconnect:** read replies concurrently, reduce pipeline size or raise `--max-output-bytes` within the configured maximum. Raising limits increases possible memory consumption.

**Unexpected TTL:** TTL rounds to the nearest second, and SET/MSET clear expiry. Runtime uses a monotonic clock; restart loses all data.

**Key-limit error:** the server caps stored keys at 100,000. Delete unused keys; active expiration will reclaim due entries. There is no eviction policy.

**Benchmark CONFIG warning:** redis-benchmark may query unsupported CONFIG for informational settings. The harness explicitly disables Redis persistence, verifies preload and captures stderr; the warning does not enable persistence on MiniRedis.

**Debug/sanitizer benchmark is slow:** use `cmake --preset release` and the release binary for performance. Sanitizer runs establish exercised memory-safety behavior, not throughput.
