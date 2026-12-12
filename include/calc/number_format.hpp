#pragma once

#include "calc/calculator.hpp"

#include <limits>

namespace calc {

// Enough space for any finite CalcReal at max_digits10, including its sign,
// decimal point, compact exponent, and terminating null character.
constexpr std::size_t kNumberBufferCapacity = 32;

// Format significant digits with round-to-nearest, ties-to-even. Like %G,
// scientific notation is used below 1E-4 or when the rounded exponent reaches
// the requested precision. Exponents use compact uppercase E; trailing zeros
// and a negative zero sign are omitted. This function never allocates.
// Return false, leaving an empty string when possible, for nonfinite values,
// unsupported precision, or insufficient capacity. No partial number is output.
bool format_number(CalcReal value,
                   char* out,
                   std::size_t capacity,
                   int significant_digits = std::numeric_limits<CalcReal>::max_digits10);

}  // namespace calc
