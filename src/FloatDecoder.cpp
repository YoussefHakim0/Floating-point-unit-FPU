#include "FloatDecoder.hpp"
#include <cstring>     
#include <iostream>    
#include <iomanip>     
#include <tuple>       

std::tuple<bool, int32_t, uint32_t> FloatDecoder::decode(uint32_t raw, uint8_t exp_bits, uint8_t mant_bits) {

    bool sign = (raw >> 31) & 1; 
    
    uint32_t exp_mask = (1U << exp_bits) - 1;
    uint32_t exponent_field = (raw >> mant_bits) & exp_mask; 
    
    uint32_t mant_mask = (1U << mant_bits) - 1;
    uint32_t mantissa_field = raw & mant_mask; 
    
    const int32_t bias = (1 << (exp_bits - 1)) - 1;
    

    if (exponent_field == 0) {
        if (mantissa_field == 0) {
            return std::make_tuple(sign, 1 - bias, 0); // same exponent as subnormals 
        } else {
            int32_t unbiased_exp = 1 - bias;
            return std::make_tuple(sign, unbiased_exp, mantissa_field); 
        }
    }
    
    uint32_t exp_field_all_ones = (1U << exp_bits) - 1;

    if (exponent_field == exp_field_all_ones) {
        if (mantissa_field == 0) {
        } else {
        }
        int32_t unbiased_exp = bias + 1; // dieses unbiased_exp ist nur ein placeholder für Inf/NaN
        return std::make_tuple(sign, unbiased_exp, mantissa_field);
    }

    // Normal numbers
    int32_t unbiased_exp = static_cast<int32_t>(exponent_field) - bias;

    return std::make_tuple(sign, unbiased_exp, mantissa_field | (1U << mant_bits));
}

bool FloatDecoder::isNaN(uint32_t raw, uint8_t exp_bits, uint8_t mant_bits) {
    uint32_t exp_mask = (1U << exp_bits) - 1;
    uint32_t exponent_field = (raw >> mant_bits) & exp_mask; 
    uint32_t mantissa_field = raw & ((1U << mant_bits) - 1); 
    
    uint32_t exp_field_all_ones = (1U << exp_bits) - 1;
    return (exponent_field == exp_field_all_ones) && (mantissa_field != 0);
}

bool FloatDecoder::isInf(uint32_t raw, uint8_t exp_bits, uint8_t mant_bits) {
    uint32_t exp_mask = (1U << exp_bits) - 1;
    uint32_t exponent_field = (raw >> mant_bits) & exp_mask; 
    uint32_t mantissa_field = raw & ((1U << mant_bits) - 1); 
    
    uint32_t exp_field_all_ones = (1U << exp_bits) - 1;
    return (exponent_field == exp_field_all_ones) && (mantissa_field == 0);
}

bool FloatDecoder::isZero(uint32_t raw, uint8_t exp_bits, uint8_t mant_bits) {
    // Eine 32-Bit-Gleitkommazahl ist null, wenn Exponent und Mantisse null sind.
    // Das Vorzeichen ist irrelevant, daher wird es hier ignoriert.
    uint32_t non_sign_mask = ~(1U << 31); // Alle bits außer sign bit 
    return ((raw & non_sign_mask) == 0); 
}

bool FloatDecoder::getSign(uint32_t raw, uint8_t exp_bits, uint8_t mant_bits) {
    return (raw >> 31) & 1; 
}

float FloatDecoder::toFloat(uint32_t raw) {
    float value;
    std::memcpy(&value, &raw, sizeof(value));
    return value;
}

uint32_t FloatDecoder::toBits(float value) {
    uint32_t raw;
    std::memcpy(&raw, &value, sizeof(value));
    return raw;
} 