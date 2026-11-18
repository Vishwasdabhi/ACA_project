# Attribution

The vendored C++ baseline comes from David Schall and the EASE lab's trace artifact at commit `68e1caec1c3d490ab4b7244b5b44dd41468d70a5`. Their TAGE-SC-L implementation derives from André Seznec's CBP-5 submission. The folded-history code credits Stephen Pruett. The CBP operation types retain the Samsung Austin Semiconductor copyright. Original MIT notices are preserved in the source and in `vendor/LICENSE`. [Pinned artifact](https://github.com/dhschall/LLBP-X/tree/68e1caec1c3d490ab4b7244b5b44dd41468d70a5)

The predictor integration in `src/predictor.cpp` adapts the authors’ arbitration, training and prefetch behavior. The instruction reader uses their ChampSim register classification. The CTT, shared LLBP implementation, experiment controls, tests, reporting and driver are project additions. See `docs/implementation.md` for changes relative to the pinned source.

The external workload files are hosted by the authors. The download manifest identifies them by filename, byte length and published MD5. Only the generated sample trace is distributed here. [Zenodo record](https://zenodo.org/records/13133243)

Schall, D., Ďuračková, M. and Grot, B. “The Last-Level Branch Predictor Revisited.” IEEE International Symposium on High Performance Computer Architecture (HPCA), 2026. [Paper DOI](https://doi.org/10.1109/HPCA68181.2026.11408567)
