import collections,csv,json,statistics,sys
from pathlib import Path
root=Path(sys.argv[1] if len(sys.argv)>1 else "benchmarks/results/final")
groups=collections.defaultdict(list)
for line in (root/"runs.jsonl").read_text().splitlines():
    r=json.loads(line);groups[(r["engine"],r["workload"],r["clients"],r["payload"],r["pipeline"])].append(r)
with (root/"summary.csv").open("w") as f:
    w=csv.writer(f);w.writerow(["engine","workload","clients","payload","pipeline","repetitions","median_rps","min_rps","max_rps","median_p50_ms","median_p95_ms","median_p99_ms","median_cpu_percent","max_sampled_rss_bytes"])
    for key,rows in sorted(groups.items()):
        rates=[r["rps"] for r in rows]
        w.writerow([*key,len(rows),statistics.median(rates),min(rates),max(rates),*[statistics.median(r[k] for r in rows) for k in ("p50_ms","p95_ms","p99_ms","cpu_percent")],max(r["sampled_peak_rss_bytes"] for r in rows)])
print(f"Summarized {sum(map(len,groups.values()))} runs into {root}/summary.csv")
