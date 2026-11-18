// Register-based branch classification follows the authors' ChampSim reader.
#include "trace.hpp"
#include <algorithm>
#include <stdexcept>

namespace study {
Trace::Trace(const char* path) : input(gzopen(path, "rb")) {
    if (!input) throw std::runtime_error(std::string("cannot open trace ") + path);
    gzbuffer(input, 256 * 1024);
}
Trace::~Trace() { gzclose(input); }

std::optional<Instruction> Trace::read() {
    std::array<unsigned char,64> bytes;
    int n = gzread(input, bytes.data(), bytes.size());
    int error = Z_OK;
    const char* message = gzerror(input, &error);
    if (error != Z_OK && error != Z_STREAM_END) throw std::runtime_error(message);
    if (n == 0) return {};
    if (n != 64) throw std::runtime_error("partial 64-byte ChampSim instruction");
    uint64_t pc = 0;
    for (int i = 0; i < 8; ++i) pc |= uint64_t(bytes[i]) << (8*i);
    if (bytes[8] > 1 || bytes[9] > 1) throw std::runtime_error("invalid ChampSim branch flags");
    Instruction inst{pc, OPTYPE_OP, false};
    if (!bytes[8]) return inst;
    auto has = [&](int first, int last, int reg) {
        return std::find(bytes.begin()+first, bytes.begin()+last, reg) != bytes.begin()+last;
    };
    bool wip = has(10,12,26), wsp = has(10,12,6);
    bool rip = has(12,16,26), rsp = has(12,16,6), flags = has(12,16,25);
    bool other = std::any_of(bytes.begin()+12,bytes.begin()+16, [](int r){
        return r && r != 6 && r != 25 && r != 26;
    });
    if (!wip) return inst;
    if (!rsp && !flags) inst.type = other ? OPTYPE_JMP_INDIRECT_UNCOND : OPTYPE_JMP_DIRECT_UNCOND;
    else if (!rsp && rip && !wsp && flags && !other) inst.type = OPTYPE_JMP_DIRECT_COND;
    else if (rsp && rip && wsp && !flags) inst.type = other ? OPTYPE_CALL_INDIRECT_UNCOND : OPTYPE_CALL_DIRECT_UNCOND;
    else if (rsp && !rip && wsp) inst.type = OPTYPE_RET_UNCOND;
    inst.taken = inst.type == OPTYPE_JMP_DIRECT_COND ? bytes[9] : inst.type != OPTYPE_OP;
    return inst;
}
}
