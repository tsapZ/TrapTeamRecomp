#pragma once

// A question mark in the Soul Gems while they bring random Skylanders (gem_mark_hook.cpp).

#include <cstdint>

#include "portal_rex/game_font.h"

namespace trapteamrecomp {

// The question mark, from the game's own title font. Before the game runs.
void InstallGemMark(const skylanders::GameFonts& fonts);

// Once a frame on the game's thread (where_hook.cpp).
void GemMarkFrame(uint8_t* base);

}  // namespace trapteamrecomp
