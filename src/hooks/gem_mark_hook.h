#pragma once

// A question mark in the Soul Gems while they bring random Skylanders (gem_mark_hook.cpp).

#include <cstdint>

#include "portal_rex/game_font.h"

namespace trapteamrecomp {

// The question mark, from the game's own title font. Before the game runs.
void InstallGemMark(const skylanders::GameFonts& fonts);

// The game's scripts make the message of a Soul Gem (`comes_up`), or it still stands (soul_gem_hook.cpp; the game's thread).
void GemMessage(uint8_t* base, bool comes_up);

// Whether that message is up right now, as far as is known. Any thread, one atomic read.
bool GemMessageStands();

// Once a frame on the game's thread (where_hook.cpp).
void GemMarkFrame(uint8_t* base);

}  // namespace trapteamrecomp
