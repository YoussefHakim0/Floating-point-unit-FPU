#include "FloatMul.hpp"
#include "FloatDecoder.hpp"
#include <iostream>
#include <iomanip>
#include <tuple>

FloatResult FloatMul::mul(uint32_t a, uint32_t b,
                          uint8_t exp_bits, uint8_t mant_bits, RoundMode mode) {
    FloatResult result = FloatResult(); 

    const int32_t exp_bias = (1 << (exp_bits - 1)) - 1;
   
    bool sign_a, sign_b;
    int32_t exp_a, exp_b;
    uint32_t mant_a_decoded, mant_b_decoded;

    auto decode_result_a = FloatDecoder::decode(a, exp_bits, mant_bits);
    sign_a = std::get<0>(decode_result_a);
    exp_a = std::get<1>(decode_result_a);
    mant_a_decoded = std::get<2>(decode_result_a);

    auto decode_result_b = FloatDecoder::decode(b, exp_bits, mant_bits);
    sign_b = std::get<0>(decode_result_b);
    exp_b = std::get<1>(decode_result_b);
    mant_b_decoded = std::get<2>(decode_result_b);

    uint64_t mant_a_ext = static_cast<uint64_t>(mant_a_decoded); 
    uint64_t mant_b_ext = static_cast<uint64_t>(mant_b_decoded); 
    
    
    
// Überprüft, ob NaN- oder Inf-Eingaben korrekt dekodiert werden.
    bool decode_ok = true;
    if (FloatDecoder::isNaN(a, exp_bits, mant_bits) && !(exp_a == exp_bias+1 && mant_a_ext != 0)) {
        decode_ok = false;
    }
    if (FloatDecoder::isInf(a, exp_bits, mant_bits) && !(exp_a == exp_bias+1 && mant_a_ext == 0)) {
        decode_ok = false;
    }

    // Speziell fälle
    bool a_is_nan = FloatDecoder::isNaN(a, exp_bits, mant_bits);
    bool b_is_nan = FloatDecoder::isNaN(b, exp_bits, mant_bits);
    bool a_is_inf = FloatDecoder::isInf(a, exp_bits, mant_bits);
    bool b_is_inf = FloatDecoder::isInf(b, exp_bits, mant_bits);
    bool a_is_zero = FloatDecoder::isZero(a, exp_bits, mant_bits);
    bool b_is_zero = FloatDecoder::isZero(b, exp_bits, mant_bits);

    const uint32_t max_exp = (1U << exp_bits) - 1;

    //Nan

    if (a_is_nan || b_is_nan) {

        if (a_is_zero||b_is_zero){
            bool result_sign = sign_a ^ sign_b;
            result.sign = result_sign;
            result.value = 0;
            result.zero = true;
            result.overflow = false;
            result.underflow=false;
            result.inexact=false;
            result.nan=false;
            return result;
        }
        else{
            result.value = (max_exp << mant_bits) | 1; // Quiet NaN
            result.nan=true;
            result.sign = 0;
            result.value = 0;
            result.zero = false;
            result.overflow = false;
            result.underflow=false;
            result.inexact=false;
            return result;
        }
    } 

    //inf*0
    if ((a_is_inf && b_is_zero)||  (a_is_zero && b_is_inf))
    {
        result.nan=true;
        result.sign = 0;
        result.value = 0;
        result.zero = false;
        result.overflow = false;
        result.underflow=false;
        result.inexact=false;
        result.value = (max_exp << mant_bits) | 1;
        return result;
    }
    
    // zero Multiplication: das Vorzeichen bleibt erhalten (-0)
    result.sign = sign_a ^ sign_b;
    const uint32_t sign_field = static_cast<uint32_t>(result.sign) << 31;
    if (a_is_zero || b_is_zero) {
        result.value = sign_field;
        result.zero = true;
        return result;
    }
    // infinity * Nummer 

    if (a_is_inf || b_is_inf) {
        result.value = sign_field | (max_exp << mant_bits);
        result.overflow = true;
        return result;
    }

    // MULTIPLICATION LOGIk

    // multiplication
    uint64_t mant_res_ext;
    bool sign_res;
    uint64_t exp_res_ext;
    mant_res_ext = mant_b_ext * mant_a_ext;
    exp_res_ext = exp_a + exp_b;
    if (sign_a == sign_b) {
        sign_res = false;
    }
    else{
        sign_res = true;
    }



    // normalisation

    const int target_hidden_bit_pos = 2 * mant_bits;

    int actual_msb_pos = -1;
    
    int count = 0;

    if (mant_res_ext == 0) count= 64;
    for (uint64_t mask = 1ULL << 63; !(mant_res_ext & mask); mask >>= 1) {
        ++count;
    }
    
    
    if (mant_res_ext > 0) {
        actual_msb_pos = 63 - count;
    }
    

    int shift_needed = actual_msb_pos - target_hidden_bit_pos;

    if (shift_needed != 0) {
        exp_res_ext += shift_needed;
    
        
        // normalisation 
        //  Normalisierung des Ergebnisses 
        // Das Ergebnis muss in die Form 1.xxx * 2^exp gebracht werden
        if (shift_needed > 0) { 
            // Rechts-Shift: Ergebnis-Mantisse war zu groß
            // Sticky-Bit für die Rundungsgenauigkeit aus den verlorenen Bits erfassen.
            if (shift_needed >= 64){
                result.overflow = true;
                result.inexact = true;
                uint32_t exp_field = (1U << exp_bits) - 1;
                result.value = sign_field | (exp_field << mant_bits);
                return result;
            }

            // wenn 0<x<64
            bool sticky = (mant_res_ext & ((1ULL << shift_needed) - 1)) != 0; 
            mant_res_ext >>= shift_needed;
            if (sticky) mant_res_ext |= 1; 
            

        } 
        else if (shift_needed < 0) { 
            // Links-Shift: Ergebnis-Mantisse war zu klein
            int shift_l = -shift_needed;
            
            if (shift_l >= 64){
                result.underflow = true;
                result.inexact = true;
                uint32_t exp_field = (1U << exp_bits) - 1;
                result.value = sign_field; 
                return result;
            }

            mant_res_ext <<= (shift_l); 
            

        }
    }
     
    //rounding

    uint64_t guard_bit = (mant_res_ext >> (mant_bits - 1)) & 1;
    uint64_t round_bit = (mant_res_ext >> (mant_bits - 2)) & 1;

    uint64_t sticky_mask = (1ULL << (mant_bits - 2)) - 1;
    bool sticky_bit = (mant_res_ext & sticky_mask) != 0;

    uint64_t final_mant_with_hidden = mant_res_ext >> mant_bits;

 

    // Inexakt-Flag setzen, wenn Bits bei der Rundung verloren gehen
    if (guard_bit || round_bit || sticky_bit) {
        result.inexact = true;
    }

    bool increment = false;
    bool lsb = final_mant_with_hidden & 1; 

    switch (mode) {
        case RoundMode::NearestEven: 
            if (guard_bit) {
                if (round_bit || sticky_bit) { 
                    increment = true;
                } else {
                    increment = lsb; 
                }
            }
            break;
        case RoundMode::NearestAway: 
            increment = guard_bit;
            break;
        case RoundMode::TowardZero: 
            increment = false;
            break;
        case RoundMode::TowardPositive: 
            increment = !sign_res && (guard_bit || round_bit || sticky_bit);
            break;
        case RoundMode::TowardNegative: 
            increment = sign_res && (guard_bit || round_bit || sticky_bit);
            break;
    }

    if (increment) {
        final_mant_with_hidden++;
        //wenn die rundung zum Overflow führt muss noch mal normaliziert
    }

    if (final_mant_with_hidden >= (1ULL << (mant_bits + 1))) {
        final_mant_with_hidden >>= 1;
        exp_res_ext++;

    }

    const int32_t exp_max_val = (1 << exp_bits) - 1;
    const int32_t biased_exp = exp_res_ext + exp_bias;
    // finale prüfung von over/underlauf
    if (biased_exp >= exp_max_val) {
        result.overflow = true;
        result.inexact = true;
        uint32_t exp_field = exp_max_val;
        result.value = sign_field | 
                    (exp_field << mant_bits);
        return result;
    }

    if (biased_exp <= 0) {
        // Underflow: Ergebnis wird zu Null
        result.underflow = true;
        result.inexact = true;
        
        result.value = sign_field;
        result.zero = true;
        return result;
    }

    //Endwert zussammenpacken
    uint32_t final_exp_field = static_cast<uint32_t>(biased_exp);
    uint32_t final_mant_field = final_mant_with_hidden & ((1U << mant_bits) - 1); 

    result.sign = sign_res;
    result.value = sign_field | 
                (final_exp_field << mant_bits) | 
                final_mant_field;

    result.zero = (final_exp_field == 0 && final_mant_field == 0);


    return result;
}