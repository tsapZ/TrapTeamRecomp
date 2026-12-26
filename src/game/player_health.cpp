// The players' Skylanders as the game's script keeps them (player_health.h).

#include "player_health.h"
#include "script_vars.h"

#include <algorithm>
#include <cstdlib>
#include <string>
#include <string_view>

#include <rex/logging.h>

#if defined(SKYLANDERS_DEVKIT)
#include <rex/system/kernel_state.h>

#include "dev/input_script.h"
#endif

namespace trapteamrecomp {
namespace {

constexpr std::string_view kDying = "players dying";
constexpr uint32_t kStructureVtable = 0x8210B5F0;  // a script structure: +18 its fields, a list
constexpr uint32_t kNumberVtable = 0x82109360;     // a script number: +20 the value
constexpr uint32_t kFieldsOffset = 0x18;           // also a set's items
constexpr uint32_t kNumberValue = 0x20;
constexpr uint32_t kListCount = 0x08;
constexpr uint32_t kListItems = 0x14;
constexpr uint32_t kMostItems = 256;  // the largest structure on the way has 60 fields
constexpr auto kRescan = std::chrono::seconds(2);

using Memory = rex::memory::Memory;

bool Is(Memory* memory, uint32_t object, uint32_t vtable, uint32_t size) {
  return object && !(object & 3) && script::ReadableBytes(memory, object) >= size &&
         script::ReadU32(memory, object) == vtable;
}

// The items of the list a structure or a set points to at +18.
std::vector<uint32_t> Items(Memory* memory, uint32_t holder) {
  const uint32_t list = script::ReadU32(memory, holder + kFieldsOffset);
  if (!list || (list & 3) || script::ReadableBytes(memory, list) < kListItems + 4) return {};
  const uint32_t count = script::ReadU32(memory, list + kListCount);
  const uint32_t items = script::ReadU32(memory, list + kListItems);
  if (!count || count > kMostItems || (items & 3) || script::ReadableBytes(memory, items) < 4 * count) return {};
  std::vector<uint32_t> out;
  for (uint32_t i = 0; i < count; ++i) out.push_back(script::ReadU32(memory, items + 4 * i));
  return out;
}

// What a script reference leads to; anything else itself.
uint32_t Follow(Memory* memory, uint32_t object) {
  for (int i = 0; i < 4 && Is(memory, object, script::kScriptReferenceVtable, script::kVariableSize); ++i) {
    object = script::Value(memory, object);
  }
  return object;
}

// What a structure's field holds, 0 if there is no such field or nothing in it.
uint32_t Field(Memory* memory, uint32_t structure, std::string_view name) {
  if (!Is(memory, structure, kStructureVtable, kFieldsOffset + 4)) return 0;
  for (const uint32_t field : Items(memory, structure)) {
    if (script::ObjectName(memory, field) == name) return Follow(memory, field);
  }
  return 0;
}

std::optional<int32_t> Number(Memory* memory, uint32_t number) {
  if (!Is(memory, number, kNumberVtable, kNumberValue + 4)) return std::nullopt;
  return int32_t(script::ReadU32(memory, number + kNumberValue));
}

std::optional<PlayerHealth> ReadPlayer(Memory* memory, uint32_t structure) {
  const auto player = Number(memory, Field(memory, structure, "player"));
  if (!player || *player < 0 || *player > 3) return std::nullopt;
  PlayerHealth out;
  out.player = uint32_t(*player);
  const uint32_t tag = Field(memory, Field(memory, structure, "portal object def"), "tag");
  out.toy = uint32_t(Number(memory, Field(memory, tag, "toy id")).value_or(0));
  const uint32_t skylander = Field(memory, structure, "minion data");
  const uint32_t health = Field(memory, skylander, "cur hp");
  if (const auto points = Number(memory, health)) {
    out.health = *points;
    out.health_at = health;
  }
  const uint32_t parameters = Field(memory, Field(memory, skylander, "creature info"), "character parameters");
  out.most = Number(memory, Field(memory, parameters, "hp max")).value_or(-1);
  return out;
}

uint32_t FindSet(Memory* memory, std::string_view name) {
  return script::FindVariables(memory, {name}, script::kScriptSetVtable).front();
}

#if defined(SKYLANDERS_DEVKIT)
// Two input script commands for tests, only in a build with the developer kit.
constexpr std::string_view kPlayers = "players";

// The script's structure of player 1 or 2, 0 without a Skylander on the field.
uint32_t PlayerStructure(Memory* memory, long player) {
  if (const uint32_t players = FindSet(memory, kPlayers)) {
    for (const uint32_t item : Items(memory, players)) {
      const uint32_t structure = Follow(memory, item);
      const auto found = ReadPlayer(memory, structure);
      if (found && found->health_at && long(found->player) + 1 == player) return structure;
    }
  }
  REXLOG_WARN("Player health: player {} has no Skylander on the field", player);
  return 0;
}

// sethealth <player> <points>: one enemy hit then brings a Skylander down, or none does. The script itself notices
// nothing until the next hit.
void SetHealth(const std::string& args) {
  char* rest = nullptr;
  const long player = std::strtol(args.c_str(), &rest, 10);
  const long points = std::strtol(rest, nullptr, 10);
  rex::system::KernelState* kernel = rex::system::kernel_state();
  if (!kernel || player < 1 || points < 1) {
    REXLOG_WARN("Player health: sethealth <player> <points>");
    return;
  }
  Memory* memory = kernel->memory();
  const uint32_t structure = PlayerStructure(memory, player);
  const auto found = structure ? ReadPlayer(memory, structure) : std::nullopt;
  if (!found || !found->health_at) return;
  rex::memory::store_and_swap<uint32_t>(memory->TranslateVirtual<uint8_t*>(found->health_at + kNumberValue),
                                        uint32_t(points));
  REXLOG_INFO("Player health: player {} (toy {}) set from {} to {} of {}", player, found->toy, found->health, points,
              found->most);
}

// putplayer <player> <x> <y> <z>: that player's Skylander there, z the height; it drops to the ground from there. The
// kit's goto moves only one of the two.
void PutPlayer(const std::string& args) {
  char* end = nullptr;
  const long player = std::strtol(args.c_str(), &end, 10);
  float to[3] = {};
  for (float& value : to) {
    const char* from = end;
    value = std::strtof(from, &end);
    if (end == from) {
      REXLOG_WARN("Player health: putplayer <player> <x> <y> <z>");
      return;
    }
  }
  rex::system::KernelState* kernel = rex::system::kernel_state();
  if (!kernel) return;
  Memory* memory = kernel->memory();
  const uint32_t structure = PlayerStructure(memory, player);
  if (!structure) return;
  // "minion" refers to somebody in the level (class 0x82109610): +1C the actor (0x820F0430), its place at +3C as y,
  // height, x (the kit's goto writes the same three).
  const uint32_t minion = Field(memory, Field(memory, structure, "minion data"), "minion");
  const uint32_t actor = Is(memory, minion, 0x82109610, 0x20) ? script::ReadU32(memory, minion + 0x1C) : 0;
  if (!Is(memory, actor, 0x820F0430, 0x50)) {
    REXLOG_WARN("Player health: player {}'s Skylander isn't in the level", player);
    return;
  }
  uint8_t* place = memory->TranslateVirtual<uint8_t*>(actor + 0x3C);
  REXLOG_INFO("Player health: player {} put at {:.1f} {:.1f} {:.1f}, was at {:.1f} {:.1f} {:.1f}", player, to[0], to[1],
              to[2], rex::memory::load_and_swap<float>(place + 8), rex::memory::load_and_swap<float>(place),
              rex::memory::load_and_swap<float>(place + 4));
  rex::memory::store_and_swap<float>(place, to[1]);
  rex::memory::store_and_swap<float>(place + 4, to[2]);
  rex::memory::store_and_swap<float>(place + 8, to[0]);
}

struct TestCommands {
  TestCommands() {
    skylanders::dev::RegisterScriptCommand("sethealth", SetHealth);
    skylanders::dev::RegisterScriptCommand("putplayer", PutPlayer);
  }
} g_test_commands;
#endif

}  // namespace

void FallWatch::Poll(Memory* memory, const std::function<void(const PlayerHealth&)>& fell) {
  if (!script::IsVariable(memory, set_, kDying, script::kScriptSetVtable)) {
    set_ = 0;
    falling_.clear();
    readings_.clear();
    const auto now = std::chrono::steady_clock::now();
    if (scanned_ && now - *scanned_ < kRescan) return;
    set_ = FindSet(memory, kDying);
    scanned_ = std::chrono::steady_clock::now();
    if (!set_) return;
    REXLOG_INFO("Player health: the list of the falling is at {:08X}", set_);
  }
  const std::vector<uint32_t> items = Items(memory, set_);
  std::vector<uint32_t> known;
  std::vector<std::pair<uint32_t, uint32_t>> readings;
  for (const uint32_t item : items) {
    if (std::find(falling_.begin(), falling_.end(), item) == falling_.end()) {
      // The script makes the item first and then writes the player into it, and the item may be one used before: only
      // what two polls in a row say counts.
      const auto player = ReadPlayer(memory, Field(memory, Follow(memory, item), "player data"));
      if (!player) continue;
      const std::pair<uint32_t, uint32_t> reading{item, player->player};
      readings.push_back(reading);
      if (std::find(readings_.begin(), readings_.end(), reading) == readings_.end()) continue;
      REXLOG_INFO("Player health: player {}'s Skylander (toy {}) fell, health {} of {}", player->player + 1, player->toy,
                  player->health, player->most);
      fell(*player);
    }
    known.push_back(item);
  }
  falling_ = std::move(known);
  readings_ = std::move(readings);
}

}  // namespace trapteamrecomp
