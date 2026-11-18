# Traces

`sample/loops.trace.gz` is a deterministic functional fixture with repeated PCs, calls, returns, both conditional outcomes and nonbranches. Regenerate with `python scripts/make_sample.py benchmarks/sample/loops.trace.gz` from the project root. Its dynamic PC sequence is synthetic. It is intended for build verification.

Place external files under the git-ignored `benchmarks/external/` directory. Use `scripts/fetch_traces.py --help` for selecting individual workloads or prefix lengths. [Trace format, acquisition and measurement windows](../docs/experiments.md)
