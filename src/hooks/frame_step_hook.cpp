// The last boss's attacks go by time, not by frames (Core of Light #335).
//
// The level scripts run once per frame, and the boss fights' scripts move three things by a fixed step each time (read
// 2026-12-27 from the scripts of the last fight):
//
//   - the columns that glide away from his wing cuts (the Chef's fire waves, used again):
//       distance delta = -35 / 60, then in every frame: distance = distance + distance delta * speed multiplier
//     35 feet a second at 60 FPS, 70 at 120.
//   - the rings that spread from his energy column (Level_316 has them too):
//       scale delta per frame = radius / 30 / expand time * 100, then in every frame: scale = scale + scale delta per
//       frame * my time scale / 100
//     They grow to their full size in 4 seconds at 30 FPS, 2 at 60, 1 at 120.
//   - what the fights turn, speed up, raise or count down by an amount per second:
//       delta per frame = delta per second * Game Time Scale / 6000, or Game Time Scale / 60 seconds
//     (Game Time Scale is 100, less in slow motion, and knows no frame rate): right at 60 FPS, twice as fast at 120.
//
// The scripts' multiplication (sub_822883B0) and their division by a constant (sub_822888C8) meet these expressions, told
// by their variables' names or by the property's getter. One rule for all: a step
// is a 60th of a second, the frame time the game itself is built for (sub_82291130). Up to 60 FPS each frame stays a whole
// step, as the game has it. Above, a frame counts as the part of a 60th it lasts, so everything is as fast as at 60.
//
// The frame's time is the game's own (sub_82291130), before slow motion: the scripts put that in themselves.

#include "hooks/frame_step_hook.h"

#include <algorithm>
#include <chrono>
#include <iterator>
#include <memory>

#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/memory/utils.h>
#include <rex/ppc/context.h>
#include <rex/system/kernel_state.h>

#include "script_objects.h"

REXCVAR_DEFINE_BOOL(fix_frame_steps, true, "Game",
                    "Blades, gears and other things the levels turn or move a little in every frame are as fast at any frame rate as at 60 FPS");
// For test runs: how far a column and a ring get in a second, twice a second.
REXCVAR_DEFINE_BOOL(log_frame_steps, false, "Debug", "Log how fast the boss fights' columns, rings and turns are, twice a second");

namespace {

using rex::memory::load_and_swap;
using trapteamrecomp::script::LastItem;
using trapteamrecomp::script::NameIs;
using trapteamrecomp::script::ReadU32;

enum class Kind : uint8_t { kNone, kColumn, kRing, kPerSecond };
constexpr const char* kNames[] = {"", "column", "ring", "per second"};

constexpr uint32_t kTimeScaleGetter = 0x82281EC0;  // the property "Game Time Scale": [0x82826248] * 100
constexpr uint32_t kSixty = 0x42700000;            // 60.0f

// The frame's time, on the game's thread only. A 60th until the first frame is counted.
double g_seconds = 1.0 / 60.0;

// Whether the script object is the property "Game Time Scale" (its getter is at +0xC).
bool IsTimeScale(uint8_t* base, uint32_t item) {
  uint32_t getter = 0;
  return ReadU32(base, item + 0xC, getter) && getter == kTimeScaleGetter;
}

// Whether a script's variable has the name: a structure's member has it at +0x1C, a number of its own (ValueInfo) at +8.
bool IsNamed(uint8_t* base, uint32_t item, const char* name) { return NameIs(base, item + 0x1C, name) || NameIs(base, item + 8, name); }

Kind Classify(uint8_t* base, uint32_t expression, bool divide) {
  const uint32_t left = LastItem(base, expression + 8);
  if (!left) return Kind::kNone;
  if (divide) {
    // Game Time Scale / 60: a constant has no path, its value is at +0x24.
    uint32_t constant = 0, value = 0;
    return ReadU32(base, expression + 0x10, constant) && ReadU32(base, constant + 0x24, value) && value == kSixty &&
                   IsTimeScale(base, left)
               ? Kind::kPerSecond
               : Kind::kNone;
  }
  const uint32_t right = LastItem(base, expression + 0x10);
  if (!right) return Kind::kNone;
  if (IsTimeScale(base, right)) return Kind::kPerSecond;
  if (IsNamed(base, right, "Firewave Speed Multiplier") && IsNamed(base, left, "Destination distance delta")) {
    return Kind::kColumn;
  }
  if (IsNamed(base, right, "my time scale") && IsNamed(base, left, "scale delta per frame")) return Kind::kRing;
  return Kind::kNone;
}

// Every product of every script passes here, so an expression is looked at once: its answer is kept in a direct-mapped
// table, with both sides' pointers to tell another level's expression at the same address (as multiplier_cheats_hook.cpp).
Kind KindOf(uint8_t* base, uint32_t expression, bool divide) {
  struct Slot {
    uint32_t expression;
    Kind kind;
    uint64_t sides;
  };
  constexpr uint32_t kSlots = 8192;  // the index below is the hash's top 13 bits
  thread_local std::unique_ptr<Slot[]> table;
  if (!table) table.reset(new Slot[kSlots]());
  const uint64_t sides = (uint64_t(load_and_swap<uint32_t>(base + expression + 8)) << 32) |
                         load_and_swap<uint32_t>(base + expression + 0x10);
  Slot& slot = table[(expression * 2654435761u) >> 19];
  if (slot.expression != expression || slot.sides != sides) slot = {expression, Classify(base, expression, divide), sides};
  return slot.kind;
}

// log_frame_steps: one line per expression and half second (a ring is over in one at 120 FPS without the fix). Two columns
// pass the same expression twice a frame, so the way per second is the mean step times the frames, not the sum.
void LogStep(uint32_t expression, Kind kind, double step, double factor) {
  using Clock = std::chrono::steady_clock;
  struct Row {
    uint32_t expression = 0;
    int calls = 0;
    double sum = 0;
    Clock::time_point since;
  };
  static Row rows[64];  // the fight loaded again has its scripts elsewhere; the game's thread only
  const auto now = Clock::now();
  Row* row = std::find_if(std::begin(rows), std::end(rows), [&](const Row& r) { return r.expression == expression || !r.expression; });
  if (row == std::end(rows)) return;
  const double seconds = std::chrono::duration<double>(now - row->since).count();
  // A pause (no column there) starts a new count.
  if (!row->expression || seconds > 0.8) {
    *row = {expression, 0, 0, now};
  } else if (seconds >= 0.5) {
    const double rate = 1.0 / std::max(g_seconds, 1e-4);
    REXLOG_INFO("Frame step {} {:08X}: {:.3f} a second, {:.4f} a call, {} calls, {:.1f} frames a second, factor {:.3f}",
                kNames[int(kind)], expression, row->sum / row->calls * rate, row->sum / row->calls, row->calls, rate, factor);
    *row = {expression, 0, 0, now};
  }
  ++row->calls;
  row->sum += step;
}

}  // namespace

namespace trapteamrecomp {

void FrameStepSeconds(double seconds) { g_seconds = seconds; }

double FrameStepFactor(uint32_t expression, bool divide, double left, double right) {
  const bool fix = REXCVAR_GET(fix_frame_steps), log = REXCVAR_GET(log_frame_steps);
  if (!fix && !log) return 1.0;
  const Kind kind = KindOf(rex::system::kernel_state()->memory()->virtual_membase(), expression, divide);
  if (kind == Kind::kNone) return 1.0;
  double factor = 1.0;
  if (fix) {
    // A frame at 60 FPS is a little shorter or longer than a 60th: that is a whole step still.
    const double steps = g_seconds * 60.0;
    if (steps < 0.95) factor = steps;
  }
  if (log) {
    // The ring's scale is 100 a foot and its product 100 times the scale's step: here in feet.
    const double step = (divide ? left / right : left * right) * factor;
    LogStep(expression, kind, kind == Kind::kRing ? step / 10000.0 : step, factor);
  }
  return factor;
}

}  // namespace trapteamrecomp

// '/' by a constant (sub_822888C8): fdivs f12,f0,f13, f0 the left value, f13 the constant.
void ScriptDivideFloatHook(PPCRegister& r30, PPCRegister& f0, PPCRegister& f13) {
  const double factor = trapteamrecomp::FrameStepFactor(r30.u32, true, f0.f64, f13.f64);
  if (factor != 1.0) f0.f64 = double(float(f0.f64 * factor));
}
