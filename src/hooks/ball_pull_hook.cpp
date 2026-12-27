// The pull on Midnight Museum's rolling balls goes by time, not by frames (Core of Light #230).
//
// Holes, magnets and repellers in Level_308_NiteLite pull or push a ball that comes near. Their scripts do it in the part
// that runs in every frame, with a displace that adds a fixed amount to the ball's velocity:
//   - 0.5 feet a second towards the hole, 10 to 30 feet away (the door sensors of the first two ball rooms)
//   - 0.8 and 0.5 towards the three holes of the last room, 0.2 towards its magnet
//   - 0.1 along their own direction for its three repellers
// So at 120 FPS a ball was pulled twice as hard as at 60: it rolled faster, flew farther and circled the edge of the ramp
// instead of falling into the hole. At 60 a player finished the puzzle.
//
// 60 is also what the scripts are made for: the game has a value for them called "Frame Rate Scale" (sub_82251EF0), the
// script's frame time times 60. These scripts just don't use it, so the amount gets it here. The displace itself
// (sub_82271B00) and the setter of the velocity know no time. Nothing changes at 60 FPS.
//
// Which displace it is: one that adds to a velocity (told by the property's setter) with exactly one of these four
// amounts. Everything else in the game that adds to a velocity is a single kick or a thrown thing of many feet a second.

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <iterator>

#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/memory/utils.h>
#include <rex/ppc/context.h>
#include <rex/system/kernel_state.h>

REXCVAR_DEFINE_BOOL(fix_ball_pull, true, "Game",
                    "Pull Midnight Museum's rolling balls as hard at any frame rate as at 60 FPS (the game adds the pull once per frame)");
// For test runs: how much a second each pull adds and how fast its ball is, once a second.
REXCVAR_DEFINE_BOOL(log_ball_pull, false, "Debug", "Log the pull on Midnight Museum's rolling balls once a second");

namespace {

constexpr float kAmounts[] = {0.8f, 0.5f, 0.2f, 0.1f};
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

// In sub_82271B00, the displace op, before the length is turned into metres: r29 the property it changes, r30 the op,
// r1 its stack (+80 the reference to the value), f13 the length in feet.
void BallPullHook(PPCRegister& r29, PPCRegister& r30, PPCRegister& r1, PPCRegister& f13) {
  // Every displace of every script passes here: the amount alone rules out nearly all of them.
  const float amount = float(f13.f64);
  if (std::find(std::begin(kAmounts), std::end(kAmounts), amount) == std::end(kAmounts)) return;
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
