# Running experiments

The offline fixture and the authors’ fourteen public server workloads use the conventional 64-byte little-endian ChampSim instruction format. Each record contains an eight-byte PC, branch flags, two destination and four source register IDs, and six eight-byte memory operands. The original server traces include user and kernel instructions. The register IDs for the stack pointer, flags and instruction pointer are 6, 25 and 26 respectively. [Dataset and individual file metadata](https://zenodo.org/records/13133243)

## Windows and measurements

The sample runs from cold state to EOF. The prefix experiment requests 500,000 instructions plus one successor record per file, then uses 100,000 warm-up and 400,000 measurement instructions. Recreate both with the README commands. `runs.json` records input SHA-256 hashes, configuration arguments and the warm-up and measurement intervals. Compression metadata can affect a file hash when regenerating a prefix on another platform. Full downloads are independently verified against Zenodo’s published size/ranges and MD5.

Run one predictor with explicit parameters:

```sh
./build/predictor llbpx benchmarks/external/prefix/nodeapp-nodeapp.trace.gz --warmup 100000 --measure 400000 --ctt 4096 --hth 112 --switch 7
```

Run the paper’s trace windows with the complete dataset (about 22.35 GiB compressed). Supply one or more workload names to the download script to stage a subset. Point the runner at a directory containing only the desired traces.

```sh
python scripts/fetch_traces.py --out benchmarks/external/full
python scripts/run_experiments.py --traces benchmarks/external/full --warmup 100000000 --measure 200000000 --suite comparison --jobs 4 --out results/local-full
python scripts/generate_results.py results/local-full
```

Omit `--suite comparison` for all fourteen configurations. `--jobs` bounds independent predictor processes. An absent or too-short trace is an error. Each process starts with empty predictor state and trains continuously. ROI counters exclude warm-up. Runs never use future outcomes for prediction. The successor PC supplies the resolved taken target during update.

The published Whiskey file contains 237,378,000 instructions. A single pass therefore cannot supply the 300M total instructions in the command above. Omitting `--measure` measures the remaining trace after warm-up. The authors' driver can wrap a trace. This driver requires sufficient recorded instructions for an explicit interval.

Reproduce the two additional Whiskey comparisons by downloading the complete file into its own directory, extracting the shorter prefix, and running:

```sh
python scripts/fetch_traces.py --out benchmarks/external/whiskey-full whiskey.426708
python scripts/fetch_traces.py --out benchmarks/external/whiskey25m --prefix 25000000 --from-file benchmarks/external/whiskey-full/whiskey.426708.champsim.trace.gz whiskey.426708
python scripts/run_experiments.py --traces benchmarks/external/whiskey25m --warmup 10000000 --measure 15000000 --suite comparison --jobs 3 --out results/local-whiskey25m
python scripts/generate_results.py results/local-whiskey25m
python scripts/run_experiments.py --traces benchmarks/external/whiskey-full --warmup 100000000 --suite comparison --jobs 3 --out results/local-whiskey-full
python scripts/generate_results.py results/local-whiskey-full
```

## Metrics and tables

Conditional accuracy = 100 × correct / conditional. Conditional branch MPKI = 1,000 × incorrect / all measured instructions. Reduction = 100 × (1 − candidate misses / baseline misses) for equal instruction windows. Positive reduction indicates fewer misses. Empty denominators produce JSON null or blank CSV fields. The summary reports the arithmetic mean across defined per-workload percentages and how many were defined. A low-miss workload can have a large percentage swing from a small change in miss count.

- `runs.json` is the raw bundle.
- `comparison.csv` has one row per workload and configuration, including conditional, correct, incorrect, accuracy, MPKI, reduction, capacities, accepted allocations, range drops and switches.
- `summary.csv` gives the unweighted means and total depth transitions during measurement.
- `mpki.png`, `reduction.png` and `storage.png` cover the three main predictors. The full matrix also yields `ablation.png`, `depth.png` and `sensitivity.png`.

## Experimental controls

| Question | Configurations |
|---|---|
| Main comparison | TAGE-SC-L, original LLBP, paper-configured LLBP-X |
| Fixed context depth | Original LLBP at W=2, 8 and 64 with its original bank list |
| Adaptive depth alone | X fixed W2 and X adaptive uniform, both using the original 16-bank list |
| Range selection | X adaptive uniform and LLBP-X, both with a trainable CTT |
| Depth × range interaction | The above plus X W2 short, which always uses the first 16 banks |
| CTT capacity | 4, 6 and 8 ways at 1,024 sets |
| Voting and hysteresis | Hth=37, 112, 232 and 1,444 bits. Switch limits of three and seven |

## Optional gem5 route

The authors’ separate gem5 port targets v25.1.0.0. Their `scripts/setup_gem5.sh` and `scripts/run_all_gem5.sh` build and run the syscall-emulation example on Linux. The HPCA full-system setup used v25.0.0.0 with speculative-history and decoupled-front-end patches, server images, 200M warm-up and 300M measured instructions. The four Google workloads are trace-only. A syscall-emulation example cannot supply that comparison. No gem5 IPC or speedup measurements are included here. [Pinned gem5 integration and commands](https://github.com/dhschall/LLBP-X/tree/68e1caec1c3d490ab4b7244b5b44dd41468d70a5#gem5-simulation)
