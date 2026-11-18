#pragma once
#include "bpmodels/tage/tage_scl.h"
#include "context.hpp"
#include "patterns.hpp"
#include <deque>
#include <memory>
#include <optional>
#include "bpmodels/components/cache.h"

namespace study {
struct Config {
    bool extended = false;
    unsigned depth = 8; // zero selects adaptive depth
    bool split = false;
    unsigned entries = 6144, historyThreshold = 232, switchLimit = 7;
};
struct Events {
    uint64_t providers = 0, allocations = 0, rangeDrops = 0, promotions = 0, reversions = 0;
};

class Predictor final : public LLBP::TageSCL {
    friend struct PredictorTest;
    Config config;
    RollingContext rcr;
    std::optional<ContextTable> ctt;
    BaseCache<uint64_t, PatternSet> store{14*1024,7};
    struct BufferEntry { bool locked = false; };
    BaseCache<uint64_t, BufferEntry> buffer{64,4};
    struct Request { uint16_t id; int ready; };
    std::deque<Request> pending;
    std::vector<FoldedHistoryFast> fold1, fold2;
    Events counts;
    int hitBank = 0, hitTag = 0;
    unsigned hitOrdinal = 0;
    int8_t hitCounter = 0;
    bool supplying = false;
    int tag(uint64_t pc, int bank);
    void prefetch();
    void install(uint16_t id, bool prefetched);
    PatternSet& ensureSet(uint16_t id);

    bool predict(uint64_t pc) override;
    unsigned chooseProvider() override;
    int allocate(int bank, uint64_t pc, bool taken) override;
    void updateTables(uint64_t pc, bool taken, bool prediction) override;
    void updateGHist(bool bit) override;
    bool isUseful(bool taken) override { return !hitBank && TageBase::isUseful(taken); }
    bool isNotUseful(bool taken) override { return !hitBank && TageBase::isNotUseful(taken); }
public:
    explicit Predictor(Config cfg);
    void TrackOtherInst(uint64_t pc, OpType op, bool taken, uint64_t target) override;
    void UpdatePredictor(uint64_t pc, bool taken, bool predicted, uint64_t target) override;
    void tick() override;
    Events events() const;
};
}
