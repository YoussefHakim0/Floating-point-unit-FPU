#include "FloatRounder.hpp"
#include <cmath> 
#include <limits> 
#include <iostream>
#include <iomanip> 

uint64_t FloatRounder::shiftRightSticky(uint64_t value, int shift) {
    if (shift <= 0) return value;
    if (shift >= 64) return value != 0;
    const bool sticky = (value & ((1ULL << shift) - 1)) != 0;
    return (value >> shift) | (sticky ? 1 : 0);
}

FloatResult FloatRounder::normalizeAndRound(bool sign, int32_t exponent, uint64_t mantissa,
                                            int hidden_pos, uint8_t exp_bits, uint8_t mant_bits,
                                            RoundMode mode) {
    int msb = 63;
    while (msb > 0 && !((mantissa >> msb) & 1)) --msb;

    exponent += msb - hidden_pos;
    const int shift = msb - (mant_bits + 2);
    mantissa = shift >= 0 ? shiftRightSticky(mantissa, shift) : mantissa << -shift;
    return round(sign, exponent, mantissa, exp_bits, mant_bits, mode);
}

FloatResult FloatRounder::round(bool sign, int32_t exponent, uint64_t mantissa_ext,
                                uint8_t exp_bits, uint8_t mant_bits, RoundMode mode) {
    // Wir nutzen den default constructor 
    FloatResult result{}; 
    result.sign = sign;
    const int32_t exp_max_val = (1 << exp_bits) - 1; // alle sind einsen für nan und inf check
    const int32_t exp_bias = (1 << (exp_bits - 1)) - 1;
    const int32_t exp_min_norm = 1 - exp_bias; // Exponent für kleinsten normalized Nummer
    const int32_t exp_max_norm = exp_max_val - 1 - exp_bias; // Max normal exponent alle einsen nur LSB 0, then unbiased



    // Wir extracten den Guard Round bits vom mantissa_ext 
    bool round_bit = (mantissa_ext >> 0) & 1; // Die niedrigste bit ist die Round bit
    bool guard_bit = (mantissa_ext >> 1) & 1; // Die vorniedrigste bit ist die Guard bit

    // wir isolieren die Mantisse  durch Abtrennen der Guard, Round, Sticky 
    uint64_t rounded_mantissa_with_hidden = mantissa_ext >> 2; 

    

    // wir handeln Denormalization and Underflow vor rundung
    if (exponent < exp_min_norm) {
        result.underflow = true;
        result.inexact = true; // dinormaliezierung kann zu ungenauigkeit führen

        int32_t shift_needed = exp_min_norm - exponent;
        
        // Hier prüfen wir ob die Zahl bei der Denormalisierung zu Null wird
        // Dies geschieht wenn unser Shift alle Präzisionsbits (Mantisse, Hidden, GRS) eliminiert
        if (shift_needed >= (mant_bits + 1 + 2)) {
            result.zero = true;
            result.value = static_cast<uint32_t>(sign) << 31; 
            return result;
        }

        // Denormalisierung durch Rechts-Shift Ein "Sticky-Bit" erfasst dabei
        // die herausgeschobenen Bits, um die Rundungsgenauigkeit zu erhalten.
        uint64_t sticky_mask_for_denorm = (1ULL << shift_needed) - 1; 
        bool sticky_for_denorm = (mantissa_ext & sticky_mask_for_denorm) != 0;
        
        mantissa_ext >>= shift_needed; // Wir verschieben die erweiterte Mantisse zur Denormalisierung
        guard_bit = (mantissa_ext >> 1) & 1; // wir nachrechnen Guard sticky and round nach dem Shift
        round_bit = (mantissa_ext >> 0) & 1;
        if (sticky_for_denorm) round_bit = 1; // Das neue Sticky-Bit für die Rundung in das Round-Bit integrieren

        rounded_mantissa_with_hidden = mantissa_ext >> 2; // Mantisse erneut extrahieren.
        exponent = exp_min_norm; // Der effektive Exponent für denormalisierte Zahlen ist exp_min_norm
    }
    
    // Hier entscheiden wir ob wir round incrementieren oder nicht 
    bool increment = false;
    // Das LSB der Mantisse nach dem Shift, wird für die "Round to Even"-Tie-Break-Regel benötigt
    bool mantissa_lsb_for_even = rounded_mantissa_with_hidden & 1; 

    switch (mode) {
        case RoundMode::NearestEven: 
            increment = guard_bit && (round_bit || mantissa_lsb_for_even);
            break;
        case RoundMode::NearestAway: 
            increment = guard_bit; 
            break;
        case RoundMode::TowardZero:
            increment = false;
            break;
        case RoundMode::TowardPositive: 
            increment = !sign && (guard_bit || round_bit);
            break;
        case RoundMode::TowardNegative: 
            increment = sign && (guard_bit || round_bit);
            break;
    }

    if (increment) {
        rounded_mantissa_with_hidden++;
        result.inexact = true; 
    } else {
        // wenn round oder guard bit waren gesezt aber kein inkrement es ist noh inexcat
        if (guard_bit || round_bit) {
            result.inexact = true; 
        }
    }

    // Re-Normalisierung nach der Rundung 
    // Falls das Aufrunden einen Überlauf der Mantisse verursacht 
    // muss das Ergebnis hier erneut normalisiert werden /Shift nach rechts und Exponent erhöhen
    if (rounded_mantissa_with_hidden >= (1ULL << (mant_bits + 1))) {
        rounded_mantissa_with_hidden >>= 1; // Shift rechts einmal
        exponent++; // wir inkrementieren den exponent
    }

    // Hier behandlen wir den overflow
    // Wenn der Exponent den maximalen normalen Wert
    // überschreitet wird das Ergebnis zu inf
    if (exponent > exp_max_norm) { 
        result.overflow = true;
        result.inexact = true; 
        result.value = (static_cast<uint32_t>(sign) << 31) | 
                       (static_cast<uint32_t>(exp_max_val) << mant_bits); // Alle einen exponent, null mantissa
        return result;
    }

    // Wir behandlen für echtes null Ergebnis 
    // Wenn die Mantisse nach Denormalisierung/Rundung Null ist, wird das Ergebnis
    // als echte Null behandelt 
    if (rounded_mantissa_with_hidden == 0 && exponent == exp_min_norm) { 
        result.zero = true;
        result.value = static_cast<uint32_t>(sign) << 31; 
        return result;
    }
    
    // Hier packen wir alles zusammen
    // wir entfernen das hidden bit vom mantesa 
    // für denoramlized nummern gilt das nicht 
    uint32_t final_mantissa_field;
    if (exponent == exp_min_norm) {
    // Bei denormalisierten Zahlen hat die Mantisse kein implizites 1-Bit
    // und wurde bereits durch die Denormalisierung korrekt positioniert
        final_mantissa_field = static_cast<uint32_t>(rounded_mantissa_with_hidden); // Use as is
    } else {
        // Bei normalisierten Zahlen wird hier das implizite 1-Bit  entfernt.
        final_mantissa_field = static_cast<uint32_t>(rounded_mantissa_with_hidden & ((1U << mant_bits) - 1));
    }
    
    // Biased exponent field von dem finale wert für den finalen wert
    uint32_t final_exponent_field;
    if (exponent == exp_min_norm && final_mantissa_field == 0) {
        final_exponent_field = 0;
    } else if (exponent == exp_min_norm) { // für Denormalized nummern , exponent field ist  0
        final_exponent_field = 0;
    } else { 
        // Bei normalisierten Zahlen wird der Bias zum Exponenten addiert
        final_exponent_field = (exponent + exp_bias); 
        // wir stellen sicher  dass das Exponentenfeld seinen Maximalwert nicht überschreitet
        // Wir maskieren hier auf die Bitbreite von exp_bits
        final_exponent_field &= ((1U << exp_bits) - 1); 
    }
    

    result.value = (static_cast<uint32_t>(sign) << 31) | 
                   ( (static_cast<uint32_t>(final_exponent_field) << mant_bits) & 0xFFFFFFFF ) | 
                   ( (static_cast<uint32_t>(final_mantissa_field)) & 0xFFFFFFFF ); 
    
    // Wir prufen ob das Ergebnis null ist 
    result.zero = ((result.value & ~(1U << 31)) == 0); 


    return result;
} 