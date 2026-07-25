# Final-audit measurements

This directory contains fresh comparisons for the final engineering audit. Earlier result directories are preserved unchanged.

- `before/`, `after/`: first matched network pass, 120 measured repetitions each.
- `recheck-after/`, `recheck-before/`: second pass in reversed code-variant order, 120 repetitions each.
- `comparison.csv`: combined ten-repetition summaries, including all observed ranges and latency percentiles.
- `core/before.jsonl`: initial screening measurements, retained separately.
- `core-paired/`: 14 repetitions per variant for each isolated core probe, executable digests, and summary.
- `provenance.json`: source references and actual build commands/flags. Each network directory also stores the binary digest and working-tree digest separately. For `recheck-before`, the working tree is optimized while the supplied executable is the saved baseline; use the binary digest and provenance reference, not that working-tree digest, to identify baseline code.

The network baseline is commit `8b80b59` (correctness fixes, before storage/parser optimization). The initial/paired core baseline is `56e03dc`; it predates the canonical-length fix, which does not change the valid probe inputs. Optimized runtime sources are identified by the source digest in `provenance.json` and the optimization commit containing this dataset.

Run the server benchmark in Linux with Release binaries and fresh output paths:

```sh
python3 benchmarks/run_benchmark.py --binary PATH_TO_RELEASE_BINARY --matrix quick --requests 100000 --output benchmarks/results/new-comparison
python3 benchmarks/compare_results.py benchmarks/results/new-comparison
```

The quick matrix contains `(clients, bytes, pipeline)` = `(1,64,1)`, `(50,64,1)`, `(50,64,16)`, `(100,1024,64)`; each exercises SET, verified GET hits and GET misses with five repetitions for both MiniRedis and Redis. Run the variants in both orders to evaluate ordering drift. Do not claim uniform speedups from the measured medians.

To rebuild the original core probe, export its baseline from the host (the Docker development image need not contain Git):

```sh
mkdir -p build/audit/reference
git archive 56e03dc | tar -x -C build/audit/reference
```

Then inside the development Docker environment:

```sh
g++ -std=c++23 -O3 -DNDEBUG -Wall -Wextra -Wpedantic -Ibuild/audit/reference/include benchmarks/core_probe.cpp build/audit/reference/src/database.cpp build/audit/reference/src/resp_parser.cpp -o build/audit/core-before
g++ -std=c++23 -O3 -DNDEBUG -Wall -Wextra -Wpedantic -Iinclude benchmarks/core_probe.cpp src/database.cpp src/resp_parser.cpp -o build/audit/core-after
python3 benchmarks/run_core_probe.py build/audit/core-before build/audit/core-after benchmarks/results/new-core-comparison
```

Use unsanitized Release code for these timing/allocation probes. Run correctness/sanitizer checks separately. See [the engineering audit](../../../docs/engineering_audit.md) for interpretation and limitations.
