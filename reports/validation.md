# Validation record

End-to-end verification was completed on November 18, 2026 with GCC 13.2.0 (MSYS2 UCRT64), CMake 4.4.5, Ninja 1.13.2, zlib 1.3, Python 3.12.4 and matplotlib 3.11.2 on Windows.

## Defect found and corrected

Review identified a training defect when a correct TAGE prediction overrides an incorrect LLBP match. The usefulness field is stored in `int8_t` but represents an unsigned one-bit value. Passing it to the signed prediction-counter overload capped it at zero. The corrected path explicitly increments up to `(1 << uwidth) - 1`, matching the intended usefulness semantics. A targeted regression test failed before the fix and passes afterward.

All 216 saved experiments were rerun after this correction. It changed 54 of the 196 prefix rows and both LLBP variants in each longer Whiskey window; the sample results and all TAGE-SC-L baseline rows remained unchanged. The regenerated tables, 18 figures, README and research report supersede earlier results. In the longest Whiskey window, corrected LLBP-X records 855,597 misses versus 886,639 for TAGE-SC-L, a 3.501% reduction. The fourteen-workload prefix mean remains negative at −1.977%.

## Build checks

| Check | Outcome |
|---|---|
| Release build | Passed |
| Architecture CTest suite | Passed |
| Simulator CTest suite | Passed |
| Acquisition CTest suite | Passed |
| Fresh Debug build with undefined-behavior traps and standard-library assertions | All three suites passed |
| Full prefix matrix with undefined-behavior traps | All 196 completed and matched release JSON rows exactly |
| Clean-source distribution copy | Configured and built from scratch, all three suites passed |
| Clean-source sample matrix | All 14 result rows and input hashes matched the saved bundle |
| Saved experiment reruns | All 216 completed, including both longer Whiskey windows |
| Trace identity and measurement counts | SHA-256 hashes checked; independent decoding matched instruction and conditional-branch totals in all four bundles |
| Result audit | All 216 JSON/CSV rows agree; counts, accuracy and MPKI arithmetic checked |
| Python script compilation | Passed |
| Figure generation | All 18 regenerated from corrected run bundles; representative comparison and ablation figures visually checked |
| Distribution audit | 72 release files, local Markdown links resolved, external traces and build products excluded |

The installed MinGW toolchain lacks the separately linked UBSan runtime. The checked build used `-O1 -D_GLIBCXX_ASSERTIONS -fsanitize=undefined -fsanitize-undefined-trap-on-error -Wall -Wextra` and completed without a trap. Legacy warnings remain in the vendored predictor, including unused parameters, signed/unsigned comparisons and format specifiers in diagnostics not invoked by this driver. AddressSanitizer and Linux builds have not been run in this environment.

## Architecture tests

The C++ suite exercises shifted context hashes, modulo-14 shifting, wraparound, the four-update PCID/CCID delay and finite-tag collisions. It checks CTT cold misses, qualification, counter hysteresis, promotion, reversion, six-way collisions and LRU eviction. Pattern checks cover tag/selector agreement, weak and confident counters, bucket overflow, victim selection and independent buckets. Integrated predictor tests verify longest matching bank selection, late-prefetch suppression, six-tick installation, rejected-range votes in both directions, normal prediction/training qualification at seven confident patterns, directory eviction invalidation of both PB and pending requests, and TAGE usefulness training after rejecting an incorrect LLBP match.

## Simulator tests

The Python suite covers all three predictor entry points using empty, always-taken, never-taken and mixed traces. It checks deterministic results, warm-up partitioning, exact instruction counts, accuracy and MPKI arithmetic, conditional totals, allocations and PB participation. An additional mixed-register trace includes high 64-bit PCs, conditional branches, direct and indirect calls, returns and indirect jumps; raw and gzip input produce identical results. Missing files, partial records, missing taken-target lookahead, truncated gzip streams, insufficient intervals, unsupported predictors and invalid options must fail.

The acquisition suite verifies ordered range assembly, published-checksum validation, unexpected-range rejection, prefix lookahead and atomic preservation of existing output on a failed extraction. Actual online acquisition succeeded for all fourteen prefixes and for the checksum-verified full Whiskey file.

## Release scope

These checks validate the runnable trace simulator and its saved experiments. They do not establish cycle-for-cycle equivalence to the authors' implementation, reproduce the paper's fourteen-workload long-window aggregate, or verify its full-system speedup. The model differences are documented in [implementation notes](../docs/implementation.md) and the remaining evaluation gaps in [limitations](../docs/limitations.md).

The public tree contains source, a small generated test fixture, configurations, documentation, saved numeric output and figures. Build directories and external traces are ignored. The licensed paper remains outside the project. The repository is initialized on `main`. Publication still requires the owner to create a remote, review the source and attribution, commit the files and push.
