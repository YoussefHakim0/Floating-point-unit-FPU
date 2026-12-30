#include "Fma.hpp"
#include "FloatDecoder.hpp"
#include "FloatRounder.hpp"
#include <iostream>
#include <iomanip>
#include <tuple> 


FloatResult FloatFMA::fma(uint32_t a, uint32_t b, uint32_t c, RoundMode mode,
                          uint8_t exp_bits, uint8_t mant_bits) {
    
    //Das ist die erste Phase vom project wo Special Case Handling & Decoding gibt
    // wir haben direct 
    FloatResult result{};
    bool sign_a, sign_b, sign_c;
    int32_t exp_a, exp_b, exp_c;
    uint32_t mant_a, mant_b, mant_c;
    std::tie(sign_a, exp_a, mant_a) = FloatDecoder::decode(a, exp_bits, mant_bits);
    std::tie(sign_b, exp_b, mant_b) = FloatDecoder::decode(b, exp_bits, mant_bits);
    std::tie(sign_c, exp_c, mant_c) = FloatDecoder::decode(c, exp_bits, mant_bits);


    // Dieses code Abschnitt ist für special case handeling 

    // Wir nutzen den Decoder um die NaNs am Anfang zu fangen. 
    bool a_is_nan = FloatDecoder::isNaN(a, exp_bits, mant_bits);
    bool b_is_nan = FloatDecoder::isNaN(b, exp_bits, mant_bits);
    bool c_is_nan = FloatDecoder::isNaN(c, exp_bits, mant_bits);

    if (a_is_nan || b_is_nan || c_is_nan) {
        result.nan = true;
        result.value = ((1U << exp_bits) - 1) << mant_bits;
        result.value |= (1U << (mant_bits - 1));
        return result;
    }

    // Wir nutzen den Decoder um die Inf zu fangen
    bool a_is_inf = FloatDecoder::isInf(a, exp_bits, mant_bits);
    bool b_is_inf = FloatDecoder::isInf(b, exp_bits, mant_bits);
    bool c_is_inf = FloatDecoder::isInf(c, exp_bits, mant_bits);

    // Wir nutzen den Decoder um die Zeros für b und c zu fangen
    bool b_is_zero = FloatDecoder::isZero(b, exp_bits, mant_bits);
    bool c_is_zero = FloatDecoder::isZero(c, exp_bits, mant_bits);

    // Dieses abschnitt ist damit wir Inf * 0 Produkt Handlen, das gibt uns ein NaN
    if ((b_is_inf && c_is_zero) || (c_is_inf && b_is_zero)) {
        result.nan = true;
        result.value = ((1U << exp_bits) - 1) << mant_bits;
        result.value |= (1U << (mant_bits - 1));
        return result;
    }

    // Hier handeln wir die Infinity Arethmetik
    bool prod_is_inf = b_is_inf || c_is_inf;
    if (a_is_inf || prod_is_inf) {
        bool sign_prod = sign_b ^ sign_c;

        // Fall wo Inf - Inf = NaN 
        // Das passiert wenn a und das Produkt  Inf  sind , aber mit unterschielichen  Vorzeichen haben 
        if (a_is_inf && prod_is_inf && (sign_a != sign_prod)) {
            result.nan = true;
            result.value = ((1U << exp_bits) - 1) << mant_bits;
            result.value |= (1U << (mant_bits - 1));
            return result;
        }

        // Sonst das Ergebnis ist Inf and den Vorzeichen ist vom Input determiniert
        result.overflow = true;
        bool result_sign = a_is_inf ? sign_a : sign_prod;
        result.sign = result_sign;
        uint32_t inf_val = ((1U << exp_bits) - 1) << mant_bits;
        result.value = result_sign ? (inf_val | (1U << 31)) : inf_val;
        return result;
    }

    // wenn das produkt zero ist dann ist a das Ergebnis
    if (b_is_zero || c_is_zero) {
        // (+0) + (-0) ist +0, beim Runden Richtung -INF aber -0
        if (FloatDecoder::isZero(a, exp_bits, mant_bits) && sign_a != (sign_b ^ sign_c)) {
            sign_a = (mode == RoundMode::TowardNegative);
            a = static_cast<uint32_t>(sign_a) << 31;
        }
        result.value = a;
        result.sign = sign_a;
        result.zero = FloatDecoder::isZero(a, exp_bits, mant_bits);
        return result;
    }


    //Multiplication von (b * c) 
    bool sign_prod = sign_b ^ sign_c;
    // das resultat kann mehr als 32 bits sein deswegen braucht man ein 64 bit variable damit die oberen Bits nicht verloren werden 
    uint64_t mant_prod = static_cast<uint64_t>(mant_b) * static_cast<uint64_t>(mant_c);
    int32_t exp_prod = exp_b + exp_c;

    // 3 zusätzliche Bits für Guard, Round und Sticky
    const int guard = 3;
    const int hidden_pos = 2 * mant_bits + guard;
    uint64_t mant_a_ext = static_cast<uint64_t>(mant_a) << (mant_bits + guard);
    uint64_t mant_prod_ext = mant_prod << guard;

    // Produkt normalisieren, damit das höchstwertige Bit an hidden_pos liegt
    if (mant_prod_ext >> (hidden_pos + 1)) {
        mant_prod_ext = FloatRounder::shiftRightSticky(mant_prod_ext, 1);
        exp_prod++;
    }
    while (!(mant_prod_ext >> hidden_pos)) { // nur bei denormalisierten Eingaben
        mant_prod_ext <<= 1;
        exp_prod--;
    }

    // Die Zahl mit dem kleineren Exponenten nach rechts schieben
    const int32_t exp_result = exp_a > exp_prod ? exp_a : exp_prod;
    mant_a_ext = FloatRounder::shiftRightSticky(mant_a_ext, exp_result - exp_a);
    mant_prod_ext = FloatRounder::shiftRightSticky(mant_prod_ext, exp_result - exp_prod);

    // Addition und Substruction Logik
    uint64_t mant_result_ext;
    bool sign_result;

    // wenn gleiche Vorzeichen addieren 
    if (sign_a == sign_prod) { 
        mant_result_ext = mant_a_ext + mant_prod_ext;
        sign_result = sign_a;
    // sonst wird die Substraktion durch geführt
    } else { 
        if (mant_a_ext >= mant_prod_ext) {
            mant_result_ext = mant_a_ext - mant_prod_ext;
            sign_result = sign_a;
        } else {
            mant_result_ext = mant_prod_ext - mant_a_ext;
            sign_result = sign_prod;
        }
    }

    // Exakte Auslöschung: +0, beim Runden Richtung -INF aber -0
    if (mant_result_ext == 0) {
        result.zero = true;
        result.sign = (mode == RoundMode::TowardNegative);
        result.value = static_cast<uint32_t>(result.sign) << 31;
        return result;
    }

    // Erst normalisieren, dann genau einmal runden
    return FloatRounder::normalizeAndRound(sign_result, exp_result, mant_result_ext, hidden_pos,
                                           exp_bits, mant_bits, mode);
}
