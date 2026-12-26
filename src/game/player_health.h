#pragma once

// The players' Skylanders as the game's script keeps them: health, and the list of those that are falling.
//
// The script structure "portal player interface" has two sets (script_vars.h) that matter here. "players" holds the two
// players, always both, each a structure with
//   "player"             0 or 1
//   "minion data"        -> the Skylander on the field: "cur hp" -> its health, "creature info" -> "character parameters" ->
//                        "hp max"; nothing while the player has none
//   "portal object def"  -> "tag" -> "toy id", the toy's number (467 Enigma)
// "players dying" is empty in play. The macro "Combat - Kill Minion" puts an item into it, with the player's structure in
// "player data", when a player's Skylander is out of health, and the script takes it out about 2 s later when it has
// removed the Skylander ("Finalize Minion Kill"), before the rest screen. So the list says who fell, better than a health
// of zero does: a deadly hazard leaves some. Two that fall at once are both in it. A trapped villain never is: its
// fall is another macro ("Kill Ally"), which sends it back into its trap.
//
// Found 2026-12-26 in the script's macros and in memory pictures of levels (health 379 of 379 for the one with 379 in
// the picture; the health chain also held with two players in the runs of 2026-12-24). The structures lie in the
// script's own data and stay; both sets are looked for by class and name and checked on every poll. Only reads.

#include <chrono>
#include <cstdint>
#include <functional>
#include <optional>
#include <utility>
#include <vector>

#include <rex/system/xmemory.h>

namespace trapteamrecomp {

struct PlayerHealth {
  uint32_t player = 0;       // the game's: 0 or 1
  uint32_t toy = 0;          // the toy's number, 0 if not known
  int32_t health = -1;       // -1: not known
  int32_t most = -1;
  uint32_t health_at = 0;    // the script number that holds the health
};

// Tells of every Skylander of a player that falls. One thread.
class FallWatch {
 public:
  // `fell` hears each one once.
  void Poll(rex::memory::Memory* memory, const std::function<void(const PlayerHealth&)>& fell);

 private:
  uint32_t set_ = 0;
  std::optional<std::chrono::steady_clock::time_point> scanned_;
  std::vector<uint32_t> falling_;  // the list's items that were told
  std::vector<std::pair<uint32_t, uint32_t>> readings_;  // new ones at the last poll: item, player
};

}  // namespace trapteamrecomp
