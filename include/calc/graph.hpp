#pragma once

#include "calc/calculator.hpp"

namespace calc {

// Graph axes must have finite, ordered bounds and a finite span. Invalid
// interpolation returns NaN; failed mappings leave the output coordinates alone.
bool graph_axis_valid(CalcReal minimum, CalcReal maximum);
bool graph_window_valid(const GraphWindow& window);
CalcReal graph_axis_value(CalcReal minimum, CalcReal maximum, CalcReal fraction);
CalcReal graph_axis_fraction(CalcReal minimum, CalcReal maximum, CalcReal value);

// Includes bounded offscreen coordinates for line clipping. top and bottom are
// inclusive framebuffer rows; the horizontal extent is the fixed LCD width.
bool graph_to_viewport(const GraphWindow& window, CalcReal x, CalcReal y,
                       int top, int bottom, int& sx, int& sy);

}  // namespace calc
