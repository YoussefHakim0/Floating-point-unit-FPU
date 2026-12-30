#ifndef FPU_HPP
#define FPU_HPP

#include <systemc> // Standard SystemC top-level include
#include <cstdint>
#include "FloatTypes.hpp"

// CRITICAL: Explicitly bring sc_core namespace into scope to define sc_in, sc_out, sc_module, sc_clock, etc.
using namespace sc_core;
// For sc_bv, it's usually in sc_dt namespace, so we'll explicitly qualify it below.
// using namespace sc_dt; // Can add this too if preferred, but explicit qualification is safer.


// Opcode definitions
#define FADD 8
#define FSUB 9
#define FMUL 10
#define FMIN 13
#define FMAX 14
#define FMA 15

SC_MODULE(FPU) {
public:
    // Inputs (now recognized due to 'using namespace sc_core;')
    sc_in<bool> clk;
    sc_in<uint32_t> r1;
    sc_in<uint32_t> r2;
    sc_in<uint32_t> r3;
    sc_in<sc_dt::sc_bv<4>> op; // Explicitly qualify sc_bv from sc_dt namespace

    // Outputs
    sc_out<uint32_t> ro;
    sc_out<bool> zero;
    sc_out<bool> sign;
    sc_out<bool> overflow;
    sc_out<bool> underflow;
    sc_out<bool> inexact;
    sc_out<bool> nan;

    // Standard SystemC constructor declaration (defined by SC_CTOR macro)
    SC_CTOR(FPU); 

    // Custom parameterized constructor declaration
    FPU(sc_module_name name, uint8_t exp_bits, uint8_t mant_bits, RoundMode mode);

    // Methods
    uint32_t getPositiveInf() const;
    uint32_t getNegativeInf() const;
    double getMax() const;
    double getMin() const;

private:
    uint8_t sizeExponent;
    uint8_t sizeMantissa;
    RoundMode roundMode;

    void compute(); // The main computation method
};

#endif 