#include "FloatMinMax.hpp"
#include "FloatDecoder.hpp"
#include <algorithm> 
#include <iostream> 
#include <iomanip> 

FloatResult FloatMinMax::min(uint32_t a, uint32_t b, uint8_t exp_bits, uint8_t mant_bits) {
    

    // NaN checks
    if (FloatDecoder::isNaN(a, exp_bits, mant_bits) || FloatDecoder::isNaN(b, exp_bits, mant_bits)) {
        uint32_t qnan_val = ( (1U << exp_bits) - 1 ) << mant_bits; // Alle einsen exponent
        qnan_val |= (1U << (mant_bits - 1)); // Erzeugt ein NaN durch Setzen eines Bits in der Mantisse nach der definition
        return FloatResult(qnan_val, false, false, false, false, false, true);
    }

    // Spezialfall Unendlichkeit: Überschreibt den Standardvergleich.
    bool a_is_inf = FloatDecoder::isInf(a, exp_bits, mant_bits);
    bool b_is_inf = FloatDecoder::isInf(b, exp_bits, mant_bits);
    bool a_sign = FloatDecoder::getSign(a, exp_bits, mant_bits);
    bool b_sign = FloatDecoder::getSign(b, exp_bits, mant_bits);

    if (a_is_inf && b_is_inf) {
        if (a_sign && !b_sign) { // -Inf vs +Inf
            return FloatResult(a, false, true, true, false, false, false); // Return -Inf
        }
        if (!a_sign && b_sign) { // +Inf vs -Inf
            return FloatResult(b, false, true, true, false, false, false); // Return -Inf
        }
        // Beide gleich sign Inf
        return FloatResult(a, false, a_sign, true, false, false, false);
    }
    if (a_is_inf) { // wenn a  Inf ist , b nicht 
        if (a_sign) { // a ist -Inf
            return FloatResult(a, false, true, true, false, false, false); // -Inf is always min
        } else { // a ist +Inf
            return FloatResult(b, FloatDecoder::isZero(b, exp_bits, mant_bits), b_sign, false, false, false, false); // Any finite number is smaller than +Inf
        }
    }
    if (b_is_inf) { // wenn b Inf ist , a nicht
        if (b_sign) { // b ist -Inf
            return FloatResult(b, false, true, true, false, false, false); // -Inf is always min
        } else { // b ist +Inf
            return FloatResult(a, FloatDecoder::isZero(a, exp_bits, mant_bits), a_sign, false, false, false, false); // Any finite number is smaller than +Inf
        }
    }

    //  zero Werte 
    bool a_is_zero = FloatDecoder::isZero(a, exp_bits, mant_bits);
    bool b_is_zero = FloatDecoder::isZero(b, exp_bits, mant_bits);
    
    if (a_is_zero && b_is_zero) {
        // wenn beide zeros sind , geben wir -0 zuruck sonst +0
        uint32_t final_zero_val = (a_sign || b_sign) ? (1U << 31) : 0;
        bool final_zero_sign = (a_sign || b_sign);
        return FloatResult(final_zero_val, true, final_zero_sign, false, false, false, false);
    }

    // Unterschiedliche vorzeichen 
    if (a_sign != b_sign) {
        return a_sign ? FloatResult(a, a_is_zero, true, false, false, false, false) 
                      : FloatResult(b, b_is_zero, true, false, false, false, false); 
    }

    // Bei gleichem Vorzeichen wird das rohe bit pattern verglichen:
    // - Positiv: Ein kleineres bitpattern bedeutet einen kleineren Wert.
    // - Negativ: Ein größeres bitpattern bedeutet einen kleineren Wert 
    bool a_smaller = (a < b) ^ a_sign; 
    FloatResult final_result = a_smaller ? FloatResult(a, a_is_zero, a_sign, false, false, false, false)
                                         : FloatResult(b, b_is_zero, b_sign, false, false, false, false);

    return final_result;
}

FloatResult FloatMinMax::max(uint32_t a, uint32_t b, uint8_t exp_bits, uint8_t mant_bits) {
    
    // Nan
    if (FloatDecoder::isNaN(a, exp_bits, mant_bits) || FloatDecoder::isNaN(b, exp_bits, mant_bits)) {
        uint32_t qnan_val = ( (1U << exp_bits) - 1 ) << mant_bits; 
        qnan_val |= (1U << (mant_bits - 1));
        return FloatResult(qnan_val, false, false, false, false, false, true);
    }

    //  Inf
    bool a_is_inf = FloatDecoder::isInf(a, exp_bits, mant_bits);
    bool b_is_inf = FloatDecoder::isInf(b, exp_bits, mant_bits);
    bool a_sign = FloatDecoder::getSign(a, exp_bits, mant_bits);
    bool b_sign = FloatDecoder::getSign(b, exp_bits, mant_bits);

    if (a_is_inf && b_is_inf) {
        if (a_sign && !b_sign) { // -Inf vs +Inf
            return FloatResult(b, false, false, true, false, false, false); 
        }
        if (!a_sign && b_sign) { // +Inf vs -Inf
            return FloatResult(a, false, false, true, false, false, false); // Return +Inf
        }
        // Gleich Vorzeichen
        return FloatResult(a, false, a_sign, true, false, false, false);
    }
    if (a_is_inf) { // wenn a inf ist and b nicht 
        if (a_sign) { // a is -Inf
            return FloatResult(b, FloatDecoder::isZero(b, exp_bits, mant_bits), b_sign, false, false, false, false); // Any finite number is larger than -Inf
        } else { // a is +Inf
            return FloatResult(a, false, false, true, false, false, false); // +Inf is always max
        }
    }
    if (b_is_inf) { // wenn b inf ist and a nicht
        if (b_sign) { // b is -Inf
            return FloatResult(a, FloatDecoder::isZero(a, exp_bits, mant_bits), a_sign, false, false, false, false); // Any finite number is larger than -Inf
        } else { // b is +Inf
            return FloatResult(b, false, false, true, false, false, false); // +Inf is always max
        }
    }
    // Für zero  geben wir 0+ wenn eine 0+ ist sonst 0-
    bool a_is_zero = FloatDecoder::isZero(a, exp_bits, mant_bits);
    bool b_is_zero = FloatDecoder::isZero(b, exp_bits, mant_bits);
    
    if (a_is_zero && b_is_zero) {
        uint32_t final_zero_val = (a_sign && b_sign) ? (1U << 31) : 0; 
        bool final_zero_sign = (a_sign && b_sign);
        return FloatResult(final_zero_val, true, final_zero_sign, false, false, false, false);
    }

    // Ungleiche vorzeichen 
    if (a_sign != b_sign) {
        return a_sign ? FloatResult(b, b_is_zero, false, false, false, false, false) 
                      : FloatResult(a, a_is_zero, false, false, false, false, false); }

    // Bei gleichem Vorzeichen wird das rohe bitpattern verglichen:
    // - Positiv: Ein größeres Bitmuster bitpattern einen größeren Wert
    // - Negativ: Ein kleineres Bitmuster bitpattern einen größeren Wert 
    bool a_larger = (a > b) ^ a_sign;
    FloatResult final_result = a_larger ? FloatResult(a, a_is_zero, a_sign, false, false, false, false)
                                        : FloatResult(b, b_is_zero, b_sign, false, false, false, false);

    return final_result;
} 