#pragma once

#include "calc/calculator.hpp"

namespace calc {

enum class Distribution : std::uint8_t {
    NormalPdf, NormalCdf, InvNorm,
    TPdf, TCdf, InvT,
    ChiSquarePdf, ChiSquareCdf,
    FPdf, FCdf,
    BinomialPdf, BinomialCdf, InvBinom,
    PoissonPdf, PoissonCdf,
    GeometricPdf, GeometricCdf
};

// Discrete algorithms require distinguishable adjacent integer counts in the
// double working format. An inverse also checks that its integer result is
// exactly representable in CalcReal. Larger counts report Overflow, not a
// rounded count. These are representation limits, not loop-count limits.
constexpr std::uint64_t kDistributionMaxExactCount = (std::uint64_t{1} << 53) - 1;
constexpr unsigned kDistributionIterationLimit = 20000;

bool distribution_arity_valid(Distribution function, int arity);

// Scalar, real-only distribution calculations. CDFs of continuous variables
// take lower and upper bounds; discrete CDFs include floor(x). PDF arguments
// for discrete distributions must be integers. Inverse normal/t endpoints
// are infinite and report Overflow. Optional normal mean/sigma default to0/1.
// The optional callback shares the caller's work allowance. A denied charge
// reports WorkLimit; a bounded numerical iteration that fails to converge
// reports NoConvergence. Uses fixed scalar storage and no heap allocation.
EvalResult evaluate_distribution(Distribution function, const CalcReal* arguments,
                                 int arity, bool (*consume_work)(unsigned) = nullptr);

}  // namespace calc
