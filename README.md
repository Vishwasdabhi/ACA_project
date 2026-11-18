# LLBP-X branch prediction study

A C++20 trace simulator for the HPCA 2026 paper *The Last-Level Branch Predictor Revisited*. It compares the authors’ 64 KiB TAGE-SC-L core, original fixed-depth LLBP, and a paper-guided implementation of LLBP-X. All three consume the same ChampSim instruction records through the CBP prediction/update interface.

A fixed context depth creates two costs. Hard branches can overflow a 16-pattern set, while simple branches must relearn the same pattern in many contexts. LLBP-X monitors pressure, chooses between two and 64 unconditional branch PCs per context, and changes the 16 eligible history banks with that choice.

## Build and run

Requirements are a C++20 compiler, CMake 3.20+, Ninja, zlib development files and Python 3.11+. The plotting step also needs matplotlib.

On Windows, install the MSYS2 UCRT64 packages shown below, then double-click **Run LLBP-X.bat**. It builds the predictor, runs the tests and prints a prediction summary for the bundled offline sample. From PowerShell, you can run `./run.ps1`. To compare predictors on downloaded traces, use `./run.ps1 -Full -Traces path\to\trace-folder`.

On Linux, install the packages below and run `./run.sh` from the project folder. This builds the predictor, runs the tests and executes the bundled sample. To compare predictors on downloaded traces, run `./run.sh --full path/to/trace-folder`.

On Ubuntu 24.04 or newer, install dependencies and activate a Python environment.

```sh
sudo apt install build-essential cmake ninja-build zlib1g-dev python3 python3-venv
python3 -m venv .venv
. .venv/bin/activate
```

On Windows, open an MSYS2 UCRT64 shell and install the compiler, build tools and zlib.

```sh
pacman -S --needed mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja mingw-w64-ucrt-x86_64-zlib
```

Put a native Windows Python 3.11+ installation with pip on that shell's PATH. Keep the UCRT64 shell open for the build and runs so the compiler and zlib DLL directories remain available.

To build manually, run these commands from the repository root with a single-configuration CMake generator.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
./build/predictor llbpx benchmarks/sample/loops.trace.gz
python scripts/run_experiments.py --out results/local-sample
python -m pip install -r requirements.txt
python scripts/generate_results.py results/local-sample
```

Use `python3` if that is your Python 3 command. For MSYS2, add `-G Ninja` to the configure command. The runner accepts `--binary PATH` for another build layout. The simulator writes one JSON object per run. The bundled loop fixture has 6,145 instructions and 2,048 conditional branches. Its checked-in outputs provide an end-to-end example.

## Experiments

Rebuild the published prefix comparison, ablation, fixed-depth and sensitivity sweeps:

```sh
python scripts/fetch_traces.py --out benchmarks/external/prefix --prefix 500000
python scripts/run_experiments.py --traces benchmarks/external/prefix --warmup 100000 --measure 400000 --out results/local-prefix --jobs 4
python scripts/generate_results.py results/local-prefix
```

The fourteen prefixes yielded 29,322 TAGE-SC-L misses, 29,272 LLBP misses and 29,354 LLBP-X misses. The arithmetic mean of per-workload MPKI reductions was −1.98% for LLBP-X. The paper reports +12.1% for its longer windows. Commands for full traces, aggregation definitions and the research report are linked below.

The complete Whiskey file was also measured after 100M instructions of warm-up. Over the remaining 137.378M instructions, LLBP-X reduced MPKI by 3.50% and original LLBP by 3.08%. In total, the project includes 216 measured runs and 18 generated figures. All three test suites passed in release, clean-source and undefined-behavior-checked builds. All 196 prefix runs also matched the checked build exactly. These results include the TAGE usefulness training fix verified on November 18, 2026, and supersede the earlier measurements. [Validation record](reports/validation.md)

![Conditional MPKI on fourteen server trace prefixes](results/server-prefix/mpki.png)

| Directory | Contents |
|---|---|
| `src/`, `vendor/` | Trace driver, shared LLBP implementation, adaptive policy and attributed predictor sources |
| `tests/`, `benchmarks/sample/` | Architecture and simulator tests, offline fixture |
| `scripts/`, `configs/` | Trace acquisition, experiment matrix, plotting, dataset checksums |
| `results/` | Machine-readable runs, per-workload tables, summaries and figures |
| `docs/`, `reports/` | Architecture, implementation notes, replication instructions and evaluation |

[Architecture](docs/architecture.md) · [Implementation and artifact differences](docs/implementation.md) · [Experiments](docs/experiments.md) · [Limitations](docs/limitations.md) · [Research report](reports/study.md) · [Per-workload results](results/server-prefix/comparison.csv)

David Schall, Mária Ďuračková and Boris Grot. *The Last-Level Branch Predictor Revisited*. 32nd IEEE International Symposium on High-Performance Computer Architecture, 2026. The original paper, large external traces and compiled executables are excluded from the distribution. [Authors’ implementation](https://github.com/dhschall/LLBP-X) · [Attribution and source revision](NOTICE.md)
