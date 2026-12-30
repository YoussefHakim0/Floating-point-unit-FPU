#ifndef FLOAT_ROUNDER_HPP
#define FLOAT_ROUNDER_HPP

#include "FloatTypes.hpp"
#include <cstdint>
#include <iostream>

class FloatRounder {
public:
    // Right shift that keeps lost bits as a sticky 1 in the lowest bit
    static uint64_t shiftRightSticky(uint64_t value, int shift);

    // Normalizes an unrounded, non-zero mantissa and rounds it once.
    // hidden_pos is the bit position that has weight 2^exponent.
    static FloatResult normalizeAndRound(bool sign, int32_t exponent, uint64_t mantissa,
                                         int hidden_pos, uint8_t exp_bits, uint8_t mant_bits,
                                         RoundMode mode);

    // Expects the hidden bit at mant_bits + 2, followed by guard and sticky bits
    static FloatResult round(bool sign, int32_t exponent, uint64_t mantissa_ext,
                           uint8_t exp_bits, uint8_t mant_bits, RoundMode mode);
};

#endif 