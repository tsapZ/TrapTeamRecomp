// The photo mode's side of this game (skylanders-portal portal_rex/photo_mode.h): photo_mode_hook.cpp.

#pragma once

namespace trapteamrecomp {

// Whether the photo mode can open now: a level or the hub plays with a player in it and its time runs. UI thread; only
// reads.
bool PhotoModeCanOpen();

}  // namespace trapteamrecomp
