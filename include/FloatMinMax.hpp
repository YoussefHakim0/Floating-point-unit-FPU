#ifndef FLOAT_MINMAX_HPP
#define FLOAT_MINMAX_HPP

#include "FloatTypes.hpp"
#include <cstdint>
#include <iostream>

class FloatMinMax {
public:
    static FloatResult min(uint32_t a, uint32_t b, uint8_t exp_bits, uint8_t mant_bits);
    static FloatResult max(uint32_t a, uint32_t b, uint8_t exp_bits, uint8_t mant_bits);
};
#endif 