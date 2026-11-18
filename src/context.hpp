#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <list>
#include <stdexcept>
#include <vector>

namespace study {
struct ContextId {
    uint16_t directory = 0;
    uint16_t shallow = 0;
    bool deep = false;
};

// Shifts wrap at the 14-bit CD width in the reference hash. The CTT
// retains two additional hash bits to give 10 index and 6 tag bits.
class RollingContext {
    std::array<uint64_t, 64> pcs{};
    std::array<ContextId, 4> delay{};
    size_t head = 0, slot = 0;
public:
    ContextId current{}, upcoming{};
    explicit RollingContext(bool initiallyDeep = false) {
        current.deep = upcoming.deep = initiallyDeep;
        delay.fill(current);
    }
    void push(uint64_t pc) {
        head = (head + 63) % 64;
        pcs[head] = pc;
    }
    uint16_t hash(unsigned depth, unsigned shift) const {
        uint64_t value = 0;
        for (unsigned i = 0; i < depth; ++i)
            value ^= pcs[(head + i) % 64] << ((shift * i) % 14);
        return static_cast<uint16_t>(value);
    }
    void select(unsigned depth, unsigned shift, uint16_t shallow) {
        upcoming = {static_cast<uint16_t>(hash(depth, shift) & 0x3fff), shallow, depth == 64};
        current = delay[slot];
        delay[slot] = upcoming;
        slot = (slot + 1) % delay.size();
    }
};

class ContextTable {
    struct Entry { uint16_t id; bool deep = false; unsigned evidence = 0; };
    using Set = std::list<Entry>;
    std::vector<Set> sets;
    unsigned ways, threshold;
    Entry* lookup(uint16_t id) {
        auto& set = sets[id & 1023];
        auto it = std::find_if(set.begin(), set.end(), [id](auto& e){ return e.id == id; });
        if (it == set.end()) return nullptr;
        set.splice(set.begin(), set, it);
        return &set.front();
    }
public:
    uint64_t promotions = 0, reversions = 0;
    ContextTable(unsigned capacity, unsigned limit) : sets(1024), ways(capacity / 1024), threshold(limit) {
        if (capacity % 1024 || ways < 1 || ways > 64 || limit == 0 || limit > 7)
            throw std::invalid_argument("CTT requires 1..64 ways x 1024 sets and a switch limit of 1..7");
    }
    bool deep(uint16_t id) {
        auto* e = lookup(id);
        return e && e->deep;
    }
    void track(uint16_t id) {
        if (lookup(id)) return;
        auto& set = sets[id & 1023];
        if (set.size() == ways) set.pop_back();
        set.push_front({id});
    }
    void observe(uint16_t id, bool longHistory) {
        auto* e = lookup(id);
        if (!e) return;
        if (longHistory == e->deep) {
            if (e->evidence) --e->evidence;
        } else if (e->evidence == threshold) {
            e->deep = !e->deep;
            e->evidence = 0;
            if (e->deep) ++promotions; else ++reversions;
        } else {
            ++e->evidence;
        }
    }
};

inline constexpr std::array<int,16> originalBanks{6,10,13,14,15,16,17,18,19,20,22,24,26,28,32,36};
inline constexpr std::array<int,16> shallowBanks{2,6,9,10,11,12,13,14,15,16,17,18,19,20,21,22};
inline constexpr std::array<int,16> deepBanks{12,13,14,15,16,17,18,19,20,21,22,24,26,28,32,36};
inline const auto& historyBanks(bool split, bool deep) {
    return split ? (deep ? deepBanks : shallowBanks) : originalBanks;
}
}
