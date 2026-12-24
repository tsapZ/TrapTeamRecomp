// The shop character in the Academy (seller_hook.cpp): only in a Soul Gem run with the shop, behind run_seller, off by default.
// All on the game's thread.

#pragma once

#include <cstdint>
#include <string>

#include <rex/ppc/context.h>

namespace trapteamrecomp {

// Before the game's update (where_hook.cpp), every frame: the level, and whether the game loads nothing.
void SellerFrame(PPCContext& ctx, uint8_t* base, const std::string& level, bool idle);

// Before the update of one of the level's objects (player_place_hook.cpp, NoteActorPlace).
void SellerActor(uint8_t* base, uint32_t actor);

}  // namespace trapteamrecomp
