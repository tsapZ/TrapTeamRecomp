// Steps the boss scripts take once per frame, by time (frame_step_hook.cpp).

#pragma once

#include <cstdint>

namespace trapteamrecomp {

// The frame that begins now lasts this long, as the game counts it (frame_time_hook.cpp, on the game's thread).
void FrameStepSeconds(double seconds);

// What the product (or, with `divide`, the quotient) of a script's expression is to be multiplied by: 1 for all but the
// steps this file knows. `left` and `right` are the two values, for the log.
double FrameStepFactor(uint32_t expression, bool divide, double left, double right);

}  // namespace trapteamrecomp
