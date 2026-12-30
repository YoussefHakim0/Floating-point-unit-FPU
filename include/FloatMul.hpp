#ifndef FLOAT_MUL_HPP
#define FLOAT_MUL_HPP

#include "FloatTypes.hpp"
#include <cstdint>
#include <iostream>

class FloatMul {
public:
    static FloatResult mul(uint32_t a, uint32_t b,
                         uint8_t exp_bits, uint8_t mant_bits, RoundMode mode);
};

#endif 