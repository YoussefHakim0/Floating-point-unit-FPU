#include "FloatAdder.hpp"
#include "FloatDecoder.hpp"
#include "FloatRounder.hpp"
#include <algorithm> // For std::max, std::abs
#include <iostream>
#include <iomanip>

FloatResult FloatAdder::add(uint32_t a, uint32_t b, RoundMode mode,
                          uint8_t exp_bits, uint8_t mant_bits) {
    FloatResult result{}; // Use default constructor

    auto decode_result_a = FloatDecoder::decode(a, exp_bits, mant_bits);
    bool sign_a = std::get<0>(decode_result_a);
    int32_t exp_a = std::get<1>(decode_result_a);
    uint32_t mant_a_decoded = std::get<2>(decode_result_a);
    
    auto decode_result_b = FloatDecoder::decode(b, exp_bits, mant_bits);
    bool sign_b = std::get<0>(decode_result_b);
    int32_t exp_b = std::get<1>(decode_result_b);
    uint32_t mant_b_decoded = std::get<2>(decode_result_b);

    // --- Special Cases Handling ---
    // NaN and Inf are now primarily handled in FPU::compute() before calling add/sub.
    // If this function were called directly, robust NaN/Inf handling would be here.
    // Assuming FPU::compute has filtered them.

    // --- Align Exponents and Mantissas ---
    // mant_a_decoded/mant_b_decoded already contain the hidden bit for normalized numbers.
    // The extra low bits keep the alignment exact, or leave a sticky bit far below
    // the rounding position. The largest mantissa (30 bits) plus 30 plus a carry fits in 64 bits.
    const int extra_bits = 30;
    uint64_t mant_a_ext = static_cast<uint64_t>(mant_a_decoded) << extra_bits;
    uint64_t mant_b_ext = static_cast<uint64_t>(mant_b_decoded) << extra_bits;

    const int32_t exp_res = std::max(exp_a, exp_b);
    mant_a_ext = FloatRounder::shiftRightSticky(mant_a_ext, exp_res - exp_a);
    mant_b_ext = FloatRounder::shiftRightSticky(mant_b_ext, exp_res - exp_b);

    // --- Perform Addition or Subtraction ---
    uint64_t mant_res_ext; // Extended mantissa for result
    bool sign_res;

    if (sign_a == sign_b) {
        // Same signs: add mantissas
        mant_res_ext = mant_a_ext + mant_b_ext;
        sign_res = sign_a;
    } else {
        // Different signs: subtract mantissas (larger absolute value minus smaller)
        if (mant_a_ext >= mant_b_ext) { 
            mant_res_ext = mant_a_ext - mant_b_ext;
            sign_res = sign_a;
        } else {
            mant_res_ext = mant_b_ext - mant_a_ext;
            sign_res = sign_b;
        }
    }

    // --- Handle True Zero Result ---
    // x - x is +0, or -0 when rounding toward negative. (-0) + (-0) stays -0.
    if (mant_res_ext == 0) {
        result.zero = true;
        result.sign = (sign_a == sign_b) ? sign_a : (mode == RoundMode::TowardNegative);
        result.value = static_cast<uint32_t>(result.sign) << 31;
        return result;
    }

    return FloatRounder::normalizeAndRound(sign_res, exp_res, mant_res_ext, mant_bits + extra_bits,
                                           exp_bits, mant_bits, mode);
}
