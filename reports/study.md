# LLBP-X implementation and evaluation

## Research question

The Last-Level Branch Predictor moves most of its pattern capacity behind a small, fast pattern buffer. It groups patterns by a rolling hash of unconditional branches. A fixed grouping can waste capacity in opposite ways. Difficult branches overflow their pattern sets, while predictable branches replicate their useful patterns in many contexts. LLBP-X dynamically varies context depth to respond to that imbalance.

The paper proposes two depths, W=2 and W=64, selected by a context tracking table. Seven confident patterns qualify a context for history tracking. Long allocation histories favor the deeper grouping. Shallow contexts use the first 16 TAGE banks and deep contexts the last 16. The paper reports a mean 12.1% MPKI reduction over 64 KiB TAGE-SC-L across fourteen workloads and approximately 1% full-system speedup. [Schall, Ďuračková and Grot, HPCA 2026](https://doi.org/10.1109/HPCA68181.2026.11408567)

## Implementation

The project integrates the authors' TAGE-SC-L core and CBP interface into a shared implementation of LLBP and LLBP-X. This preserves the baseline's bank hashing, allocation policy, statistical corrector and loop predictor. The project adds explicit range maps, reversible CTT adaptation, instruction-exact trace processing, configurable ablations and automated measurements.

The paper and public artifact differ in several operational details. The shared model uses the paper's D=4 and six-tick access, implements both switch directions, and applies range restrictions before a context has a CTT entry. The X ablations retain a common tag hash and SC arbitration. Counter boundary choices, retained artifact behavior, baseline correctness fixes and host-independent storage estimates are documented alongside the code. [Implementation decisions](../docs/implementation.md)

## Experimental setup

The main matrix uses prefixes from all fourteen server workloads in the authors' Zenodo record. Each run warms for 100,000 instructions and measures 400,000. Fourteen configurations cover the main comparison, fixed context depths, depth/range ablations, CTT capacity and switching thresholds. The offline sample adds fourteen functional runs.

Whiskey was also evaluated over two longer windows. The first uses 10M warm-up and 15M measurement. The second uses 100M warm-up and all 137,378,000 remaining instructions in the verified full file. Its total length is 237,378,000 instructions. An attempted 100M+200M run failed at EOF and contributes no result. The authors' driver can wrap input. These measurements use one pass through recorded instructions.

All 216 successful experiment rows are saved. They were rerun on November 18, 2026 after correcting TAGE usefulness training when TAGE overrides an incorrect LLBP match. These measurements supersede the previous results. Conditional accuracy uses the conditional-branch count. MPKI uses every measured instruction. The main summary is an arithmetic mean of per-workload percentage reductions. Input SHA-256 hashes and exact command parameters accompany every result bundle. [Reproduction commands and configuration matrix](../docs/experiments.md)

## Fourteen-workload prefix comparison

The three primary configurations each measured 5.6M instructions and 714,773 conditional branches across workloads.

| Predictor | Incorrect predictions | Mean MPKI | Mean per-workload reduction |
|---|---:|---:|---:|
| TAGE-SC-L | 29,322 | 5.236071 | 0.000% |
| LLBP | 29,272 | 5.227143 | −4.660% |
| LLBP-X | 29,354 | 5.241786 | −1.977% |

The total miss counts are nearly equal. Their per-workload percentages vary considerably because each workload receives equal weight. Tomcat has only 17 baseline misses. Three additional misses under LLBP-X give a 17.65% regression for that workload. Merced improves by 3.31%, TPCC by 1.63% and Wikipedia by 1.88%. The measured baseline MPKI ranges from 0.0425 to 11.6725, whereas the paper's Table I ranges from 0.26 to 5.38. The prefixes cover substantially different training conditions and phases.

![Per-workload MPKI reductions](../results/server-prefix/reduction.png)

The four-way ablation holds X tag construction and arbitration constant. Fixed shallow depth with the original bank list gives −3.876% mean reduction. Fixed shallow depth with short histories gives −2.082%. Dynamic depth with the original bank list gives −3.580%, and the combined X design gives −1.977%. History selection accounts for most of the change in these short runs. Dynamic adaptation contributes only a small change, with 21 promotions and seven reversions during the measured intervals.

![Depth and range ablation](../results/server-prefix/ablation.png)

The 4K, 6K and 8K CTT runs produce identical prediction and adaptation statistics on these prefixes. The experiment does not distinguish those capacities. Hth=112 gives −1.847%, Hth=37 gives −1.872%, and Hth=1,444 gives −2.082%. Reducing the switch limit from seven to three increases transitions to 61 promotions and 40 reversions, with a mean reduction of −1.984%. Longer workload windows and additional phases are needed to assess general sensitivity. [All prefix measurements](../results/server-prefix/comparison.csv)

## Longer Whiskey windows

| Window | Predictor | Conditional branches | Incorrect | MPKI | Reduction |
|---|---|---:|---:|---:|---:|
| 10M warm-up, 15M measured | TAGE-SC-L | 2,190,793 | 77,954 | 5.196933 | 0.000% |
| Same window | LLBP | 2,190,793 | 76,500 | 5.100000 | 1.865% |
| Same window | LLBP-X | 2,190,793 | 76,714 | 5.114267 | 1.591% |
| 100M warm-up, 137.378M measured | TAGE-SC-L | 21,678,330 | 886,639 | 6.454010 | 0.000% |
| Same window | LLBP | 21,678,330 | 859,299 | 6.254997 | 3.084% |
| Same window | LLBP-X | 21,678,330 | 855,597 | 6.228050 | 3.501% |

The longer measurement produces a positive reduction for both LLBP designs. X makes 3,702 fewer misses than original LLBP in the final window. X records 953 promotions and 901 reversions, demonstrating ongoing adaptation after warm-up. The shorter window still favors original LLBP. A single workload cannot establish the benefit across all fourteen applications.

![Long-window Whiskey comparison](../results/whiskey-full/mpki.png)

## Comparison with the paper

The fourteen-workload prefix mean of −1.98% differs from the paper's +12.1%. The full-file Whiskey result provides +3.50% on one workload. A claim that these reproduce the paper's aggregate is unsupported by the measured intervals.

Several concrete differences affect comparability. The prefix warm-up is 1,000 times shorter than the paper's trace warm-up. The full Whiskey measurement is 137.378M instructions and stops at EOF. Its baseline MPKI of 6.454 also differs from the paper's 5.38 for Whiskey. The simulator uses a branch-based timing approximation, while the paper also evaluates an integrated pipeline. The artifact fixes and explicit hysteresis interpretation introduce additional implementation differences. These factors require controlled follow-up measurements to separate their effects.

No IPC or full-system speedup was measured. The paper's approximately 1% speedup remains a reference value. The required gem5 front-end patches, server system images and full-system workload setup were unavailable in this workspace. [Execution-driven evaluation route and limitations](../docs/experiments.md)

## Storage and validation

The hardware-capacity figures use the paper's rounded backing-store estimates. Original LLBP is approximately 515 KiB plus the 64 KiB baseline. Default X adds 9.36 KiB, giving approximately 588.36 KiB including the baseline. These figures express modeled capacity. C++ containers and debug metadata occupy additional host memory.

Release, clean-source and undefined-behavior-checked builds passed all three test suites. All 196 prefix runs were repeated under the checked build and matched release output exactly. The clean-source sample matrix matched all fourteen saved rows. An independent decoder verified the measured instruction and conditional-branch counts against the hashed input files. Architecture tests include both context transitions, range rejection with continued voting, pressure qualification, pattern overflow, prefetch eviction and TAGE usefulness training. [Validation record](validation.md)

## Conclusion

The project provides a runnable implementation and a reproducible comparison framework. Measurements confirm that the adaptive policy is active in both directions, and that its effectiveness depends on the workload interval. The observed results support further evaluation of warm-up, switching overhead and phase selection. Completing the fourteen-workload long-window study and an execution-driven evaluation would test the paper's aggregate accuracy and speedup claims.
