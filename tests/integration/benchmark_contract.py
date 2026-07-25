"""Protect measurement provenance without running a performance workload in CI."""
import importlib.util
import subprocess
import sys
import tempfile
from pathlib import Path
from types import SimpleNamespace

root=Path(__file__).resolve().parents[2]
script=root/"benchmarks/run_benchmark.py"
spec=importlib.util.spec_from_file_location("benchmark_runner",script)
runner=importlib.util.module_from_spec(spec)
spec.loader.exec_module(runner)
with tempfile.TemporaryDirectory() as temp:
    evidence=Path(temp)/"runs.jsonl"
    evidence.write_text("retained evidence\n")
    try:
        runner.run(SimpleNamespace(output=temp,binary="does-not-exist"))
        raise AssertionError("existing benchmark evidence would be overwritten")
    except ValueError as error:
        assert "not empty" in str(error)
    assert evidence.read_text()=="retained evidence\n"
    result=subprocess.run([sys.executable,str(script),"--keys","100001","--output",temp],capture_output=True)
    assert result.returncode!=0 and b"100000" in result.stderr
print("Benchmark contract: preserve evidence and reject incomparable key capacity passed")
