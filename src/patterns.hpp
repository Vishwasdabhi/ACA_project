#pragma once
#include "context.hpp"
#include <cstdlib>
#include "bpmodels/components/counters.h"

namespace study {
struct Pattern {
    int tag = -1;
    int8_t counter = 0;
    unsigned selector = 0;
    bool confident() const { return std::abs(center(counter)) > 1; }
};

struct PatternSet {
    std::array<Pattern,16> patterns{};
    unsigned replacement = 0;
    int confident = 0;

    Pattern* match(unsigned ordinal, int tag) {
        unsigned start = ordinal & ~3u;
        for (unsigned i = start; i < start + 4; ++i) {
            auto& p = patterns[i];
            if (p.tag == tag && p.selector == ordinal % 4) return &p;
        }
        return nullptr;
    }
    void allocate(unsigned ordinal, int tag, bool taken) {
        if (match(ordinal, tag)) return;
        auto first = patterns.begin() + (ordinal & ~3u);
        auto end = first + 4;
        auto victim = std::find_if(first, end, [](auto& p){ return p.tag < 0; });
        if (victim == end) {
            // Oldest wins equal-confidence ties. New entries move to the front.
            victim = end - 1;
            for (auto it = end; it != first;) {
                --it;
                if (std::abs(center(it->counter)) < std::abs(center(victim->counter))) victim = it;
            }
            confident -= victim->confident();
        }
        std::move_backward(first, victim, victim + 1);
        *first = {tag, static_cast<int8_t>(taken ? 0 : -1), ordinal % 4};
    }
    void train(Pattern& p, bool taken, int replacementBits) {
        bool was = p.confident();
        ctrupdate(p.counter, taken, 3);
        if (was != p.confident()) {
            confident += p.confident() ? 1 : -1;
            ctrupdate(replacement, p.confident(), replacementBits);
        }
    }
};
}
