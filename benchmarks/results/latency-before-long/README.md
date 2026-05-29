# Failed diagnostic run

The pre-TCP_NODELAY 10,000-request diagnostic aborted when redis-benchmark reported all clients disconnected during a single-client large-pipeline SET run. Completed measurements before that failure are preserved; this is not a complete matrix or a passing result.
