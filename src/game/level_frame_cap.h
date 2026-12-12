// At most 60 FPS in the levels whose physics need it (level_frame_cap.cpp).

#pragma once

#include <string>

namespace trapteamrecomp {

// The level changed (where_hook.cpp, on the game's thread): starts or ends the pacing for the levels of the list.
void CapFrameRateForLevel(const std::string& level);

// Once a frame, before the game's update (where_hook.cpp, the game's thread): in such a level with a frame rate limit
// above 60, waits so that the updates start at most 60 times a second. Elsewhere only a flag is read.
void PaceCappedLevel();

}  // namespace trapteamrecomp
