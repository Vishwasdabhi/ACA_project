"""Fetch full Zenodo traces or reproducible instruction prefixes (one lookahead)."""
import argparse
import gzip
import hashlib
import json
from concurrent.futures import ThreadPoolExecutor
import tempfile
import time
from pathlib import Path
from urllib.request import Request, urlopen

WORKLOADS = (
    "nodeapp-nodeapp", "mwnginxfpm-wiki", "benchbase-tpcc", "benchbase-twitter",
    "benchbase-wikipedia", "dacapo-kafka", "dacapo-spring", "dacapo-tomcat",
    "renaissance-finagle-chirper", "renaissance-finagle-http", "charlie.1006518",
    "delta.507252", "merced.467915", "whiskey.426708",
)
RECORD = "https://zenodo.org/records/13133243/files/"


def download_full(filename, dest, metadata):
    size = metadata["bytes"]
    digest = hashlib.md5(usedforsecurity=False)
    step = 4 << 20
    api = f"https://zenodo.org/api/records/13133243/files/{filename}/content"
    def part(start):
        end = min(start + step, size) - 1
        req = Request(api + f"?part={start}", headers={"Range": f"bytes={start}-{end}"})
        for attempt in range(3):
            try:
                with urlopen(req, timeout=60) as remote:
                    if remote.headers.get("Content-Range") != f"bytes {start}-{end}/{size}":
                        raise ValueError("Zenodo returned an unexpected byte range")
                    chunk = remote.read(end-start+2)
                    if len(chunk) != end-start+1:
                        raise OSError("incomplete Zenodo range")
                return chunk
            except OSError:
                if attempt == 2:
                    raise
                time.sleep(2 ** attempt)
    with ThreadPoolExecutor(max_workers=4) as pool:
        for batch in range(0, size, 4 * step):
            for chunk in pool.map(part, range(batch, min(batch+4*step,size), step)):
                digest.update(chunk)
                dest.write(chunk)
    if digest.hexdigest() != metadata["md5"]:
        raise ValueError("full trace failed the Zenodo checksum")


def fetch(name, out, prefix, local_source=None):
    filename = name + ".champsim.trace.gz"
    target = out / (name + ".trace.gz" if prefix else filename)
    url = RECORD + filename + "?download=1"
    if prefix:
        # A bounded range avoids downloading an entire multi-GB gzip member.
        # Attach the range to the query too, for caches that key only on URL.
        bound = max(1024 * 1024, prefix * 12)
        request = Request(url + f"&prefix={prefix}", headers={"Range": f"bytes=0-{bound-1}"})
    with tempfile.NamedTemporaryFile(dir=out, delete=False) as tmp:
        path = Path(tmp.name)
    try:
        with path.open("wb") as dest:
            if prefix:
                source = local_source.open("rb") if local_source else urlopen(request, timeout=90)
                with source as remote, gzip.GzipFile(fileobj=remote) as src, gzip.GzipFile(
                        filename="", mode="wb", fileobj=dest, mtime=0) as gz:
                    remaining = (prefix + 1) * 64
                    while remaining:
                        chunk = src.read(min(remaining, 1 << 20))
                        if not chunk:
                            raise ValueError("trace too short")
                        gz.write(chunk)
                        remaining -= len(chunk)
            else:
                manifest = Path(__file__).resolve().parents[1] / "configs/zenodo.json"
                download_full(filename, dest, json.loads(manifest.read_text())[filename])
        with path.open("rb") as stream:
            digest = hashlib.file_digest(stream, "sha256").hexdigest()
        path.replace(target)
        return dict(file=target.name, source=url, prefix=prefix, sha256=digest)
    finally:
        path.unlink(missing_ok=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--prefix", type=int, default=0, help="instructions; zero downloads full files")
    parser.add_argument("--from-file", type=Path, help="extract one workload prefix from a local gzip stream")
    parser.add_argument("workloads", nargs="*", help="defaults to all fourteen workloads")
    args = parser.parse_args()
    if args.prefix < 0 or set(args.workloads) - set(WORKLOADS):
        parser.error("invalid workload or prefix")
    if args.from_file and (len(args.workloads) != 1 or not args.prefix):
        parser.error("--from-file needs one named workload and a positive --prefix")
    args.out.mkdir(parents=True, exist_ok=True)
    for name in args.workloads or WORKLOADS:
        for attempt in range(3):
            try:
                info = fetch(name, args.out, args.prefix, args.from_file)
                break
            except OSError:
                if attempt == 2:
                    raise
                time.sleep(2 ** attempt)
        (args.out / (name + ".json")).write_text(json.dumps(info, indent=2) + "\n")
        print(name, info["sha256"], flush=True)


if __name__ == "__main__":
    main()
