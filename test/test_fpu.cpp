// Drives the FPU module clock by clock and compares each result with the host
// CPU's IEEE 754 single-precision arithmetic, including the zero, sign, inexact
// and nan flags. Ties-away rounding has no host equivalent and is not covered.
//
// Usage: test_fpu <add|sub|mul|min|max|fma> [nearest|zero|up|down] [cases per range]
#include "FPU.hpp"
#include "FloatDecoder.hpp"

#include <cfenv>
#include <cfloat>
#include <cmath>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <random>
#include <string>

namespace {

float compute(int op, volatile float a, volatile float b, volatile float c) {
    switch (op) {
        case FADD: return a + b;
        case FSUB: return a - b;
        case FMUL: return a * b;
        case FMIN: return std::fmin(a, b);
        case FMAX: return std::fmax(a, b);
        default:   return std::fma(b, c, a);  // FMA computes r1 + r2 * r3
    }
}

struct Expected {
    float value;
    bool inexact;
};

Expected expected(int op, int host_mode, float a, float b, float c) {
    std::fesetround(host_mode);
    std::feclearexcept(FE_ALL_EXCEPT);
    const volatile float value = compute(op, a, b, c);
    const bool inexact = std::fetestexcept(FE_INEXACT) != 0;
    std::fesetround(FE_TONEAREST);
    return {value, inexact};
}

int opcodeFor(const std::string& name) {
    if (name == "add") return FADD;
    if (name == "sub") return FSUB;
    if (name == "mul") return FMUL;
    if (name == "min") return FMIN;
    if (name == "max") return FMAX;
    if (name == "fma") return FMA;
    return -1;
}

bool subnormal(float x) { return std::fpclassify(x) == FP_SUBNORMAL; }

}  // namespace

int sc_main(int argc, char* argv[]) {
    const std::string name = argc > 1 ? argv[1] : "";
    const int opcode = opcodeFor(name);
    const std::string mode_name = argc > 2 ? argv[2] : "nearest";
    const long cases = argc > 3 ? std::atol(argv[3]) : 200000;

    RoundMode mode = RoundMode::NearestEven;
    int host_mode = FE_TONEAREST;
    bool mode_ok = true;
    if (mode_name == "zero")      { mode = RoundMode::TowardZero;     host_mode = FE_TOWARDZERO; }
    else if (mode_name == "up")   { mode = RoundMode::TowardPositive; host_mode = FE_UPWARD; }
    else if (mode_name == "down") { mode = RoundMode::TowardNegative; host_mode = FE_DOWNWARD; }
    else mode_ok = mode_name == "nearest";

    if (opcode < 0 || !mode_ok || cases <= 0) {
        std::cerr << "usage: test_fpu <add|sub|mul|min|max|fma> [nearest|zero|up|down] [cases]\n";
        return 2;
    }

    sc_clock clk("clk", 10, SC_NS);
    sc_signal<uint32_t> r1, r2, r3, ro;
    sc_signal<sc_dt::sc_bv<4>> op;
    sc_signal<bool> zero, sign, overflow, underflow, inexact, nan;

    FPU fpu("fpu", 8, 23, mode);
    fpu.clk(clk);
    fpu.r1(r1); fpu.r2(r2); fpu.r3(r3); fpu.op(op); fpu.ro(ro);
    fpu.zero(zero); fpu.sign(sign); fpu.overflow(overflow);
    fpu.underflow(underflow); fpu.inexact(inexact); fpu.nan(nan);

    op.write(opcode);
    sc_start(1, SC_NS);

    long failures = 0;
    auto check = [&](const char* group, long& bad, float a, float b, float c) {
        r1.write(FloatDecoder::toBits(a));
        r2.write(FloatDecoder::toBits(b));
        r3.write(FloatDecoder::toBits(c));
        sc_start(10, SC_NS);

        const Expected ref = expected(opcode, host_mode, a, b, c);
        const float want = ref.value;
        const uint32_t got = ro.read();
        const bool ok = std::isnan(want)
            ? nan.read() && std::isnan(FloatDecoder::toFloat(got))
            : got == FloatDecoder::toBits(want) && !nan.read()
                  && zero.read() == (want == 0.0f) && sign.read() == std::signbit(want)
                  && inexact.read() == ref.inexact;
        if (ok) return;
        ++failures;
        if (++bad <= 3) {
            std::cout << "  " << name << " [" << group << "] " << std::setprecision(9)
                      << "a=" << a << " b=" << b;
            if (opcode == FMA) std::cout << " c=" << c;
            std::cout << " got=" << FloatDecoder::toFloat(got) << " want=" << want
                      << " inexact=" << inexact.read() << "/" << ref.inexact << "\n";
        }
    };

    // Hand-picked values, every combination
    const float inf = INFINITY;
    const float values[] = {0.0f, -0.0f, 1.0f, -1.0f, 1.5f, 2.0f, -3.25f, 0.1f, 1e10f, inf, -inf};
    long special_total = 0, special_bad = 0;
    for (float a : values)
        for (float b : values)
            for (float c : values) {
                if (opcode != FMA && c != 1.0f) continue;
                // IEEE 754 leaves min/max of +0 and -0 open
                if ((opcode == FMIN || opcode == FMAX) && a == 0.0f && b == 0.0f) continue;
                check("special", special_bad, a, b, c);
                ++special_total;
            }

    // Random operands. "typical" has magnitudes 2^-20..2^20, "full" covers every
    // normal exponent. Left out: subnormal operands and results, and results that
    // directed rounding caps at FLT_MAX, because this unit always overflows to infinity.
    std::mt19937 rng(12345);
    long bad[2] = {0, 0};
    for (int range = 0; range < 2; ++range) {
        std::uniform_int_distribution<uint32_t> exponent(range ? 1 : 107, range ? 254 : 147);
        auto draw = [&] {
            const uint32_t bits = rng();
            return FloatDecoder::toFloat((bits & 0x807FFFFFu) | (exponent(rng) << 23));
        };
        for (long i = 0; i < cases;) {
            const float a = draw(), b = draw(), c = draw();
            const float want = expected(opcode, host_mode, a, b, c).value;
            if (subnormal(want) || std::fabs(want) == FLT_MAX) continue;
            check(range ? "full" : "typical", bad[range], a, b, c);
            ++i;
        }
    }

    std::cout << (failures ? "FAIL " : "PASS ") << name << " " << mode_name
              << "  special " << special_total - special_bad << "/" << special_total
              << "  typical " << cases - bad[0] << "/" << cases
              << "  full " << cases - bad[1] << "/" << cases << "\n";
    return failures ? 1 : 0;
}
