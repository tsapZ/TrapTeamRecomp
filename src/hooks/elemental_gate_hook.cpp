// Elemental gates open for everyone (run_gates_open, a rule of a run or a Challenge, off by default).
//
// The gates are one script, Elemental_Gate_Base_2014.ai. Once a second it asks for each player's Skylander:
//
//   use "Minion - Get Properties of All Minions" with only check trappers = 1, return elements
//     check [only check trappers] > 0            then only a Trap Master's elements come into the list
//   for each of return elements:
//     check [current in for each] == [this gate's element]
//       ELEMENTAL RANGE = how far away he is     at 20 or less the gate opens
//   check [ELEMENTAL RANGE] == 1000              nobody: a wrong element, or no Trap Master
//
// Read 2026-12-27 from Level_303's file (kit tt_level_picture.py, tt_actor_scripts.py: ops 55 to 66) and the hub's heap (the
// macro, op B70F9E24). With the rule on the first check comes out false, so everybody's elements are asked, and the second true
// until the third one ends this Skylander's turn. In the level and the hub read, only the gate calls the macro that way. The
// distance, the scene and what the save keeps stay the script's; a gate the game has locked for good (Light and Dark without
// their first use) stays locked. Only the result in r3 is written.
#include "elemental_gate_hook.h"

#include <chrono>
#include <memory>

#include <rex/logging.h>
#include <rex/memory/utils.h>

#include "portal_rex/run_rules.h"
#include "script_objects.h"

namespace trapteamrecomp::elemental_gate {
namespace {

using rex::memory::load_and_swap;
using script::NameIs;

const bool g_offered = (skylanders::run::OfferOpenGates(), true);

constexpr uint32_t kParameter = 0x8210B0E0;  // a macro's parameter, its name at +0x1C
constexpr uint32_t kForEach = 0x82109C98;    // "current in [for each]"
constexpr uint32_t kVariable = 0x821098A0;   // a script's own variable, its name at +0x1C

enum class Kind : uint8_t { kNone, kOnlyTrappers, kEach, kRange };

// The cheap tests come first and read only what the game has just used for the compare; a name asks the memory's page table.
Kind Classify(uint8_t* base, uint32_t op) {
  const uint32_t compare = load_and_swap<uint32_t>(base + op + 0x20);
  if (compare != 1 && compare != 4) return Kind::kNone;  // == and >
  const uint32_t path = load_and_swap<uint32_t>(base + op + 0x1C);
  const uint32_t items = path && load_and_swap<uint32_t>(base + path + 8) == 1 ? load_and_swap<uint32_t>(base + path + 0x14) : 0;
  const uint32_t only = items ? load_and_swap<uint32_t>(base + items) : 0;
  if (!only) return Kind::kNone;
  const uint32_t type = load_and_swap<uint32_t>(base + only);
  if (compare == 4) {
    return type == kParameter && NameIs(base, only + 0x1C, "only check trappers") ? Kind::kOnlyTrappers : Kind::kNone;
  }
  if (type == kForEach) return Kind::kEach;
  return type == kVariable && NameIs(base, only + 0x1C, "ELEMENTAL RANGE") ? Kind::kRange : Kind::kNone;
}

}  // namespace

void Check(uint8_t* base, uint32_t op, PPCRegister& r3) {
  // Each op is looked at once; its sides' pointers tell another level's op at the same address from it.
  struct Seen {
    uint32_t op;
    Kind kind;
    uint64_t sides;
  };
  constexpr uint32_t kSlots = 16384;  // the index below is the hash's top 14 bits
  thread_local std::unique_ptr<Seen[]> table;
  thread_local bool gate_asks = false;  // from the macro's check to the end of this Skylander's turn
  if (!table) table.reset(new Seen[kSlots]());
  const uint64_t sides =
      (uint64_t(load_and_swap<uint32_t>(base + op + 0x1C)) << 32) | load_and_swap<uint32_t>(base + op + 0x24);
  Seen& seen = table[(op * 2654435761u) >> 18];
  if (seen.op != op || seen.sides != sides) seen = {op, Classify(base, op), sides};
  switch (seen.kind) {
    case Kind::kOnlyTrappers:
      if (r3.s32 < 1) return;  // another script that takes everybody
      r3.u64 = 0;
      gate_asks = true;
      return;
    case Kind::kEach: {
      if (!gate_asks || r3.s32 >= 1) return;
      r3.u64 = 1;
      thread_local std::chrono::steady_clock::time_point last{};
      const auto now = std::chrono::steady_clock::now();
      if (now - last > std::chrono::seconds(10)) REXLOG_INFO("Elemental gates: open for a Skylander of another element");
      last = now;
      return;
    }
    case Kind::kRange: gate_asks = false; return;
    case Kind::kNone: return;
  }
}

}  // namespace trapteamrecomp::elemental_gate
