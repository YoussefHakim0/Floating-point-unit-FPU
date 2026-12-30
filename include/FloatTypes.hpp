#ifndef FLOAT_TYPES_HPP
#define FLOAT_TYPES_HPP

#include <cstdint>

enum class RoundMode {
    NearestEven, 
    NearestAway,    
    TowardZero,
    TowardPositive,
    TowardNegative
};

struct FloatResult {
    uint32_t value;
    bool zero;
    bool sign;
    bool overflow;
    bool underflow;
    bool inexact;
    bool nan;

    FloatResult() : value(0), zero(false), sign(false), overflow(false), 
                    underflow(false), inexact(false), nan(false) {}
    
    FloatResult(uint32_t val, bool z, bool s, bool ov, bool un, bool in, bool n)
        : value(val), zero(z), sign(s), overflow(ov), underflow(un), inexact(in), nan(n) {}
};
#endif 