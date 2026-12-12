#pragma once

#include "calc/calculator.hpp"

namespace calc {

enum class ExtremumMode { Minimum, Maximum };
constexpr unsigned kExtremumSampleLimit = 257;

// Single-threaded local search of a pure, finite real callback. Twelve fixed
// scratch owners support nested calls; there is no heap or recursive search.
// Bounds must be finite and strictly ordered, and tolerance finite/positive.
// Interior acceptance requires an absolute bracket span <= tolerance and
// observed objective stabilization. No relative/roundoff tolerance is added.
// An original endpoint may instead be returned after finite one-sided checks;
// adjacent original bounds select the better evaluated endpoint. This is a
// constrained boundary estimate, not a finer continuous-location guarantee.
// Sampled local checks do not prove continuity, unimodality, or global
// optimality. Failure to resolve the search returns NoConvergence. Callback
// failures propagate intact. The hook charges samples and iteration work;
// evaluator callers must supply their shared evaluation-budget hook.
EvalResult extremum_finite(EvalResult (*sample)(CalcReal, void*), void* user,
                          CalcReal lower, CalcReal upper, CalcReal tolerance,
                          ExtremumMode mode, bool (*consume_work)(unsigned) = nullptr);

}  // namespace calc
