#pragma once
#include "utils/common.h"
#include <array>
#include <optional>
#include <zlib.h>

namespace study {
struct Instruction {
    uint64_t pc;
    OpType type;
    bool taken;
};
class Trace {
    gzFile input;
public:
    explicit Trace(const char* path);
    ~Trace();
    Trace(const Trace&) = delete;
    Trace& operator=(const Trace&) = delete;
    std::optional<Instruction> read();
};
}
