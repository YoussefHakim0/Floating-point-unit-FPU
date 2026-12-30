#ifndef FLOAT_FMA_HPP
#define FLOAT_FMA_HPP

#include "FPU.hpp"

class FloatFMA {
public:
static FloatResult fma(uint32_t a, uint32_t b, uint32_t c, RoundMode mode,
                           uint8_t exp_bits, uint8_t mant_bits);
};


#endif 