// The fight on the train's roof at the end of Nightmare Express goes on when its trolls are beaten early (TrapTeamRecomp #46).
//
// The level's script (Setup_Train_Controller) sends helicopters one after the other. Eight seconds after the fifth one is called two
// trolls jump out of it, nine seconds after the sixth one the last troll with a stun gun. If a player beats the trolls that sit in the
// helicopter before that, it has nobody left and flies away at once, and the script skips the jump: the trolls that should have jumped
// stay switched off. They still count as alive, so the next helicopter is never called, or the fight never ends, and nobody is left to
// beat. Seen in a run on 2026-12-31 that hit every troll while it was still in the air; with the two trolls and then the last one
// switched on by hand the same fight went on and ended.
//
// So once such a helicopter has been gone for a moment and its trolls were never switched on, they are switched on here, with the same
// two numbers the script gives them (activation range 300, deactivation buffer 25). They land on the roof as always. Safe: nothing is
// touched unless the helicopter is gone, the troll never came and the fight is still going on; in a fight that goes the script's way the
// trolls are there before the helicopter leaves.
//
// The objects are the level's tfbActorInfo (vtable 820F0430), found by name once after the level is loaded: +84 the state (1 there, 2 not
// switched on yet, 3 gone), +208 the activation range, +212 the deactivation buffer.

#include "hooks/train_fight_hook.h"

#include <chrono>
#include <cstdint>
#include <string>

#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/memory/utils.h>

#include "hooks/script_objects.h"

REXCVAR_DEFINE_BOOL(fix_train_fight, true, "Game",
                    "Let the fight on the train's roof in Nightmare Express go on when its trolls are beaten before they jump");

namespace trapteamrecomp {
namespace {

using Clock = std::chrono::steady_clock;

constexpr uint32_t kActorInfo = 0x820F0430;
constexpr uint32_t kState = 84, kRange = 208, kBuffer = 212;
constexpr uint32_t kThere = 1, kNotYet = 2, kGone = 3;

enum { kFight, kFifth, kSixth, kJumperA, kJumperB, kStunGun };
script::Named g_actors[] = {
    {kActorInfo, "Setup_Train_Controller"},       {kActorInfo, "GroupTransport_Helecopter(5)"},
    {kActorInfo, "GroupTransport_Helecopter(6)"}, {kActorInfo, "Enemy_S4_TrollNearWelder_(18)"},
    {kActorInfo, "Enemy_S4_TrollNearWelder_(19)"}, {kActorInfo, "Enemy_S4_StunGun_(8)"},
};
struct Jump {
  int helicopter, troll;
  Clock::time_point since{};  // when the helicopter was first seen gone without the troll
};
Jump g_jumps[] = {{kFifth, kJumperA}, {kFifth, kJumperB}, {kSixth, kStunGun}};

bool g_here = false, g_found = false;
int g_looks = 0;
Clock::time_point g_next;

uint32_t State(uint8_t* base, int actor) {
  return rex::memory::load_and_swap<uint32_t>(base + g_actors[actor].at + kState);
}

}  // namespace

void TrainFightLevel(const std::string& level) {
  g_here = level == "Level_325_FlynnXP";
  g_found = false;
  g_looks = 0;
  g_next = Clock::now() + std::chrono::seconds(3);
  for (script::Named& actor : g_actors) actor.at = 0;
  for (Jump& jump : g_jumps) jump.since = {};
}

void TrainFightFrame(uint8_t* base, bool idle) {
  if (!g_here || !idle || !REXCVAR_GET(fix_train_fight)) return;
  const auto now = Clock::now();
  if (now < g_next) return;
  g_next = now + std::chrono::milliseconds(250);
  if (!g_found) {
    if (g_looks >= 5) return;
    ++g_looks;
    g_found = script::FindNamed(base, g_actors);
    if (g_found) {
      REXLOG_INFO("Train fight: found its helicopters and trolls");
    } else {
      g_next = now + std::chrono::seconds(5);
      if (g_looks == 5) REXLOG_WARN("Train fight: its helicopters and trolls were not found");
    }
    return;
  }
  for (const script::Named& actor : g_actors) {
    if (actor.Valid(base) && script::Readable(base, actor.at, kBuffer + 4)) continue;
    g_found = false;  // the level's objects were loaded anew
    g_looks = 0;
    return;
  }
  if (State(base, kFight) != kThere) return;
  for (Jump& jump : g_jumps) {
    if (State(base, jump.helicopter) != kGone || State(base, jump.troll) != kNotYet) {
      jump.since = {};
      continue;
    }
    if (jump.since == Clock::time_point{}) jump.since = now;
    if (now - jump.since < std::chrono::milliseconds(1500)) continue;
    uint8_t* troll = base + g_actors[jump.troll].at;
    if (rex::memory::load_and_swap<float>(troll + kRange) != 0.0f) continue;  // switched on, it comes in a moment
    rex::memory::store_and_swap<float>(troll + kRange, 300.0f);
    rex::memory::store_and_swap<float>(troll + kBuffer, 25.0f);
    REXLOG_INFO("Train fight: {} never jumped, its helicopter is gone; it comes now", g_actors[jump.troll].name);
  }
}

}  // namespace trapteamrecomp
