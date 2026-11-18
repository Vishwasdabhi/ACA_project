// Prediction arbitration, allocation and prefetch behavior adapted from David
// Schall and EASE lab's LLBP models. See vendor/LICENSE and NOTICE.md.
#include "predictor.hpp"

namespace study {
Predictor::Predictor(Config cfg) : TageSCL(LLBP::TSCL64kCfgDefault), config(cfg), rcr(cfg.depth == 64) {
    if (cfg.depth != 0 && cfg.depth != 2 && cfg.depth != 8 && cfg.depth != 64)
        throw std::invalid_argument("depth must be adaptive, 2, 8 or 64");
    if (!cfg.depth) ctt.emplace(cfg.entries, cfg.switchLimit);
    if (!cfg.extended) {
        for (int bank = 1; bank <= nhist; ++bank) {
            int length = m[bank] + (bank % 2 ? 0 : 2);
            fold1.emplace_back(ghr, length, 13);
            fold2.emplace_back(ghr, length, 12);
        }
    }
}

int Predictor::tag(uint64_t pc, int bank) {
    if (config.extended) return (gtag(pc, bank) ^ (gindex(pc, bank) << 2)) & 8191;
    return (pc ^ fold1[bank-1].value ^ (fold2[bank-1].value << 1)) & 8191;
}

void Predictor::updateGHist(bool bit) {
    TageBase::updateGHist(bit);
    for (auto& f : fold1) f.update();
    for (auto& f : fold2) f.update();
}

void Predictor::TrackOtherInst(uint64_t pc, OpType op, bool taken, uint64_t target) {
    TageSCL::TrackOtherInst(pc, op, taken, target);
    rcr.push(pc);
    unsigned shift = config.extended ? 1 : 2;
    auto shallow = rcr.hash(2, shift);
    unsigned depth = config.depth;
    if (ctt) depth = ctt->deep(shallow) ? 64 : 2;
    rcr.select(depth, shift, shallow);
    prefetch();
}

void Predictor::prefetch() {
    auto id = rcr.upcoming.directory;
    if (buffer.exists(id)) {
        buffer.touch(id);
        return;
    }
    if (store.exists(id) && std::none_of(pending.begin(), pending.end(),
                                        [id](auto r){ return r.id == id; }))
        pending.push_back({id, ticks + 6});
}

void Predictor::install(uint16_t id, bool prefetched) {
    if (auto* victim = buffer.getVictim(id); victim && victim->locked && !prefetched) return;
    buffer.insert(id)->locked = prefetched;
}

void Predictor::tick() {
    TageBase::tick();
    if (!pending.empty() && pending.front().ready <= ticks) {
        install(pending.front().id, true);
        pending.pop_front();
    }
}

PatternSet& Predictor::ensureSet(uint16_t id) {
    if (auto* set = store.get(id)) return *set;
    auto& ways = store.getSet(id);
    ways.sort([](auto& a, auto& b){ return a.second.replacement > b.second.replacement; });
    if (store.getVictim(id)) {
        auto evicted = ways.back().first;
        buffer.erase(evicted);
        std::erase_if(pending, [evicted](auto r){ return r.id == evicted; });
    }
    auto* set = store.insert(id);
    install(id, false);
    return *set;
}

bool Predictor::predict(uint64_t pc) {
    basePredict(pc);
    hitBank = 0;
    auto id = rcr.current.directory;
    if (auto* entry = buffer.get(id)) {
        entry->locked = false;
        auto* set = store.get(id);
        const auto& banks = historyBanks(config.split, rcr.current.deep);
        for (int i = 15; i >= 0; --i) {
            int key = tag(pc, banks[i]);
            if (auto* p = set->match(i, key)) {
                hitBank = banks[i];
                hitTag = key;
                hitOrdinal = i;
                hitCounter = p->counter;
                break;
            }
        }
    }
    supplying = hitBank != 0;
    if (supplying) {
        base_pred = hitCounter >= 0;
        baseConf = compConf(hitCounter, 3);
    }
    tage_provider = BASE;
    tagePredict(pc);
    tage_scl_pred = tage_pred;
    scl_provider = tage_provider;
    SCLPredict(pc);
    provider = scl_provider;
    if (supplying) {
        ++counts.providers;
        if (!config.extended) {
            provider = BASE;
            return hitCounter >= 0;
        }
    }
    return tage_scl_pred;
}

unsigned Predictor::chooseProvider() {
    if (hitBank >= HitBank) {
        AltBank = 0;
        altConf = baseConf;
        alttaken = base_pred;
        return BASE;
    }
    supplying = false;
    base_pred = BIM > 1;
    baseConf = (BIM == 0 || BIM == 3) ? HighConf : LowConf;
    if (!AltBank) {
        alttaken = base_pred;
        altConf = baseConf;
    }
    return TageBase::chooseProvider();
}

int Predictor::allocate(int bank, uint64_t pc, bool taken) {
    int result = TageBase::allocate(bank, pc, taken);
    if (result <= 0) return result;
    const auto ctx = rcr.current;
    if (ctt) ctt->observe(ctx.shallow, unsigned(m[bank]) > config.historyThreshold);
    const auto& banks = historyBanks(config.split, ctx.deep);
    auto pos = std::find(banks.begin(), banks.end(), bank);
    if (pos == banks.end()) {
        ++counts.rangeDrops;
        return result;
    }
    ensureSet(ctx.directory).allocate(static_cast<unsigned>(pos - banks.begin()), tag(pc, bank), taken);
    ++counts.allocations;
    return result;
}

void Predictor::updateTables(uint64_t pc, bool taken, bool predicted) {
    int start = HitBank;
    bool allocateMore = tage_pred != taken;
    if (supplying) {
        HitBank = hitBank;
    } else if (HitBank) {
        if (tageConf == LowConf && LongestMatchPred == taken) allocateMore = false;
        updateChooser(taken);
    }
    allocateTables(allocateMore && HitBank < nhist ? 1 + nnn : 0, pc, taken);
    HitBank = start;

    bool trainBase = false;
    if (supplying) {
        // A same-bucket allocation can evict the predicted entry on resolution.
        auto* set = store.get(rcr.current.directory);
        if (auto* p = set->match(hitOrdinal, hitTag)) {
            set->train(*p, taken, config.extended ? 3 : 2);
            if (ctt && set->confident >= 7) ctt->track(rcr.current.shallow);
        }
        trainBase = (hitCounter >= 0) != taken && compConf(hitCounter, 3) == LowConf;
    } else {
        trainBase = tageUpdate(pc, taken);
        if (hitBank && HitBank && LongestMatchPred == taken && (hitCounter >= 0) != taken
            && HitEntry->u < (1 << uwidth) - 1)
            ++HitEntry->u;
    }
    if (trainBase) baseUpdate(pc, taken, predicted);
    SCLUpdate(pc, taken, predicted);
}

void Predictor::UpdatePredictor(uint64_t pc, bool taken, bool predicted, uint64_t target) {
    TageBase::UpdatePredictor(pc, taken, predicted, target);
    if (taken != predicted) {
        pending.clear();
        prefetch();
    }
}

Events Predictor::events() const {
    auto e = counts;
    if (ctt) {
        e.promotions = ctt->promotions;
        e.reversions = ctt->reversions;
    }
    return e;
}
}
