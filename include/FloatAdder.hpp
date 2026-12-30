#ifndef FLOAT_ADDER_HPP
#define FLOAT_ADDER_HPP

#include "FloatTypes.hpp"
#include <cstdint>
#include <iostream>

class FloatAdder {
public:
    static FloatResult add(uint32_t a, uint32_t b, RoundMode mode,
                         uint8_t exp_bits, uint8_t mant_bits);
    
    static FloatResult sub(uint32_t a, uint32_t b, RoundMode mode,
                     uint8_t exp_bits, uint8_t mant_bits) {
        return add(a, b ^ (1U << 31), mode, exp_bits, mant_bits);
    } 
};

#endif 