// At most 60 FPS in the levels whose physics need it (level_frame_cap.cpp).

#pragma once

#include <string>

namespace trapteamrecomp {

// The level changed (where_hook.cpp, on the game's thread): lowers a frame rate limit above 60 while a level of the
// list runs, and puts the player's back after it.
void CapFrameRateForLevel(const std::string& level);

}  // namespace trapteamrecomp
