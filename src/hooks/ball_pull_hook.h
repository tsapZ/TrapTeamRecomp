// The pull on the balls of the ball puzzles, by time (ball_pull_hook.cpp).

#pragma once

#include <string>

namespace trapteamrecomp {

// The level changed (where_hook.cpp, on the game's thread): which pulls are scaled in it, if any.
void BallPullLevel(const std::string& level);

}  // namespace trapteamrecomp
