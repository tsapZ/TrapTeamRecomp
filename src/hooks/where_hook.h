// Where the player is, for problem reports: the level and player 1's position (where_hook.cpp).

#pragma once

#include <filesystem>
#include <string>

namespace trapteamrecomp {

// Names the level after the level file the game opened last (skylanders-portal dev/where.h),
// spelled as in <game data>\level. Also starts the Soul Gem signals for the run: the movies the game opens, and
// a thread of the lib's that looks at the slot saves under `user_data_root` once a second (soul_gems.h).
void InstallWhere(const std::filesystem::path& game_data_root, const std::filesystem::path& user_data_root);

// The adventure level (Level_3xx: the story and the expansions) the player was in last, also after
// the Academy began to load; empty before the first. Any thread.
std::string LastAdventureLevel();

}  // namespace trapteamrecomp
