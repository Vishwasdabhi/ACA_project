#include "predictor.hpp"
#include "trace.hpp"
#include <charconv>
#include <iomanip>
#include <limits>
#include <set>

namespace {
using namespace study;
uint64_t number(std::string_view value) {
    uint64_t result;
    auto [end, error] = std::from_chars(value.data(), value.data()+value.size(), result);
    if (error != std::errc{} || end != value.data()+value.size())
        throw std::invalid_argument("invalid unsigned integer: " + std::string(value));
    return result;
}

struct Options {
    std::string model;
    Config config;
    uint64_t warmup = 0, measure = UINT64_MAX;
};
Options options(int argc, char** argv) {
    Options opt;
    opt.model = argv[1];
    bool tage = opt.model == "tage", original = opt.model == "llbp";
    if (!tage && !original && opt.model != "llbpx") throw std::invalid_argument("unknown predictor");
    Config& c = opt.config;
    c.extended = !tage && !original;
    c.depth = c.extended ? 0 : 8;
    c.split = c.extended;
    std::set<std::string> seen;
    for (int i = 3; i < argc; i += 2) {
        std::string key = argv[i];
        if (i + 1 == argc || !seen.insert(key).second) throw std::invalid_argument("missing or duplicate option: " + key);
        auto n = number(argv[i+1]);
        if (key == "--warmup") opt.warmup = n;
        else if (key == "--measure") opt.measure = n;
        else {
            if (n > UINT32_MAX) throw std::invalid_argument("option too large: " + key);
            if (key == "--depth" && !tage && (n == 2 || n == 8 || n == 64 || (!n && c.extended))) c.depth = n;
            else if (key == "--split" && c.extended && n <= 1) c.split = n;
            else if (key == "--ctt" && c.extended) c.entries = n;
            else if (key == "--switch" && c.extended) c.switchLimit = n;
            else if (key == "--hth" && c.extended && n > 0 && n <= 3000) c.historyThreshold = n;
            else throw std::invalid_argument("invalid option for " + opt.model + ": " + key);
        }
    }
    if (c.depth && (seen.contains("--ctt") || seen.contains("--switch") || seen.contains("--hth")))
        throw std::invalid_argument("CTT options require adaptive depth");
    if (c.depth == 8 && c.split) throw std::invalid_argument("split histories require depth 2, 64 or adaptive");
    return opt;
}

int run(const Options& opt, const char* path) {
    Trace trace(path);
    std::unique_ptr<BasePredictor> model;
    Predictor* llbp = nullptr;
    if (opt.model == "tage") model = std::make_unique<LLBP::TageSCL64k>();
    else {
        auto p = std::make_unique<Predictor>(opt.config);
        llbp = p.get();
        model = std::move(p);
    }
    uint64_t warm = 0, instructions = 0, conditional = 0, misses = 0, skipped = 0;
    Events before;
    auto current = trace.read();
    while (current && (warm < opt.warmup || instructions < opt.measure)) {
        auto next = trace.read();
        auto [pc, type, taken] = *current;
        bool roi = warm == opt.warmup;
        if (roi) ++instructions; else ++warm;
        if (type == OPTYPE_OP) ++skipped;
        else {
            if (taken && !next) throw std::runtime_error("final taken branch requires a successor instruction for its target");
            uint64_t target = taken ? next->pc : 0;
            if (taken || skipped > 8) model->tick();
            skipped = 0;
            if (type == OPTYPE_JMP_DIRECT_COND) {
                bool predicted = model->GetPrediction(pc);
                model->UpdatePredictor(pc, taken, predicted, target);
                if (roi) {
                    ++conditional;
                    misses += predicted != taken;
                }
            } else model->TrackOtherInst(pc, type, taken, target);
        }
        if (!roi && warm == opt.warmup && llbp) before = llbp->events();
        current = next;
    }
    if (warm < opt.warmup || (opt.measure != UINT64_MAX && instructions != opt.measure))
        throw std::runtime_error("trace ended before the requested interval");
    Events e = llbp ? llbp->events() : Events{};
    const auto& c = opt.config;
    double backing = llbp ? 515 : 0;
    if (c.extended && !c.depth) backing += (224.0 + 142.0 + c.entries*1.5)/1024;
    std::cout << std::setprecision(14)
              << "{\"model\":\"" << opt.model << "\",\"warmup\":" << warm
              << ",\"instructions\":" << instructions << ",\"conditional\":" << conditional
              << ",\"correct\":" << conditional-misses << ",\"incorrect\":" << misses
              << ",\"accuracy_pct\":" << (conditional ? std::to_string(100.0*(conditional-misses)/conditional) : "null")
              << ",\"mpki\":" << (instructions ? std::to_string(1000.0*misses/instructions) : "null")
              << ",\"backing_kib\":" << backing << ",\"total_kib\":" << 64 + backing
              << ",\"depth\":" << (llbp ? c.depth : 0) << ",\"split\":" << c.split
              << ",\"ctt_entries\":" << (c.extended && !c.depth ? c.entries : 0)
              << ",\"hth\":" << c.historyThreshold << ",\"switch_limit\":" << c.switchLimit
              << ",\"pb_providers\":" << e.providers-before.providers
              << ",\"accepted_allocations\":" << e.allocations-before.allocations
              << ",\"range_drops\":" << e.rangeDrops-before.rangeDrops
              << ",\"promotions\":" << e.promotions-before.promotions
              << ",\"reversions\":" << e.reversions-before.reversions << "}\n";
    return 0;
}
}

int main(int argc, char** argv) {
    if (argc < 3) {
        std::cerr << "Usage: predictor {tage|llbp|llbpx} TRACE [--warmup N] [--measure N] "
                     "[--depth 0|2|8|64] [--split 0|1] [--ctt N] [--hth N] [--switch N]\n";
        return 2;
    }
    try { return run(options(argc,argv), argv[2]); }
    catch (const std::exception& error) { std::cerr << error.what() << '\n'; return 1; }
}
