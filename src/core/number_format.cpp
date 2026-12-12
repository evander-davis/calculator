#include "calc/number_format.hpp"

#include <cmath>
#include <cstring>

namespace calc {
namespace {

constexpr std::uint32_t kDecimalBase = 1000000000u;
constexpr int kBinaryDigits = std::numeric_limits<CalcReal>::digits;
constexpr int kMaxNegativeExponent = kBinaryDigits - std::numeric_limits<CalcReal>::min_exponent;
// log10(2) < .30103 and log10(5) < .69898. The larger exact decimal
// expansion is (2^digits - 1) * 5^(-minimum binary exponent), rather than
// the largest finite integer. This bounds storage at 86 limbs for double.
constexpr int kMaxDecimalDigits = (kBinaryDigits * 30103 + kMaxNegativeExponent * 69898) / 100000 + 1;
constexpr int kDecimalLimbs = (kMaxDecimalDigits + 8) / 9;

struct DecimalInteger {
    std::uint32_t limbs[kDecimalLimbs]{};
    int count = 0;

    explicit DecimalInteger(std::uint64_t value) {
        do {
            limbs[count++] = static_cast<std::uint32_t>(value % kDecimalBase);
            value /= kDecimalBase;
        } while (value != 0);
    }

    bool multiply(std::uint32_t factor) {
        std::uint64_t carry = 0;
        for (int i = 0; i < count; ++i) {
            const std::uint64_t product = static_cast<std::uint64_t>(limbs[i]) * factor + carry;
            limbs[i] = static_cast<std::uint32_t>(product % kDecimalBase);
            carry = product / kDecimalBase;
        }
        if (carry != 0) {
            if (count == kDecimalLimbs) return false;
            limbs[count++] = static_cast<std::uint32_t>(carry);
        }
        return true;
    }
};

}  // namespace

bool format_number(CalcReal value, char* out, std::size_t capacity, int significant_digits) {
    if (out == nullptr || capacity == 0) return false;
    out[0] = '\0';
    if (!std::isfinite(value) || significant_digits < 1 ||
        significant_digits > std::numeric_limits<CalcReal>::max_digits10) {
        return false;
    }
    if (value == CalcReal(0)) {
        if (capacity < 2) return false;
        out[0] = '0';
        out[1] = '\0';
        return true;
    }

    int binary_exponent = 0;
    const CalcReal fraction = std::frexp(std::fabs(value), &binary_exponent);
    std::uint64_t significand = static_cast<std::uint64_t>(std::ldexp(fraction, kBinaryDigits));
    binary_exponent -= kBinaryDigits;
    // frexp normalizes subnormals too. Remove its trailing zero bits before
    // constructing the decimal integer, keeping the smallest exponent -1074.
    while ((significand & 1u) == 0) {
        significand >>= 1;
        ++binary_exponent;
    }

    DecimalInteger integer(significand);
    const int decimal_scale = binary_exponent < 0 ? -binary_exponent : 0;
    if (binary_exponent < 0) {
        int remaining = -binary_exponent;
        // m * 2^-n = m * 5^n / 10^n, an exact terminating decimal.
        while (remaining >= 12) {
            if (!integer.multiply(244140625u)) return false;  // 5^12
            remaining -= 12;
        }
        std::uint32_t factor = 1;
        while (remaining-- > 0) factor *= 5u;
        if (!integer.multiply(factor)) return false;
    } else {
        int remaining = binary_exponent;
        while (remaining >= 29) {
            if (!integer.multiply(1u << 29)) return false;
            remaining -= 29;
        }
        if (!integer.multiply(1u << remaining)) return false;
    }

    int leading_digits = 1;
    std::uint32_t leading_divisor = 1;
    while (integer.limbs[integer.count - 1] / leading_divisor >= 10u) {
        leading_divisor *= 10u;
        ++leading_digits;
    }
    const int exact_digits = (integer.count - 1) * 9 + leading_digits;
    int decimal_exponent = exact_digits - decimal_scale - 1;
    char digits[std::numeric_limits<CalcReal>::max_digits10]{};
    int digit_index = 0;
    int rounding_digit = 0;
    bool sticky = false;
    for (int i = integer.count - 1; i >= 0; --i) {
        std::uint32_t limb = integer.limbs[i];
        std::uint32_t divisor = i == integer.count - 1 ? leading_divisor : 100000000u;
        while (divisor != 0) {
            const int digit = static_cast<int>(limb / divisor);
            limb %= divisor;
            divisor /= 10u;
            if (digit_index < significant_digits) {
                digits[digit_index] = static_cast<char>('0' + digit);
            } else if (digit_index == significant_digits) {
                rounding_digit = digit;
            } else if (digit != 0) {
                sticky = true;
            }
            ++digit_index;
        }
    }
    int count = exact_digits < significant_digits ? exact_digits : significant_digits;
    if (rounding_digit > 5 ||
        (rounding_digit == 5 && (sticky || ((digits[count - 1] - '0') & 1) != 0))) {
        int i = count - 1;
        while (i >= 0 && digits[i] == '9') digits[i--] = '0';
        if (i >= 0) {
            ++digits[i];
        } else {
            digits[0] = '1';
            ++decimal_exponent;
        }
    }
    while (count > 1 && digits[count - 1] == '0') --count;

    char formatted[kNumberBufferCapacity]{};
    std::size_t length = 0;
    auto put = [&](char ch) { formatted[length++] = ch; };
    if (std::signbit(value)) put('-');
    if (decimal_exponent < -4 || decimal_exponent >= significant_digits) {
        put(digits[0]);
        if (count > 1) put('.');
        for (int i = 1; i < count; ++i) put(digits[i]);
        put('E');
        int exponent = decimal_exponent;
        if (exponent < 0) {
            put('-');
            exponent = -exponent;
        }
        if (exponent >= 100) put(static_cast<char>('0' + exponent / 100));
        if (exponent >= 10) put(static_cast<char>('0' + (exponent / 10) % 10));
        put(static_cast<char>('0' + exponent % 10));
    } else if (decimal_exponent < 0) {
        put('0');
        put('.');
        for (int i = -1; i > decimal_exponent; --i) put('0');
        for (int i = 0; i < count; ++i) put(digits[i]);
    } else {
        for (int i = 0; i <= decimal_exponent; ++i) put(i < count ? digits[i] : '0');
        if (count > decimal_exponent + 1) {
            put('.');
            for (int i = decimal_exponent + 1; i < count; ++i) put(digits[i]);
        }
    }
    if (length >= capacity) return false;
    std::memcpy(out, formatted, length + 1);
    return true;
}

}  // namespace calc
