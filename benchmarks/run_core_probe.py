"""Alternate two prebuilt Release core probes and retain all repetitions."""
import argparse
import collections
import hashlib
import json
import platform
import statistics
import subprocess
from pathlib import Path


def run(before, after, output):
    destination=Path(output)
    destination.mkdir(parents=True,exist_ok=True)
    if any(destination.iterdir()):
        raise ValueError("use an empty output directory to preserve measurements")
    binaries={"before":Path(before).resolve(),"after":Path(after).resolve()}
    metadata={"platform":platform.platform(),"binaries":{name:{"path":str(path),"sha256":hashlib.sha256(path.read_bytes()).hexdigest()} for name,path in binaries.items()},"method":"two batches of seven repetitions per variant; reverse execution order in second batch; counted scalar operator new calls, not process RSS"}
    (destination/"environment.json").write_text(json.dumps(metadata,indent=2)+"\n")
    grouped=collections.defaultdict(list)
    for batch,order in enumerate((("before","after"),("after","before")),1):
        for variant in order:
            result=subprocess.run([str(binaries[variant])],capture_output=True,text=True,check=True)
            with (destination/f"{variant}.jsonl").open("a") as file:
                for line in result.stdout.splitlines():
                    row=json.loads(line);row["batch"]=batch
                    file.write(json.dumps(row)+"\n")
                    grouped[(variant,row["workload"])].append(row)
    summary=[]
    for (variant,workload),rows in sorted(grouped.items()):
        times=[r["elapsed_ns"]/r["operations"] for r in rows]
        counts=[r["allocations"]/r["operations"] for r in rows]
        summary.append(dict(variant=variant,workload=workload,repetitions=len(rows),median_ns_per_operation=statistics.median(times),min_ns_per_operation=min(times),max_ns_per_operation=max(times),allocations_per_operation=statistics.median(counts)))
    (destination/"summary.json").write_text(json.dumps(summary,indent=2)+"\n")
    print(json.dumps(summary,indent=2))


if __name__=="__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("before");parser.add_argument("after");parser.add_argument("output")
    args=parser.parse_args()
    run(args.before,args.after,args.output)
