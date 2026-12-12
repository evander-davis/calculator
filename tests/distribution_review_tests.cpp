#include "calc/calculator.hpp"
#include "calc/distributions.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <limits>

// Independently generated reference values, not runtime output. Integer and
// half-integer cases use 180-digit Python Decimal finite sums, gamma recurrences
// and trigonometric integrals; inverse values use independent bisection.
// Fractional-degree cases use adaptive Simpson integration of the density.
// Small-shape decades also use Decimal beta power series and composite Simpson
// integration with Richardson extrapolation, normalized by a 30-term Stirling
// series after recurrence to64: https://dlmf.nist.gov/5.11.E1
// Each precision's oracle starts with the actual binary-rounded input values.
// Finite beta identity: https://dlmf.nist.gov/8.17.E5
// Gamma special values: https://dlmf.nist.gov/8.4
// TI scalar signatures and inverse-binomial ordering:
// https://education.ti.com/html/eguides/graphing/84PlusCEPy/EN/content/eg_84ref/m_appxa/aa_appxa_i.HTML
// TI documents geometric 0 <= p <= 1 in the distribution chapter:
// https://education.ti.com/-/media/6CC4C5AED5004F808892046AD33D4A35
// Regeneration script and high-precision decimal output are retained in
// out/distribution-review/ during development; this test has no Python dependency.

namespace {
using namespace calc;
constexpr bool kFloat = sizeof(CalcReal) == sizeof(float);
int checks = 0;
int failures = 0;

struct Oracle {
    const char* expression;
    double expected_double;
    double expected_float;
};

const Oracle kOracles[] = {
    // BEGIN GENERATED ORACLES
    {"normalpdf(-10)", 7.6945986267064188e-23, 7.6945986267064188e-23},
    {"normalpdf(-3)", 0.0044318484119380075, 0.0044318484119380075},
    {"normalpdf(0)", 0.3989422804014327, 0.3989422804014327},
    {"normalpdf(.1)", 0.39695254747701175, 0.39695254741786123},
    {"normalpdf(1)", 0.24197072451914334, 0.24197072451914334},
    {"normalpdf(4)", 0.00013383022576488534, 0.00013383022576488534},
    {"normalpdf(8)", 5.0522710835368919e-15, 5.0522710835368919e-15},
    {"normalpdf(12)", 2.1463837356630605e-32, 2.1463837356630605e-32},
    {"normalpdf(20)", 5.5209483621597635e-88, 5.5209483621597635e-88},
    {"normalpdf(38)", 1.0972210519949712e-314, 1.0972210519949712e-314},
    {"normalpdf(36,35,2)", 0.17603266338214973, 0.17603266338214973},
    {"normalpdf(1,1)", 0.3989422804014327, 0.3989422804014327},
    {"normalpdf(0,0,1e-30)", 3.9894228040143264e+29, 3.9894227913635603e+29},
    {"normalcdf(-1,1)", 0.68268949213708585, 0.68268949213708585},
    {"normalcdf(8,8.0001)", 5.0502507054774624e-19, 5.0571063619570169e-19},
    {"normalcdf(9,9.001)", 1.0233651354074934e-21, 1.0237770809755458e-21},
    {"normalcdf(12,13)", 1.7764759949132793e-33, 1.7764759949132793e-33},
    {"normalcdf(20,20.1)", 2.3846560322340949e-89, 2.384658868269579e-89},
    {"normalcdf(-12,-11.9999)", 2.1476720776055959e-36, 2.1505904381870066e-36},
    {"normalcdf(.1,.10001)", 3.9695234899403445e-06, 3.9689991794973635e-06},
    {"normalcdf(-1e30,0)", 0.5, 0.5},
    {"normalcdf(0,1e30)", 0.5, 0.5},
    {"normalcdf(7,8)", 1.2791904478284077e-12, 1.2791904478284077e-12},
    {"normalcdf(1,1)", 0, 0},
    {"normalcdf(5,15,10,2.5)", 0.95449973610364158, 0.95449973610364158},
    {"normalcdf(0,1e-20,0,1e-20)", 0.34134474606854293, 0.34134474606854293},
    {"invNorm(1e-20)", -9.262340089798407, -9.2623400931859763},
    {"invNorm(1e-12)", -7.0344838253011321, -7.0344838258583176},
    {"invNorm(.000001)", -4.7534243088228987, -4.7534243093331225},
    {"invNorm(.0001)", -3.7190164854556804, -3.7190164918374551},
    {"invNorm(.5)", 0, 0},
    {"invNorm(.95)", 1.6448536269514722, 1.6448535113665228},
    {"invNorm(.975)", 1.9599639845400538, 1.959964392476387},
    {"invNorm(.999999)", 4.7534243088170873, 4.7507577546030335},
    {"invNorm(.6914624678,35,2)", 36.000000037072589, 35.999999976743013},
    {"tpdf(0,1)", 0.31830988618379069, 0.31830988618379069},
    {"tpdf(1,1)", 0.15915494309189535, 0.15915494309189535},
    {"tpdf(10,1)", 0.0031515830315226798, 0.0031515830315226798},
    {"tpdf(0,2)", 0.35355339059327379, 0.35355339059327379},
    {"tpdf(1,2)", 0.19245008972987526, 0.19245008972987526},
    {"tpdf(10,2)", 0.00097073288527124929, 0.00097073288527124929},
    {"tpdf(0,3)", 0.36755259694786135, 0.36755259694786135},
    {"tpdf(1,3)", 0.206748335783172, 0.206748335783172},
    {"tpdf(10,3)", 0.0003118082168470876, 0.0003118082168470876},
    {"tpdf(0,4)", 0.375, 0.375},
    {"tpdf(1,4)", 0.2146625258399798, 0.2146625258399798},
    {"tpdf(10,4)", 0.0001087922347290222, 0.0001087922347290222},
    {"tpdf(0,5)", 0.37960668982249446, 0.37960668982249446},
    {"tpdf(1,5)", 0.21967979735098056, 0.21967979735098056},
    {"tpdf(10,5)", 4.0989816415343313e-05, 4.0989816415343313e-05},
    {"tpdf(0,10)", 0.38910838396603104, 0.38910838396603104},
    {"tpdf(1,10)", 0.23036198922913864, 0.23036198922913864},
    {"tpdf(10,10)", 7.2846857229125399e-07, 7.2846857229125399e-07},
    {"tpdf(0,30)", 0.39563218489409774, 0.39563218489409774},
    {"tpdf(1,30)", 0.23799334232287983, 0.23799334232287983},
    {"tpdf(10,30)", 5.3278145782741683e-11, 5.3278145782741683e-11},
    {"tpdf(0,1000)", 0.39884255731385815, 0.39884255731385815},
    {"tpdf(1,1000)", 0.24184978955233824, 0.24184978955233824},
    {"tpdf(10,1000)", 7.6517816843875259e-22, 7.6517816843875259e-22},
    {"tcdf(0,1,1)", 0.25, 0.25},
    {"tcdf(1,5,4)", 0.18320526620939218, 0.18320526620939218},
    {"tcdf(10000,10001,2)", 9.9984999000499958e-13, 9.9984999000499958e-13},
    {"tcdf(-10001,-10000,2)", 9.9984999000499958e-13, 9.9984999000499958e-13},
    {"tcdf(10,11,30)", 2.0501139343981544e-11, 2.0501139343981544e-11},
    {"tcdf(0,0,5)", 0, 0},
    {"tcdf(-2,2,1000)", 0.95422965350674838, 0.95422965350674838},
    {"tcdf(1e8,1.001e8,1)", 3.1799189428950115e-12, 3.1799189428950115e-12},
    {"invT(.95,24)", 1.710882079909428, 1.7108819526601351},
    {"invT(.68759,18)", 0.49755670351318454, 0.49755671223412429},
    {"invT(.001,1)", -318.30883898555044, -318.30882386659312},
    {"invT(1e-8,2)", -7071.0677057994571, -7071.0677272865623},
    {"invT(.9999,3)", 22.203742273205002, 22.202508277900609},
    {"invT(.999999,5)", 24.771029720372489, 24.705306054824916},
    {"invT(.025,30)", -2.0422724563012382, -2.042272449219189},
    {"invT(.5,1)", 0, 0},
    {"chi2pdf(0,2)", 0.5, 0.5},
    {"chi2pdf(0,4)", 0, 0},
    {"chi2pdf(1e-20,1)", 3989422804.014327, 3989422867.3154521},
    {"chi2pdf(1,1)", 0.24197072451914334, 0.24197072451914334},
    {"chi2pdf(1,2)", 0.30326532985631671, 0.30326532985631671},
    {"chi2pdf(1,4)", 0.15163266492815836, 0.15163266492815836},
    {"chi2pdf(100,4)", 4.8218746199097944e-21, 4.8218746199097944e-21},
    {"chi2pdf(999,1000)", 0.0089258287714772677, 0.0089258287714772677},
    {"chi2pdf(1000,1000)", 0.00891913393475589, 0.00891913393475589},
    {"chi2cdf(0,2,2)", 0.63212055882855767, 0.63212055882855767},
    {"chi2cdf(90,90.1,4)", 6.2857616182362066e-20, 6.2856680305695182e-20},
    {"chi2cdf(100,110,20)", 1.2399678711741481e-12, 1.2399678711741481e-12},
    {"chi2cdf(.00001,.00002,1)", 0.0010451080213748525, 0.001045108008174222},
    {"chi2cdf(999,1001,1000)", 0.017836787402832534, 0.017836787402832534},
    {"chi2cdf(-5,-1,4)", 0, 0},
    {"chi2cdf(4,4,10)", 0, 0},
    {"chi2cdf(0,1,1)", 0.68268949213708585, 0.68268949213708585},
    {"Fpdf(0,2,2)", 1, 1},
    {"Fpdf(0,4,4)", 0, 0},
    {"Fpdf(1,1,1)", 0.15915494309189535, 0.15915494309189535},
    {"Fpdf(1,2,2)", 0.25, 0.25},
    {"Fpdf(2,4,6)", 0.1542214553459868, 0.1542214553459868},
    {"Fpdf(1000,2,4)", 7.952191361914638e-09, 7.952191361914638e-09},
    {"Fpdf(1e-15,1,30)", 12510988.199342104, 12510988.17665034},
    {"Fcdf(0,1,2,2)", 0.5, 0.5},
    {"Fcdf(0,1,1,1)", 0.5, 0.5},
    {"Fcdf(1e5,100001,2,4)", 7.9994000303986995e-15, 7.9994000303986995e-15},
    {"Fcdf(1e-12,1e-10,4,2)", 3.9995999984000019e-20, 3.9996001052146543e-20},
    {"Fcdf(1,2,10,20)", 0.38571775358914179, 0.38571775358914179},
    {"Fcdf(1,2,1,30)", 0.15771450740668377, 0.15771450740668377},
    {"Fcdf(1,2,30,1)", 0.15964835325700821, 0.15964835325700821},
    {"Fcdf(0,1,100,100)", 0.5, 0.5},
    {"Fcdf(2,2,4,6)", 0, 0},
    {"Fcdf(-5,-1,4,6)", 0, 0},
    {"binompdf(10,.5,0)", 0.0009765625, 0.0009765625},
    {"binompdf(10,.5,5)", 0.24609375, 0.24609375},
    {"binompdf(10,.5,10)", 0.0009765625, 0.0009765625},
    {"binompdf(20,.1,2)", 0.28517980706429835, 0.28517980706429824},
    {"binompdf(1000,.5,500)", 0.0252250181783608, 0.0252250181783608},
    {"binompdf(10000,1e-8,0)", 0.9999000049993334, 0.99990000499994103},
    {"binompdf(10000,.999999,9990)", 2.7160853864157659e-27, 3.0986752333554279e-27},
    {"binompdf(4,0,0)", 1, 1},
    {"binompdf(4,1,4)", 1, 1},
    {"binomcdf(10,.5,4)", 0.376953125, 0.376953125},
    {"binomcdf(10,.5,4.9)", 0.376953125, 0.376953125},
    {"binomcdf(30,.5,19)", 0.95063142664730549, 0.95063142664730549},
    {"binomcdf(1000,.5,500)", 0.51261250908918043, 0.51261250908918043},
    {"binomcdf(10000,1e-8,0)", 0.9999000049993334, 0.99990000499994103},
    {"binomcdf(10000,.999999,9990)", 2.7185541431515943e-27, 3.101529172939581e-27},
    {"binomcdf(4,0,0)", 1, 1},
    {"binomcdf(4,1,3)", 0, 0},
    {"binomcdf(4,1,4)", 1, 1},
    {"binomcdf(4,.5,-1)", 0, 0},
    {"binomcdf(4,.5,6)", 1, 1},
    {"invBinom(.95,30,.5)", 19, 19},
    {"invBinom(.5,10,.5)", 5, 5},
    {"invBinom(.9999,1000,.01)", 24, 24},
    {"invBinom(.1,10000,.0001)", 0, 0},
    {"invBinom(1e-10,1000,.5)", 400, 400},
    {"invBinom(.875,3,.5)", 2, 2},
    {"invBinom(.8750001,3,.5)", 3, 3},
    {"invBinom(.8749999,3,.5)", 2, 2},
    {"poissonpdf(6,10)", 0.041303093412337719, 0.041303093412337719},
    {"poissonpdf(.126,0)", 0.88161484678341606, 0.88161484499677245},
    {"poissonpdf(1e-12,1)", 9.9999999999899993e-13, 9.9999999600319715e-13},
    {"poissonpdf(1000,1000)", 0.012614611348721499, 0.012614611348721499},
    {"poissonpdf(10000,10000)", 0.003989389558962826, 0.003989389558962826},
    {"poissonpdf(1000,1)", 0, 0},
    {"poissoncdf(6,10)", 0.95737907641746189, 0.95737907641746189},
    {"poissoncdf(.126,0)", 0.88161484678341606, 0.88161484499677245},
    {"poissoncdf(.126,2.9)", 0.99969657613189322, 0.9996965761177109},
    {"poissoncdf(1000,999)", 0.49579475581978449, 0.49579475581978449},
    {"poissoncdf(10000,10000)", 0.50265958121900767, 0.50265958121900767},
    {"poissoncdf(1000,1)", 0, 0},
    {"poissoncdf(1e-12,0)", 0.99999999999900002, 0.99999999999900002},
    {"poissoncdf(6,-1)", 0, 0},
    {"geometpdf(.4,6)", 0.031103999999999996, 0.031103998918533333},
    {"geometpdf(.5,1)", 0.5, 0.5},
    {"geometpdf(1e-12,1)", 9.9999999999999998e-13, 9.999999960041972e-13},
    {"geometpdf(1e-12,100000000)", 9.9990000500083309e-13, 9.9990000100582942e-13},
    {"geometpdf(.999999,2)", 9.9999900002875564e-07, 1.0132779344473875e-06},
    {"geometpdf(1,1)", 1, 1},
    {"geometpdf(1,2)", 0, 0},
    {"geometpdf(0,10)", 0, 0},
    {"geometcdf(.5,3)", 0.875, 0.875},
    {"geometcdf(.5,3.9)", 0.875, 0.875},
    {"geometcdf(1e-12,1)", 9.9999999999999998e-13, 9.999999960041972e-13},
    {"geometcdf(1e-20,100000000)", 9.9999999999949996e-13, 9.9999996826502251e-13},
    {"geometcdf(.5,0)", 0, 0},
    {"geometcdf(0,10)", 0, 0},
    {"geometcdf(1,1)", 1, 1},
    {"geometcdf(1,2)", 1, 1},
    {"tpdf(1,.5)", 0.11830465704039263, 0.11830465704039263},
    {"tcdf(-2,3,.5)", 0.59358847691546279, 0.59358847691546279},
    {"tpdf(2,2.5)", 0.067963490509794625, 0.067963490509794625},
    {"tcdf(10,11,2.5)", 0.00046358746040333926, 0.00046358746040333926},
    {"chi2pdf(1,.5)", 0.14067411288159112, 0.14067411288159112},
    {"chi2cdf(.1,4,.5)", 0.46615866731001754, 0.46615866546131596},
    {"chi2cdf(90,90.1,3.5)", 2.6402795728272463e-20, 2.6402402676406044e-20},
    {"Fpdf(1,.5,.5)", 0.09534497043772662, 0.09534497043772662},
    {"Fcdf(.1,4,.5,2.5)", 0.45568617057504468, 0.45568616910807846},
    {"Fcdf(10000,10001,1.5,2.5)", 1.7041681986444836e-09, 1.7041681986444836e-09},
    {"tcdf(0,1,1e-3)", 0.0020691387753683762, 0.0020691388616145387},
    {"tcdf(1,10,1e-3)", 0.0011450862322651494, 0.0011450862863870591},
    {"chi2cdf(1,10,1e-3)", 0.00027938528361398825, 0.00027938529688752519},
    {"Fcdf(1,10,1e-3,1e-3)", 0.00057513416183078763, 0.00057513418912389291},
    {"tcdf(0,1,1e-4)", 0.00026484489472828693, 0.00026484488867075333},
    {"tcdf(1,10,1e-4)", 0.00011505378857667702, 0.0001150537856719343},
    {"chi2cdf(1,10,1e-4)", 2.793199165981675e-05, 2.7931990954176929e-05},
    {"Fcdf(1,10,1e-4,1e-4)", 5.755950195711303e-05, 5.7559500503167173e-05},
    {"tcdf(0,1,1e-5)", 3.2247001589891431e-05, 3.2247000838441361e-05},
    {"tcdf(1,10,1e-5)", 1.1512038038499738e-05, 1.1512037747702158e-05},
    {"chi2cdf(1,10,1e-5)", 2.7931337632905312e-06, 2.7931336927298534e-06},
    {"Fcdf(1,10,1e-5,1e-5)", 5.7564114745500873e-06, 5.756411329132196e-06},
    {"tcdf(0,1,1e-6)", 3.8004367057621057e-06, 3.8004366967981466e-06},
    {"tcdf(1,10,1e-6)", 1.1512823464558922e-06, 1.151282343549208e-06},
    {"chi2cdf(1,10,1e-6)", 2.7931272226646413e-07, 2.7931272156126717e-07},
    {"Fcdf(1,10,1e-6,1e-6)", 5.756457606649031e-07, 5.7564575921153856e-07},
    {"tcdf(0,1,1e-7)", 4.3760955799355085e-07, 4.3760956281534434e-07},
    {"tcdf(1,10,1e-7)", 1.1512913939414649e-07, 1.1512914073955556e-07},
    {"chi2cdf(1,10,1e-7)", 2.7931265685984848e-08, 2.7931266012392349e-08},
    {"Fcdf(1,10,1e-7,1e-7)", 5.7564622199010799e-08, 5.7564622871716525e-08},
    {"tcdf(0,1,1e-8)", 4.9517435302642406e-08, 4.9517435016895319e-08},
    {"tcdf(1,10,1e-8)", 1.1512924179866708e-08, 1.1512924109897253e-08},
    {"chi2cdf(1,10,1e-8)", 2.7931265031918335e-09, 2.7931264862166882e-09},
    {"Fcdf(1,10,1e-8,1e-8)", 5.7564626812267065e-09, 5.7564626462419719e-09},
    {"tcdf(0,1,1e-9)", 5.5273900188839187e-09, 5.5273898696291356e-09},
    {"tcdf(1,10,1e-9)", 1.1512925323205125e-09, 1.1512924997597363e-09},
    {"chi2cdf(1,10,1e-9)", 2.7931264966511682e-10, 2.7931264176561558e-10},
    {"Fcdf(1,10,1e-9,1e-9)", 5.7564627273592738e-10, 5.7564625645553889e-10},
    {"tcdf(0,1,1e-10)", 6.1030363190323205e-10, 6.1030363971787365e-10},
    {"tcdf(1,10,1e-10)", 1.1512925449468244e-10, 1.1512925603182284e-10},
    {"chi2cdf(1,10,1e-10)", 2.7931264959971015e-11, 2.79312653328934e-11},
    {"Fcdf(1,10,1e-10,1e-10)", 5.7564627319725303e-11, 5.7564628088295503e-11},
    {"tcdf(0,1,1e-11)", 6.6786825955667435e-11, 6.678682569878996e-11},
    {"tcdf(1,10,1e-11)", 1.1512925463287482e-11, 1.1512925417284103e-11},
    {"chi2cdf(1,10,1e-11)", 2.7931264959316946e-12, 2.7931264847709121e-12},
    {"Fcdf(1,10,1e-11,1e-11)", 5.7564627324338559e-12, 5.7564627094321659e-12},
    {"tcdf(0,1,1e-12)", 7.2543288692094033e-12, 7.2543288412214872e-12},
    {"tcdf(1,10,1e-12)", 1.1512925464788699e-12, 1.151292541878532e-12},
    {"chi2cdf(1,10,1e-12)", 2.7931264959251541e-13, 2.7931264847643713e-13},
    {"Fcdf(1,10,1e-12,1e-12)", 5.7564627324799879e-13, 5.7564627094782984e-13},
    {"tcdf(0,1,1e-13)", 7.8299751425044824e-13, 7.8299750094885772e-13},
    {"tcdf(1,10,1e-13)", 1.1512925464950751e-13, 1.1512925262918134e-13},
    {"chi2cdf(1,10,1e-13)", 2.7931264959245003e-14, 2.7931264469097949e-14},
    {"Fcdf(1,10,1e-13,1e-13)", 5.756462732484602e-14, 5.7564626314682948e-14},
    {"tcdf(0,1,1e-14)", 8.4056214157584253e-14, 8.4056212726408893e-14},
    {"tcdf(1,10,1e-14)", 1.1512925464968148e-14, 1.1512925262935533e-14},
    {"chi2cdf(1,10,1e-14)", 2.7931264959244349e-15, 2.7931264469097292e-15},
    {"Fcdf(1,10,1e-14,1e-14)", 5.7564627324850633e-15, 5.7564626314687556e-15},
    {"tcdf(0,1,1e-15)", 8.9812676890075646e-15, 8.9812677206801816e-15},
    {"tcdf(1,10,1e-15)", 1.1512925464970008e-15, 1.1512925506733071e-15},
    {"chi2cdf(1,10,1e-15)", 2.7931264959244282e-16, 2.7931265060564768e-16},
    {"Fcdf(1,10,1e-15,1e-15)", 5.7564627324851094e-16, 5.7564627533666412e-16},
    {"tcdf(0,1,1e-16)", 9.5569139622561463e-16, 9.556914119192898e-16},
    {"tcdf(1,10,1e-16)", 1.1512925464970205e-16, 1.151292565910557e-16},
    {"chi2cdf(1,10,1e-16)", 2.7931264959244277e-17, 2.7931265430231979e-17},
    {"Fcdf(1,10,1e-16,1e-16)", 5.7564627324851134e-17, 5.7564628295527961e-17},
    {"tcdf(0,1,1e-17)", 1.0132560235504666e-16, 1.0132560075161697e-16},
    {"tcdf(1,10,1e-17)", 1.1512925464970227e-17, 1.1512925278174841e-17},
    {"chi2cdf(1,10,1e-17)", 2.7931264959244275e-18, 2.7931264506063942e-18},
    {"Fcdf(1,10,1e-17,1e-17)", 5.7564627324851149e-18, 5.7564626390874219e-18},
    {"tcdf(0,1,1e-18)", 1.0708206508753179e-17, 1.0708206987882366e-17},
    {"tcdf(1,10,1e-18)", 1.1512925464970229e-18, 1.1512925992419998e-18},
    {"chi2cdf(1,10,1e-18)", 2.7931264959244278e-19, 2.7931266238879005e-19},
    {"Fcdf(1,10,1e-18,1e-18)", 5.7564627324851145e-19, 5.7564629962099992e-19},
    {"tcdf(0,1,1e-19)", 1.128385278200169e-18, 1.1283852431848138e-18},
    {"tcdf(1,10,1e-19)", 1.1512925464970229e-19, 1.1512925099613554e-19},
    {"chi2cdf(1,10,1e-19)", 2.7931264959244271e-20, 2.7931264072860177e-20},
    {"Fcdf(1,10,1e-19,1e-19)", 5.7564627324851143e-20, 5.7564625498067771e-20},
    {"tcdf(0,1,1e-20)", 1.1859499055250201e-19, 1.1859498686828816e-19},
    {"tcdf(1,10,1e-20)", 1.1512925464970227e-20, 1.1512925099613555e-20},
    {"chi2cdf(1,10,1e-20)", 2.7931264959244273e-21, 2.7931264072860177e-21},
    {"Fcdf(1,10,1e-20,1e-20)", 5.7564627324851137e-21, 5.7564625498067773e-21},
    {"tcdf(0,1,1e-21)", 1.2435145328498712e-20, 1.2435144941809492e-20},
    {"tcdf(1,10,1e-21)", 1.1512925464970227e-21, 1.1512925099613554e-21},
    {"chi2cdf(1,10,1e-21)", 2.7931264959244271e-22, 2.7931264072860175e-22},
    {"Fcdf(1,10,1e-21,1e-21)", 5.7564627324851133e-22, 5.7564625498067771e-22},
    {"tcdf(0,1,1e-22)", 1.3010791601747224e-21, 1.3010792002109339e-21},
    {"tcdf(1,10,1e-22)", 1.1512925464970228e-22, 1.15129258261813e-22},
    {"chi2cdf(1,10,1e-22)", 2.7931264959244276e-23, 2.7931265835570812e-23},
    {"Fcdf(1,10,1e-22,1e-22)", 5.756462732485114e-23, 5.7564629130906498e-23},
    {"tcdf(0,1,1e-23)", 1.3586437874995736e-22, 1.3586437872594626e-22},
    {"tcdf(1,10,1e-23)", 1.1512925464970227e-23, 1.1512925462897427e-23},
    {"chi2cdf(1,10,1e-23)", 2.7931264959244274e-24, 2.7931264954215494e-24},
    {"Fcdf(1,10,1e-23,1e-23)", 5.7564627324851137e-24, 5.7564627314487134e-24},
    {"tcdf(0,1,1e-24)", 1.4162084148244247e-23, 1.4162084420106979e-23},
    {"tcdf(1,10,1e-24)", 1.1512925464970227e-24, 1.1512925689949847e-24},
    {"chi2cdf(1,10,1e-24)", 2.7931264959244273e-25, 2.793126550506257e-25},
    {"Fcdf(1,10,1e-24,1e-24)", 5.7564627324851137e-25, 5.7564628449749236e-25},
    {"tcdf(0,1,1e-25)", 1.4737730421492759e-24, 1.4737730704604472e-24},
    {"tcdf(1,10,1e-25)", 1.1512925464970229e-25, 1.1512925689949847e-25},
    {"chi2cdf(1,10,1e-25)", 2.7931264959244275e-26, 2.7931265505062566e-26},
    {"Fcdf(1,10,1e-25,1e-25)", 5.7564627324851146e-26, 5.7564628449749236e-26},
    // END GENERATED ORACLES
    // For df=1 the chi-square survival function is erfc(sqrt(x/2)). These
    // wide tail intervals must retain their mass near the lower endpoint.
    {"chi2cdf(100,200,1)", 1.5239706048320992e-23, 1.5239706048320992e-23},
    {"chi2cdf(400,800,1)", 5.5072482372123859e-89, 5.5072482372123859e-89},
    {"chi2cdf(1000,2000,1)", 1.7958327848006394e-219, 1.7958327848006394e-219},
    // The decimal upper endpoint is one double ULP above1, and rounds to1
    // in the float build. The reference is local density times exact width.
    {"tcdf(1,1.0000000000000002,.5)", 2.6268910833325302e-17, 0},
    {"tcdf(1,1.0000000000000002,1e-12)", 1.1102230246084909e-28, 0},
};

void check(bool condition, const char* expression, const char* path) {
    ++checks;
    if (!condition) {
        ++failures;
        std::printf("FAIL [%s]: %s\n", path, expression);
    }
}

bool same_context(const EvalContext& a, const EvalContext& b) {
    if (a.ans != b.ans || a.ans_imag != b.ans_imag || a.degree_mode != b.degree_mode || a.rng_state != b.rng_state) return false;
    for (int index = 0; index < 26; ++index) {
        if (a.variables[index] != b.variables[index] || a.variable_imag[index] != b.variable_imag[index] ||
            a.variable_valid[index] != b.variable_valid[index]) return false;
    }
    return true;
}

EvalContext context() {
    EvalContext result{};
    eval_context_init(result);
    result.ans = CalcReal(23);
    result.ans_imag = CalcReal(-4);
    result.variables[0] = CalcReal(37);
    result.variable_imag[0] = CalcReal(2);
    result.variable_valid[0] = true;
    return result;
}

void value_is(EvalResult result, const Oracle& fixture, const char* path) {
    const double expected = kFloat ? fixture.expected_float : fixture.expected_double;
    const double actual = static_cast<double>(result.value);
    // A relative check is essential: an absolute 1e-10 tolerance would accept
    // a silently lost 1e-20 tail. Only unavoidable subnormal rounding is exempt.
    const double tolerance = (kFloat ? 4e-5 : 3e-10) * std::fabs(expected) +
                             4 * static_cast<double>(std::numeric_limits<CalcReal>::denorm_min());
    const bool correct = result.ok && result.imag == 0 && std::isfinite(actual) && std::fabs(actual - expected) <= tolerance;
    check(correct, fixture.expression, path);
    if (!correct) {
        std::printf("  actual %.17g + %.17gi (%s), expected %.17g, tolerance %.3g\n",
                    actual, static_cast<double>(result.imag), eval_error_text(result.error), expected, tolerance);
    }
}

void numerical_oracles() {
    for (const Oracle& fixture : kOracles) {
        EvalContext state = context();
        value_is(evaluate_expression(fixture.expression, state), fixture, "generic");
        value_is(evaluate_expression(fixture.expression, state), fixture, "cached");
        state.degree_mode = true;
        value_is(evaluate_expression(fixture.expression, state), fixture, "degree mode invariant");
        CompiledExpression compiled{};
        check(compile_expression(fixture.expression, compiled), fixture.expression, "compile");
        if (compiled.valid) {
            const EvalContext before = state;
            value_is(evaluate_compiled_with_x_readonly(compiled, state, 123), fixture, "compiled");
            check(same_context(state, before), fixture.expression, "compiled read-only context");
            // Exercise the complex RPN backend independently of the real fast
            // path while retaining the same valid compiled workspace generation.
            compiled.real_fast_path = false;
            value_is(evaluate_compiled_with_x_readonly(compiled, state, 123), fixture, "complex RPN");
        }
    }
}

void invalid(const char* expression, EvalError expected, bool syntax = false) {
    EvalContext state = context();
    const EvalContext before = state;
    const EvalResult result = evaluate_expression(expression, state);
    check(!result.ok && result.error == expected, expression, "expected error");
    if (result.ok || result.error != expected) std::printf("  got %s\n", eval_error_text(result.error));
    check(same_context(state, before), expression, "failed evaluation preserves complete context");
    CompiledExpression compiled{};
    const bool compiled_ok = compile_expression(expression, compiled);
    check(syntax ? !compiled_ok : compiled_ok, expression, "error compilation");
    if (compiled_ok) {
        const EvalResult first = evaluate_compiled_with_x_readonly(compiled, state, 7);
        check(!first.ok && first.error == expected, expression, "compiled error");
        compiled.real_fast_path = false;
        const EvalResult second = evaluate_compiled_with_x_readonly(compiled, state, 7);
        check(!second.ok && second.error == expected, expression, "complex RPN error");
        check(same_context(state, before), expression, "error paths are read-only");
    }
}

void arity_and_domains() {
    const char* syntax[] = {
        "normalpdf()", "normalpdf(0,0,1,2)", "normalcdf(0)", "normalcdf(0,1,0,1,2)",
        "invNorm()", "invNorm(.5,0,1,2)", "tpdf(0)", "tpdf(0,1,2)",
        "tcdf(0,1)", "tcdf(0,1,2,3)", "invT(.5)", "invT(.5,1,2)",
        "chi2pdf(0)", "chi2pdf(0,1,2)", "chi2cdf(0,1)", "chi2cdf(0,1,2,3)",
        "Fpdf(1,2)", "Fpdf(1,2,3,4)", "Fcdf(0,1,2)", "Fcdf(0,1,2,3,4)",
        "binompdf(10,.5)", "binompdf(10,.5,3,4)", "binomcdf(10,.5)",
        "invBinom(.5,10)", "invBinom(.5,10,.5,0)", "poissonpdf(1)",
        "poissoncdf(1,2,3)", "geometpdf(.5)", "geometcdf(.5,1,2)",
    };
    for (const char* expression : syntax) invalid(expression, EvalError::UnexpectedToken, true);
    const char* domains[] = {
        "normalpdf(0,0,0)", "normalpdf(0,0,-1)", "normalcdf(2,1)", "normalcdf(0,1,0,0)",
        "invNorm(-.1)", "invNorm(1.1)", "invNorm(.5,0,0)", "normalpdf(i)",
        "normalpdf(1e-13i)", "normalcdf(-1,1,1e-13i,1)", "invBinom(.5,3,.5+1e-13i)",
        "tpdf(1,0)", "tpdf(1,-1)", "tcdf(1,0,2)", "tcdf(0,1,0)",
        "invT(.5,0)", "invT(-.1,3)", "invT(1.1,3)", "tpdf(1,i)",
        "chi2pdf(1,0)", "chi2cdf(1,0,3)", "chi2cdf(0,1,-1)",
        "Fpdf(1,0,2)", "Fpdf(1,2,-1)", "Fcdf(2,1,2,2)", "Fcdf(0,1,2,0)",
        "binompdf(-1,.5,0)", "binompdf(2.5,.5,0)", "binompdf(5,-.1,0)",
        "binompdf(5,1.1,0)", "binompdf(5,.5,1.5)", "binomcdf(5,i,1)",
        "invBinom(-.1,5,.5)", "invBinom(1.1,5,.5)", "invBinom(.5,2.5,.5)",
        "poissonpdf(-1,0)", "poissonpdf(1,1.5)", "poissoncdf(-1,3)",
        "geometpdf(-.1,1)", "geometpdf(1.1,1)", "geometpdf(.5,1.5)",
        "geometcdf(-.1,1)", "geometcdf(1.1,1)",
    };
    for (const char* expression : domains) invalid(expression, EvalError::Domain);
    const char* overflows[] = {"invNorm(0)", "invNorm(1)", "invT(0,3)", "invT(1,3)", "chi2pdf(0,1)", "Fpdf(0,1,3)"};
    for (const char* expression : overflows) invalid(expression, EvalError::Overflow);
    invalid("binompdf(0,.5,0)", EvalError::Domain);
    invalid("poissonpdf(0,0)", EvalError::Domain);
    const char* transactions[] = {
        "rand()+normalpdf(0,0,0)", "normalpdf(rand(),0,0)->A", "A=rand()+normalpdf(0,0,0)",
    };
    for (const char* expression : transactions) {
        EvalContext state = context();
        const EvalContext before = state;
        const EvalResult result = evaluate_expression(expression, state);
        check(!result.ok && result.error == EvalError::Domain, expression, "transaction domain");
        check(same_context(state, before), expression, "transaction rolls back RNG, variables and Ans");
    }
}

void variable_and_inverse_properties() {
    EvalContext state = context();
    state.variable_valid['X' - 'A'] = true;
    state.variables['X' - 'A'] = 99;
    const EvalContext before = state;
    for (int x = -3; x <= 3; ++x) {
        const Oracle expected{"normalpdf(X)", std::exp(-x*x/2.0)/std::sqrt(2*std::acos(-1.0)),
                              std::exp(-x*x/2.0)/std::sqrt(2*std::acos(-1.0))};
        value_is(evaluate_expression_with_x_readonly(expected.expression, state, CalcReal(x)), expected, "graph generic X");
        CompiledExpression compiled{};
        check(compile_expression(expected.expression, compiled), expected.expression, "graph compile");
        if (compiled.valid) value_is(evaluate_compiled_with_x_readonly(compiled, state, CalcReal(x)), expected, "graph compiled X");
        check(same_context(state, before), expected.expression, "graph distribution leaves stored X, Ans and RNG unchanged");
    }
    const Oracle inverse_identities[] = {
        {"normalcdf(-1e30,invNorm(.975))", .975, static_cast<double>(CalcReal(.975))},
        {"tcdf(-1e30,invT(.95,24),24)", .95, static_cast<double>(CalcReal(.95))},
        {"invBinom(binomcdf(3,.5,2),3,.5)", 2, 2},
        {"invBinom(binomcdf(10,.5,4),10,.5)", 4, 4},
    };
    for (const Oracle& fixture : inverse_identities) value_is(evaluate_expression(fixture.expression, state), fixture, "inverse boundary roundtrip");
}

void evaluation_work_bound() {
    EvalContext state = context();
    const EvalContext before = state;
    const char* expression = "sum(invT(.975,X),X,1,10000)";
    const EvalResult result = evaluate_expression(expression, state);
    check(!result.ok && result.error == EvalError::WorkLimit, expression, "nested numerical work is bounded");
    check(same_context(state, before), expression, "work exhaustion preserves context");
    const Oracle ordinary{"normalpdf(0)", 0.3989422804014327, 0.3989422804014327};
    value_is(evaluate_expression(ordinary.expression, state), ordinary, "fresh call after work exhaustion");
}

void fair_coin_thresholds() {
    // For n <= 53 the entire fair-coin cumulative numerator is an exactly
    // representable integer. This reference uses integer combinatorics only.
    for (int n = 1; n <= (kFloat ? 20 : 53); ++n) {
        std::uint64_t coefficient = 1, cumulative = 0;
        for (int k = 0; k < n; ++k) {
            cumulative += coefficient;
            const CalcReal area = static_cast<CalcReal>(std::ldexp(static_cast<double>(cumulative), -n));
            CalcReal args[] = {static_cast<CalcReal>(n), CalcReal(.5), static_cast<CalcReal>(k)};
            const EvalResult cdf = evaluate_distribution(Distribution::BinomialCdf, args, 3);
            char description[96]{};
            std::snprintf(description, sizeof(description), "fair coin n=%d k=%d", n, k);
            check(cdf.ok && cdf.value == area, description, "exact cumulative boundary");
            for (int side = -1; side <= 1; ++side) {
                args[0] = side < 0 ? std::nextafter(area, CalcReal(0)) :
                          side > 0 ? std::nextafter(area, CalcReal(1)) : area;
                args[1] = static_cast<CalcReal>(n);
                args[2] = CalcReal(.5);
                const EvalResult inverse = evaluate_distribution(Distribution::InvBinom, args, 3);
                const int expected = side > 0 ? k + 1 : k;
                check(inverse.ok && inverse.value == CalcReal(expected), description,
                      side < 0 ? "inverse immediately below" : side > 0 ? "inverse immediately above" : "inverse at equality");
                if (!inverse.ok || inverse.value != CalcReal(expected)) {
                    std::printf("  area %.17g returned %.17g (%s); expected %d\n", double(args[0]),
                                double(inverse.value), eval_error_text(inverse.error), expected);
                }
            }
            coefficient = coefficient * static_cast<unsigned>(n-k) / static_cast<unsigned>(k+1);
        }
    }
}

unsigned work_left = 0;
unsigned work_charged = 0;
bool charge_work(unsigned amount) {
    if (amount > work_left) return false;
    work_left -= amount;
    work_charged += amount;
    return true;
}

void direct_api_boundaries() {
    struct DirectCase { Distribution function; CalcReal args[4]; int count; };
    const DirectCase cases[] = {
        {Distribution::NormalPdf, {0}, 1}, {Distribution::NormalCdf, {-1,1}, 2},
        {Distribution::InvNorm, {CalcReal(.975)}, 1}, {Distribution::TPdf, {1,4}, 2},
        {Distribution::TCdf, {-1,1,4}, 3}, {Distribution::InvT, {CalcReal(.975),4}, 2},
        {Distribution::ChiSquarePdf, {1,4}, 2}, {Distribution::ChiSquareCdf, {1,2,4}, 3},
        {Distribution::FPdf, {1,4,6}, 3}, {Distribution::FCdf, {1,2,4,6}, 4},
        {Distribution::BinomialPdf, {10,CalcReal(.5),4}, 3},
        {Distribution::BinomialCdf, {10,CalcReal(.5),4}, 3},
        {Distribution::InvBinom, {CalcReal(.95),30,CalcReal(.5)}, 3},
        {Distribution::PoissonPdf, {6,10}, 2}, {Distribution::PoissonCdf, {6,10}, 2},
        {Distribution::GeometricPdf, {CalcReal(.4),6}, 2}, {Distribution::GeometricCdf, {CalcReal(.4),6}, 2},
    };
    for (const DirectCase& entry : cases) {
        work_left = work_charged = 0;
        const EvalResult denied = evaluate_distribution(entry.function, entry.args, entry.count, charge_work);
        check(!denied.ok && denied.error == EvalError::WorkLimit, "every distribution", "zero work allowance");
        work_left = 100000;
        work_charged = 0;
        const EvalResult allowed = evaluate_distribution(entry.function, entry.args, entry.count, charge_work);
        check(allowed.ok && work_charged > 0 && work_charged <= 100000, "every distribution", "explicit bounded work charges");
        for (int index = 0; index < entry.count; ++index) {
            for (const CalcReal bad : {std::numeric_limits<CalcReal>::infinity(), std::numeric_limits<CalcReal>::quiet_NaN()}) {
                CalcReal arguments[4]{};
                for (int at = 0; at < entry.count; ++at) arguments[at] = entry.args[at];
                arguments[index] = bad;
                const EvalResult result = evaluate_distribution(entry.function, arguments, entry.count);
                check(!result.ok && result.error == EvalError::Domain, "nonfinite distribution argument", "direct API domain");
            }
        }
    }
    const DirectCase quadrature_cases[] = {
        {Distribution::TCdf, {0,1,CalcReal(1e-12)}, 3},
        {Distribution::ChiSquareCdf, {400,800,1}, 3},
        {Distribution::FCdf, {1,10,CalcReal(1e-12),CalcReal(1e-12)}, 4},
    };
    for (const DirectCase& entry : quadrature_cases) {
        for (unsigned allowance : {8u,24u,40u}) {
            work_left = allowance;
            work_charged = 0;
            const EvalResult result = evaluate_distribution(entry.function, entry.args, entry.count, charge_work);
            check(!result.ok && result.error == EvalError::WorkLimit && work_charged <= allowance,
                  "transformed interval quadrature", "mid-calculation work exhaustion is explicit");
        }
    }
    const CalcReal excessive_count = CalcReal(9007199254740992.0);
    const CalcReal binomial[] = {excessive_count, CalcReal(.5), 0};
    const CalcReal poisson[] = {1, excessive_count};
    const EvalResult a = evaluate_distribution(Distribution::BinomialCdf, binomial, 3);
    const EvalResult b = evaluate_distribution(Distribution::PoissonCdf, poisson, 2);
    check(!a.ok && a.error == EvalError::Overflow, "binomial count beyond adjacent binary64 integers", "representation bound");
    check(!b.ok && b.error == EvalError::Overflow, "Poisson count beyond adjacent binary64 integers", "representation bound");
}

void value_or_nonconvergence(Distribution function, const CalcReal* arguments, int count,
                            double expected, const char* description) {
    const EvalResult result = evaluate_distribution(function, arguments, count);
    if (result.ok) {
        value_is(result, {description, expected, expected}, "extreme valid result");
    } else {
        // Extreme shapes may exceed a bounded algorithm's accuracy range.
        // Declining explicitly is acceptable; a successful wrong number is not.
        check(result.error == EvalError::NoConvergence, description, "explicit numerical nonconvergence");
    }
}

void extreme_parameters() {
    const CalcReal tiny = std::numeric_limits<CalcReal>::denorm_min();
    const CalcReal enormous = CalcReal(1e30);
    const double pi = std::acos(-1.0);
    const CalcReal tiny_t[] = {0,tiny};
    const CalcReal tiny_chi[] = {tiny,tiny};
    const CalcReal tiny_f[] = {0,1,tiny,tiny};
    const CalcReal tiny_f_numerator[] = {tiny,tiny,2};
    const CalcReal tiny_f_denominator[] = {tiny,2,tiny};
    const CalcReal tiny_t_interval[] = {0,1,tiny};
    value_or_nonconvergence(Distribution::TPdf, tiny_t, 2, .5*std::sqrt(double(tiny)), "t density minimum positive df");
    value_or_nonconvergence(Distribution::ChiSquarePdf, tiny_chi, 2, .5, "chi-square x=df minimum positive");
    value_or_nonconvergence(Distribution::FCdf, tiny_f, 4, .5, "F equal positive df exact median");
    value_or_nonconvergence(Distribution::FPdf, tiny_f_numerator, 3, .5, "F tiny numerator df at x=df");
    value_or_nonconvergence(Distribution::FPdf, tiny_f_denominator, 3, 1.0/3, "F tiny denominator df at x=df");
    // The small-df central mass is df/2*log(2/sqrt(df)) + O(df^2 log^2(df)).
    // Evaluate as df*(coefficient), avoiding premature df/2 underflow.
    const double tiny_mass = double(tiny) * (.5*std::log(2.0)-.25*std::log(double(tiny)));
    value_or_nonconvergence(Distribution::TCdf, tiny_t_interval, 3, tiny_mass, "t central mass at minimum df");
    const CalcReal small_t_interval[] = {0,1,CalcReal(1e-20)};
    const double small_mass = double(small_t_interval[2]) * (.5*std::log(2.0)-.25*std::log(double(small_t_interval[2])));
    value_or_nonconvergence(Distribution::TCdf, small_t_interval, 3, small_mass, "t central mass at df=1e-20");

    const CalcReal large_t[] = {0,enormous};
    const CalcReal large_inverse_t[] = {CalcReal(.975),enormous};
    const CalcReal normal_inverse[] = {CalcReal(.975)};
    const CalcReal large_f_density[] = {1,enormous,enormous};
    const CalcReal large_f_cdf[] = {0,1,enormous,enormous};
    const CalcReal large_chi_density[] = {enormous,enormous};
    const CalcReal large_chi_cdf[] = {0,enormous,enormous};
    value_or_nonconvergence(Distribution::TPdf, large_t, 2, 1/std::sqrt(2*pi), "large-df t density normal limit");
    const EvalResult normal_quantile = evaluate_distribution(Distribution::InvNorm, normal_inverse, 1);
    check(normal_quantile.ok, "normal quantile reference for large-df t", "inverse asymptotic limit");
    if (normal_quantile.ok) value_or_nonconvergence(Distribution::InvT, large_inverse_t, 2, double(normal_quantile.value), "large-df t quantile normal limit");
    value_or_nonconvergence(Distribution::FPdf, large_f_density, 3, std::sqrt(double(enormous))/(2*std::sqrt(2*pi)), "large equal-df F density limit");
    value_or_nonconvergence(Distribution::FCdf, large_f_cdf, 4, .5, "large equal-df F exact median");
    value_or_nonconvergence(Distribution::ChiSquarePdf, large_chi_density, 2, 1/std::sqrt(4*pi*double(enormous)), "chi-square density at huge mean");
    value_or_nonconvergence(Distribution::ChiSquareCdf, large_chi_cdf, 3, .5, "chi-square CDF at huge mean");

    // The equal-df log-F density has the exact shape exp(-u-n*log(cosh(u/2))),
    // u=log(x). At these n, replacing log(cosh(u/2)) by u^2/8 and using its
    // normalizing limit introduces much less error than the target precision.
    const CalcReal peaked_shape = kFloat ? CalcReal(1e12) : enormous;
    for (int steps : {1,4,8}) {
        CalcReal x = 1;
        for (int i = 0; i < steps; ++i) x = std::nextafter(x,CalcReal(2));
        const CalcReal pdf_args[] = {x,peaked_shape,peaked_shape};
        const CalcReal cdf_args[] = {1,x,peaked_shape,peaked_shape};
        const double u = std::log1p(double(x)-1), n = double(peaked_shape);
        const double expected_pdf = std::sqrt(n)/(2*std::sqrt(2*pi))*std::exp(-u-n*u*u/8);
        const double expected_cdf = .5*std::erf(u*std::sqrt(n)/(2*std::sqrt(2.0)));
        value_or_nonconvergence(Distribution::FPdf, pdf_args, 3, expected_pdf, "huge equal F df near peak");
        value_or_nonconvergence(Distribution::FCdf, cdf_args, 4, expected_cdf, "huge equal F df one-to-eight-ULP interval");

        CalcReal chi_upper = peaked_shape;
        for (int i = 0; i < steps; ++i) chi_upper = std::nextafter(chi_upper,std::numeric_limits<CalcReal>::max());
        const CalcReal chi_args[] = {peaked_shape,chi_upper,peaked_shape};
        const double chi_mass = .5*std::erf((double(chi_upper)-n)/(2*std::sqrt(n)));
        // At huge df, the chi-square normal-limit correction is O(1/sqrt(df)).
        // Reconstructing x from its rounded logarithm can move it many standard
        // deviations and must not silently replace a mean-centered interval.
        value_or_nonconvergence(Distribution::ChiSquareCdf, chi_args, 3, chi_mass, "huge chi df one-to-eight-ULP mean interval");
    }
    const CalcReal thin_chi[] = {1,std::nextafter(CalcReal(1),CalcReal(2)),CalcReal(1e-30)};
    const double thin_mass = double(thin_chi[2])/2*std::exp(-.5)*(double(thin_chi[1])-1);
    value_or_nonconvergence(Distribution::ChiSquareCdf, thin_chi, 3, thin_mass, "tiny chi df one-ULP positive interval");

    // On one-ULP intervals the midpoint-density error is O(width), below
    // the comparison tolerance. This catches subtraction of rounded asinh
    // coordinates even when the original x endpoints remain distinct.
    for (CalcReal df : {CalcReal(.5),CalcReal(.1),CalcReal(1e-12),CalcReal(1e-20)}) {
        const CalcReal next = std::nextafter(CalcReal(1),CalcReal(2));
        const double v = double(df);
        const double logarithm = std::lgamma((v+1)/2) - std::lgamma(v/2) -
                                 .5*std::log(pi*v) - (v+1)/2*std::log1p(1/v);
        const double expected = std::exp(logarithm)*(double(next)-1);
        for (bool negative : {false,true}) {
            const CalcReal arguments[] = {negative ? -next : CalcReal(1), negative ? CalcReal(-1) : next, df};
            value_is(evaluate_distribution(Distribution::TCdf, arguments, 3),
                     {"small-df t one-ULP interval", expected, expected}, "thin transformed interval");
        }
    }

    // F(1,n) approaches chi-square(1); at n=1e30 the omitted relative tail
    // correction is O(x^2/n), far below either precision for these bounds.
    // A unit-width log quadrature alone misses this sharply decaying mass.
    for (CalcReal lower : {CalcReal(100),CalcReal(400),CalcReal(1000)}) {
        const CalcReal arguments[] = {lower,2*lower,1,enormous};
        const double expected = std::erfc(std::sqrt(double(lower)/2)) - std::erfc(std::sqrt(double(lower)));
        value_or_nonconvergence(Distribution::FCdf, arguments, 4, expected, "wide F right tail with huge denominator df");
    }

    // For even numerator df=2,4,6 the complementary incomplete beta has a
    // finite positive polynomial. Keep its logarithm before expm1 so tiny
    // lower-support probabilities are not a subtraction from a rounded1.
    for (CalcReal denominator_df : {CalcReal(1e-3),CalcReal(1e-8),CalcReal(1e-12),
                                    CalcReal(1e-20),CalcReal(1e-30),CalcReal(1e-100)}) {
        if (denominator_df == 0) continue;
        for (CalcReal numerator_df : {CalcReal(2),CalcReal(4),CalcReal(6)}) {
            const double p = double(numerator_df), q = double(denominator_df), b = q/2;
            const double x = p/(p+q);
            double extra = p >= 4 ? b*x : 0;
            if (p >= 6) extra += b*(b+1)*x*x/2;
            const double reference = -std::expm1(b*(std::log(q)-std::log(p+q)) + std::log1p(extra));
            const CalcReal arguments[] = {0,1,numerator_df,denominator_df};
            value_or_nonconvergence(Distribution::FCdf, arguments, 4, reference, "F lower support with tiny denominator df");
        }
    }

    // In the same small-shape beta boundary family, a central t quantile
    // must resolve the immediately adjacent probability on either side of.5.
    // Under x=sqrt(df)*sinh(u), mass=integral cosh(u)^(-df)du/B(df/2,.5).
    // Using u=mass*B has relative quantile error O(df*u^2), below 3e-14 in
    // the finite double cases and 2e-6 in the finite float cases below.
    const CalcReal central_shapes[] = {
        kFloat ? CalcReal(1e-4) : CalcReal(1e-12),
        kFloat ? CalcReal(1e-6) : CalcReal(1e-15),
        kFloat ? CalcReal(1e-7) : CalcReal(1e-16),
        kFloat ? CalcReal(1e-8) : CalcReal(1e-17),
        kFloat ? CalcReal(1e-9) : CalcReal(1e-18),
        kFloat ? CalcReal(1e-10) : CalcReal(1e-20),
    };
    for (CalcReal df : central_shapes) {
        for (bool negative : {false,true}) {
            const CalcReal area = std::nextafter(CalcReal(.5), negative ? CalcReal(0) : CalcReal(1));
            const double v = double(df), mass = std::fabs(double(area)-.5);
            const double u = mass*std::exp(std::lgamma(v/2)+std::lgamma(.5)-std::lgamma((v+1)/2));
            const double log_sinh = u > 20 ? u-std::log(2.0)+std::log1p(-std::exp(-2*u)) : std::log(std::sinh(u));
            const double log_quantile = .5*std::log(v)+log_sinh;
            const CalcReal arguments[] = {area,df};
            if (log_quantile > std::log(double(std::numeric_limits<CalcReal>::max()))) {
                const EvalResult result = evaluate_distribution(Distribution::InvT, arguments, 2);
                check(!result.ok && (result.error == EvalError::Overflow || result.error == EvalError::NoConvergence),
                      "t central quantile beyond CalcReal", "explicit range or numerical failure");
            } else {
                const double expected = (negative ? -1 : 1)*std::exp(log_quantile);
                value_or_nonconvergence(Distribution::InvT, arguments, 2, expected, "tiny-df t quantile adjacent to median");
            }
        }
    }
}
}

int main() {
    numerical_oracles();
    arity_and_domains();
    variable_and_inverse_properties();
    evaluation_work_bound();
    fair_coin_thresholds();
    direct_api_boundaries();
    extreme_parameters();
    std::printf("%d distribution review checks, %d failures (%s)\n", checks, failures, kFloat ? "float" : "double");
    return failures ? 1 : 0;
}
