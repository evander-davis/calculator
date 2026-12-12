#include "calc/calculator.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <limits>

// Independent scalar hyperbolic review. Decimal reference fixtures below use
// exact target-rounded binary inputs, 500-digit exp/log/sqrt identities, and a
// single rounding of the final result. No runtime libm hyperbolic function is
// used as the numeric oracle. Hex constants preserve the fixture bit patterns.
namespace {
using namespace calc;
constexpr bool narrow = sizeof(CalcReal) == sizeof(float);
enum class Function { Sinh, Cosh, Tanh, Asinh, Acosh, Atanh };
const char* names[] = {"sinh", "cosh", "tanh", "asinh", "acosh", "atanh"};
struct Reference { Function function; CalcReal input; CalcReal expected; bool overflow; };
const Reference references[] = {
    // BEGIN GENERATED DECIMAL REFERENCES
#if defined(CALC_USE_FLOAT) && CALC_USE_FLOAT
    {Function::Sinh, CalcReal(-0x1.fffffe0000000p+127), CalcReal(0), true},
    {Function::Sinh, CalcReal(-0x1.f400000000000p+9), CalcReal(0), true},
    {Function::Sinh, CalcReal(-0x1.65aa080000000p+6), CalcReal(0), true},
    {Function::Sinh, CalcReal(-0x1.65aa060000000p+6), CalcReal(0), true},
    {Function::Sinh, CalcReal(-0x1.65aa040000000p+6), CalcReal(0), true},
    {Function::Sinh, CalcReal(-0x1.65aa020000000p+6), CalcReal(0), true},
    {Function::Sinh, CalcReal(-0x1.65aa000000000p+6), CalcReal(0), true},
    {Function::Sinh, CalcReal(-0x1.65a9fe0000000p+6), CalcReal(0), true},
    {Function::Sinh, CalcReal(-0x1.65a9fc0000000p+6), CalcReal(0), true},
    {Function::Sinh, CalcReal(-0x1.65a9fa0000000p+6), CalcReal(0), true},
    {Function::Sinh, CalcReal(-0x1.65a9f80000000p+6), CalcReal(-0x1.ffffd80000000p+127), false},
    {Function::Sinh, CalcReal(-0x1.65a9f60000000p+6), CalcReal(-0x1.fffed80000000p+127), false},
    {Function::Sinh, CalcReal(-0x1.65a9f40000000p+6), CalcReal(-0x1.fffdd80000000p+127), false},
    {Function::Sinh, CalcReal(-0x1.65a9f20000000p+6), CalcReal(-0x1.fffcd80000000p+127), false},
    {Function::Sinh, CalcReal(-0x1.65a9f00000000p+6), CalcReal(-0x1.fffbd80000000p+127), false},
    {Function::Sinh, CalcReal(-0x1.65a9ee0000000p+6), CalcReal(-0x1.fffad80000000p+127), false},
    {Function::Sinh, CalcReal(-0x1.65a9ec0000000p+6), CalcReal(-0x1.fff9d80000000p+127), false},
    {Function::Sinh, CalcReal(-0x1.65a9ea0000000p+6), CalcReal(-0x1.fff8d80000000p+127), false},
    {Function::Sinh, CalcReal(-0x1.65a9e80000000p+6), CalcReal(-0x1.fff7d80000000p+127), false},
    {Function::Sinh, CalcReal(-0x1.62e4400000000p+6), CalcReal(-0x1.0004040000000p+127), false},
    {Function::Sinh, CalcReal(-0x1.62e43e0000000p+6), CalcReal(-0x1.0003840000000p+127), false},
    {Function::Sinh, CalcReal(-0x1.62e43c0000000p+6), CalcReal(-0x1.0003040000000p+127), false},
    {Function::Sinh, CalcReal(-0x1.62e43a0000000p+6), CalcReal(-0x1.0002840000000p+127), false},
    {Function::Sinh, CalcReal(-0x1.62e4380000000p+6), CalcReal(-0x1.0002040000000p+127), false},
    {Function::Sinh, CalcReal(-0x1.62e4360000000p+6), CalcReal(-0x1.0001840000000p+127), false},
    {Function::Sinh, CalcReal(-0x1.62e4340000000p+6), CalcReal(-0x1.0001040000000p+127), false},
    {Function::Sinh, CalcReal(-0x1.62e4320000000p+6), CalcReal(-0x1.0000840000000p+127), false},
    {Function::Sinh, CalcReal(-0x1.62e4300000000p+6), CalcReal(-0x1.0000040000000p+127), false},
    {Function::Sinh, CalcReal(-0x1.62e42e0000000p+6), CalcReal(-0x1.ffff080000000p+126), false},
    {Function::Sinh, CalcReal(-0x1.62e42c0000000p+6), CalcReal(-0x1.fffe080000000p+126), false},
    {Function::Sinh, CalcReal(-0x1.62e42a0000000p+6), CalcReal(-0x1.fffd080000000p+126), false},
    {Function::Sinh, CalcReal(-0x1.62e4280000000p+6), CalcReal(-0x1.fffc080000000p+126), false},
    {Function::Sinh, CalcReal(-0x1.62e4260000000p+6), CalcReal(-0x1.fffb080000000p+126), false},
    {Function::Sinh, CalcReal(-0x1.62e4240000000p+6), CalcReal(-0x1.fffa080000000p+126), false},
    {Function::Sinh, CalcReal(-0x1.62e4220000000p+6), CalcReal(-0x1.fff9080000000p+126), false},
    {Function::Sinh, CalcReal(-0x1.62e4200000000p+6), CalcReal(-0x1.fff8080000000p+126), false},
    {Function::Sinh, CalcReal(-0x1.4000000000000p+4), CalcReal(-0x1.ceb0880000000p+27), false},
    {Function::Sinh, CalcReal(-0x1.4000000000000p+3), CalcReal(-0x1.5829dc0000000p+13), false},
    {Function::Sinh, CalcReal(-0x1.0000000000000p+1), CalcReal(-0x1.d03cf60000000p+1), false},
    {Function::Sinh, CalcReal(-0x1.0000000000000p+0), CalcReal(-0x1.2cd9fc0000000p+0), false},
    {Function::Sinh, CalcReal(-0x1.0000000000000p-1), CalcReal(-0x1.0acd000000000p-1), false},
    {Function::Sinh, CalcReal(-0x1.99999a0000000p-4), CalcReal(-0x1.9a48740000000p-4), false},
    {Function::Sinh, CalcReal(-0x1.47ae140000000p-7), CalcReal(-0x1.47af7a0000000p-7), false},
    {Function::Sinh, CalcReal(-0x1.0c6f7a0000000p-20), CalcReal(-0x1.0c6f7a0000000p-20), false},
    {Function::Sinh, CalcReal(-0x1.0000000000000p-23), CalcReal(-0x1.0000000000000p-23), false},
    {Function::Sinh, CalcReal(-0x1.1979980000000p-40), CalcReal(-0x1.1979980000000p-40), false},
    {Function::Sinh, CalcReal(-0x1.0000000000000p-46), CalcReal(-0x1.0000000000000p-46), false},
    {Function::Sinh, CalcReal(-0x1.4484c00000000p-100), CalcReal(-0x1.4484c00000000p-100), false},
    {Function::Sinh, CalcReal(-0x1.0000000000000p-126), CalcReal(-0x1.0000000000000p-126), false},
    {Function::Sinh, CalcReal(-0x1.0000000000000p-149), CalcReal(-0x1.0000000000000p-149), false},
    {Function::Sinh, CalcReal(0x0.0p+0), CalcReal(0x0.0p+0), false},
    {Function::Sinh, CalcReal(0x1.0000000000000p-149), CalcReal(0x1.0000000000000p-149), false},
    {Function::Sinh, CalcReal(0x1.0000000000000p-126), CalcReal(0x1.0000000000000p-126), false},
    {Function::Sinh, CalcReal(0x1.4484c00000000p-100), CalcReal(0x1.4484c00000000p-100), false},
    {Function::Sinh, CalcReal(0x1.0000000000000p-46), CalcReal(0x1.0000000000000p-46), false},
    {Function::Sinh, CalcReal(0x1.1979980000000p-40), CalcReal(0x1.1979980000000p-40), false},
    {Function::Sinh, CalcReal(0x1.0000000000000p-23), CalcReal(0x1.0000000000000p-23), false},
    {Function::Sinh, CalcReal(0x1.0c6f7a0000000p-20), CalcReal(0x1.0c6f7a0000000p-20), false},
    {Function::Sinh, CalcReal(0x1.47ae140000000p-7), CalcReal(0x1.47af7a0000000p-7), false},
    {Function::Sinh, CalcReal(0x1.99999a0000000p-4), CalcReal(0x1.9a48740000000p-4), false},
    {Function::Sinh, CalcReal(0x1.0000000000000p-1), CalcReal(0x1.0acd000000000p-1), false},
    {Function::Sinh, CalcReal(0x1.0000000000000p+0), CalcReal(0x1.2cd9fc0000000p+0), false},
    {Function::Sinh, CalcReal(0x1.0000000000000p+1), CalcReal(0x1.d03cf60000000p+1), false},
    {Function::Sinh, CalcReal(0x1.4000000000000p+3), CalcReal(0x1.5829dc0000000p+13), false},
    {Function::Sinh, CalcReal(0x1.4000000000000p+4), CalcReal(0x1.ceb0880000000p+27), false},
    {Function::Sinh, CalcReal(0x1.62e4200000000p+6), CalcReal(0x1.fff8080000000p+126), false},
    {Function::Sinh, CalcReal(0x1.62e4220000000p+6), CalcReal(0x1.fff9080000000p+126), false},
    {Function::Sinh, CalcReal(0x1.62e4240000000p+6), CalcReal(0x1.fffa080000000p+126), false},
    {Function::Sinh, CalcReal(0x1.62e4260000000p+6), CalcReal(0x1.fffb080000000p+126), false},
    {Function::Sinh, CalcReal(0x1.62e4280000000p+6), CalcReal(0x1.fffc080000000p+126), false},
    {Function::Sinh, CalcReal(0x1.62e42a0000000p+6), CalcReal(0x1.fffd080000000p+126), false},
    {Function::Sinh, CalcReal(0x1.62e42c0000000p+6), CalcReal(0x1.fffe080000000p+126), false},
    {Function::Sinh, CalcReal(0x1.62e42e0000000p+6), CalcReal(0x1.ffff080000000p+126), false},
    {Function::Sinh, CalcReal(0x1.62e4300000000p+6), CalcReal(0x1.0000040000000p+127), false},
    {Function::Sinh, CalcReal(0x1.62e4320000000p+6), CalcReal(0x1.0000840000000p+127), false},
    {Function::Sinh, CalcReal(0x1.62e4340000000p+6), CalcReal(0x1.0001040000000p+127), false},
    {Function::Sinh, CalcReal(0x1.62e4360000000p+6), CalcReal(0x1.0001840000000p+127), false},
    {Function::Sinh, CalcReal(0x1.62e4380000000p+6), CalcReal(0x1.0002040000000p+127), false},
    {Function::Sinh, CalcReal(0x1.62e43a0000000p+6), CalcReal(0x1.0002840000000p+127), false},
    {Function::Sinh, CalcReal(0x1.62e43c0000000p+6), CalcReal(0x1.0003040000000p+127), false},
    {Function::Sinh, CalcReal(0x1.62e43e0000000p+6), CalcReal(0x1.0003840000000p+127), false},
    {Function::Sinh, CalcReal(0x1.62e4400000000p+6), CalcReal(0x1.0004040000000p+127), false},
    {Function::Sinh, CalcReal(0x1.65a9e80000000p+6), CalcReal(0x1.fff7d80000000p+127), false},
    {Function::Sinh, CalcReal(0x1.65a9ea0000000p+6), CalcReal(0x1.fff8d80000000p+127), false},
    {Function::Sinh, CalcReal(0x1.65a9ec0000000p+6), CalcReal(0x1.fff9d80000000p+127), false},
    {Function::Sinh, CalcReal(0x1.65a9ee0000000p+6), CalcReal(0x1.fffad80000000p+127), false},
    {Function::Sinh, CalcReal(0x1.65a9f00000000p+6), CalcReal(0x1.fffbd80000000p+127), false},
    {Function::Sinh, CalcReal(0x1.65a9f20000000p+6), CalcReal(0x1.fffcd80000000p+127), false},
    {Function::Sinh, CalcReal(0x1.65a9f40000000p+6), CalcReal(0x1.fffdd80000000p+127), false},
    {Function::Sinh, CalcReal(0x1.65a9f60000000p+6), CalcReal(0x1.fffed80000000p+127), false},
    {Function::Sinh, CalcReal(0x1.65a9f80000000p+6), CalcReal(0x1.ffffd80000000p+127), false},
    {Function::Sinh, CalcReal(0x1.65a9fa0000000p+6), CalcReal(0), true},
    {Function::Sinh, CalcReal(0x1.65a9fc0000000p+6), CalcReal(0), true},
    {Function::Sinh, CalcReal(0x1.65a9fe0000000p+6), CalcReal(0), true},
    {Function::Sinh, CalcReal(0x1.65aa000000000p+6), CalcReal(0), true},
    {Function::Sinh, CalcReal(0x1.65aa020000000p+6), CalcReal(0), true},
    {Function::Sinh, CalcReal(0x1.65aa040000000p+6), CalcReal(0), true},
    {Function::Sinh, CalcReal(0x1.65aa060000000p+6), CalcReal(0), true},
    {Function::Sinh, CalcReal(0x1.65aa080000000p+6), CalcReal(0), true},
    {Function::Sinh, CalcReal(0x1.f400000000000p+9), CalcReal(0), true},
    {Function::Sinh, CalcReal(0x1.fffffe0000000p+127), CalcReal(0), true},
    {Function::Cosh, CalcReal(-0x1.fffffe0000000p+127), CalcReal(0), true},
    {Function::Cosh, CalcReal(-0x1.f400000000000p+9), CalcReal(0), true},
    {Function::Cosh, CalcReal(-0x1.65aa080000000p+6), CalcReal(0), true},
    {Function::Cosh, CalcReal(-0x1.65aa060000000p+6), CalcReal(0), true},
    {Function::Cosh, CalcReal(-0x1.65aa040000000p+6), CalcReal(0), true},
    {Function::Cosh, CalcReal(-0x1.65aa020000000p+6), CalcReal(0), true},
    {Function::Cosh, CalcReal(-0x1.65aa000000000p+6), CalcReal(0), true},
    {Function::Cosh, CalcReal(-0x1.65a9fe0000000p+6), CalcReal(0), true},
    {Function::Cosh, CalcReal(-0x1.65a9fc0000000p+6), CalcReal(0), true},
    {Function::Cosh, CalcReal(-0x1.65a9fa0000000p+6), CalcReal(0), true},
    {Function::Cosh, CalcReal(-0x1.65a9f80000000p+6), CalcReal(0x1.ffffd80000000p+127), false},
    {Function::Cosh, CalcReal(-0x1.65a9f60000000p+6), CalcReal(0x1.fffed80000000p+127), false},
    {Function::Cosh, CalcReal(-0x1.65a9f40000000p+6), CalcReal(0x1.fffdd80000000p+127), false},
    {Function::Cosh, CalcReal(-0x1.65a9f20000000p+6), CalcReal(0x1.fffcd80000000p+127), false},
    {Function::Cosh, CalcReal(-0x1.65a9f00000000p+6), CalcReal(0x1.fffbd80000000p+127), false},
    {Function::Cosh, CalcReal(-0x1.65a9ee0000000p+6), CalcReal(0x1.fffad80000000p+127), false},
    {Function::Cosh, CalcReal(-0x1.65a9ec0000000p+6), CalcReal(0x1.fff9d80000000p+127), false},
    {Function::Cosh, CalcReal(-0x1.65a9ea0000000p+6), CalcReal(0x1.fff8d80000000p+127), false},
    {Function::Cosh, CalcReal(-0x1.65a9e80000000p+6), CalcReal(0x1.fff7d80000000p+127), false},
    {Function::Cosh, CalcReal(-0x1.62e4400000000p+6), CalcReal(0x1.0004040000000p+127), false},
    {Function::Cosh, CalcReal(-0x1.62e43e0000000p+6), CalcReal(0x1.0003840000000p+127), false},
    {Function::Cosh, CalcReal(-0x1.62e43c0000000p+6), CalcReal(0x1.0003040000000p+127), false},
    {Function::Cosh, CalcReal(-0x1.62e43a0000000p+6), CalcReal(0x1.0002840000000p+127), false},
    {Function::Cosh, CalcReal(-0x1.62e4380000000p+6), CalcReal(0x1.0002040000000p+127), false},
    {Function::Cosh, CalcReal(-0x1.62e4360000000p+6), CalcReal(0x1.0001840000000p+127), false},
    {Function::Cosh, CalcReal(-0x1.62e4340000000p+6), CalcReal(0x1.0001040000000p+127), false},
    {Function::Cosh, CalcReal(-0x1.62e4320000000p+6), CalcReal(0x1.0000840000000p+127), false},
    {Function::Cosh, CalcReal(-0x1.62e4300000000p+6), CalcReal(0x1.0000040000000p+127), false},
    {Function::Cosh, CalcReal(-0x1.62e42e0000000p+6), CalcReal(0x1.ffff080000000p+126), false},
    {Function::Cosh, CalcReal(-0x1.62e42c0000000p+6), CalcReal(0x1.fffe080000000p+126), false},
    {Function::Cosh, CalcReal(-0x1.62e42a0000000p+6), CalcReal(0x1.fffd080000000p+126), false},
    {Function::Cosh, CalcReal(-0x1.62e4280000000p+6), CalcReal(0x1.fffc080000000p+126), false},
    {Function::Cosh, CalcReal(-0x1.62e4260000000p+6), CalcReal(0x1.fffb080000000p+126), false},
    {Function::Cosh, CalcReal(-0x1.62e4240000000p+6), CalcReal(0x1.fffa080000000p+126), false},
    {Function::Cosh, CalcReal(-0x1.62e4220000000p+6), CalcReal(0x1.fff9080000000p+126), false},
    {Function::Cosh, CalcReal(-0x1.62e4200000000p+6), CalcReal(0x1.fff8080000000p+126), false},
    {Function::Cosh, CalcReal(-0x1.4000000000000p+4), CalcReal(0x1.ceb0880000000p+27), false},
    {Function::Cosh, CalcReal(-0x1.4000000000000p+3), CalcReal(0x1.5829de0000000p+13), false},
    {Function::Cosh, CalcReal(-0x1.0000000000000p+1), CalcReal(0x1.e18fa00000000p+1), false},
    {Function::Cosh, CalcReal(-0x1.0000000000000p+0), CalcReal(0x1.8b07560000000p+0), false},
    {Function::Cosh, CalcReal(-0x1.0000000000000p-1), CalcReal(0x1.20ac180000000p+0), false},
    {Function::Cosh, CalcReal(-0x1.99999a0000000p-4), CalcReal(0x1.0147f40000000p+0), false},
    {Function::Cosh, CalcReal(-0x1.47ae140000000p-7), CalcReal(0x1.0003460000000p+0), false},
    {Function::Cosh, CalcReal(-0x1.0c6f7a0000000p-20), CalcReal(0x1.0000000000000p+0), false},
    {Function::Cosh, CalcReal(-0x1.0000000000000p-23), CalcReal(0x1.0000000000000p+0), false},
    {Function::Cosh, CalcReal(-0x1.1979980000000p-40), CalcReal(0x1.0000000000000p+0), false},
    {Function::Cosh, CalcReal(-0x1.0000000000000p-46), CalcReal(0x1.0000000000000p+0), false},
    {Function::Cosh, CalcReal(-0x1.4484c00000000p-100), CalcReal(0x1.0000000000000p+0), false},
    {Function::Cosh, CalcReal(-0x1.0000000000000p-126), CalcReal(0x1.0000000000000p+0), false},
    {Function::Cosh, CalcReal(-0x1.0000000000000p-149), CalcReal(0x1.0000000000000p+0), false},
    {Function::Cosh, CalcReal(0x0.0p+0), CalcReal(0x1.0000000000000p+0), false},
    {Function::Cosh, CalcReal(0x1.0000000000000p-149), CalcReal(0x1.0000000000000p+0), false},
    {Function::Cosh, CalcReal(0x1.0000000000000p-126), CalcReal(0x1.0000000000000p+0), false},
    {Function::Cosh, CalcReal(0x1.4484c00000000p-100), CalcReal(0x1.0000000000000p+0), false},
    {Function::Cosh, CalcReal(0x1.0000000000000p-46), CalcReal(0x1.0000000000000p+0), false},
    {Function::Cosh, CalcReal(0x1.1979980000000p-40), CalcReal(0x1.0000000000000p+0), false},
    {Function::Cosh, CalcReal(0x1.0000000000000p-23), CalcReal(0x1.0000000000000p+0), false},
    {Function::Cosh, CalcReal(0x1.0c6f7a0000000p-20), CalcReal(0x1.0000000000000p+0), false},
    {Function::Cosh, CalcReal(0x1.47ae140000000p-7), CalcReal(0x1.0003460000000p+0), false},
    {Function::Cosh, CalcReal(0x1.99999a0000000p-4), CalcReal(0x1.0147f40000000p+0), false},
    {Function::Cosh, CalcReal(0x1.0000000000000p-1), CalcReal(0x1.20ac180000000p+0), false},
    {Function::Cosh, CalcReal(0x1.0000000000000p+0), CalcReal(0x1.8b07560000000p+0), false},
    {Function::Cosh, CalcReal(0x1.0000000000000p+1), CalcReal(0x1.e18fa00000000p+1), false},
    {Function::Cosh, CalcReal(0x1.4000000000000p+3), CalcReal(0x1.5829de0000000p+13), false},
    {Function::Cosh, CalcReal(0x1.4000000000000p+4), CalcReal(0x1.ceb0880000000p+27), false},
    {Function::Cosh, CalcReal(0x1.62e4200000000p+6), CalcReal(0x1.fff8080000000p+126), false},
    {Function::Cosh, CalcReal(0x1.62e4220000000p+6), CalcReal(0x1.fff9080000000p+126), false},
    {Function::Cosh, CalcReal(0x1.62e4240000000p+6), CalcReal(0x1.fffa080000000p+126), false},
    {Function::Cosh, CalcReal(0x1.62e4260000000p+6), CalcReal(0x1.fffb080000000p+126), false},
    {Function::Cosh, CalcReal(0x1.62e4280000000p+6), CalcReal(0x1.fffc080000000p+126), false},
    {Function::Cosh, CalcReal(0x1.62e42a0000000p+6), CalcReal(0x1.fffd080000000p+126), false},
    {Function::Cosh, CalcReal(0x1.62e42c0000000p+6), CalcReal(0x1.fffe080000000p+126), false},
    {Function::Cosh, CalcReal(0x1.62e42e0000000p+6), CalcReal(0x1.ffff080000000p+126), false},
    {Function::Cosh, CalcReal(0x1.62e4300000000p+6), CalcReal(0x1.0000040000000p+127), false},
    {Function::Cosh, CalcReal(0x1.62e4320000000p+6), CalcReal(0x1.0000840000000p+127), false},
    {Function::Cosh, CalcReal(0x1.62e4340000000p+6), CalcReal(0x1.0001040000000p+127), false},
    {Function::Cosh, CalcReal(0x1.62e4360000000p+6), CalcReal(0x1.0001840000000p+127), false},
    {Function::Cosh, CalcReal(0x1.62e4380000000p+6), CalcReal(0x1.0002040000000p+127), false},
    {Function::Cosh, CalcReal(0x1.62e43a0000000p+6), CalcReal(0x1.0002840000000p+127), false},
    {Function::Cosh, CalcReal(0x1.62e43c0000000p+6), CalcReal(0x1.0003040000000p+127), false},
    {Function::Cosh, CalcReal(0x1.62e43e0000000p+6), CalcReal(0x1.0003840000000p+127), false},
    {Function::Cosh, CalcReal(0x1.62e4400000000p+6), CalcReal(0x1.0004040000000p+127), false},
    {Function::Cosh, CalcReal(0x1.65a9e80000000p+6), CalcReal(0x1.fff7d80000000p+127), false},
    {Function::Cosh, CalcReal(0x1.65a9ea0000000p+6), CalcReal(0x1.fff8d80000000p+127), false},
    {Function::Cosh, CalcReal(0x1.65a9ec0000000p+6), CalcReal(0x1.fff9d80000000p+127), false},
    {Function::Cosh, CalcReal(0x1.65a9ee0000000p+6), CalcReal(0x1.fffad80000000p+127), false},
    {Function::Cosh, CalcReal(0x1.65a9f00000000p+6), CalcReal(0x1.fffbd80000000p+127), false},
    {Function::Cosh, CalcReal(0x1.65a9f20000000p+6), CalcReal(0x1.fffcd80000000p+127), false},
    {Function::Cosh, CalcReal(0x1.65a9f40000000p+6), CalcReal(0x1.fffdd80000000p+127), false},
    {Function::Cosh, CalcReal(0x1.65a9f60000000p+6), CalcReal(0x1.fffed80000000p+127), false},
    {Function::Cosh, CalcReal(0x1.65a9f80000000p+6), CalcReal(0x1.ffffd80000000p+127), false},
    {Function::Cosh, CalcReal(0x1.65a9fa0000000p+6), CalcReal(0), true},
    {Function::Cosh, CalcReal(0x1.65a9fc0000000p+6), CalcReal(0), true},
    {Function::Cosh, CalcReal(0x1.65a9fe0000000p+6), CalcReal(0), true},
    {Function::Cosh, CalcReal(0x1.65aa000000000p+6), CalcReal(0), true},
    {Function::Cosh, CalcReal(0x1.65aa020000000p+6), CalcReal(0), true},
    {Function::Cosh, CalcReal(0x1.65aa040000000p+6), CalcReal(0), true},
    {Function::Cosh, CalcReal(0x1.65aa060000000p+6), CalcReal(0), true},
    {Function::Cosh, CalcReal(0x1.65aa080000000p+6), CalcReal(0), true},
    {Function::Cosh, CalcReal(0x1.f400000000000p+9), CalcReal(0), true},
    {Function::Cosh, CalcReal(0x1.fffffe0000000p+127), CalcReal(0), true},
    {Function::Tanh, CalcReal(-0x1.fffffe0000000p+127), CalcReal(-0x1.0000000000000p+0), false},
    {Function::Tanh, CalcReal(-0x1.9000000000000p+6), CalcReal(-0x1.0000000000000p+0), false},
    {Function::Tanh, CalcReal(-0x1.4000000000000p+4), CalcReal(-0x1.0000000000000p+0), false},
    {Function::Tanh, CalcReal(-0x1.4000000000000p+3), CalcReal(-0x1.0000000000000p+0), false},
    {Function::Tanh, CalcReal(-0x1.1542460000000p+3), CalcReal(-0x1.fffffe0000000p-1), false},
    {Function::Tanh, CalcReal(-0x1.4000000000000p+2), CalcReal(-0x1.fff41a0000000p-1), false},
    {Function::Tanh, CalcReal(-0x1.0000000000000p+1), CalcReal(-0x1.ed95060000000p-1), false},
    {Function::Tanh, CalcReal(-0x1.0000000000000p+0), CalcReal(-0x1.85efac0000000p-1), false},
    {Function::Tanh, CalcReal(-0x1.8000000000000p-1), CalcReal(-0x1.45323e0000000p-1), false},
    {Function::Tanh, CalcReal(-0x1.0000000000000p-1), CalcReal(-0x1.d9353e0000000p-2), false},
    {Function::Tanh, CalcReal(-0x1.0000000000000p-2), CalcReal(-0x1.f597ea0000000p-3), false},
    {Function::Tanh, CalcReal(-0x1.99999a0000000p-4), CalcReal(-0x1.983d780000000p-4), false},
    {Function::Tanh, CalcReal(-0x1.47ae140000000p-7), CalcReal(-0x1.47ab480000000p-7), false},
    {Function::Tanh, CalcReal(-0x1.0c6f7a0000000p-20), CalcReal(-0x1.0c6f7a0000000p-20), false},
    {Function::Tanh, CalcReal(-0x1.0000000000000p-23), CalcReal(-0x1.0000000000000p-23), false},
    {Function::Tanh, CalcReal(-0x1.1979980000000p-40), CalcReal(-0x1.1979980000000p-40), false},
    {Function::Tanh, CalcReal(-0x1.0000000000000p-46), CalcReal(-0x1.0000000000000p-46), false},
    {Function::Tanh, CalcReal(-0x1.4484c00000000p-100), CalcReal(-0x1.4484c00000000p-100), false},
    {Function::Tanh, CalcReal(-0x1.0000000000000p-126), CalcReal(-0x1.0000000000000p-126), false},
    {Function::Tanh, CalcReal(-0x1.0000000000000p-149), CalcReal(-0x1.0000000000000p-149), false},
    {Function::Tanh, CalcReal(0x0.0p+0), CalcReal(0x0.0p+0), false},
    {Function::Tanh, CalcReal(0x1.0000000000000p-149), CalcReal(0x1.0000000000000p-149), false},
    {Function::Tanh, CalcReal(0x1.0000000000000p-126), CalcReal(0x1.0000000000000p-126), false},
    {Function::Tanh, CalcReal(0x1.4484c00000000p-100), CalcReal(0x1.4484c00000000p-100), false},
    {Function::Tanh, CalcReal(0x1.0000000000000p-46), CalcReal(0x1.0000000000000p-46), false},
    {Function::Tanh, CalcReal(0x1.1979980000000p-40), CalcReal(0x1.1979980000000p-40), false},
    {Function::Tanh, CalcReal(0x1.0000000000000p-23), CalcReal(0x1.0000000000000p-23), false},
    {Function::Tanh, CalcReal(0x1.0c6f7a0000000p-20), CalcReal(0x1.0c6f7a0000000p-20), false},
    {Function::Tanh, CalcReal(0x1.47ae140000000p-7), CalcReal(0x1.47ab480000000p-7), false},
    {Function::Tanh, CalcReal(0x1.99999a0000000p-4), CalcReal(0x1.983d780000000p-4), false},
    {Function::Tanh, CalcReal(0x1.0000000000000p-2), CalcReal(0x1.f597ea0000000p-3), false},
    {Function::Tanh, CalcReal(0x1.0000000000000p-1), CalcReal(0x1.d9353e0000000p-2), false},
    {Function::Tanh, CalcReal(0x1.8000000000000p-1), CalcReal(0x1.45323e0000000p-1), false},
    {Function::Tanh, CalcReal(0x1.0000000000000p+0), CalcReal(0x1.85efac0000000p-1), false},
    {Function::Tanh, CalcReal(0x1.0000000000000p+1), CalcReal(0x1.ed95060000000p-1), false},
    {Function::Tanh, CalcReal(0x1.4000000000000p+2), CalcReal(0x1.fff41a0000000p-1), false},
    {Function::Tanh, CalcReal(0x1.1542460000000p+3), CalcReal(0x1.fffffe0000000p-1), false},
    {Function::Tanh, CalcReal(0x1.4000000000000p+3), CalcReal(0x1.0000000000000p+0), false},
    {Function::Tanh, CalcReal(0x1.4000000000000p+4), CalcReal(0x1.0000000000000p+0), false},
    {Function::Tanh, CalcReal(0x1.9000000000000p+6), CalcReal(0x1.0000000000000p+0), false},
    {Function::Tanh, CalcReal(0x1.fffffe0000000p+127), CalcReal(0x1.0000000000000p+0), false},
    {Function::Asinh, CalcReal(-0x1.fffffe0000000p+127), CalcReal(-0x1.65a9f80000000p+6), false},
    {Function::Asinh, CalcReal(-0x1.93e5940000000p+99), CalcReal(-0x1.1715320000000p+6), false},
    {Function::Asinh, CalcReal(-0x1.fffffe0000000p+63), CalcReal(-0x1.686fc00000000p+5), false},
    {Function::Asinh, CalcReal(-0x1.2a05f20000000p+33), CalcReal(-0x1.7b81040000000p+4), false},
    {Function::Asinh, CalcReal(-0x1.3880000000000p+13), CalcReal(-0x1.3ce95e0000000p+3), false},
    {Function::Asinh, CalcReal(-0x1.9000000000000p+6), CalcReal(-0x1.53180a0000000p+2), false},
    {Function::Asinh, CalcReal(-0x1.4000000000000p+4), CalcReal(-0x1.d841aa0000000p+1), false},
    {Function::Asinh, CalcReal(-0x1.4000000000000p+3), CalcReal(-0x1.7fc5c60000000p+1), false},
    {Function::Asinh, CalcReal(-0x1.0000000000000p+1), CalcReal(-0x1.7192180000000p+0), false},
    {Function::Asinh, CalcReal(-0x1.0000000000000p+0), CalcReal(-0x1.c343660000000p-1), false},
    {Function::Asinh, CalcReal(-0x1.0000000000000p-1), CalcReal(-0x1.ecc2ca0000000p-2), false},
    {Function::Asinh, CalcReal(-0x1.99999a0000000p-4), CalcReal(-0x1.98eb9e0000000p-4), false},
    {Function::Asinh, CalcReal(-0x1.47ae140000000p-7), CalcReal(-0x1.47acae0000000p-7), false},
    {Function::Asinh, CalcReal(-0x1.0c6f7a0000000p-20), CalcReal(-0x1.0c6f7a0000000p-20), false},
    {Function::Asinh, CalcReal(-0x1.0000000000000p-23), CalcReal(-0x1.0000000000000p-23), false},
    {Function::Asinh, CalcReal(-0x1.1979980000000p-40), CalcReal(-0x1.1979980000000p-40), false},
    {Function::Asinh, CalcReal(-0x1.0000000000000p-46), CalcReal(-0x1.0000000000000p-46), false},
    {Function::Asinh, CalcReal(-0x1.4484c00000000p-100), CalcReal(-0x1.4484c00000000p-100), false},
    {Function::Asinh, CalcReal(-0x1.0000000000000p-126), CalcReal(-0x1.0000000000000p-126), false},
    {Function::Asinh, CalcReal(-0x1.0000000000000p-149), CalcReal(-0x1.0000000000000p-149), false},
    {Function::Asinh, CalcReal(0x0.0p+0), CalcReal(0x0.0p+0), false},
    {Function::Asinh, CalcReal(0x1.0000000000000p-149), CalcReal(0x1.0000000000000p-149), false},
    {Function::Asinh, CalcReal(0x1.0000000000000p-126), CalcReal(0x1.0000000000000p-126), false},
    {Function::Asinh, CalcReal(0x1.4484c00000000p-100), CalcReal(0x1.4484c00000000p-100), false},
    {Function::Asinh, CalcReal(0x1.0000000000000p-46), CalcReal(0x1.0000000000000p-46), false},
    {Function::Asinh, CalcReal(0x1.1979980000000p-40), CalcReal(0x1.1979980000000p-40), false},
    {Function::Asinh, CalcReal(0x1.0000000000000p-23), CalcReal(0x1.0000000000000p-23), false},
    {Function::Asinh, CalcReal(0x1.0c6f7a0000000p-20), CalcReal(0x1.0c6f7a0000000p-20), false},
    {Function::Asinh, CalcReal(0x1.47ae140000000p-7), CalcReal(0x1.47acae0000000p-7), false},
    {Function::Asinh, CalcReal(0x1.99999a0000000p-4), CalcReal(0x1.98eb9e0000000p-4), false},
    {Function::Asinh, CalcReal(0x1.0000000000000p-1), CalcReal(0x1.ecc2ca0000000p-2), false},
    {Function::Asinh, CalcReal(0x1.0000000000000p+0), CalcReal(0x1.c343660000000p-1), false},
    {Function::Asinh, CalcReal(0x1.0000000000000p+1), CalcReal(0x1.7192180000000p+0), false},
    {Function::Asinh, CalcReal(0x1.4000000000000p+3), CalcReal(0x1.7fc5c60000000p+1), false},
    {Function::Asinh, CalcReal(0x1.4000000000000p+4), CalcReal(0x1.d841aa0000000p+1), false},
    {Function::Asinh, CalcReal(0x1.9000000000000p+6), CalcReal(0x1.53180a0000000p+2), false},
    {Function::Asinh, CalcReal(0x1.3880000000000p+13), CalcReal(0x1.3ce95e0000000p+3), false},
    {Function::Asinh, CalcReal(0x1.2a05f20000000p+33), CalcReal(0x1.7b81040000000p+4), false},
    {Function::Asinh, CalcReal(0x1.fffffe0000000p+63), CalcReal(0x1.686fc00000000p+5), false},
    {Function::Asinh, CalcReal(0x1.93e5940000000p+99), CalcReal(0x1.1715320000000p+6), false},
    {Function::Asinh, CalcReal(0x1.fffffe0000000p+127), CalcReal(0x1.65a9f80000000p+6), false},
    {Function::Acosh, CalcReal(0x1.0000000000000p+0), CalcReal(0x0.0p+0), false},
    {Function::Acosh, CalcReal(0x1.0000020000000p+0), CalcReal(0x1.0000000000000p-11), false},
    {Function::Acosh, CalcReal(0x1.0000040000000p+0), CalcReal(0x1.6a09e60000000p-11), false},
    {Function::Acosh, CalcReal(0x1.0000060000000p+0), CalcReal(0x1.bb67ae0000000p-11), false},
    {Function::Acosh, CalcReal(0x1.0000080000000p+0), CalcReal(0x1.fffffe0000000p-11), false},
    {Function::Acosh, CalcReal(0x1.0000100000000p+0), CalcReal(0x1.6a09e40000000p-10), false},
    {Function::Acosh, CalcReal(0x1.0000200000000p+0), CalcReal(0x1.fffffa0000000p-10), false},
    {Function::Acosh, CalcReal(0x1.0000800000000p+0), CalcReal(0x1.ffffea0000000p-9), false},
    {Function::Acosh, CalcReal(0x1.0002000000000p+0), CalcReal(0x1.ffffaa0000000p-8), false},
    {Function::Acosh, CalcReal(0x1.00068e0000000p+0), CalcReal(0x1.cf71b00000000p-7), false},
    {Function::Acosh, CalcReal(0x1.0008000000000p+0), CalcReal(0x1.fffeaa0000000p-7), false},
    {Function::Acosh, CalcReal(0x1.028f5c0000000p+0), CalcReal(0x1.2163d60000000p-3), false},
    {Function::Acosh, CalcReal(0x1.19999a0000000p+0), CalcReal(0x1.c636c60000000p-2), false},
    {Function::Acosh, CalcReal(0x1.8000000000000p+0), CalcReal(0x1.ecc2ca0000000p-1), false},
    {Function::Acosh, CalcReal(0x1.0000000000000p+1), CalcReal(0x1.5124280000000p+0), false},
    {Function::Acosh, CalcReal(0x1.8000000000000p+1), CalcReal(0x1.c343660000000p+0), false},
    {Function::Acosh, CalcReal(0x1.4000000000000p+3), CalcReal(0x1.7f21ee0000000p+1), false},
    {Function::Acosh, CalcReal(0x1.9000000000000p+6), CalcReal(0x1.5317380000000p+2), false},
    {Function::Acosh, CalcReal(0x1.3880000000000p+13), CalcReal(0x1.3ce95e0000000p+3), false},
    {Function::Acosh, CalcReal(0x1.2a05f20000000p+33), CalcReal(0x1.7b81040000000p+4), false},
    {Function::Acosh, CalcReal(0x1.93e5940000000p+99), CalcReal(0x1.1715320000000p+6), false},
    {Function::Acosh, CalcReal(0x1.fffffe0000000p+127), CalcReal(0x1.65a9f80000000p+6), false},
    {Function::Atanh, CalcReal(-0x1.fffffe0000000p-1), CalcReal(-0x1.1542460000000p+3), false},
    {Function::Atanh, CalcReal(-0x1.fffffc0000000p-1), CalcReal(-0x1.0a2b240000000p+3), false},
    {Function::Atanh, CalcReal(-0x1.fffffa0000000p-1), CalcReal(-0x1.03ae5a0000000p+3), false},
    {Function::Atanh, CalcReal(-0x1.fffff80000000p-1), CalcReal(-0x1.fe28040000000p+2), false},
    {Function::Atanh, CalcReal(-0x1.fffff00000000p-1), CalcReal(-0x1.e7f9c20000000p+2), false},
    {Function::Atanh, CalcReal(-0x1.ffffe00000000p-1), CalcReal(-0x1.d1cb7e0000000p+2), false},
    {Function::Atanh, CalcReal(-0x1.ffff800000000p-1), CalcReal(-0x1.a56ef40000000p+2), false},
    {Function::Atanh, CalcReal(-0x1.fffe000000000p-1), CalcReal(-0x1.7912620000000p+2), false},
    {Function::Atanh, CalcReal(-0x1.fff8000000000p-1), CalcReal(-0x1.4cb5ac0000000p+2), false},
    {Function::Atanh, CalcReal(-0x1.ff7cee0000000p-1), CalcReal(-0x1.e66d340000000p+1), false},
    {Function::Atanh, CalcReal(-0x1.fae1480000000p-1), CalcReal(-0x1.52c5860000000p+1), false},
    {Function::Atanh, CalcReal(-0x1.cccccc0000000p-1), CalcReal(-0x1.78e35e0000000p+0), false},
    {Function::Atanh, CalcReal(-0x1.8000000000000p-1), CalcReal(-0x1.f2272a0000000p-1), false},
    {Function::Atanh, CalcReal(-0x1.0000000000000p-1), CalcReal(-0x1.193ea80000000p-1), false},
    {Function::Atanh, CalcReal(-0x1.0000000000000p-2), CalcReal(-0x1.058af00000000p-2), false},
    {Function::Atanh, CalcReal(-0x1.99999a0000000p-4), CalcReal(-0x1.9af93e0000000p-4), false},
    {Function::Atanh, CalcReal(-0x1.47ae140000000p-7), CalcReal(-0x1.47b0e00000000p-7), false},
    {Function::Atanh, CalcReal(-0x1.0c6f7a0000000p-20), CalcReal(-0x1.0c6f7a0000000p-20), false},
    {Function::Atanh, CalcReal(-0x1.0000000000000p-23), CalcReal(-0x1.0000000000000p-23), false},
    {Function::Atanh, CalcReal(-0x1.1979980000000p-40), CalcReal(-0x1.1979980000000p-40), false},
    {Function::Atanh, CalcReal(-0x1.0000000000000p-46), CalcReal(-0x1.0000000000000p-46), false},
    {Function::Atanh, CalcReal(-0x1.4484c00000000p-100), CalcReal(-0x1.4484c00000000p-100), false},
    {Function::Atanh, CalcReal(-0x1.0000000000000p-126), CalcReal(-0x1.0000000000000p-126), false},
    {Function::Atanh, CalcReal(-0x1.0000000000000p-149), CalcReal(-0x1.0000000000000p-149), false},
    {Function::Atanh, CalcReal(0x0.0p+0), CalcReal(0x0.0p+0), false},
    {Function::Atanh, CalcReal(0x1.0000000000000p-149), CalcReal(0x1.0000000000000p-149), false},
    {Function::Atanh, CalcReal(0x1.0000000000000p-126), CalcReal(0x1.0000000000000p-126), false},
    {Function::Atanh, CalcReal(0x1.4484c00000000p-100), CalcReal(0x1.4484c00000000p-100), false},
    {Function::Atanh, CalcReal(0x1.0000000000000p-46), CalcReal(0x1.0000000000000p-46), false},
    {Function::Atanh, CalcReal(0x1.1979980000000p-40), CalcReal(0x1.1979980000000p-40), false},
    {Function::Atanh, CalcReal(0x1.0000000000000p-23), CalcReal(0x1.0000000000000p-23), false},
    {Function::Atanh, CalcReal(0x1.0c6f7a0000000p-20), CalcReal(0x1.0c6f7a0000000p-20), false},
    {Function::Atanh, CalcReal(0x1.47ae140000000p-7), CalcReal(0x1.47b0e00000000p-7), false},
    {Function::Atanh, CalcReal(0x1.99999a0000000p-4), CalcReal(0x1.9af93e0000000p-4), false},
    {Function::Atanh, CalcReal(0x1.0000000000000p-2), CalcReal(0x1.058af00000000p-2), false},
    {Function::Atanh, CalcReal(0x1.0000000000000p-1), CalcReal(0x1.193ea80000000p-1), false},
    {Function::Atanh, CalcReal(0x1.8000000000000p-1), CalcReal(0x1.f2272a0000000p-1), false},
    {Function::Atanh, CalcReal(0x1.cccccc0000000p-1), CalcReal(0x1.78e35e0000000p+0), false},
    {Function::Atanh, CalcReal(0x1.fae1480000000p-1), CalcReal(0x1.52c5860000000p+1), false},
    {Function::Atanh, CalcReal(0x1.ff7cee0000000p-1), CalcReal(0x1.e66d340000000p+1), false},
    {Function::Atanh, CalcReal(0x1.fff8000000000p-1), CalcReal(0x1.4cb5ac0000000p+2), false},
    {Function::Atanh, CalcReal(0x1.fffe000000000p-1), CalcReal(0x1.7912620000000p+2), false},
    {Function::Atanh, CalcReal(0x1.ffff800000000p-1), CalcReal(0x1.a56ef40000000p+2), false},
    {Function::Atanh, CalcReal(0x1.ffffe00000000p-1), CalcReal(0x1.d1cb7e0000000p+2), false},
    {Function::Atanh, CalcReal(0x1.fffff00000000p-1), CalcReal(0x1.e7f9c20000000p+2), false},
    {Function::Atanh, CalcReal(0x1.fffff80000000p-1), CalcReal(0x1.fe28040000000p+2), false},
    {Function::Atanh, CalcReal(0x1.fffffa0000000p-1), CalcReal(0x1.03ae5a0000000p+3), false},
    {Function::Atanh, CalcReal(0x1.fffffc0000000p-1), CalcReal(0x1.0a2b240000000p+3), false},
    {Function::Atanh, CalcReal(0x1.fffffe0000000p-1), CalcReal(0x1.1542460000000p+3), false},
#else
    {Function::Sinh, CalcReal(-0x1.fffffffffffffp+1023), CalcReal(0), true},
    {Function::Sinh, CalcReal(-0x1.f400000000000p+9), CalcReal(0), true},
    {Function::Sinh, CalcReal(-0x1.633ce8fb9f885p+9), CalcReal(0), true},
    {Function::Sinh, CalcReal(-0x1.633ce8fb9f884p+9), CalcReal(0), true},
    {Function::Sinh, CalcReal(-0x1.633ce8fb9f883p+9), CalcReal(0), true},
    {Function::Sinh, CalcReal(-0x1.633ce8fb9f882p+9), CalcReal(0), true},
    {Function::Sinh, CalcReal(-0x1.633ce8fb9f881p+9), CalcReal(0), true},
    {Function::Sinh, CalcReal(-0x1.633ce8fb9f880p+9), CalcReal(0), true},
    {Function::Sinh, CalcReal(-0x1.633ce8fb9f87fp+9), CalcReal(0), true},
    {Function::Sinh, CalcReal(-0x1.633ce8fb9f87ep+9), CalcReal(0), true},
    {Function::Sinh, CalcReal(-0x1.633ce8fb9f87dp+9), CalcReal(-0x1.ffffffffffd3bp+1023), false},
    {Function::Sinh, CalcReal(-0x1.633ce8fb9f87cp+9), CalcReal(-0x1.ffffffffff93bp+1023), false},
    {Function::Sinh, CalcReal(-0x1.633ce8fb9f87bp+9), CalcReal(-0x1.ffffffffff53bp+1023), false},
    {Function::Sinh, CalcReal(-0x1.633ce8fb9f87ap+9), CalcReal(-0x1.ffffffffff13bp+1023), false},
    {Function::Sinh, CalcReal(-0x1.633ce8fb9f879p+9), CalcReal(-0x1.fffffffffed3bp+1023), false},
    {Function::Sinh, CalcReal(-0x1.633ce8fb9f878p+9), CalcReal(-0x1.fffffffffe93bp+1023), false},
    {Function::Sinh, CalcReal(-0x1.633ce8fb9f877p+9), CalcReal(-0x1.fffffffffe53bp+1023), false},
    {Function::Sinh, CalcReal(-0x1.633ce8fb9f876p+9), CalcReal(-0x1.fffffffffe13bp+1023), false},
    {Function::Sinh, CalcReal(-0x1.633ce8fb9f875p+9), CalcReal(-0x1.fffffffffdd3bp+1023), false},
    {Function::Sinh, CalcReal(-0x1.62e42fefa39f7p+9), CalcReal(-0x1.0000000000f95p+1023), false},
    {Function::Sinh, CalcReal(-0x1.62e42fefa39f6p+9), CalcReal(-0x1.0000000000d95p+1023), false},
    {Function::Sinh, CalcReal(-0x1.62e42fefa39f5p+9), CalcReal(-0x1.0000000000b95p+1023), false},
    {Function::Sinh, CalcReal(-0x1.62e42fefa39f4p+9), CalcReal(-0x1.0000000000995p+1023), false},
    {Function::Sinh, CalcReal(-0x1.62e42fefa39f3p+9), CalcReal(-0x1.0000000000795p+1023), false},
    {Function::Sinh, CalcReal(-0x1.62e42fefa39f2p+9), CalcReal(-0x1.0000000000595p+1023), false},
    {Function::Sinh, CalcReal(-0x1.62e42fefa39f1p+9), CalcReal(-0x1.0000000000395p+1023), false},
    {Function::Sinh, CalcReal(-0x1.62e42fefa39f0p+9), CalcReal(-0x1.0000000000195p+1023), false},
    {Function::Sinh, CalcReal(-0x1.62e42fefa39efp+9), CalcReal(-0x1.fffffffffff2ap+1022), false},
    {Function::Sinh, CalcReal(-0x1.62e42fefa39eep+9), CalcReal(-0x1.ffffffffffb2ap+1022), false},
    {Function::Sinh, CalcReal(-0x1.62e42fefa39edp+9), CalcReal(-0x1.ffffffffff72ap+1022), false},
    {Function::Sinh, CalcReal(-0x1.62e42fefa39ecp+9), CalcReal(-0x1.ffffffffff32ap+1022), false},
    {Function::Sinh, CalcReal(-0x1.62e42fefa39ebp+9), CalcReal(-0x1.fffffffffef2ap+1022), false},
    {Function::Sinh, CalcReal(-0x1.62e42fefa39eap+9), CalcReal(-0x1.fffffffffeb2ap+1022), false},
    {Function::Sinh, CalcReal(-0x1.62e42fefa39e9p+9), CalcReal(-0x1.fffffffffe72ap+1022), false},
    {Function::Sinh, CalcReal(-0x1.62e42fefa39e8p+9), CalcReal(-0x1.fffffffffe32ap+1022), false},
    {Function::Sinh, CalcReal(-0x1.62e42fefa39e7p+9), CalcReal(-0x1.fffffffffdf2ap+1022), false},
    {Function::Sinh, CalcReal(-0x1.4000000000000p+4), CalcReal(-0x1.ceb088b68e804p+27), false},
    {Function::Sinh, CalcReal(-0x1.4000000000000p+3), CalcReal(-0x1.5829dced69992p+13), false},
    {Function::Sinh, CalcReal(-0x1.0000000000000p+1), CalcReal(-0x1.d03cf63b6e19fp+1), false},
    {Function::Sinh, CalcReal(-0x1.0000000000000p+0), CalcReal(-0x1.2cd9fc44eb982p+0), false},
    {Function::Sinh, CalcReal(-0x1.0000000000000p-1), CalcReal(-0x1.0acd00fe63b97p-1), false},
    {Function::Sinh, CalcReal(-0x1.999999999999ap-4), CalcReal(-0x1.9a487337b59b3p-4), false},
    {Function::Sinh, CalcReal(-0x1.47ae147ae147bp-7), CalcReal(-0x1.47af7a654e9efp-7), false},
    {Function::Sinh, CalcReal(-0x1.0c6f7a0b5ed8dp-20), CalcReal(-0x1.0c6f7a0b5f0a0p-20), false},
    {Function::Sinh, CalcReal(-0x1.19799812dea11p-40), CalcReal(-0x1.19799812dea11p-40), false},
    {Function::Sinh, CalcReal(-0x1.0000000000000p-52), CalcReal(-0x1.0000000000000p-52), false},
    {Function::Sinh, CalcReal(-0x1.4484bfeebc2a0p-100), CalcReal(-0x1.4484bfeebc2a0p-100), false},
    {Function::Sinh, CalcReal(-0x1.0000000000000p-104), CalcReal(-0x1.0000000000000p-104), false},
    {Function::Sinh, CalcReal(-0x1.0000000000000p-1022), CalcReal(-0x1.0000000000000p-1022), false},
    {Function::Sinh, CalcReal(-0x0.0000000000001p-1022), CalcReal(-0x0.0000000000001p-1022), false},
    {Function::Sinh, CalcReal(0x0.0p+0), CalcReal(0x0.0p+0), false},
    {Function::Sinh, CalcReal(0x0.0000000000001p-1022), CalcReal(0x0.0000000000001p-1022), false},
    {Function::Sinh, CalcReal(0x1.0000000000000p-1022), CalcReal(0x1.0000000000000p-1022), false},
    {Function::Sinh, CalcReal(0x1.0000000000000p-104), CalcReal(0x1.0000000000000p-104), false},
    {Function::Sinh, CalcReal(0x1.4484bfeebc2a0p-100), CalcReal(0x1.4484bfeebc2a0p-100), false},
    {Function::Sinh, CalcReal(0x1.0000000000000p-52), CalcReal(0x1.0000000000000p-52), false},
    {Function::Sinh, CalcReal(0x1.19799812dea11p-40), CalcReal(0x1.19799812dea11p-40), false},
    {Function::Sinh, CalcReal(0x1.0c6f7a0b5ed8dp-20), CalcReal(0x1.0c6f7a0b5f0a0p-20), false},
    {Function::Sinh, CalcReal(0x1.47ae147ae147bp-7), CalcReal(0x1.47af7a654e9efp-7), false},
    {Function::Sinh, CalcReal(0x1.999999999999ap-4), CalcReal(0x1.9a487337b59b3p-4), false},
    {Function::Sinh, CalcReal(0x1.0000000000000p-1), CalcReal(0x1.0acd00fe63b97p-1), false},
    {Function::Sinh, CalcReal(0x1.0000000000000p+0), CalcReal(0x1.2cd9fc44eb982p+0), false},
    {Function::Sinh, CalcReal(0x1.0000000000000p+1), CalcReal(0x1.d03cf63b6e19fp+1), false},
    {Function::Sinh, CalcReal(0x1.4000000000000p+3), CalcReal(0x1.5829dced69992p+13), false},
    {Function::Sinh, CalcReal(0x1.4000000000000p+4), CalcReal(0x1.ceb088b68e804p+27), false},
    {Function::Sinh, CalcReal(0x1.62e42fefa39e7p+9), CalcReal(0x1.fffffffffdf2ap+1022), false},
    {Function::Sinh, CalcReal(0x1.62e42fefa39e8p+9), CalcReal(0x1.fffffffffe32ap+1022), false},
    {Function::Sinh, CalcReal(0x1.62e42fefa39e9p+9), CalcReal(0x1.fffffffffe72ap+1022), false},
    {Function::Sinh, CalcReal(0x1.62e42fefa39eap+9), CalcReal(0x1.fffffffffeb2ap+1022), false},
    {Function::Sinh, CalcReal(0x1.62e42fefa39ebp+9), CalcReal(0x1.fffffffffef2ap+1022), false},
    {Function::Sinh, CalcReal(0x1.62e42fefa39ecp+9), CalcReal(0x1.ffffffffff32ap+1022), false},
    {Function::Sinh, CalcReal(0x1.62e42fefa39edp+9), CalcReal(0x1.ffffffffff72ap+1022), false},
    {Function::Sinh, CalcReal(0x1.62e42fefa39eep+9), CalcReal(0x1.ffffffffffb2ap+1022), false},
    {Function::Sinh, CalcReal(0x1.62e42fefa39efp+9), CalcReal(0x1.fffffffffff2ap+1022), false},
    {Function::Sinh, CalcReal(0x1.62e42fefa39f0p+9), CalcReal(0x1.0000000000195p+1023), false},
    {Function::Sinh, CalcReal(0x1.62e42fefa39f1p+9), CalcReal(0x1.0000000000395p+1023), false},
    {Function::Sinh, CalcReal(0x1.62e42fefa39f2p+9), CalcReal(0x1.0000000000595p+1023), false},
    {Function::Sinh, CalcReal(0x1.62e42fefa39f3p+9), CalcReal(0x1.0000000000795p+1023), false},
    {Function::Sinh, CalcReal(0x1.62e42fefa39f4p+9), CalcReal(0x1.0000000000995p+1023), false},
    {Function::Sinh, CalcReal(0x1.62e42fefa39f5p+9), CalcReal(0x1.0000000000b95p+1023), false},
    {Function::Sinh, CalcReal(0x1.62e42fefa39f6p+9), CalcReal(0x1.0000000000d95p+1023), false},
    {Function::Sinh, CalcReal(0x1.62e42fefa39f7p+9), CalcReal(0x1.0000000000f95p+1023), false},
    {Function::Sinh, CalcReal(0x1.633ce8fb9f875p+9), CalcReal(0x1.fffffffffdd3bp+1023), false},
    {Function::Sinh, CalcReal(0x1.633ce8fb9f876p+9), CalcReal(0x1.fffffffffe13bp+1023), false},
    {Function::Sinh, CalcReal(0x1.633ce8fb9f877p+9), CalcReal(0x1.fffffffffe53bp+1023), false},
    {Function::Sinh, CalcReal(0x1.633ce8fb9f878p+9), CalcReal(0x1.fffffffffe93bp+1023), false},
    {Function::Sinh, CalcReal(0x1.633ce8fb9f879p+9), CalcReal(0x1.fffffffffed3bp+1023), false},
    {Function::Sinh, CalcReal(0x1.633ce8fb9f87ap+9), CalcReal(0x1.ffffffffff13bp+1023), false},
    {Function::Sinh, CalcReal(0x1.633ce8fb9f87bp+9), CalcReal(0x1.ffffffffff53bp+1023), false},
    {Function::Sinh, CalcReal(0x1.633ce8fb9f87cp+9), CalcReal(0x1.ffffffffff93bp+1023), false},
    {Function::Sinh, CalcReal(0x1.633ce8fb9f87dp+9), CalcReal(0x1.ffffffffffd3bp+1023), false},
    {Function::Sinh, CalcReal(0x1.633ce8fb9f87ep+9), CalcReal(0), true},
    {Function::Sinh, CalcReal(0x1.633ce8fb9f87fp+9), CalcReal(0), true},
    {Function::Sinh, CalcReal(0x1.633ce8fb9f880p+9), CalcReal(0), true},
    {Function::Sinh, CalcReal(0x1.633ce8fb9f881p+9), CalcReal(0), true},
    {Function::Sinh, CalcReal(0x1.633ce8fb9f882p+9), CalcReal(0), true},
    {Function::Sinh, CalcReal(0x1.633ce8fb9f883p+9), CalcReal(0), true},
    {Function::Sinh, CalcReal(0x1.633ce8fb9f884p+9), CalcReal(0), true},
    {Function::Sinh, CalcReal(0x1.633ce8fb9f885p+9), CalcReal(0), true},
    {Function::Sinh, CalcReal(0x1.f400000000000p+9), CalcReal(0), true},
    {Function::Sinh, CalcReal(0x1.fffffffffffffp+1023), CalcReal(0), true},
    {Function::Cosh, CalcReal(-0x1.fffffffffffffp+1023), CalcReal(0), true},
    {Function::Cosh, CalcReal(-0x1.f400000000000p+9), CalcReal(0), true},
    {Function::Cosh, CalcReal(-0x1.633ce8fb9f885p+9), CalcReal(0), true},
    {Function::Cosh, CalcReal(-0x1.633ce8fb9f884p+9), CalcReal(0), true},
    {Function::Cosh, CalcReal(-0x1.633ce8fb9f883p+9), CalcReal(0), true},
    {Function::Cosh, CalcReal(-0x1.633ce8fb9f882p+9), CalcReal(0), true},
    {Function::Cosh, CalcReal(-0x1.633ce8fb9f881p+9), CalcReal(0), true},
    {Function::Cosh, CalcReal(-0x1.633ce8fb9f880p+9), CalcReal(0), true},
    {Function::Cosh, CalcReal(-0x1.633ce8fb9f87fp+9), CalcReal(0), true},
    {Function::Cosh, CalcReal(-0x1.633ce8fb9f87ep+9), CalcReal(0), true},
    {Function::Cosh, CalcReal(-0x1.633ce8fb9f87dp+9), CalcReal(0x1.ffffffffffd3bp+1023), false},
    {Function::Cosh, CalcReal(-0x1.633ce8fb9f87cp+9), CalcReal(0x1.ffffffffff93bp+1023), false},
    {Function::Cosh, CalcReal(-0x1.633ce8fb9f87bp+9), CalcReal(0x1.ffffffffff53bp+1023), false},
    {Function::Cosh, CalcReal(-0x1.633ce8fb9f87ap+9), CalcReal(0x1.ffffffffff13bp+1023), false},
    {Function::Cosh, CalcReal(-0x1.633ce8fb9f879p+9), CalcReal(0x1.fffffffffed3bp+1023), false},
    {Function::Cosh, CalcReal(-0x1.633ce8fb9f878p+9), CalcReal(0x1.fffffffffe93bp+1023), false},
    {Function::Cosh, CalcReal(-0x1.633ce8fb9f877p+9), CalcReal(0x1.fffffffffe53bp+1023), false},
    {Function::Cosh, CalcReal(-0x1.633ce8fb9f876p+9), CalcReal(0x1.fffffffffe13bp+1023), false},
    {Function::Cosh, CalcReal(-0x1.633ce8fb9f875p+9), CalcReal(0x1.fffffffffdd3bp+1023), false},
    {Function::Cosh, CalcReal(-0x1.62e42fefa39f7p+9), CalcReal(0x1.0000000000f95p+1023), false},
    {Function::Cosh, CalcReal(-0x1.62e42fefa39f6p+9), CalcReal(0x1.0000000000d95p+1023), false},
    {Function::Cosh, CalcReal(-0x1.62e42fefa39f5p+9), CalcReal(0x1.0000000000b95p+1023), false},
    {Function::Cosh, CalcReal(-0x1.62e42fefa39f4p+9), CalcReal(0x1.0000000000995p+1023), false},
    {Function::Cosh, CalcReal(-0x1.62e42fefa39f3p+9), CalcReal(0x1.0000000000795p+1023), false},
    {Function::Cosh, CalcReal(-0x1.62e42fefa39f2p+9), CalcReal(0x1.0000000000595p+1023), false},
    {Function::Cosh, CalcReal(-0x1.62e42fefa39f1p+9), CalcReal(0x1.0000000000395p+1023), false},
    {Function::Cosh, CalcReal(-0x1.62e42fefa39f0p+9), CalcReal(0x1.0000000000195p+1023), false},
    {Function::Cosh, CalcReal(-0x1.62e42fefa39efp+9), CalcReal(0x1.fffffffffff2ap+1022), false},
    {Function::Cosh, CalcReal(-0x1.62e42fefa39eep+9), CalcReal(0x1.ffffffffffb2ap+1022), false},
    {Function::Cosh, CalcReal(-0x1.62e42fefa39edp+9), CalcReal(0x1.ffffffffff72ap+1022), false},
    {Function::Cosh, CalcReal(-0x1.62e42fefa39ecp+9), CalcReal(0x1.ffffffffff32ap+1022), false},
    {Function::Cosh, CalcReal(-0x1.62e42fefa39ebp+9), CalcReal(0x1.fffffffffef2ap+1022), false},
    {Function::Cosh, CalcReal(-0x1.62e42fefa39eap+9), CalcReal(0x1.fffffffffeb2ap+1022), false},
    {Function::Cosh, CalcReal(-0x1.62e42fefa39e9p+9), CalcReal(0x1.fffffffffe72ap+1022), false},
    {Function::Cosh, CalcReal(-0x1.62e42fefa39e8p+9), CalcReal(0x1.fffffffffe32ap+1022), false},
    {Function::Cosh, CalcReal(-0x1.62e42fefa39e7p+9), CalcReal(0x1.fffffffffdf2ap+1022), false},
    {Function::Cosh, CalcReal(-0x1.4000000000000p+4), CalcReal(0x1.ceb088b68e804p+27), false},
    {Function::Cosh, CalcReal(-0x1.4000000000000p+3), CalcReal(0x1.5829dd053712dp+13), false},
    {Function::Cosh, CalcReal(-0x1.0000000000000p+1), CalcReal(0x1.e18fa0df2d9bcp+1), false},
    {Function::Cosh, CalcReal(-0x1.0000000000000p+0), CalcReal(0x1.8b07551d9f550p+0), false},
    {Function::Cosh, CalcReal(-0x1.0000000000000p-1), CalcReal(0x1.20ac1862ae8d0p+0), false},
    {Function::Cosh, CalcReal(-0x1.999999999999ap-4), CalcReal(0x1.0147f40224b38p+0), false},
    {Function::Cosh, CalcReal(-0x1.47ae147ae147bp-7), CalcReal(0x1.000346de27853p+0), false},
    {Function::Cosh, CalcReal(-0x1.0c6f7a0b5ed8dp-20), CalcReal(0x1.00000000008ccp+0), false},
    {Function::Cosh, CalcReal(-0x1.19799812dea11p-40), CalcReal(0x1.0000000000000p+0), false},
    {Function::Cosh, CalcReal(-0x1.0000000000000p-52), CalcReal(0x1.0000000000000p+0), false},
    {Function::Cosh, CalcReal(-0x1.4484bfeebc2a0p-100), CalcReal(0x1.0000000000000p+0), false},
    {Function::Cosh, CalcReal(-0x1.0000000000000p-104), CalcReal(0x1.0000000000000p+0), false},
    {Function::Cosh, CalcReal(-0x1.0000000000000p-1022), CalcReal(0x1.0000000000000p+0), false},
    {Function::Cosh, CalcReal(-0x0.0000000000001p-1022), CalcReal(0x1.0000000000000p+0), false},
    {Function::Cosh, CalcReal(0x0.0p+0), CalcReal(0x1.0000000000000p+0), false},
    {Function::Cosh, CalcReal(0x0.0000000000001p-1022), CalcReal(0x1.0000000000000p+0), false},
    {Function::Cosh, CalcReal(0x1.0000000000000p-1022), CalcReal(0x1.0000000000000p+0), false},
    {Function::Cosh, CalcReal(0x1.0000000000000p-104), CalcReal(0x1.0000000000000p+0), false},
    {Function::Cosh, CalcReal(0x1.4484bfeebc2a0p-100), CalcReal(0x1.0000000000000p+0), false},
    {Function::Cosh, CalcReal(0x1.0000000000000p-52), CalcReal(0x1.0000000000000p+0), false},
    {Function::Cosh, CalcReal(0x1.19799812dea11p-40), CalcReal(0x1.0000000000000p+0), false},
    {Function::Cosh, CalcReal(0x1.0c6f7a0b5ed8dp-20), CalcReal(0x1.00000000008ccp+0), false},
    {Function::Cosh, CalcReal(0x1.47ae147ae147bp-7), CalcReal(0x1.000346de27853p+0), false},
    {Function::Cosh, CalcReal(0x1.999999999999ap-4), CalcReal(0x1.0147f40224b38p+0), false},
    {Function::Cosh, CalcReal(0x1.0000000000000p-1), CalcReal(0x1.20ac1862ae8d0p+0), false},
    {Function::Cosh, CalcReal(0x1.0000000000000p+0), CalcReal(0x1.8b07551d9f550p+0), false},
    {Function::Cosh, CalcReal(0x1.0000000000000p+1), CalcReal(0x1.e18fa0df2d9bcp+1), false},
    {Function::Cosh, CalcReal(0x1.4000000000000p+3), CalcReal(0x1.5829dd053712dp+13), false},
    {Function::Cosh, CalcReal(0x1.4000000000000p+4), CalcReal(0x1.ceb088b68e804p+27), false},
    {Function::Cosh, CalcReal(0x1.62e42fefa39e7p+9), CalcReal(0x1.fffffffffdf2ap+1022), false},
    {Function::Cosh, CalcReal(0x1.62e42fefa39e8p+9), CalcReal(0x1.fffffffffe32ap+1022), false},
    {Function::Cosh, CalcReal(0x1.62e42fefa39e9p+9), CalcReal(0x1.fffffffffe72ap+1022), false},
    {Function::Cosh, CalcReal(0x1.62e42fefa39eap+9), CalcReal(0x1.fffffffffeb2ap+1022), false},
    {Function::Cosh, CalcReal(0x1.62e42fefa39ebp+9), CalcReal(0x1.fffffffffef2ap+1022), false},
    {Function::Cosh, CalcReal(0x1.62e42fefa39ecp+9), CalcReal(0x1.ffffffffff32ap+1022), false},
    {Function::Cosh, CalcReal(0x1.62e42fefa39edp+9), CalcReal(0x1.ffffffffff72ap+1022), false},
    {Function::Cosh, CalcReal(0x1.62e42fefa39eep+9), CalcReal(0x1.ffffffffffb2ap+1022), false},
    {Function::Cosh, CalcReal(0x1.62e42fefa39efp+9), CalcReal(0x1.fffffffffff2ap+1022), false},
    {Function::Cosh, CalcReal(0x1.62e42fefa39f0p+9), CalcReal(0x1.0000000000195p+1023), false},
    {Function::Cosh, CalcReal(0x1.62e42fefa39f1p+9), CalcReal(0x1.0000000000395p+1023), false},
    {Function::Cosh, CalcReal(0x1.62e42fefa39f2p+9), CalcReal(0x1.0000000000595p+1023), false},
    {Function::Cosh, CalcReal(0x1.62e42fefa39f3p+9), CalcReal(0x1.0000000000795p+1023), false},
    {Function::Cosh, CalcReal(0x1.62e42fefa39f4p+9), CalcReal(0x1.0000000000995p+1023), false},
    {Function::Cosh, CalcReal(0x1.62e42fefa39f5p+9), CalcReal(0x1.0000000000b95p+1023), false},
    {Function::Cosh, CalcReal(0x1.62e42fefa39f6p+9), CalcReal(0x1.0000000000d95p+1023), false},
    {Function::Cosh, CalcReal(0x1.62e42fefa39f7p+9), CalcReal(0x1.0000000000f95p+1023), false},
    {Function::Cosh, CalcReal(0x1.633ce8fb9f875p+9), CalcReal(0x1.fffffffffdd3bp+1023), false},
    {Function::Cosh, CalcReal(0x1.633ce8fb9f876p+9), CalcReal(0x1.fffffffffe13bp+1023), false},
    {Function::Cosh, CalcReal(0x1.633ce8fb9f877p+9), CalcReal(0x1.fffffffffe53bp+1023), false},
    {Function::Cosh, CalcReal(0x1.633ce8fb9f878p+9), CalcReal(0x1.fffffffffe93bp+1023), false},
    {Function::Cosh, CalcReal(0x1.633ce8fb9f879p+9), CalcReal(0x1.fffffffffed3bp+1023), false},
    {Function::Cosh, CalcReal(0x1.633ce8fb9f87ap+9), CalcReal(0x1.ffffffffff13bp+1023), false},
    {Function::Cosh, CalcReal(0x1.633ce8fb9f87bp+9), CalcReal(0x1.ffffffffff53bp+1023), false},
    {Function::Cosh, CalcReal(0x1.633ce8fb9f87cp+9), CalcReal(0x1.ffffffffff93bp+1023), false},
    {Function::Cosh, CalcReal(0x1.633ce8fb9f87dp+9), CalcReal(0x1.ffffffffffd3bp+1023), false},
    {Function::Cosh, CalcReal(0x1.633ce8fb9f87ep+9), CalcReal(0), true},
    {Function::Cosh, CalcReal(0x1.633ce8fb9f87fp+9), CalcReal(0), true},
    {Function::Cosh, CalcReal(0x1.633ce8fb9f880p+9), CalcReal(0), true},
    {Function::Cosh, CalcReal(0x1.633ce8fb9f881p+9), CalcReal(0), true},
    {Function::Cosh, CalcReal(0x1.633ce8fb9f882p+9), CalcReal(0), true},
    {Function::Cosh, CalcReal(0x1.633ce8fb9f883p+9), CalcReal(0), true},
    {Function::Cosh, CalcReal(0x1.633ce8fb9f884p+9), CalcReal(0), true},
    {Function::Cosh, CalcReal(0x1.633ce8fb9f885p+9), CalcReal(0), true},
    {Function::Cosh, CalcReal(0x1.f400000000000p+9), CalcReal(0), true},
    {Function::Cosh, CalcReal(0x1.fffffffffffffp+1023), CalcReal(0), true},
    {Function::Tanh, CalcReal(-0x1.fffffffffffffp+1023), CalcReal(-0x1.0000000000000p+0), false},
    {Function::Tanh, CalcReal(-0x1.9000000000000p+6), CalcReal(-0x1.0000000000000p+0), false},
    {Function::Tanh, CalcReal(-0x1.4000000000000p+4), CalcReal(-0x1.0000000000000p+0), false},
    {Function::Tanh, CalcReal(-0x1.2b708872320e2p+4), CalcReal(-0x1.fffffffffffffp-1), false},
    {Function::Tanh, CalcReal(-0x1.4000000000000p+3), CalcReal(-0x1.ffffffdc96f35p-1), false},
    {Function::Tanh, CalcReal(-0x1.4000000000000p+2), CalcReal(-0x1.fff419668df11p-1), false},
    {Function::Tanh, CalcReal(-0x1.0000000000000p+1), CalcReal(-0x1.ed9505e1bc3d4p-1), false},
    {Function::Tanh, CalcReal(-0x1.0000000000000p+0), CalcReal(-0x1.85efab514f394p-1), false},
    {Function::Tanh, CalcReal(-0x1.8000000000000p-1), CalcReal(-0x1.45323e552f228p-1), false},
    {Function::Tanh, CalcReal(-0x1.0000000000000p-1), CalcReal(-0x1.d9353d7568af3p-2), false},
    {Function::Tanh, CalcReal(-0x1.0000000000000p-2), CalcReal(-0x1.f597ea69a1c86p-3), false},
    {Function::Tanh, CalcReal(-0x1.999999999999ap-4), CalcReal(-0x1.983d7795f413ap-4), false},
    {Function::Tanh, CalcReal(-0x1.47ae147ae147bp-7), CalcReal(-0x1.47ab48ae4595ep-7), false},
    {Function::Tanh, CalcReal(-0x1.0c6f7a0b5ed8dp-20), CalcReal(-0x1.0c6f7a0b5e767p-20), false},
    {Function::Tanh, CalcReal(-0x1.19799812dea11p-40), CalcReal(-0x1.19799812dea11p-40), false},
    {Function::Tanh, CalcReal(-0x1.0000000000000p-52), CalcReal(-0x1.0000000000000p-52), false},
    {Function::Tanh, CalcReal(-0x1.4484bfeebc2a0p-100), CalcReal(-0x1.4484bfeebc2a0p-100), false},
    {Function::Tanh, CalcReal(-0x1.0000000000000p-104), CalcReal(-0x1.0000000000000p-104), false},
    {Function::Tanh, CalcReal(-0x1.0000000000000p-1022), CalcReal(-0x1.0000000000000p-1022), false},
    {Function::Tanh, CalcReal(-0x0.0000000000001p-1022), CalcReal(-0x0.0000000000001p-1022), false},
    {Function::Tanh, CalcReal(0x0.0p+0), CalcReal(0x0.0p+0), false},
    {Function::Tanh, CalcReal(0x0.0000000000001p-1022), CalcReal(0x0.0000000000001p-1022), false},
    {Function::Tanh, CalcReal(0x1.0000000000000p-1022), CalcReal(0x1.0000000000000p-1022), false},
    {Function::Tanh, CalcReal(0x1.0000000000000p-104), CalcReal(0x1.0000000000000p-104), false},
    {Function::Tanh, CalcReal(0x1.4484bfeebc2a0p-100), CalcReal(0x1.4484bfeebc2a0p-100), false},
    {Function::Tanh, CalcReal(0x1.0000000000000p-52), CalcReal(0x1.0000000000000p-52), false},
    {Function::Tanh, CalcReal(0x1.19799812dea11p-40), CalcReal(0x1.19799812dea11p-40), false},
    {Function::Tanh, CalcReal(0x1.0c6f7a0b5ed8dp-20), CalcReal(0x1.0c6f7a0b5e767p-20), false},
    {Function::Tanh, CalcReal(0x1.47ae147ae147bp-7), CalcReal(0x1.47ab48ae4595ep-7), false},
    {Function::Tanh, CalcReal(0x1.999999999999ap-4), CalcReal(0x1.983d7795f413ap-4), false},
    {Function::Tanh, CalcReal(0x1.0000000000000p-2), CalcReal(0x1.f597ea69a1c86p-3), false},
    {Function::Tanh, CalcReal(0x1.0000000000000p-1), CalcReal(0x1.d9353d7568af3p-2), false},
    {Function::Tanh, CalcReal(0x1.8000000000000p-1), CalcReal(0x1.45323e552f228p-1), false},
    {Function::Tanh, CalcReal(0x1.0000000000000p+0), CalcReal(0x1.85efab514f394p-1), false},
    {Function::Tanh, CalcReal(0x1.0000000000000p+1), CalcReal(0x1.ed9505e1bc3d4p-1), false},
    {Function::Tanh, CalcReal(0x1.4000000000000p+2), CalcReal(0x1.fff419668df11p-1), false},
    {Function::Tanh, CalcReal(0x1.4000000000000p+3), CalcReal(0x1.ffffffdc96f35p-1), false},
    {Function::Tanh, CalcReal(0x1.2b708872320e2p+4), CalcReal(0x1.fffffffffffffp-1), false},
    {Function::Tanh, CalcReal(0x1.4000000000000p+4), CalcReal(0x1.0000000000000p+0), false},
    {Function::Tanh, CalcReal(0x1.9000000000000p+6), CalcReal(0x1.0000000000000p+0), false},
    {Function::Tanh, CalcReal(0x1.fffffffffffffp+1023), CalcReal(0x1.0000000000000p+0), false},
    {Function::Asinh, CalcReal(-0x1.fffffffffffffp+1023), CalcReal(-0x1.633ce8fb9f87ep+9), false},
    {Function::Asinh, CalcReal(-0x1.7e43c8800759cp+996), CalcReal(-0x1.59bbfd8b83e44p+9), false},
    {Function::Asinh, CalcReal(-0x1.4e718d7d7625ap+664), CalcReal(-0x1.cd35cd6cad20fp+8), false},
    {Function::Asinh, CalcReal(-0x1.fffffffffffffp+511), CalcReal(-0x1.6395a2079b70cp+8), false},
    {Function::Asinh, CalcReal(-0x1.249ad2594c37dp+332), CalcReal(-0x1.cde73f84a4f2cp+7), false},
    {Function::Asinh, CalcReal(-0x1.93e5939a08ceap+99), CalcReal(-0x1.1715325f7f438p+6), false},
    {Function::Asinh, CalcReal(-0x1.2a05f20000000p+33), CalcReal(-0x1.7b810429a7c2ap+4), false},
    {Function::Asinh, CalcReal(-0x1.3880000000000p+13), CalcReal(-0x1.3ce95ebba7243p+3), false},
    {Function::Asinh, CalcReal(-0x1.9000000000000p+6), CalcReal(-0x1.53180a93d3c2ap+2), false},
    {Function::Asinh, CalcReal(-0x1.4000000000000p+4), CalcReal(-0x1.d841a9abe2ebbp+1), false},
    {Function::Asinh, CalcReal(-0x1.4000000000000p+3), CalcReal(-0x1.7fc5c506d2bdbp+1), false},
    {Function::Asinh, CalcReal(-0x1.0000000000000p+1), CalcReal(-0x1.719218313d087p+0), false},
    {Function::Asinh, CalcReal(-0x1.0000000000000p+0), CalcReal(-0x1.c34366179d427p-1), false},
    {Function::Asinh, CalcReal(-0x1.0000000000000p-1), CalcReal(-0x1.ecc2caec5160ap-2), false},
    {Function::Asinh, CalcReal(-0x1.999999999999ap-4), CalcReal(-0x1.98eb9e7e5fc3ep-4), false},
    {Function::Asinh, CalcReal(-0x1.47ae147ae147bp-7), CalcReal(-0x1.47acae9508b07p-7), false},
    {Function::Asinh, CalcReal(-0x1.0c6f7a0b5ed8dp-20), CalcReal(-0x1.0c6f7a0b5ea7ap-20), false},
    {Function::Asinh, CalcReal(-0x1.19799812dea11p-40), CalcReal(-0x1.19799812dea11p-40), false},
    {Function::Asinh, CalcReal(-0x1.0000000000000p-52), CalcReal(-0x1.0000000000000p-52), false},
    {Function::Asinh, CalcReal(-0x1.4484bfeebc2a0p-100), CalcReal(-0x1.4484bfeebc2a0p-100), false},
    {Function::Asinh, CalcReal(-0x1.0000000000000p-104), CalcReal(-0x1.0000000000000p-104), false},
    {Function::Asinh, CalcReal(-0x1.0000000000000p-1022), CalcReal(-0x1.0000000000000p-1022), false},
    {Function::Asinh, CalcReal(-0x0.0000000000001p-1022), CalcReal(-0x0.0000000000001p-1022), false},
    {Function::Asinh, CalcReal(0x0.0p+0), CalcReal(0x0.0p+0), false},
    {Function::Asinh, CalcReal(0x0.0000000000001p-1022), CalcReal(0x0.0000000000001p-1022), false},
    {Function::Asinh, CalcReal(0x1.0000000000000p-1022), CalcReal(0x1.0000000000000p-1022), false},
    {Function::Asinh, CalcReal(0x1.0000000000000p-104), CalcReal(0x1.0000000000000p-104), false},
    {Function::Asinh, CalcReal(0x1.4484bfeebc2a0p-100), CalcReal(0x1.4484bfeebc2a0p-100), false},
    {Function::Asinh, CalcReal(0x1.0000000000000p-52), CalcReal(0x1.0000000000000p-52), false},
    {Function::Asinh, CalcReal(0x1.19799812dea11p-40), CalcReal(0x1.19799812dea11p-40), false},
    {Function::Asinh, CalcReal(0x1.0c6f7a0b5ed8dp-20), CalcReal(0x1.0c6f7a0b5ea7ap-20), false},
    {Function::Asinh, CalcReal(0x1.47ae147ae147bp-7), CalcReal(0x1.47acae9508b07p-7), false},
    {Function::Asinh, CalcReal(0x1.999999999999ap-4), CalcReal(0x1.98eb9e7e5fc3ep-4), false},
    {Function::Asinh, CalcReal(0x1.0000000000000p-1), CalcReal(0x1.ecc2caec5160ap-2), false},
    {Function::Asinh, CalcReal(0x1.0000000000000p+0), CalcReal(0x1.c34366179d427p-1), false},
    {Function::Asinh, CalcReal(0x1.0000000000000p+1), CalcReal(0x1.719218313d087p+0), false},
    {Function::Asinh, CalcReal(0x1.4000000000000p+3), CalcReal(0x1.7fc5c506d2bdbp+1), false},
    {Function::Asinh, CalcReal(0x1.4000000000000p+4), CalcReal(0x1.d841a9abe2ebbp+1), false},
    {Function::Asinh, CalcReal(0x1.9000000000000p+6), CalcReal(0x1.53180a93d3c2ap+2), false},
    {Function::Asinh, CalcReal(0x1.3880000000000p+13), CalcReal(0x1.3ce95ebba7243p+3), false},
    {Function::Asinh, CalcReal(0x1.2a05f20000000p+33), CalcReal(0x1.7b810429a7c2ap+4), false},
    {Function::Asinh, CalcReal(0x1.93e5939a08ceap+99), CalcReal(0x1.1715325f7f438p+6), false},
    {Function::Asinh, CalcReal(0x1.249ad2594c37dp+332), CalcReal(0x1.cde73f84a4f2cp+7), false},
    {Function::Asinh, CalcReal(0x1.fffffffffffffp+511), CalcReal(0x1.6395a2079b70cp+8), false},
    {Function::Asinh, CalcReal(0x1.4e718d7d7625ap+664), CalcReal(0x1.cd35cd6cad20fp+8), false},
    {Function::Asinh, CalcReal(0x1.7e43c8800759cp+996), CalcReal(0x1.59bbfd8b83e44p+9), false},
    {Function::Asinh, CalcReal(0x1.fffffffffffffp+1023), CalcReal(0x1.633ce8fb9f87ep+9), false},
    {Function::Acosh, CalcReal(0x1.0000000000000p+0), CalcReal(0x0.0p+0), false},
    {Function::Acosh, CalcReal(0x1.0000000000001p+0), CalcReal(0x1.6a09e667f3bccp-26), false},
    {Function::Acosh, CalcReal(0x1.0000000000002p+0), CalcReal(0x1.0000000000000p-25), false},
    {Function::Acosh, CalcReal(0x1.0000000000003p+0), CalcReal(0x1.3988e1409212ep-25), false},
    {Function::Acosh, CalcReal(0x1.0000000000004p+0), CalcReal(0x1.6a09e667f3bccp-25), false},
    {Function::Acosh, CalcReal(0x1.0000000000008p+0), CalcReal(0x1.fffffffffffffp-25), false},
    {Function::Acosh, CalcReal(0x1.0000000000010p+0), CalcReal(0x1.6a09e667f3bcbp-24), false},
    {Function::Acosh, CalcReal(0x1.0000000000040p+0), CalcReal(0x1.6a09e667f3bc5p-23), false},
    {Function::Acosh, CalcReal(0x1.0000000000100p+0), CalcReal(0x1.6a09e667f3baep-22), false},
    {Function::Acosh, CalcReal(0x1.0000000000400p+0), CalcReal(0x1.6a09e667f3b54p-21), false},
    {Function::Acosh, CalcReal(0x1.00068db8bac71p+0), CalcReal(0x1.cf67d7ec0d4e5p-7), false},
    {Function::Acosh, CalcReal(0x1.028f5c28f5c29p+0), CalcReal(0x1.2163dee5f066dp-3), false},
    {Function::Acosh, CalcReal(0x1.199999999999ap+0), CalcReal(0x1.c636c1a882f2cp-2), false},
    {Function::Acosh, CalcReal(0x1.8000000000000p+0), CalcReal(0x1.ecc2caec5160ap-1), false},
    {Function::Acosh, CalcReal(0x1.0000000000000p+1), CalcReal(0x1.5124271980435p+0), false},
    {Function::Acosh, CalcReal(0x1.8000000000000p+1), CalcReal(0x1.c34366179d427p+0), false},
    {Function::Acosh, CalcReal(0x1.4000000000000p+3), CalcReal(0x1.7f21ed1ce05d4p+1), false},
    {Function::Acosh, CalcReal(0x1.9000000000000p+6), CalcReal(0x1.531738dcbc627p+2), false},
    {Function::Acosh, CalcReal(0x1.3880000000000p+13), CalcReal(0x1.3ce95eb8f7f26p+3), false},
    {Function::Acosh, CalcReal(0x1.2a05f20000000p+33), CalcReal(0x1.7b810429a7c2ap+4), false},
    {Function::Acosh, CalcReal(0x1.93e5939a08ceap+99), CalcReal(0x1.1715325f7f438p+6), false},
    {Function::Acosh, CalcReal(0x1.249ad2594c37dp+332), CalcReal(0x1.cde73f84a4f2cp+7), false},
    {Function::Acosh, CalcReal(0x1.4e718d7d7625ap+664), CalcReal(0x1.cd35cd6cad20fp+8), false},
    {Function::Acosh, CalcReal(0x1.7e43c8800759cp+996), CalcReal(0x1.59bbfd8b83e44p+9), false},
    {Function::Acosh, CalcReal(0x1.fffffffffffffp+1023), CalcReal(0x1.633ce8fb9f87ep+9), false},
    {Function::Atanh, CalcReal(-0x1.fffffffffffffp-1), CalcReal(-0x1.2b708872320e2p+4), false},
    {Function::Atanh, CalcReal(-0x1.ffffffffffffep-1), CalcReal(-0x1.25e4f7b2737fap+4), false},
    {Function::Atanh, CalcReal(-0x1.ffffffffffffdp-1), CalcReal(-0x1.22a69334db8c9p+4), false},
    {Function::Atanh, CalcReal(-0x1.ffffffffffffcp-1), CalcReal(-0x1.205966f2b4f12p+4), false},
    {Function::Atanh, CalcReal(-0x1.ffffffffffff8p-1), CalcReal(-0x1.1acdd632f662bp+4), false},
    {Function::Atanh, CalcReal(-0x1.ffffffffffff0p-1), CalcReal(-0x1.1542457337d43p+4), false},
    {Function::Atanh, CalcReal(-0x1.fffffffffffc0p-1), CalcReal(-0x1.0a2b23f3bab73p+4), false},
    {Function::Atanh, CalcReal(-0x1.fffffffffff00p-1), CalcReal(-0x1.fe2804e87b344p+3), false},
    {Function::Atanh, CalcReal(-0x1.ffffffffffc00p-1), CalcReal(-0x1.e7f9c1e980f99p+3), false},
    {Function::Atanh, CalcReal(-0x1.ff7ced916872bp-1), CalcReal(-0x1.e66cfde9c7c2dp+1), false},
    {Function::Atanh, CalcReal(-0x1.fae147ae147aep-1), CalcReal(-0x1.52c581997cd85p+1), false},
    {Function::Atanh, CalcReal(-0x1.ccccccccccccdp-1), CalcReal(-0x1.78e360604b32dp+0), false},
    {Function::Atanh, CalcReal(-0x1.8000000000000p-1), CalcReal(-0x1.f2272ae325a57p-1), false},
    {Function::Atanh, CalcReal(-0x1.0000000000000p-1), CalcReal(-0x1.193ea7aad030bp-1), false},
    {Function::Atanh, CalcReal(-0x1.0000000000000p-2), CalcReal(-0x1.058aefa811452p-2), false},
    {Function::Atanh, CalcReal(-0x1.999999999999ap-4), CalcReal(-0x1.9af93cd234412p-4), false},
    {Function::Atanh, CalcReal(-0x1.47ae147ae147bp-7), CalcReal(-0x1.47b0e059d0597p-7), false},
    {Function::Atanh, CalcReal(-0x1.0c6f7a0b5ed8dp-20), CalcReal(-0x1.0c6f7a0b5f3b3p-20), false},
    {Function::Atanh, CalcReal(-0x1.19799812dea11p-40), CalcReal(-0x1.19799812dea11p-40), false},
    {Function::Atanh, CalcReal(-0x1.0000000000000p-52), CalcReal(-0x1.0000000000000p-52), false},
    {Function::Atanh, CalcReal(-0x1.4484bfeebc2a0p-100), CalcReal(-0x1.4484bfeebc2a0p-100), false},
    {Function::Atanh, CalcReal(-0x1.0000000000000p-104), CalcReal(-0x1.0000000000000p-104), false},
    {Function::Atanh, CalcReal(-0x1.0000000000000p-1022), CalcReal(-0x1.0000000000000p-1022), false},
    {Function::Atanh, CalcReal(-0x0.0000000000001p-1022), CalcReal(-0x0.0000000000001p-1022), false},
    {Function::Atanh, CalcReal(0x0.0p+0), CalcReal(0x0.0p+0), false},
    {Function::Atanh, CalcReal(0x0.0000000000001p-1022), CalcReal(0x0.0000000000001p-1022), false},
    {Function::Atanh, CalcReal(0x1.0000000000000p-1022), CalcReal(0x1.0000000000000p-1022), false},
    {Function::Atanh, CalcReal(0x1.0000000000000p-104), CalcReal(0x1.0000000000000p-104), false},
    {Function::Atanh, CalcReal(0x1.4484bfeebc2a0p-100), CalcReal(0x1.4484bfeebc2a0p-100), false},
    {Function::Atanh, CalcReal(0x1.0000000000000p-52), CalcReal(0x1.0000000000000p-52), false},
    {Function::Atanh, CalcReal(0x1.19799812dea11p-40), CalcReal(0x1.19799812dea11p-40), false},
    {Function::Atanh, CalcReal(0x1.0c6f7a0b5ed8dp-20), CalcReal(0x1.0c6f7a0b5f3b3p-20), false},
    {Function::Atanh, CalcReal(0x1.47ae147ae147bp-7), CalcReal(0x1.47b0e059d0597p-7), false},
    {Function::Atanh, CalcReal(0x1.999999999999ap-4), CalcReal(0x1.9af93cd234412p-4), false},
    {Function::Atanh, CalcReal(0x1.0000000000000p-2), CalcReal(0x1.058aefa811452p-2), false},
    {Function::Atanh, CalcReal(0x1.0000000000000p-1), CalcReal(0x1.193ea7aad030bp-1), false},
    {Function::Atanh, CalcReal(0x1.8000000000000p-1), CalcReal(0x1.f2272ae325a57p-1), false},
    {Function::Atanh, CalcReal(0x1.ccccccccccccdp-1), CalcReal(0x1.78e360604b32dp+0), false},
    {Function::Atanh, CalcReal(0x1.fae147ae147aep-1), CalcReal(0x1.52c581997cd85p+1), false},
    {Function::Atanh, CalcReal(0x1.ff7ced916872bp-1), CalcReal(0x1.e66cfde9c7c2dp+1), false},
    {Function::Atanh, CalcReal(0x1.ffffffffffc00p-1), CalcReal(0x1.e7f9c1e980f99p+3), false},
    {Function::Atanh, CalcReal(0x1.fffffffffff00p-1), CalcReal(0x1.fe2804e87b344p+3), false},
    {Function::Atanh, CalcReal(0x1.fffffffffffc0p-1), CalcReal(0x1.0a2b23f3bab73p+4), false},
    {Function::Atanh, CalcReal(0x1.ffffffffffff0p-1), CalcReal(0x1.1542457337d43p+4), false},
    {Function::Atanh, CalcReal(0x1.ffffffffffff8p-1), CalcReal(0x1.1acdd632f662bp+4), false},
    {Function::Atanh, CalcReal(0x1.ffffffffffffcp-1), CalcReal(0x1.205966f2b4f12p+4), false},
    {Function::Atanh, CalcReal(0x1.ffffffffffffdp-1), CalcReal(0x1.22a69334db8c9p+4), false},
    {Function::Atanh, CalcReal(0x1.ffffffffffffep-1), CalcReal(0x1.25e4f7b2737fap+4), false},
    {Function::Atanh, CalcReal(0x1.fffffffffffffp-1), CalcReal(0x1.2b708872320e2p+4), false},
#endif
    // END GENERATED DECIMAL REFERENCES
};
int checks = 0, failures = 0;
const char* current = "setup";
void check(bool condition, const char* text) {
    ++checks;
    if (!condition && ++failures <= 60) std::printf("FAIL [%s]: %s\n", current, text);
}
bool same(const EvalContext& a, const EvalContext& b, bool answer = true) {
    return std::memcmp(a.variables, b.variables, sizeof(a.variables)) == 0 &&
           std::memcmp(a.variable_imag, b.variable_imag, sizeof(a.variable_imag)) == 0 &&
           std::memcmp(a.variable_valid, b.variable_valid, sizeof(a.variable_valid)) == 0 &&
           (!answer || (a.ans == b.ans && a.ans_imag == b.ans_imag)) &&
           a.degree_mode == b.degree_mode && a.rng_state == b.rng_state;
}
EvalContext context(CalcReal input = 0, bool degrees = false) {
    EvalContext c{}; eval_context_init(c);
    c.variables[0] = input; c.variable_valid[0] = true;
    c.variables['E' - 'A'] = 11; c.variable_valid['E' - 'A'] = true;
    c.ans = 37; c.ans_imag = -2; c.degree_mode = degrees;
    return c;
}
bool within_ulps(CalcReal actual, CalcReal expected) {
    if (!std::isfinite(actual)) return false;
    if (actual == expected) return true;
    const CalcReal magnitude = std::fabs(expected);
    const CalcReal next = std::nextafter(magnitude, std::numeric_limits<CalcReal>::infinity());
    const CalcReal spacing = std::isfinite(next) ? next - magnitude :
                            magnitude - std::nextafter(magnitude, CalcReal(0));
    // Eight result ULPs apply even near zero; a fixed absolute tolerance must
    // not hide vanished subnormal or small odd-function outputs.
    return std::fabs(actual - expected) / spacing <= CalcReal(8);
}
void reference_value(EvalResult result, const Reference& ref, CalcReal imag = 0) {
    const bool valid = ref.overflow ? !result.ok && result.error == EvalError::Overflow :
        result.ok && within_ulps(result.value, ref.expected) && result.imag == imag;
    check(valid, "result matches independent Decimal reference within eight ULPs or expected overflow");
    if (!ref.overflow && ref.input != 0 && std::fabs(ref.input) <= std::numeric_limits<CalcReal>::epsilon() &&
        ref.function != Function::Cosh && ref.function != Function::Acosh)
        check(result.ok && result.value == ref.input, "tiny odd-function results preserve their nonzero representable input exactly");
    if (!valid && failures <= 60) std::printf("  x=%.17g got %.17g%+.17gi (%s), expected %.17g%s\n",
        double(ref.input), double(result.value), double(result.imag), eval_error_text(result.error),
        double(ref.expected), ref.overflow ? " OVERFLOW" : "");
}
void independent_reference_paths() {
    for (const Reference& ref : references) {
        char expression[40]{};
        std::snprintf(expression, sizeof(expression), "%s(A)", names[int(ref.function)]);
        current = expression;
        EvalResult radians{};
        for (bool degrees : {false, true}) {
            const EvalContext initial = context(ref.input, degrees);
            for (int attempt = 0; attempt < 2; ++attempt) {
                EvalContext c = initial;
                const EvalResult result = evaluate_expression(expression, c);
                reference_value(result, ref);
                check(same(c, initial, !result.ok), "scalar evaluation preserves variables/RNG and failed Ans");
                if (result.ok) check(c.ans == result.value && c.ans_imag == 0, "success updates Ans to its actual scalar result");
                if (attempt == 0) {
                    if (!degrees) radians = result;
                    else check(result.ok == radians.ok && result.error == radians.error &&
                               result.value == radians.value && result.imag == radians.imag,
                               "RAD/DEG modes produce identical results for the same scalar input");
                }
            }
            reference_value(evaluate_expression_with_x_readonly(expression, initial, 123), ref);
            CompiledExpression compiled{};
            check(compile_expression(expression, compiled) && compiled.real_fast_path,
                  "all six scalar functions support the compiled real path");
            reference_value(evaluate_compiled_with_x_readonly(compiled, initial, 123), ref);
            check(same(initial, context(ref.input, degrees)), "read-only paths preserve the complete context");
        }
        // A literal i forces the compiled complex evaluator, while the argument
        // itself remains real. The function result must agree with its fast path.
        std::snprintf(expression, sizeof(expression), "%s(A)+i", names[int(ref.function)]);
        const EvalContext c = context(ref.input);
        CompiledExpression compiled{};
        check(compile_expression(expression, compiled) && !compiled.real_fast_path, "complex outer expression uses fallback");
        reference_value(evaluate_compiled_with_x_readonly(compiled, c, 0), ref, 1);
    }
}
void expect_value(const char* expression, CalcReal expected, CalcReal tolerance = narrow ? CalcReal(2e-6) : CalcReal(2e-13),
                  bool compilable = true) {
    current = expression;
    for (bool degrees : {false, true}) {
        EvalContext c = context(); c.degree_mode = degrees;
        const EvalResult result = evaluate_expression(expression, c);
        check(result.ok && result.imag == 0 && std::fabs(result.value - expected) <= tolerance,
              "analytic composition returns its expected scalar result");
        if (!result.ok && failures <= 60) std::printf("  error %s\n", eval_error_text(result.error));
        CompiledExpression compiled{};
        check(compile_expression(expression, compiled) == compilable, "ordinary/special compilation policy is retained");
        if (compiled.valid) {
            const EvalResult fast = evaluate_compiled_with_x_readonly(compiled, c, 0);
            check(fast.ok && fast.imag == 0 && std::fabs(fast.value - expected) <= tolerance,
                  "compiled analytic composition agrees");
        }
    }
}
void expect_error(const char* expression, EvalError expected, const EvalContext& initial = context()) {
    current = expression;
    for (int mode = 0; mode < 3; ++mode) {
        EvalContext c = initial;
        const EvalResult result = mode == 0 ? evaluate_expression(expression, c) : mode == 1 ?
            evaluate_expression_with_x(expression, c, 0) : evaluate_expression_with_x_readonly(expression, c, 0);
        check(!result.ok && result.error == expected, "failure preserves its precise error code");
        check(same(c, initial), "failure preserves variables, complex Ans and RNG");
    }
    CompiledExpression compiled{};
    if (compile_expression(expression, compiled)) {
        const EvalResult result = evaluate_compiled_with_x_readonly(compiled, initial, 0);
        check(!result.ok && result.error == expected, "compiled failure has the same domain or upstream error");
    }
}
void domains_and_strict_complex_rejection() {
    for (const char* name : names) {
        char expression[80]{};
        for (CalcReal imag : {std::numeric_limits<CalcReal>::denorm_min(), CalcReal(1e-30), CalcReal(-1e-30), CalcReal(1)}) {
            EvalContext c = context(name[0] == 'a' && name[1] == 'c' ? 2 : CalcReal(.5));
            c.variable_imag[0] = imag;
            std::snprintf(expression, sizeof(expression), "%s(A)", name);
            expect_error(expression, EvalError::Domain, c);
        }
        for (CalcReal bad : {std::numeric_limits<CalcReal>::infinity(), -std::numeric_limits<CalcReal>::infinity(),
                            std::numeric_limits<CalcReal>::quiet_NaN()}) {
            EvalContext c = context(bad);
            std::snprintf(expression, sizeof(expression), "%s(A)", name);
            expect_error(expression, EvalError::Domain, c);
            c = context(2); c.variable_imag[0] = bad;
            expect_error(expression, EvalError::Domain, c);
        }
        std::snprintf(expression, sizeof(expression), "%s(1e9999)", name); expect_error(expression, EvalError::Overflow);
        std::snprintf(expression, sizeof(expression), "%s(1/0)", name); expect_error(expression, EvalError::DivideByZero);
        std::snprintf(expression, sizeof(expression), "%s(Z)", name); expect_error(expression, EvalError::UnknownIdentifier);
        std::snprintf(expression, sizeof(expression), "%s()", name); expect_error(expression, EvalError::UnexpectedToken);
        std::snprintf(expression, sizeof(expression), "%s(1,2)", name); expect_error(expression, EvalError::UnexpectedToken);
        std::snprintf(expression, sizeof(expression), "piecewise(7,1,%s(1,2),0)", name); expect_error(expression, EvalError::UnexpectedToken);
    }
    for (CalcReal input : {CalcReal(-2), CalcReal(0), std::nextafter(CalcReal(1), CalcReal(0))})
        expect_error("acosh(A)", EvalError::Domain, context(input));
    for (CalcReal input : {CalcReal(-2), CalcReal(-1), CalcReal(1), CalcReal(2),
                          std::nextafter(CalcReal(1), CalcReal(2)), std::nextafter(CalcReal(-1), CalcReal(-2))})
        expect_error("atanh(A)", EvalError::Domain, context(input));
    expect_error("sinh(1000)", EvalError::Overflow);
    expect_error("cosh(-1000)", EvalError::Overflow);
    expect_error("piecewise(7,1,sinh(,1),0)", EvalError::UnexpectedToken);
    expect_value("piecewise(7,1,acosh(0),0)", 7, 0, false);
    expect_value("piecewise(7,1,atanh(1),0)", 7, 0, false);
    expect_value("piecewise(7,1,sinh(1000),0)", 7, 0, false);
    expect_value("piecewise(7,1,sinh(Z),0)", 7, 0, false);
    expect_value("sinh(i-i)", 0, 0);
    expect_value("cosh(i-i)", 1, 0);
    expect_value("acosh(1+i-i)", 0, 0);
    expect_value("atanh(i-i)", 0, 0);
}
void identities_and_nested_evaluation() {
    expect_value("SiNh(0)+CoSh(0)+TaNh(0)", 1, 0);
    expect_value("ASINH(0)+ACOSH(1)+ATANH(0)", 0, 0);
    expect_value("sinh(ln(2))", CalcReal(.75));
    expect_value("cosh(ln(2))", CalcReal(1.25));
    expect_value("tanh(ln(2))", CalcReal(.6));
    expect_value("asinh(sinh(1))", 1);
    expect_value("asinh(sinh(-1))", -1);
    expect_value("acosh(cosh(-1))", 1);
    expect_value("atanh(tanh(.5))", CalcReal(.5));
    expect_value("sinh(asinh(3))", 3);
    expect_value("cosh(acosh(3))", 3);
    expect_value("tanh(atanh(-.5))", CalcReal(-.5));
    expect_value("cosh(.5)^2-sinh(.5)^2", 1);
    expect_value("fnInt(cosh(E),E,0,1)", CalcReal(1.1752011936438014569), CalcReal(1e-5), false);
    expect_value("nDeriv(sinh(E),E,0)", 1, narrow ? CalcReal(.001) : CalcReal(1e-8), false);
    expect_value("sum(sinh(E),E,-3,3)", 0, narrow ? CalcReal(2e-6) : CalcReal(3e-14), false);
    expect_value("sum(sum(cosh(0),E,1,2),X,1,3)", 6, 0, false);
    expect_error("fnInt(sinh(rand),E,0,1)", EvalError::Domain);
    expect_error("fnInt(sinh(E=1),E,0,1)", EvalError::Assignment);
    expect_error("fnInt(piecewise(0,1,atanh(rand),0),X,0,1)", EvalError::Domain);
    expect_error("fnInt(acosh(X),X,-1,0)", EvalError::Domain);
    expect_error("sum(atanh(E),E,1,2)", EvalError::Domain);
    expect_error("A=sinh(rand)+1/0", EvalError::DivideByZero);
    expect_error("A=atanh(1)", EvalError::Domain);
    expect_error("sinh(rand)+1/0->E", EvalError::DivideByZero);
    expect_error("sum(sum(tanh(E),E,1,10000),X,1,10000)", EvalError::WorkLimit);
    char deep[80]{}; for (int i = 0; i < 12; ++i) std::strcat(deep, "A=");
    std::strcat(deep, "sinh(rand)"); expect_error(deep, EvalError::StackOverflow);
    expect_value("sinh(0)+cosh(0)+tanh(0)", 1, 0);

    // Parsing a graph function must retain the current X override and recover
    // after failed domains, without mutating the stored graph variable or Ans.
    const EvalContext c = context();
    CompiledExpression compiled{}; current = "compiled hyperbolic graph variable";
    check(compile_expression("atanh(X)", compiled), "hyperbolic graph compiles");
    for (CalcReal x : {CalcReal(-1), CalcReal(-.5), CalcReal(0), CalcReal(.5), CalcReal(1), CalcReal(0)}) {
        const EvalResult result = evaluate_compiled_with_x_readonly(compiled, c, x);
        if (std::fabs(x) == 1) check(!result.ok && result.error == EvalError::Domain, "graph-domain boundary declines");
        else check(result.ok && std::fabs(result.value - CalcReal(x < 0 ? -.5493061443340548457 : x > 0 ? .5493061443340548457 : 0)) <=
                   (narrow ? CalcReal(1e-7) : CalcReal(2e-15)), "compiled graph recovers with the new input");
    }
    check(same(c, context()), "graph sampling preserves its stored context");
}
} // namespace

int main() {
    independent_reference_paths(); domains_and_strict_complex_rejection(); identities_and_nested_evaluation();
    std::printf("%d independent hyperbolic checks, %d failures (%s; %zu Decimal fixtures)\n",
        checks, failures, narrow ? "float" : "double", sizeof(references) / sizeof(references[0]));
    return failures ? 1 : 0;
}
