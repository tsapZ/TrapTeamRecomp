// The free camera's place in this game (free_camera_hook.cpp).
#pragma once

#include <cstdint>
#include <string_view>

#include <rex/ppc/context.h>

namespace trapteamrecomp {

// An object that may be a Skylander, by its name, at x, y, z in the engine's axes (player_place_hook.cpp, on the game's thread).
void NoteSkylander(std::string_view name, float x, float y, float z);

// Turns the camera the game has just made, its tfbScriptDrivenCamera at `at`, while the free camera is on (photo_mode_hook.cpp,
// which has the hook on the game's camera, right after the game's own code).
void TurnFreeCamera(PPCContext& ctx, uint8_t* base, uint32_t at);

}  // namespace trapteamrecomp
