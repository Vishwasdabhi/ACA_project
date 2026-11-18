"""Run the configured experiments in independent predictor processes."""
import argparse
import concurrent.futures
import hashlib
import json
import os
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def run(task):
    binary, path, warmup, measure, label, args = task
    cmd = [binary, args[0], path, *args[1:], "--warmup", str(warmup)]
    if measure is not None:
        cmd += ["--measure", str(measure)]
    proc = subprocess.run(cmd, capture_output=True, text=True)
    if proc.returncode:
        raise RuntimeError(f"{path.name} / {label}: {proc.stderr.strip()} ({proc.returncode})")
    row = json.loads(proc.stdout)
    return dict(workload=path.name.split(".champsim.trace")[0].split(".trace")[0],
                configuration=label, **row)


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--binary", type=Path, default=ROOT / "build" / ("predictor.exe" if os.name == "nt" else "predictor"))
    p.add_argument("--traces", type=Path, default=ROOT / "benchmarks/sample")
    p.add_argument("--out", type=Path, required=True)
    p.add_argument("--warmup", type=int, default=0)
    p.add_argument("--measure", type=int)
    p.add_argument("--jobs", type=int, default=1)
    p.add_argument("--suite", choices=["comparison", "all"], default="all")
    a = p.parse_args()
    if a.warmup < 0 or (a.measure is not None and a.measure < 0) or a.jobs < 1:
        p.error("invalid interval or worker count")
    specs = json.loads((ROOT / "configs/experiments.json").read_text())
    if a.suite == "comparison":
        specs = {name: specs[name] for name in ("TAGE-SC-L", "LLBP", "LLBP-X")}
    paths = sorted([*a.traces.glob("*.trace"), *a.traces.glob("*.trace.gz")])
    labels = [p.name.split(".champsim.trace")[0].split(".trace")[0] for p in paths]
    if not paths or len(labels) != len(set(labels)):
        p.error("expected uniquely named .trace or .trace.gz files in --traces")
    traces = []
    for path in paths:
        with path.open("rb") as f:
            traces.append(dict(file=path.name, sha256=hashlib.file_digest(f,"sha256").hexdigest()))
    tasks = [(a.binary.resolve(), path, a.warmup, a.measure, label, args)
             for path in paths for label, args in specs.items()]
    with concurrent.futures.ThreadPoolExecutor(max_workers=a.jobs) as pool:
        rows = list(pool.map(run, tasks))
    a.out.mkdir(parents=True, exist_ok=True)
    bundle = dict(traces=traces, configurations=specs, warmup=a.warmup, measure=a.measure, rows=rows)
    with tempfile.NamedTemporaryFile("w", encoding="utf-8", dir=a.out, delete=False) as f:
        json.dump(bundle, f, indent=2, allow_nan=False)
        f.write("\n")
    Path(f.name).replace(a.out / "runs.json")
    print(f"{len(rows)} completed runs in {a.out / 'runs.json'}")


if __name__ == "__main__":
    main()
