"""Sequential, matched Redis/MiniRedis benchmark. No third-party Python dependencies."""
import argparse,csv,hashlib,itertools,json,os,platform,socket,subprocess,sys,tempfile,time
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/"tests/integration"))
from resp_client import Client,frame,reply

def proc_stats(pid):
    fields=Path(f"/proc/{pid}/stat").read_text().split()
    cpu=(int(fields[13])+int(fields[14]))/os.sysconf("SC_CLK_TCK")
    rss=int(Path(f"/proc/{pid}/statm").read_text().split()[1])*os.sysconf("SC_PAGE_SIZE")
    return cpu,rss

def benchmark(command,pid):
    cpu0,rss=proc_stats(pid); start=time.monotonic()
    with tempfile.TemporaryFile() as out,tempfile.TemporaryFile() as err:
        p=subprocess.Popen(command,stdout=out,stderr=err)
        try:
            while p.poll() is None:
                if time.monotonic()-start>120: raise TimeoutError("benchmark repetition exceeded 120 seconds")
                _,sample=proc_stats(pid); rss=max(rss,sample); time.sleep(.01)
        finally:
            if p.poll() is None:
                p.terminate()
                try: p.wait(timeout=5)
                except subprocess.TimeoutExpired: p.kill(); p.wait()
        elapsed=time.monotonic()-start; cpu1,sample=proc_stats(pid); rss=max(rss,sample)
        out.seek(0); raw=out.read().decode(); err.seek(0); stderr=err.read().decode()
        if p.returncode: raise RuntimeError((command,raw,stderr))
    rows=list(csv.reader(raw.splitlines()))
    values=None
    for row in rows:
        if len(row)>=8:
            try: values=list(map(float,row[1:8]))
            except ValueError: continue
    if values is None: raise ValueError(raw)
    return dict(rps=values[0],avg_ms=values[1],min_ms=values[2],p50_ms=values[3],p95_ms=values[4],p99_ms=values[5],max_ms=values[6],cpu_seconds=cpu1-cpu0,cpu_percent=(cpu1-cpu0)/elapsed*100,sampled_peak_rss_bytes=rss,wall_seconds=elapsed,stdout=raw,stderr=stderr)

def run(a):
    destination=Path(a.output)
    if destination.exists() and any(destination.iterdir()):
        raise ValueError("output directory is not empty; use a new path to preserve measurements")
    binary=Path(a.binary).resolve()
    binary_sha256=hashlib.sha256(binary.read_bytes()).hexdigest()
    destination.mkdir(parents=True,exist_ok=True)
    source=hashlib.sha256()
    for f in sorted([*Path("src").glob("*.cpp"),*Path("include/miniredis").glob("*.hpp")]):source.update(f.read_bytes())
    env={"platform":platform.platform(),"architecture":platform.machine(),"cpu_count":os.cpu_count(),"cpuinfo":Path("/proc/cpuinfo").read_text(),"memory":Path("/proc/meminfo").read_text(),"compiler":subprocess.check_output(["g++","--version"],text=True),"redis":subprocess.check_output(["redis-server","--version"],text=True),"benchmark":subprocess.check_output(["redis-benchmark","--version"],text=True),"compile_flags":"not inferred from executable; record build command separately","containerized":Path("/.dockerenv").exists(),"source_sha256":source.hexdigest(),"settings":vars(a),"latency_note":"redis-benchmark pipeline latency semantics; samples within a pipeline are correlated","rss_note":"maximum process RSS sampled every 10 ms; not an exact allocation peak","cpu_note":"server user+system CPU delta; short runs have coarse clock-tick resolution"}
    # A custom --binary may not match the working tree or its Release flags.
    env["source_sha256_note"]="working-tree source digest; not proof of the supplied binary's source"
    env["binary_sha256"]=binary_sha256
    env["binary_path"]=str(binary)
    (destination/"environment.json").write_text(json.dumps(env,indent=2))
    configs=list(itertools.product([1,10,50,100],[0,16,64,1024],[1,16,64])) if a.matrix=="full" else [(1,1024,64)] if a.matrix=="latency" else [(1,64,1),(50,64,1),(50,64,16),(100,1024,64)]
    output=(destination/"runs.jsonl").open("w")
    try:
      for ci,(clients,payload,pipeline) in enumerate(configs):
        # Alternate server order across configurations to reduce ordering bias.
        engines=["redis","miniredis"] if ci%2==0 else ["miniredis","redis"]
        for engine in engines:
          with tempfile.TemporaryDirectory() as temp:
            with socket.socket() as sock: sock.bind(("127.0.0.1",0));port=sock.getsockname()[1]
            command=(["redis-server","benchmarks/redis.conf","--port",str(port),"--dir",temp] if engine=="redis" else [a.binary,"--port",str(port)])
            with tempfile.TemporaryFile() as log:
              server=subprocess.Popen(command,stdout=log,stderr=log)
              try:
                for _ in range(200):
                  try: client=Client(port);break
                  except OSError:
                    if server.poll() is not None: raise RuntimeError("benchmark server failed")
                    time.sleep(.01)
                else: raise RuntimeError("benchmark server startup timed out")
                value=b"x"*payload
                for k in range(a.keys): assert client.call("SET",f"bench:{k:012d}",value)==(b"+",b"OK")
                for k in range(a.keys): assert client.call("GET",f"bench:{k:012d}")==value
                for workload in ("SET","GET_HIT","GET_MISS"):
                  args=(["SET","bench:__rand_int__",value.decode()] if workload=="SET" else ["GET","bench:__rand_int__" if workload=="GET_HIT" else "missing:__rand_int__"])
                  base=["redis-benchmark","-h","127.0.0.1","-p",str(port),"--csv","-c",str(clients),"-P",str(pipeline),"-r",str(a.keys)]
                  warm=base+["-n",str(min(2000,a.requests))]+args
                  benchmark(warm,server.pid)
                  for rep in range(a.repetitions):
                    cmd=base+["-n",str(a.requests)]+args
                    result=benchmark(cmd,server.pid)
                    result.update(engine=engine,clients=clients,payload=payload,pipeline=pipeline,workload=workload,repetition=rep+1,command=cmd)
                    output.write(json.dumps(result)+"\n");output.flush()
                client.close()
              finally:
                server.terminate();server.wait(timeout=5)
                log.seek(0)
                (destination/f"server-{engine}-c{clients}-b{payload}-p{pipeline}.log").write_bytes(log.read())
        print(f"Benchmark config {ci+1}/{len(configs)} complete: clients={clients} bytes={payload} pipeline={pipeline}",flush=True)
    finally: output.close()

if __name__=="__main__":
    p=argparse.ArgumentParser();p.add_argument("--binary",default="build/release/miniredis-server");p.add_argument("--output",default="benchmarks/results/final");p.add_argument("--matrix",choices=["full","quick","latency"],default="full");p.add_argument("--requests",type=int,default=10000);p.add_argument("--keys",type=int,default=1000);p.add_argument("--repetitions",type=int,default=5)
    a=p.parse_args()
    if a.requests<1 or not 1<=a.keys<=100000 or a.repetitions<5:p.error("positive requests, 1–100000 keys, and at least five repetitions required")
    run(a)
