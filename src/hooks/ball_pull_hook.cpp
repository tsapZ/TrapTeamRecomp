// The pull on Trap Team's rolling balls goes by time, not by frames (Core of Light #230).
//
// Holes, magnets and repellers of the ball puzzles pull or push a ball that comes near. Their scripts do it with a
// displace that adds a fixed amount to the ball's velocity, in every frame:
//   - Midnight Museum: 0.5 feet a second towards the hole of the first two ball rooms, 0.8 and 0.5 towards the three
//     holes of the last one, 0.2 towards its magnet, 0.1 along their own direction for its three repellers
//   - three more levels have the same pulls towards their holes and magnets (kLevels)
// So at 120 FPS a ball was pulled twice as hard as at 60: it rolled faster, flew farther and circled the edge of the ramp
// instead of falling into the hole. At 60 a player finished the puzzle.
//
// 60 is also what the scripts are made for: the game has a value for them called "Frame Rate Scale" (sub_82251EF0), the
// script's frame time times 60. These scripts just don't use it, so the amount gets it here. The displace itself
// (sub_82271B00) and the setter of the velocity know no time. Nothing changes at 60 FPS.
//
// Which displace it is: one that adds to a velocity (told by the property's setter) with exactly an amount of the level's
// list. All 32 story and hub levels were read for others (2026-12-27): what else adds less than 3 feet a second is no
// pull on a ball, so it stays as it is: the player's copter in Level_312 adds 0.25 sideways to a velocity it sets anew,
// a boat and a raft (304, 309) sink with 0.5 while they are destroyed.
//
// The push of a Skylander who walks against a ball depends on the frame rate as well. The physics engine gives one push of
// at most strength x frame time for every piece of the walk's step, and measured in Midnight Museum (2026-12-28, three
// times each) the step falls into two pieces at the console's 30 FPS, but mostly into one at 60 and above. So the most a
// Skylander can push was half of the console's, and up a ramp, where the ball's weight takes most of it, the ball gained
// speed 2.5 to 3 times slower. BallPushHook gives the missing second push back: with it the ball gets 7.2 to 7.8 feet a
// second up the ramp at 30, 60, 120, 165 and 240 FPS, without it mostly 3.2 to 3.9 above 30.

#include "hooks/ball_pull_hook.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <iterator>
#include <string>
#include <string_view>

#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/memory/utils.h>
#include <rex/ppc/context.h>
#include <rex/system/kernel_state.h>

REXCVAR_DEFINE_BOOL(fix_ball_pull, true, "Game",
                    "Pull the balls of the ball puzzles as hard at any frame rate as at 60 FPS (the game adds the pull once per frame)");
REXCVAR_DEFINE_BOOL(fix_ball_push, true, "Game",
                    "Let a Skylander push the balls of the ball puzzles as hard at any frame rate as at the console's 30 FPS");
// For test runs: how much a second each pull adds and how fast its ball is, once a second.
REXCVAR_DEFINE_BOOL(log_ball_pull, false, "Debug", "Log the pull on the ball puzzles' balls once a second");

namespace {

struct Level {
  std::string_view name;
  float amounts[4];  // feet a second per frame; 0 = none
};
constexpr Level kLevels[] = {
    {"Level_308_NiteLite", {0.8f, 0.5f, 0.2f, 0.1f}},
    {"Level_311_Arkeyan_Mechanism", {0.25f, 0.2f}},
    {"Level_313_Tutorial", {0.1f}},
    {"Level_314_Tutorial_2", {0.5f, 0.1f, 0.08f}},
};
const Level* g_level = nullptr;  // the one he is in, if it is in the list; the game's thread only

constexpr uint32_t kVelocitySetter = 0x821E25D0;
constexpr uint32_t kScriptFrameTime = 0x8284E208;  // seconds, of the script that runs now; what "Frame Rate Scale" reads

const uint8_t* Base() { return rex::system::kernel_state()->memory()->virtual_membase(); }
uint32_t U32(const uint8_t* base, uint32_t at) { return rex::memory::load_and_swap<uint32_t>(base + at); }
float Float(const uint8_t* base, uint32_t at) { return rex::memory::load_and_swap<float>(base + at); }

// log_ball_pull: one line per displace and second. `value` is where the op keeps the reference to the velocity: the
// address of three floats in metres a second, with the lowest bit set.
void LogPull(const uint8_t* base, uint32_t op, uint32_t value, double added, double amount, double scale) {
  using Clock = std::chrono::steady_clock;
  struct Pull {
    uint32_t op = 0;
    int calls = 0;
    double added = 0;
    Clock::time_point since;
  };
  static Pull pulls[64];  // the level loaded again has its scripts elsewhere
  const auto now = Clock::now();
  Pull* pull = std::find_if(std::begin(pulls), std::end(pulls), [&](const Pull& p) { return p.op == op || !p.op; });
  if (pull == std::end(pulls)) return;
  const double seconds = std::chrono::duration<double>(now - pull->since).count();
  // A pause (the ball was out of reach) starts a new count.
  if (!pull->op || seconds > 1.5) {
    *pull = {op, 0, 0, now};
  } else if (seconds >= 1.0) {
    const uint32_t speed = U32(base, value) & ~1u;
    double length = 0;
    for (int i = 0; speed && i < 3; ++i) length += double(Float(base, speed + 4 * i)) * Float(base, speed + 4 * i);
    REXLOG_INFO("Ball pull {:08X}: {:.2f} ft/s a call, {} calls in {:.3f} s, {:.2f} ft/s added a second, scale {:.3f}, ball {:.2f} m/s",
                op, amount, pull->calls, seconds, pull->added / seconds, scale, std::sqrt(length));
    *pull = {op, 0, 0, now};
  }
  ++pull->calls;
  pull->added += added;
}

}  // namespace

namespace trapteamrecomp {

void BallPullLevel(const std::string& level) {
  const auto found = std::ranges::find(kLevels, std::string_view(level), &Level::name);
  g_level = found == std::end(kLevels) ? nullptr : found;
}

}  // namespace trapteamrecomp

// In sub_82299F58, where a character's push on a free body gets its limit: f9 the most it may be (strength x frame time),
// f13 the frame time in seconds. The push itself stays what the difference in speed asks for.
void BallPushHook(PPCRegister& f9, PPCRegister& f13) {
  if (!g_level || !REXCVAR_GET(fix_ball_push)) return;
  const double seconds = f13.f64;
  if (!(seconds > 0.0)) return;
  f9.f64 = double(float(f9.f64 * std::clamp(1.0 / (30.0 * seconds), 1.0, 2.0)));
}

// In sub_82271B00, the displace op, before the length is turned into metres: r29 the property it changes, r30 the op,
// r1 its stack (+80 the reference to the value), f13 the length in feet.
void BallPullHook(PPCRegister& r29, PPCRegister& r30, PPCRegister& r1, PPCRegister& f13) {
  // Every displace of every script passes here: the level and the amount rule out nearly all of them.
  if (!g_level) return;
  const float amount = float(f13.f64);
  if (amount <= 0 || std::ranges::find(g_level->amounts, amount) == std::end(g_level->amounts)) return;
  const uint8_t* base = Base();
  constexpr uint32_t kSetFunction = 0x10, kCombineMode = 0x20, kAdd = 0;
  if (U32(base, r29.u32 + kSetFunction) != kVelocitySetter || U32(base, r30.u32 + kCombineMode) != kAdd) return;
  double scale = 1.0;
  if (REXCVAR_GET(fix_ball_pull)) {
    // The game keeps it between a fraction of a 60th and three 60ths of a second; 0 while its time stands still.
    const double seconds = Float(base, kScriptFrameTime);
    if (seconds >= 0.0 && seconds <= 0.1) scale = seconds * 60.0;
  }
  f13.f64 = double(float(double(amount) * scale));
  if (REXCVAR_GET(log_ball_pull)) LogPull(base, r30.u32, r1.u32 + 80, f13.f64, amount, scale);
}
