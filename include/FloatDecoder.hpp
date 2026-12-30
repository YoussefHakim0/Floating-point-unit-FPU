#ifndef FLOAT_DECODER_HPP
#define FLOAT_DECODER_HPP

#include <tuple>
#include <cstdint>
#include <iostream>

class FloatDecoder {
public:
    static std::tuple<bool, int32_t, uint32_t> decode(uint32_t raw, uint8_t exp_bits, uint8_t mant_bits);
    static bool isNaN(uint32_t raw, uint8_t exp_bits, uint8_t mant_bits);
    static bool isInf(uint32_t raw, uint8_t exp_bits, uint8_t mant_bits);
    static bool isZero(uint32_t raw, uint8_t exp_bits, uint8_t mant_bits);
    static bool getSign(uint32_t raw, uint8_t exp_bits, uint8_t mant_bits);
    static float toFloat(uint32_t raw);
    static uint32_t toBits(float value);
};

#endif 