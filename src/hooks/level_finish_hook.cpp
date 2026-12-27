// A story level finished, for the Soul Gem run (Core of Light #71; skylanders-portal run_rules.h:
// a first finish frees Skylanders the game has no Soul Gem for).
//
// Trap Team says so in a script: at a level's end the global scripts (permanent\global.bld) call the
// macro "System - Achievements - Level Complete" with the parameter "completed adventure" (no level's
// own script names it; found 2026-11-17 in global.bld's level.bld and in a heap snapshot: the macro's
// definition, its INTERFACE with that parameter). A macro parameter is bound in sub_8226CAC8 (the
// counterpart of Giants' sub_821C8930, by its shape), r3 the parameter: its name at +0x1C and its
// macro at +0x38, a macro's name at +8 (script_objects.h; names carry a tag bit). The level is the
// adventure level the player was in last (where_hook.cpp), as the call may come while the Academy
// already loads.
//
// This runs for every parameter of every macro call: the parameter's name is read directly (the game
// has just bound it, the pointer is the parameter's own) and compared from its first byte; only on
// "completed adventure" are the pointers past it checked (system calls) and the macro's name read.
// Reads only.

#include "hooks/gem_mark_hook.h"
#include "hooks/level_finish_hook.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/memory/utils.h>
#include <rex/ppc/context.h>

#include "hooks/script_objects.h"
#include "hooks/where_hook.h"
#include "portal_rex/portal_menu.h"
#include "portal_rex/run_rules.h"

#if defined(SKYLANDERS_DEVKIT)
#include <mutex>
#include <unordered_set>
#endif

namespace {

// The story adventures, as the game lists them (global.bld's Level_AdventureTitles, without the
// expansions 308, 320, 325 and 327), by their level files' names: the prologue and Soda Springs (313,
// 314) and 16 more. The run spreads the locked Skylanders over these.
const std::vector<std::string> kStoryLevels = {
    "Level_313_Tutorial",       "Level_314_Tutorial_2",          "Level_300_BirdCage",
    "Level_301_The_Machine",    "Level_302_Chompywurm",          "Level_303_DOTA",
    "Level_304_Water_Wave",     "Level_305_WilikinFactory",      "Level_306_Copter",
    "Level_307_clockworks",     "Level_309_Sewers",              "Level_310_DreamLand",
    "Level_311_Arkeyan_Mechanism", "Level_312_Starlands",        "Level_316_PirateFortress",
    "Level_318_DOTAFortress",   "Level_319_Pyramid",             "Level_326_SciFi",
};
// The final battle is a level file of its own but not an adventure (the last chapter's end), and Midnight Museum (308) is an
// adventure pack: they count when the call comes there, and aren't in the list above, which everybody must be able to finish.
const std::vector<std::string> kAlsoLevels = {"Level_317_FinalBattle", "Level_308_NiteLite"};

constexpr char kParameter[] = "completed adventure";
constexpr char kMacro[] = "System - Achievements - Level Complete";

void LevelComplete() {
  const std::string level = trapteamrecomp::LastAdventureLevel();
  const bool story = std::find(kStoryLevels.begin(), kStoryLevels.end(), level) != kStoryLevels.end() ||
                     std::find(kAlsoLevels.begin(), kAlsoLevels.end(), level) != kAlsoLevels.end();
  // The parameter may be bound more than once for one call: one line a level for a while.
  static std::string last;
  static std::chrono::steady_clock::time_point last_at;
  const auto now = std::chrono::steady_clock::now();
  if (level == last && now - last_at < std::chrono::seconds(30)) return;
  last = level;
  last_at = now;
  REXLOG_INFO("Level finished (script): {}{}", level.empty() ? "unknown level" : level,
              story ? "" : " (not a story level)");
  if (story) skylanders::LevelFinished(level);
}

#if defined(SKYLANDERS_DEVKIT)
// The developer kit logs each macro the first time one of its parameters is bound (to see the hook
// work in any level).
void LogMacro(uint8_t* base, uint32_t param) {
  static std::mutex mutex;
  static std::unordered_set<uint32_t> seen;
  // The parameter's own field, read directly; only a macro not seen yet gets the checked reads.
  const uint32_t macro = rex::memory::load_and_swap<uint32_t>(base + param + 0x38);
  uint32_t name = 0;
  {
    std::lock_guard lock(mutex);
    if (seen.size() > 2000 || !seen.insert(macro).second) return;
  }
  if (!trapteamrecomp::script::ReadU32(base, macro + 8, name)) return;
  const uint8_t* text = trapteamrecomp::script::Readable(base, name & ~1u, 1);
  if (!text) return;
  const auto* s = reinterpret_cast<const char*>(text);
  REXLOG_INFO("Kit: macro used: {}", std::string(s, strnlen(s, 96)));
}
#endif

// The message of a Soul Gem is still up: its macro binds its parameters again and again (gem_mark_hook.cpp). Only asked while one
// stands. The binding is running, so the macro and its name are live: read directly, up to the first difference.
void GemMessageBound(uint8_t* base, uint32_t param) {
  static constexpr char kUpdate[] = "UI - Theatrical Report - Soul Gem - Update";
  const uint32_t macro = rex::memory::load_and_swap<uint32_t>(base + param + 0x38);
  if (macro < 0x40000000u || macro > 0xBFFFFF00u) return;
  const uint32_t name = rex::memory::load_and_swap<uint32_t>(base + macro + 8) & ~1u;
  if (name < 0x40000000u || name > 0xBFFFFF00u) return;
  for (size_t i = 0; i < sizeof(kUpdate); ++i) {
    if (base[name + i] != uint8_t(kUpdate[i])) return;
  }
  trapteamrecomp::GemMessage(base, false);
}

void ParameterBound(uint8_t* base, uint32_t param) {
  if (trapteamrecomp::GemMessageStands()) GemMessageBound(base, param);
#if defined(SKYLANDERS_DEVKIT)
  LogMacro(base, param);
#endif
  const uint32_t name = rex::memory::load_and_swap<uint32_t>(base + param + 0x1C) & ~1u;
  if (name < 0x10000 || base[name] != kParameter[0] ||
      std::strncmp(reinterpret_cast<const char*>(base + name), kParameter, sizeof(kParameter)) != 0) {
    return;
  }
  uint32_t macro = 0;
  if (!trapteamrecomp::script::ReadU32(base, param + 0x38, macro) ||
      !trapteamrecomp::script::NameIs(base, macro + 8, kMacro)) {
    return;
  }
  LevelComplete();
}

}  // namespace

namespace trapteamrecomp {

void InstallLevelFinish() { skylanders::run::SetStoryLevels(kStoryLevels); }

}  // namespace trapteamrecomp

extern "C" void __imp__sub_8226CAC8(PPCContext& __restrict ctx, uint8_t* base);

REX_HOOK_RAW(sub_8226CAC8) {
  ParameterBound(base, ctx.r3.u32);
  __imp__sub_8226CAC8(ctx, base);
}
