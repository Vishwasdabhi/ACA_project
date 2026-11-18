# Prediction architecture

TAGE looks for tagged matches at increasing lengths of global history. The longest match ordinarily supplies the direction. A weak counter can yield to an alternate bank or bimodal prediction. The 64 KiB CBP-5 design also uses a loop predictor and a statistical corrector (SC), which combines signed votes based on global, local, path and iteration histories. The driver resolves each dynamic conditional branch before fetching the next one.

## Original LLBP

The rolling context register (RCR) hashes a window of eight unconditional branch PCs. A context directory (CD) identifies which of 14 × 1,024 pattern sets reside in the pattern store (PS). The cache near the predictor is the 64-entry pattern buffer (PB). An unconditional branch triggers a lookup for the upcoming context. Four unconditional branches later that identifier becomes current. A prefetched set can then answer a conditional prediction without waiting for the backing store.

A set contains four buckets of four entries. Its address implies the bucket, so a pattern needs a 13-bit tag, a two-bit history selector and a three-bit signed direction counter. The predictor selects the longest matching bank and compares it with the TAGE provider. LLBP wins a tie. In original LLBP a supplying PB prediction overrides the statistical correction. An allocation starts weakly in the observed direction. Replacement favors confident patterns within a bucket and confident sets within the directory.

## Dynamic depth and history selection

```mermaid
flowchart LR
    UB[Unconditional branch PC] --> RCR[Rolling context register]
    RCR --> S[Shallow hash]
    RCR --> D[Deep hash]
    S --> CTT[Context tracking table]
    CTT --> M[Select depth and context ID]
    S --> M
    D --> M
    M --> CD[Context directory]
    CD --> PS[Pattern store]
    PS -->|six timing ticks| PB[Pattern buffer]
    M -->|four unconditional branches later| PB
    PB -->|seven confident patterns| CTT
    PB --> A[Compare matching bank with TAGE]
    TAGE[TAGE-SC-L core] --> A
    A --> SC[Loop predictor and statistical corrector]
```

A CTT miss selects W=2. A PB set containing seven confident entries qualifies its shallow context for tracking. The table has 1,024 sets and six ways with LRU replacement. On each successful TAGE bank allocation for a tracked context, a history longer than 232 bits votes for deep mode. A shorter or equal history votes for shallow mode. Consistent evidence must accumulate before either transition. After a switch, the new context hashes select a different distribution of pattern sets. Patterns are never copied between those sets. A CTT eviction restores the default depth on a subsequent lookup.

In shallow mode, the first 16 of the 21 active TAGE banks are eligible (6–232 bits). Deep mode uses the last 16 (37–3,000 bits). Some banks share a history length and differ in hash. Each group of four consecutive eligible banks shares one bucket. A vote is counted even when the active range rejects its allocation. That ordering lets a shallow context learn that it repeatedly needs histories it cannot store. LLBP-X passes the combined PB/TAGE decision into the loop predictor and SC. See Sections II-C, V-B/C and VI and Figures 3, 10 and 11 of the cited paper. [Reference and attribution](../NOTICE.md)
