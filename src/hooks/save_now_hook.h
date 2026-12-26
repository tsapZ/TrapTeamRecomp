// Gold and experience gained right before a change of Skylander aren't lost (save_now_hook.cpp).

#pragma once

#include <cstdint>

namespace trapteamrecomp {

// Before the script system's update (where_hook.cpp), every frame, on the game's thread; `idle`: the game loads nothing.
void SaveNowFrame(uint8_t* base, bool idle);

}  // namespace trapteamrecomp
