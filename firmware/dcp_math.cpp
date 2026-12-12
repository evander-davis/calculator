#include <cstdint>
#include <cstring>

// RP2350 DCP arithmetic is correctly rounded for normal values, but flushes
// subnormal inputs and results to zero (RP2350 datasheet section 3.6.2.9).
// These linker wrappers retain that fast path only where it agrees with IEEE
// arithmetic. The compiler's unwrapped helpers handle every other case.
// Classification must use integer bits: a floating comparison here would
// introduce another arithmetic helper into the dispatch path.
namespace {

std::uint64_t representation(double value) {
    std::uint64_t bits;
    static_assert(sizeof(bits) == sizeof(value), "DCP requires binary64 double");
    std::memcpy(&bits, &value, sizeof(bits));
    return bits;
}

bool normal(double value) {
    const unsigned int exponent = static_cast<unsigned int>((representation(value) >> 52) & 0x7ffu);
    return exponent != 0 && exponent != 0x7ffu;
}

template <double (*Hardware)(double, double), double (*Software)(double, double)>
double binary(double lhs, double rhs) {
    if (!normal(lhs) || !normal(rhs)) return Software(lhs, rhs);
    const double result = Hardware(lhs, rhs);
    // A zero hardware result may hide either a tiny result or cancellation.
    // Recompute both in software, preserving gradual underflow and zero signs.
    // Normal and overflow results are already rounded correctly by the DCP.
    if ((representation(result) & 0x7ff0000000000000ull) == 0) return Software(lhs, rhs);
    return result;
}

}  // namespace

extern "C" {

double calc_dcp___aeabi_dadd(double, double);
double calc_dcp___aeabi_dsub(double, double);
double calc_dcp___aeabi_drsub(double, double);
double calc_dcp___aeabi_dmul(double, double);
double calc_dcp___aeabi_ddiv(double, double);
double calc_dcp_sqrt(double);
double __real___aeabi_dadd(double, double);
double __real___aeabi_dsub(double, double);
double __real___aeabi_drsub(double, double);
double __real___aeabi_dmul(double, double);
double __real___aeabi_ddiv(double, double);
double __real_sqrt(double);

double __wrap___aeabi_dadd(double lhs, double rhs) {
    return binary<calc_dcp___aeabi_dadd, __real___aeabi_dadd>(lhs, rhs);
}

double __wrap___aeabi_dsub(double lhs, double rhs) {
    return binary<calc_dcp___aeabi_dsub, __real___aeabi_dsub>(lhs, rhs);
}

double __wrap___aeabi_drsub(double lhs, double rhs) {
    return binary<calc_dcp___aeabi_drsub, __real___aeabi_drsub>(lhs, rhs);
}

double __wrap___aeabi_dmul(double lhs, double rhs) {
    return binary<calc_dcp___aeabi_dmul, __real___aeabi_dmul>(lhs, rhs);
}

double __wrap___aeabi_ddiv(double lhs, double rhs) {
    return binary<calc_dcp___aeabi_ddiv, __real___aeabi_ddiv>(lhs, rhs);
}

double __wrap_sqrt(double value) {
    // The square root of a positive normal binary64 value is always normal.
    if (normal(value) && (representation(value) >> 63) == 0) return calc_dcp_sqrt(value);
    return __real_sqrt(value);
}

}  // extern "C"
