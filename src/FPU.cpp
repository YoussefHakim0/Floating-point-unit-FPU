#include "FPU.hpp" // Now FPU.hpp includes what it needs
#include "FloatAdder.hpp"
#include "FloatMinMax.hpp"
#include "FloatDecoder.hpp"
#include "FloatMul.hpp"
#include "Fma.hpp"
#include <cmath>
#include <stdexcept>
#include <iostream>
#include <iomanip>

// Wir definieren den standard SC_CTOR generated constructor 
FPU::FPU(sc_module_name name) : sc_module(name),
    clk("clk"), r1("r1"), r2("r2"), r3("r3"), op("op"),
    ro("ro"), zero("zero"), sign("sign"), overflow("overflow"),
    underflow("underflow"), inexact("inexact"), nan("nan"),
    sizeExponent(8), sizeMantissa(23), roundMode(RoundMode::NearestEven) 
{
    SC_METHOD(compute);
    sensitive << clk.pos();
    dont_initialize();
}

// Konstruktor
FPU::FPU(sc_module_name name, uint8_t exp_bits, uint8_t mant_bits, RoundMode mode)
    : sc_module(name), 
      clk("clk"), 
      r1("r1"),
      r2("r2"),
      r3("r3"),
      op("op"),
      ro("ro"),
      zero("zero"),
      sign("sign"),
      overflow("overflow"),
      underflow("underflow"),
      inexact("inexact"),
      nan("nan"),
      sizeExponent(exp_bits),
      sizeMantissa(mant_bits),
      roundMode(mode)
{
    const uint8_t total_required_bits = 1 + exp_bits + mant_bits;

    if (exp_bits == 0 || mant_bits == 0 || total_required_bits > 32) {
        throw std::invalid_argument("Invalid exponent/mantissa size combination. "
                                    "Exp bits and Mant bits must be non-zero, and "
                                    "total bits (1 + exp_bits + mant_bits) must not exceed 32.");
    }
    if (exp_bits < 2 || mant_bits < 2) {
    }

    SC_METHOD(compute);
    sensitive << clk.pos();
    dont_initialize();
}


void FPU::compute() {
    uint32_t a = r1.read();
    uint32_t b = r2.read();
    uint32_t c = r3.read();
    // uint32_t c = r3.read(); // r3 is currently unused for FADD/FSUB/FMIN/FMAX. Commenting out to avoid unused variable warning.
    uint8_t opcode = op.read().to_uint();

 

    FloatResult result;

    if (FloatDecoder::isNaN(a, sizeExponent, sizeMantissa) || FloatDecoder::isNaN(b, sizeExponent, sizeMantissa)) {
        result.nan = true;
        result.value = ( (1U << sizeExponent) - 1 ) << sizeMantissa;
        result.value |= (1U << (sizeMantissa - 1));
        
        ro.write(result.value);
        zero.write(result.zero);
        sign.write(result.sign);
        overflow.write(result.overflow);
        underflow.write(result.underflow);
        inexact.write(result.inexact);
        nan.write(result.nan);
        return;
    }

    if ((opcode == FADD || opcode == FSUB)) {
        bool a_is_inf = FloatDecoder::isInf(a, sizeExponent, sizeMantissa);
        bool b_is_inf = FloatDecoder::isInf(b, sizeExponent, sizeMantissa);
        bool a_sign = FloatDecoder::getSign(a, sizeExponent, sizeMantissa);
        bool b_sign = FloatDecoder::getSign(b, sizeExponent, sizeMantissa);

        if (a_is_inf && b_is_inf) {
            if ((opcode == FADD && a_sign != b_sign) || (opcode == FSUB && a_sign == b_sign)) { // Inf - Inf or Inf + (-Inf) fhurt zu NaN
                result.nan = true;
                result.value = ( (1U << sizeExponent) - 1 ) << sizeMantissa;
                result.value |= (1U << (sizeMantissa -1));
                ro.write(result.value);
                zero.write(result.zero);
                sign.write(result.sign);
                overflow.write(result.overflow);
                underflow.write(result.underflow);
                inexact.write(result.inexact);
                nan.write(result.nan);
                return;
            } else { // Inf + Inf, -Inf + (-Inf), Inf - (-Inf), -Inf - Inf (gleich vorzeichen) fruht zu inf
                result.overflow = true;
                result.sign = a_sign;
                result.value = (a_sign ? getNegativeInf() : getPositiveInf());
                ro.write(result.value);
                zero.write(result.zero);
                sign.write(result.sign);
                overflow.write(result.overflow);
                underflow.write(result.underflow);
                inexact.write(result.inexact);
                nan.write(result.nan);
                return;
            }
        } else if (a_is_inf) { // nur wenn a  Inf ist 
            result.overflow = true;
            result.value = a;
            result.sign = a_sign;
            ro.write(result.value);
            zero.write(result.zero);
            sign.write(result.sign);
            overflow.write(result.overflow);
            underflow.write(result.underflow);
            inexact.write(result.inexact);
            nan.write(result.nan);
            return;
        } else if (b_is_inf) { // nur wenn b Inf ist 
            result.overflow = true;
            result.sign = b_sign ^ (opcode == FSUB); // x - Inf = -Inf
            result.value = result.sign ? getNegativeInf() : getPositiveInf();
            ro.write(result.value);
            zero.write(result.zero);
            sign.write(result.sign);
            overflow.write(result.overflow);
            underflow.write(result.underflow);
            inexact.write(result.inexact);
            nan.write(result.nan);
            return;
        }
    }

    switch (opcode) {
        case FADD:
            result = FloatAdder::add(a, b, roundMode, sizeExponent, sizeMantissa);
            break;
        case FSUB:
            result = FloatAdder::sub(a, b, roundMode, sizeExponent, sizeMantissa);
            break;
        case FMIN:
            result = FloatMinMax::min(a, b, sizeExponent, sizeMantissa);
            break;
        case FMAX:
            result = FloatMinMax::max(a, b, sizeExponent, sizeMantissa);
            break;
        case FMUL:
            result = FloatMul::mul(a, b, sizeExponent, sizeMantissa,roundMode);
            break;
        case FMA:
            result = FloatFMA::fma(a, b, c,roundMode ,sizeExponent, sizeMantissa);
            break;
        default:
            result.nan = true;
            result.value = ( (1U << sizeExponent) - 1 ) << sizeMantissa;
            result.value |= (1U << (sizeMantissa -1));
            break;
    }

    ro.write(result.value);
    zero.write(result.zero);
    sign.write(result.sign);
    overflow.write(result.overflow);
    underflow.write(result.underflow);
    inexact.write(result.inexact);
    nan.write(result.nan);

   
}

uint32_t FPU::getPositiveInf() const {
    uint32_t inf_val = ((1U << sizeExponent) - 1);
    inf_val <<= sizeMantissa;
    return inf_val;
}

uint32_t FPU::getNegativeInf() const {
    return (1U << 31) | getPositiveInf();
}

double FPU::getMax() const {
    int max_exp_biased_field = (1 << sizeExponent) - 2;
    int32_t bias = (1 << (sizeExponent - 1)) - 1;
    int max_exp_unbiased = max_exp_biased_field - bias;
    
    double max_mantissa_double = 2.0 - std::pow(2.0, -static_cast<int>(sizeMantissa));
    return std::ldexp(max_mantissa_double, max_exp_unbiased);
}

double FPU::getMin() const {
    int32_t bias = (1 << (sizeExponent - 1)) - 1;
    int min_exp_norm_unbiased = 1 - bias;
    return std::ldexp(1.0, min_exp_norm_unbiased);
} 