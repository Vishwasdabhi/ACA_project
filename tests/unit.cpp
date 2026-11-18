#include "predictor.hpp"
#include <iostream>
#define CHECK(expr) do { if (!(expr)) throw std::runtime_error(#expr); } while (false)

namespace study {
struct PredictorTest {
    static void tageUsefulnessAfterRejectedPattern() {
        Predictor model(Config{.extended=true, .depth=0, .split=true});
        constexpr uint64_t pc = 0x42d7;
        model.GetPrediction(pc);
        auto& tageEntry = model.getEntry(36);
        tageEntry.tag = model.GTAG[36];
        tageEntry.ctr = 3;
        tageEntry.u = 0;
        auto& set = model.ensureSet(0);
        set.allocate(15, model.tag(pc,22), false);
        const bool predicted = model.GetPrediction(pc);
        CHECK(model.hitBank == 22 && model.HitBank == 36 && !model.supplying);
        model.UpdatePredictor(pc, true, predicted, pc+4);
        CHECK(tageEntry.u == 1);
        model.GetPrediction(pc);
        model.UpdatePredictor(pc, true, predicted, pc+4);
        CHECK(tageEntry.u == 1);
    }
    static void predictionPath() {
        Predictor model(Config{.extended=true, .depth=0, .split=true});
        constexpr uint64_t pc = 0x42d7;
        auto& set = model.ensureSet(0);
        set.allocate(0, model.tag(pc,2), false);
        set.allocate(15,model.tag(pc,22), true);
        model.GetPrediction(pc);
        CHECK(model.hitBank==22 && model.hitCounter==0 && model.supplying);
        model.buffer.erase(0);
        model.prefetch();
        for (int i=0;i<5;++i) model.tick();
        model.GetPrediction(pc);
        CHECK(!model.hitBank && !model.supplying);
        model.tick();
        model.GetPrediction(pc);
        CHECK(model.hitBank==22);

        // A rejected long bank in a tracked shallow context still votes.
        model.ctt->track(0);
        for (int i=0;i<8;++i) {
            model.GetPrediction(pc);
            CHECK(model.allocate(36,pc,true)>0);
        }
        CHECK(model.ctt->deep(0) && model.events().rangeDrops==8);
        model.rcr.current.deep=true;
        for (int i=0;i<8;++i) {
            model.GetPrediction(pc);
            CHECK(model.allocate(2,pc,false)>0);
        }
        CHECK(!model.ctt->deep(0) && model.events().rangeDrops==16);
    }
    static void pressureAndEviction() {
        Predictor model(Config{.extended=true, .depth=0, .split=true});
        constexpr uint64_t pc = 0x42d7;
        auto& set = model.ensureSet(0);
        for (unsigned i = 0; i < 6; ++i) {
            set.patterns[i] = {5000+static_cast<int>(i), 1, i%4};
        }
        set.confident = 6;
        set.allocate(15, model.tag(pc,22), true);
        auto predicted = model.GetPrediction(pc);
        CHECK(model.supplying);
        model.UpdatePredictor(pc,true,predicted,pc+4);
        CHECK(set.confident == 7);
        for (int i=0;i<8;++i) model.ctt->observe(0,true);
        CHECK(model.ctt->deep(0));

        // Fill one directory set, then evict its oldest equally ranked context.
        for (int i=1;i<7;++i) model.ensureSet(i*2048);
        model.buffer.erase(2048);
        model.rcr.upcoming.directory=2048;
        model.prefetch();
        CHECK(!model.pending.empty());
        model.ensureSet(7*2048);
        CHECK(!model.store.exists(2048));
        CHECK(!model.buffer.exists(2048) && model.pending.empty());
        CHECK(model.store.exists(0)); // The confident context survived.
    }
};
}

int main() {
    using namespace study;
    RollingContext r;
    r.push(3); r.push(5);
    CHECK(r.hash(2,1) == (5 ^ 6));
    r.select(2,1,r.hash(2,1));
    auto expected = r.upcoming;
    for (unsigned i=0; i<4; ++i) {
        CHECK(r.current.directory == 0);
        r.push(100+i); r.select(64,1,r.hash(2,1));
    }
    CHECK(r.current.directory == expected.directory);
    CHECK(r.current.shallow == expected.shallow);
    CHECK(!r.current.deep && r.upcoming.deep);
    for (int i=0;i<64;++i) r.push(0);
    CHECK(r.hash(64,1)==0);
    r.push(16384);
    r.select(2,1,r.hash(2,1));
    CHECK(r.upcoming.directory == 0 && r.upcoming.shallow != 0);

    ContextTable t(6144,7);
    for (int i=0;i<8;++i) t.observe(0,true);
    CHECK(!t.deep(0));
    t.track(0);
    for (int i=0;i<7;++i) t.observe(0,true);
    CHECK(!t.deep(0));
    t.observe(0,false); t.observe(0,true);
    CHECK(!t.deep(0));
    t.observe(0,true);
    CHECK(t.deep(0) && t.promotions == 1);
    for (int i=0;i<7;++i) t.observe(0,false);
    CHECK(t.deep(0));
    t.observe(0,false);
    CHECK(!t.deep(0) && t.reversions == 1);
    for (int i=0;i<6;++i) {
        t.track(i*1024);
        for (int j=0;j<8;++j) t.observe(i*1024,true);
    }
    CHECK(t.deep(0));
    t.track(6144);
    CHECK(t.deep(0) && !t.deep(1024));
    CHECK(historyBanks(true,false).front()==2 && historyBanks(true,false).back()==22);
    CHECK(historyBanks(true,true).front()==12 && historyBanks(true,true).back()==36);
    CHECK(historyBanks(false,true)==originalBanks);

    PatternSet s;
    s.allocate(1,100,true);
    auto* p = s.match(1,100);
    CHECK(p && !p->confident() && !s.match(2,100));
    s.train(*p,true,3);
    CHECK(s.confident==1 && s.replacement==1);
    for (int tag=0;tag<8;++tag) s.allocate(0,tag,false);
    CHECK(s.match(1,100) && !s.match(0,0) && s.match(0,7));
    s.allocate(4,1,false);
    CHECK(!s.match(0,1) && s.match(4,1));
    p=s.match(1,100);
    s.train(*p,false,3);
    CHECK(s.confident==0 && s.replacement==0);
    PredictorTest::predictionPath();
    PredictorTest::pressureAndEviction();
    PredictorTest::tageUsefulnessAfterRejectedPattern();
    std::cout << "RCR, CTT, history ranges and pattern replacement passed\n";
}
