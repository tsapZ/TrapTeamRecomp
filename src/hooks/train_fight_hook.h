// The fight on the train's roof in Nightmare Express (train_fight_hook.cpp).

#pragma once

#include <cstdint>
#include <string>

namespace trapteamrecomp {

// The level the player is in now (where_hook.cpp, on a change).
void TrainFightLevel(const std::string& level);

// Once a frame, on the game's thread; `idle` while no level loads.
void TrainFightFrame(uint8_t* base, bool idle);

}  // namespace trapteamrecomp
