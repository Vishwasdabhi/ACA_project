#pragma once
#include <cassert>
#include <cstdint>
#include <cstdio>

// [PPM, page 4] Discusses how to build a low latency FoldedHistory register
struct HistoryRegisterFast {
   public:
    const uint32_t size;
    uint32_t head;

    uint8_t* history;
    long long history_l;

    ~HistoryRegisterFast() { delete[] history; }
    HistoryRegisterFast(const HistoryRegisterFast&) = delete;
    HistoryRegisterFast& operator=(const HistoryRegisterFast&) = delete;

    HistoryRegisterFast(uint32_t s)
        : size(s)
    {
        history = new uint8_t[size]();

        for (uint32_t i = 0; i < size; ++i) {
            history[i] = false;
        }
        history_l = 0;

        head = 0;
    }

    void push(bool p) {
        head--;
        history[head & (size - 1)] = p;
        history_l = (history_l << 1) + (p & 0x1);
    }

    inline bool operator[](const uint32_t i) {
        return history[(head + i) & (size - 1)];
    }

    void print() {
        printf("History");
        for (uint32_t i = 0; i < size; ++i) {
            printf("%d, ", (bool)history[(head - i) % size]);
        }
        printf("\n");
    }

    long long getHistory() { return history_l; }

    uint32_t getSize() { return size; }
};


class FoldedHistoryFast {
   private:
    const uint32_t inputWidth;   // size of emulated history register
    const uint32_t outputWidth;  // size of folded register
    const uint32_t
        maxOutputWidth;  // first width register is set to. Used to calc size.
    const int32_t remainder;
    HistoryRegisterFast& ghr;  // Reference to global history register


   public:
    int32_t value;

    FoldedHistoryFast(HistoryRegisterFast& g, uint32_t iw, uint32_t ow)
        : inputWidth(iw),
          outputWidth(ow),
          maxOutputWidth(ow),
          remainder(iw % ow),
          ghr(g)
    {
        // using a 32-bit integer as register
        //  -need an extra bit, so max is 31 bits...
        assert(outputWidth < 32);
        assert(outputWidth != 0);
        value = 0;
    }

    // Expectation is that FoldedHistory push is called
    //   after HistoryRegister push
    void update() {



        // // Shift in new bit
        // value = (value << 1) | ghr[0];

        // // Get bit to shift out from Global History
        // value = value ^ ghr[inputWidth] << outputWidth;

        // // Fold and mask
        // value = value ^ (value >> outputWidth);
        // value = value & ((1 << outputWidth) - 1);




        // input bit most recent shifted into ghr
        bool inBit = ghr[0];

        // Shift in bit
        value = (value << 1) | (inBit ? 0x01 : 0x00);







        // Fold shifted-out bit in
        value = value ^ (value >> outputWidth);
        value = value & ((1 << outputWidth) - 1);

        // Get bit to shift out from Global History
        bool outputBit = ghr[inputWidth];
        int32_t outputValue = (outputBit) ? (0x01 << (remainder)) : 0x0;

        // Shift out bit
        value = value ^ outputValue;
    }

    inline int32_t get() { return value; }

    void reset() { value = 0; }

    uint32_t getSize() { return maxOutputWidth; }
};








// utility class for index computation
// this is the cyclic shift register for folding
// a long global history into a smaller number of bits; see P. Michaud's
// PPM-like predictor at CBP-1
class folded_history {
    public:
    unsigned comp;
    int CLENGTH;
    int OLENGTH;
    int OUTPOINT;
    int histbufferlen;

    folded_history() {}

    void init(int original_length, int compressed_length, int _histbufferlen) {
        comp = 0;
        OLENGTH = original_length;
        CLENGTH = compressed_length;
        OUTPOINT = OLENGTH % CLENGTH;
        histbufferlen = _histbufferlen;
    }

    void update(uint8_t *h, int PT) {
        comp = (comp << 1) ^ h[PT & (histbufferlen - 1)];
        comp ^= h[(PT + OLENGTH) & (histbufferlen - 1)] << OUTPOINT;
        comp ^= (comp >> CLENGTH);
        comp = (comp) & ((1 << CLENGTH) - 1);
    }
};

class Bentry  // TAGE bimodal table entry
{
    public:
    int8_t ctr;
    int8_t hyst;
    int8_t pred;
    uint64_t pc;
    uint64_t id;

    Bentry() {
        ctr = -1;
        pred = 0;
        hyst = 1;
        pc = 0;
        id = 0;
    }
};

class Gentry  // TAGE global table entry
{
    public:
    int8_t ctr;
    unsigned tag;
    int8_t u;
    int correct;
    int incorrect;
    int useful;
    uint64_t pc;
    int hlen;
    int idx;
    uint64_t key;
    uint64_t ctx;

    Gentry() {
        ctr = 0;
        u = 0;
        tag = 0;
        correct = -1;
        incorrect = 0;
        useful = 0;
        pc = 0;
        key = 0;
        ctx = 0;
    }
};




