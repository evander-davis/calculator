#pragma once

#include "calc/calculator.hpp"

namespace calc {

enum class DerivativeMode { Adaptive, FixedStep };
constexpr unsigned kDerivativeSampleLimit = 65;

// Single-threaded, fixed-storage differentiation of a pure real callback.
// Nested calls share twelve scratch owners; callbacks must not mutate state.
// Adaptive mode refines an initial absolute radius, which may grow to make
// coordinates representable or reduce cancellation. Its error target is
// max(tau,tau*abs(result)), tau=1e-8 for double and 1e-3 for float.
// FixedStep returns the original secant at point +/- step, divided by the
// actual representable separation. Refinements check local consistency but
// do not impose the adaptive truncation target on this fixed secant.
// Neither mode proves differentiability of an arbitrary sampled function.
// Center failures and fixed requested-endpoint failures propagate intact.
// Internal Domain/DivideByZero/Overflow probes may be retried at smaller
// radii; hard errors are never retried. If no valid stencil is found, return
// the last soft failure. Established but unresolved estimates return
// NoConvergence. The optional hook charges samples and refinement work;
// evaluator callers must supply their shared evaluation-budget hook.
EvalResult differentiate_finite(EvalResult (*sample)(CalcReal, void*), void* user,
                                CalcReal point, CalcReal step, DerivativeMode mode,
                                bool (*consume_work)(unsigned) = nullptr);

}  // namespace calc
