#include "calc/graph.hpp"

#include <cmath>
#include <limits>

namespace calc {

bool graph_axis_valid(CalcReal minimum, CalcReal maximum) {
    return std::isfinite(minimum) && std::isfinite(maximum) && maximum > minimum &&
           std::isfinite(maximum - minimum);
}

bool graph_window_valid(const GraphWindow& window) {
    return graph_axis_valid(window.xmin, window.xmax) && graph_axis_valid(window.ymin, window.ymax);
}

CalcReal graph_axis_value(CalcReal minimum, CalcReal maximum, CalcReal fraction) {
    if (!graph_axis_valid(minimum, maximum) || !std::isfinite(fraction)) {
        return std::numeric_limits<CalcReal>::quiet_NaN();
    }
    // Normalize before multiplying by the span, and add the nearer endpoint.
    const CalcReal span = maximum - minimum;
    const CalcReal value = fraction <= CalcReal(0.5)
        ? minimum + span * fraction
        : maximum - span * (CalcReal(1) - fraction);
    return std::isfinite(value) ? value : std::numeric_limits<CalcReal>::quiet_NaN();
}

CalcReal graph_axis_fraction(CalcReal minimum, CalcReal maximum, CalcReal value) {
    if (!graph_axis_valid(minimum, maximum) || !std::isfinite(value)) {
        return std::numeric_limits<CalcReal>::quiet_NaN();
    }
    const CalcReal span = maximum - minimum;
    const CalcReal distance = value - minimum;
    // An offscreen subtraction can overflow while the normalized result fits.
    return std::isfinite(distance) ? distance / span : value / span - minimum / span;
}

bool graph_to_viewport(const GraphWindow& window, CalcReal x, CalcReal y,
                       int top, int bottom, int& sx, int& sy) {
    if (!graph_window_valid(window) || top < 0 || bottom >= kLcdHeight || top >= bottom) {
        return false;
    }
    const CalcReal px = graph_axis_fraction(window.xmin, window.xmax, x) * CalcReal(kLcdWidth - 1);
    const CalcReal py = CalcReal(top) +
        (CalcReal(1) - graph_axis_fraction(window.ymin, window.ymax, y)) * CalcReal(bottom - top);
    if (!std::isfinite(px) || !std::isfinite(py) ||
        px < CalcReal(-32768) || px > CalcReal(32767) || py < CalcReal(-32768) || py > CalcReal(32767)) {
        return false;
    }
    sx = static_cast<int>(std::lround(px));
    sy = static_cast<int>(std::lround(py));
    return true;
}

bool graph_to_screen(const GraphWindow& window, CalcReal x, CalcReal y, int& sx, int& sy) {
    int px = 0;
    int py = 0;
    if (!graph_to_viewport(window, x, y, 0, kLcdHeight - 1, px, py) ||
        px < 0 || px >= kLcdWidth || py < 0 || py >= kLcdHeight) {
        return false;
    }
    sx = px;
    sy = py;
    return true;
}

CalcReal screen_to_graph_x(const GraphWindow& window, int sx) {
    return graph_axis_value(window.xmin, window.xmax, CalcReal(sx) / CalcReal(kLcdWidth - 1));
}

CalcReal screen_to_graph_y(const GraphWindow& window, int sy) {
    return graph_axis_value(window.ymin, window.ymax, CalcReal(1) - CalcReal(sy) / CalcReal(kLcdHeight - 1));
}

}  // namespace calc
