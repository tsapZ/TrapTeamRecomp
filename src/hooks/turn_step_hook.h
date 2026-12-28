// What the levels' scripts turn once per frame, by time (turn_step_hook.cpp).

#pragma once

namespace trapteamrecomp {

// A new frame of the game begins; the one before lasted this long in real time (frame_time_hook.cpp, on the game's thread).
void TurnStepFrame(double seconds);

}  // namespace trapteamrecomp
