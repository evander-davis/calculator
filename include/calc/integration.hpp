#pragma once

#include "calc/calculator.hpp"

namespace calc {

constexpr unsigned kIntegrationPanelCapacity = 128;
constexpr unsigned kIntegrationSampleLimit = 4095;

// Finite real integration using an adaptive embedded Gauss-Kronrod15/7 rule.
// The estimated absolute error target is max(tolerance, tolerance*abs(result)).
// It is a numerical estimate, not a proof for an arbitrary sampled function.
// The callback must represent a fixed function. Its errors are returned intact.
// Calls are single-threaded. Nested calls share a fixed owner-tagged workspace;
// the optional work hook lets the caller charge every sample/refinement to a
// larger evaluation budget. No heap or subdivision recursion is used.
// Reversed bounds negate the result; equal bounds skip all
// samples. The caller owns expression syntax/purity validation.
// The rule samples interior points when representable. If adjacent bounds
// leave none, endpoint samples may resolve a constant panel; differing values
// decline with NoConvergence and callback errors still propagate intact.
EvalResult integrate_finite(EvalResult (*sample)(CalcReal, void*), void* user,
                            CalcReal lower, CalcReal upper, CalcReal tolerance,
                            bool (*consume_work)(unsigned) = nullptr);

}  // namespace calc
