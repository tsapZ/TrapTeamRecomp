// What the levels' scripts turn a little in every frame turns by time (GiantsRecomp #43; Trap Team's scripts do the same).
//
// The level scripts run once per frame. Many of them turn a thing by a fixed amount each time: rotating blades and
// their arms, rolling barrels, spinning blocks and debris, windmills. That is right at 60 FPS, which the scripts are made
// for (the game has a value "Frame Rate Scale" for them, the frame's time times 60, and some scripts use it), and twice as
// fast at 120. Read 2026-12-28 from the scripts of all levels and characters. They do it in two ways:
//
//   - set (relative facing | relative tilt | relative roll) to X. Reading these properties gives 0, and setting one turns the
//     thing by X degrees from where it is (sub_8226B448, sub_8226B540, sub_8226B638).
//   - set (facing | tilt | roll) to itself plus or minus X (setters sub_8226B0E8, sub_8226B228, sub_8226B368).
//
// So this sits in those six setters, the one place all of them come through. X is a step only when
//   - the same turn was set on the same thing in the frame before: a single turn (a clone set down at an angle) stays whole
//   - that angle is still what the last step left. Some scripts attach a thing to another one in every frame (which gives it
//     that one's angles) and then turn it by an offset: that is no step, and the angle has changed in between
//   - X is less than 45 degrees
//     (but see "Turned back" below)
//   - X doesn't have the frame's time in it already ("Which amounts know the time" below)
// A step then counts as the part of a 60th of a second the frame lasts, never as more than one: the rule of
// frame_step_hook.cpp, which has the same switch. With a frame rate limit up to 60 (30, the default, too) nothing is touched.
//
// Dr. Krankcase's goo counts seconds that way too ("False clocks" below).
//
// The frame's time is the game's own (frame_time_hook.cpp), before slow motion: the scripts put that in themselves.

#include "hooks/turn_step_hook.h"

#include <algorithm>
#include <bit>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <memory>
#include <unordered_map>
#include <utility>

#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/memory/utils.h>
#include <rex/ppc/context.h>

#include "script_objects.h"

REXCVAR_DECLARE(int32_t, frame_rate_limit);

REXCVAR_DECLARE(bool, fix_frame_steps);  // frame_step_hook.cpp

// For test runs: how far each thing turned in a second, once a second.
REXCVAR_DEFINE_BOOL(log_turn_steps, false, "Debug", "Log how fast the levels' scripts turn things, once a second");

// The properties' getters: r3 points to the thing's address, and the angle is written over it.
extern "C" void __imp__sub_8226B088(PPCContext& __restrict ctx, uint8_t* base);  // facing
extern "C" void __imp__sub_8226B1C8(PPCContext& __restrict ctx, uint8_t* base);  // tilt
extern "C" void __imp__sub_8226B308(PPCContext& __restrict ctx, uint8_t* base);  // roll
// Their setters, hooked below.
extern "C" void __imp__sub_8226B448(PPCContext& __restrict ctx, uint8_t* base);
extern "C" void __imp__sub_8226B540(PPCContext& __restrict ctx, uint8_t* base);
extern "C" void __imp__sub_8226B638(PPCContext& __restrict ctx, uint8_t* base);
extern "C" void __imp__sub_8226B0E8(PPCContext& __restrict ctx, uint8_t* base);
extern "C" void __imp__sub_8226B228(PPCContext& __restrict ctx, uint8_t* base);
extern "C" void __imp__sub_8226B368(PPCContext& __restrict ctx, uint8_t* base);
extern "C" void __imp__sub_82284A08(PPCContext& __restrict ctx, uint8_t* base);

namespace {

using trapteamrecomp::script::LastItem;
using trapteamrecomp::script::Readable;
using trapteamrecomp::script::ReadU32;
using rex::memory::load_and_swap;
using rex::memory::store_and_swap;
using GuestFunction = void (*)(PPCContext& __restrict, uint8_t*);

constexpr uint32_t kFrameRateScale = 0x82251EF0;  // the getters of the scripts' properties "Frame Rate Scale"
constexpr uint32_t kScriptTimer = 0x82281CF0;     // and "Script Timer", the level's clock in seconds
constexpr uint32_t kGameTimeScale = 0x82281EC0;   // "Game Time Scale"
constexpr uint32_t kRelativeTurn = 0x822D6680;    // and of the three relative turns: always 0
// The game's own properties are objects of these classes (Float-, Int-, PairedFloat-, SpriteValue-, Enum-, Orientation- and
// ScaleMeasurement), a script's variables of others.
constexpr uint32_t kProperties[] = {0x82108480, 0x82108410, 0x821084F0, 0x820F2398, 0x82108560, 0x821087C0, 0x82108828};
constexpr uint32_t kExpression = 0x82107CFC;  // an expression (ValueRHSVariant): left +8, operator +0xC (0 + 1 - 2 * 3 /), right +0x10

// The game's thread only, all of it: scripts run on no other.
double g_seconds = 1.0 / 60.0;
uint32_t g_frame = 1;

// ---- Which amounts know the time ------------------------------------------------------------------------------------------
//
// The scripts have no names to go by: "math scratch" is an amount per frame in one of them and "Frame Rate Scale * 5" in the
// next. So this follows the time through their set-value ops, as a unit of measure. A value has the frame's time in it when
//   - it is "Frame Rate Scale", or a variable named after such a value ("time elapsed", "deltaTime"): some of them come
//     into a macro as its parameter, which is no set-value op
//   - it is the difference to "Script Timer", or of two variables named after a time
//   - it is such a value times or divided by something, or a sum of nothing but such values and constants. (A speed plus an
//     acceleration times the time is a speed, not a way.)
// A variable that gets such a value is remembered until it gets another one; the game's own properties (a place, a speed)
// belong to a thing each and are never remembered. "Game Time Scale" isn't the frame's time: that
// is the slow motion, 100 at any frame rate. But something times it and it by 60 are what frame_step_hook.cpp has given the
// frame's time already.

// What a side of an expression is.
struct Side {
  uint32_t item = 0;     // the variable or property, 0 for a constant
  uint32_t name = 0;     // its name's address, to tell another level's variable at the same place
  bool time = false;     // it is the frame's time itself
  bool timer = false;    // it is "Script Timer"
  bool slow = false;     // it is "Game Time Scale"
  bool moment = false;   // its name has "time" in it
  bool property = false; // it is a property of the game
};

// A set-value op: its target's path is at +0x1C, its expression at +0x20.
struct SetOp {
  uint32_t op = 0, target_path = 0, expression = 0;
  Side target, left, right;
  uint32_t sign = 0;
  bool two = false;    // the expression has a right side
  bool sixty = false;  // which is a constant 60
  float constant = 0;  // the right side, when it is a constant
  bool known = false;  // the expression was understood
  bool own = false;    // it sets something to itself plus or minus a value
  bool adds = false;   // the same, or it does so with what a macro's parameter stands for
};

// Whether the text at `address` has `word` (in small letters) in it.
bool Has(uint8_t* base, uint32_t address, const char* word) {
  uint32_t string = 0;
  if (!ReadU32(base, address, string)) return false;
  string &= ~1u;  // the tag bit
  char text[48] = {};
  const uint8_t* const whole = Readable(base, string, sizeof(text));  // one look at the memory for nearly every name
  for (uint32_t i = 0; i + 1 < sizeof(text); ++i) {
    const uint8_t* p = whole ? whole + i : Readable(base, string + i, 1);
    if (!p || !*p) break;
    text[i] = char(std::tolower(*p));
  }
  return std::strstr(text, word) != nullptr;
}

Side SideOf(uint8_t* base, uint32_t path_field) {
  Side side;
  uint32_t getter = 0, own_name = 0, type = 0;
  side.item = LastItem(base, path_field);
  if (!side.item) return side;
  ReadU32(base, side.item + 0xC, getter);
  if (getter == kRelativeTurn) return {};  // as good as a constant 0
  ReadU32(base, side.item, type);
  side.property = std::find(std::begin(kProperties), std::end(kProperties), type) != std::end(kProperties);
  // A variable's name is at +8, a macro parameter's or a structure's member's at +0x1C.
  ReadU32(base, side.item + 0x1C, side.name);
  ReadU32(base, side.item + 8, own_name);
  side.name ^= own_name;
  side.timer = getter == kScriptTimer;
  side.time = getter == kFrameRateScale;
  side.slow = getter == kGameTimeScale;
  // "Open Rotation" is no time, but its turns have to stay whole just as well: the closet doors the enemies come out of
  // (challenge level 072) open and close in 18 counted frames of 5.5 degrees each.
  for (const char* word : {"elapsed", "deltat", "delta time", "frame rate scale", "open rotation"}) {
    side.time |= Has(base, side.item + 8, word) || Has(base, side.item + 0x1C, word);
  }
  side.moment = Has(base, side.item + 8, "time") || Has(base, side.item + 0x1C, "time");
  return side;
}

// Whether two paths are the same variable or property of the same thing. `more`: `a` goes on for so many items.
bool SamePath(uint8_t* base, uint32_t a, uint32_t b, uint32_t more = 0) {
  uint32_t n = 0, m = 0, as = 0, bs = 0;
  if (!ReadU32(base, a + 8, n) || !ReadU32(base, b + 8, m) || !m || n != m + more || n > 16 || !ReadU32(base, a + 0x14, as) ||
      !ReadU32(base, b + 0x14, bs)) {
    return false;
  }
  for (uint32_t i = 0; i < m; ++i) {
    uint32_t x = 0, y = 0;
    if (!ReadU32(base, as + 4 * i, x) || !ReadU32(base, bs + 4 * i, y) || x != y) return false;
  }
  return true;
}

// The number a side of an expression is, 0 when it is a variable. A constant has no path; its value is at +0x24.
float Constant(uint8_t* base, uint32_t path_field) {
  uint32_t side = 0, value = 0;
  if (LastItem(base, path_field) || !ReadU32(base, path_field, side) || !ReadU32(base, side + 0x24, value)) return 0;
  return value < 0x01000000 ? float(value) : std::bit_cast<float>(value);  // a small whole number or a float
}

SetOp Classify(uint8_t* base, uint32_t op, uint32_t target, uint32_t expression) {
  SetOp out;
  out.op = op;
  out.target_path = target;
  out.expression = expression;
  out.target = SideOf(base, op + 0x1C);
  uint32_t type = 0, left_path = 0, right_path = 0;
  if (!ReadU32(base, expression, type) || type != kExpression) return out;
  if (!ReadU32(base, expression + 8, left_path) || !ReadU32(base, expression + 0xC, out.sign) ||
      !ReadU32(base, expression + 0x10, right_path)) {
    return out;
  }
  out.known = true;
  out.two = right_path != 0;
  out.left = SideOf(base, expression + 8);
  if (out.two) out.right = SideOf(base, expression + 0x10);
  if (out.two) out.constant = Constant(base, expression + 0x10);
  out.sixty = out.constant == 60.0f;
  out.own = out.two && out.sign <= 1 && left_path && SamePath(base, target, left_path);
  // 'Value'/{the variable it stands for} = 'Value' + X, in the macros that bring a value nearer to a target.
  out.adds = out.own || (out.two && out.sign <= 1 && left_path && SamePath(base, target, left_path, 1));
  return out;
}

// Thousands of set-value ops run in a frame, so each is looked at once, with its two pointers to tell another level's op at the
// same address. Four places a row, the newest first: with one, two ops of the same frame would push each other out in every frame.
const SetOp& Look(uint8_t* base, uint32_t op) {
  constexpr uint32_t kSlots = 16384, kWays = 4;  // the index below is the hash's top 14 bits
  static std::unique_ptr<SetOp[]> table(new SetOp[kSlots]());
  const uint32_t target = load_and_swap<uint32_t>(base + op + 0x1C), expression = load_and_swap<uint32_t>(base + op + 0x20);
  SetOp* const row = &table[((op * 2654435761u) >> 18) & ~(kWays - 1)];
  for (uint32_t i = 0; i < kWays; ++i) {
    if (row[i].op == op && row[i].target_path == target && row[i].expression == expression) return row[i];
  }
  for (uint32_t i = kWays - 1; i; --i) row[i] = row[i - 1];
  row[0] = Classify(base, op, target, expression);
  return row[0];
}

// The variables that have the time in them now, by address, with their names. Few do, so a table of bits answers for nearly all.
std::unordered_map<uint32_t, uint32_t> g_timed;
uint8_t g_timed_bits[8192];

uint32_t Bit(uint32_t item) { return (item * 2654435761u) >> 16; }

bool HasTime(const Side& side) {
  if (side.time) return true;
  const uint32_t bit = Bit(side.item);
  if (!side.item || side.property || !(g_timed_bits[bit >> 3] >> (bit & 7) & 1)) return false;
  const auto at = g_timed.find(side.item);
  return at != g_timed.end() && at->second == side.name;
}

bool HasTime(const SetOp& op) {
  if (!op.known) return false;
  const bool left = HasTime(op.left);
  if (!op.two) return left;
  const bool right = HasTime(op.right);
  switch (op.sign) {
    case 0:
    case 1:
      if (op.sign == 1 && (op.left.timer || op.right.timer || (op.left.moment && op.right.moment))) return true;
      return (left || right) && (left || !op.left.item) && (right || !op.right.item);
    case 2:
      return left || right || op.right.slow;
    default:
      return (left && !right) || (op.left.slow && op.sixty);
  }
}

void Remember(const Side& target, bool time) {
  const uint32_t bit = Bit(target.item);
  if (!target.item || target.property || (!time && !(g_timed_bits[bit >> 3] >> (bit & 7) & 1))) return;
  if (!time) {
    g_timed.erase(target.item);
    return;
  }
  if (g_timed.size() > 20000) {  // many levels later
    g_timed.clear();
    std::fill(std::begin(g_timed_bits), std::end(g_timed_bits), uint8_t(0));
  }
  g_timed[target.item] = target.name;
  g_timed_bits[bit >> 3] |= uint8_t(1 << (bit & 7));
}

// The set-value op that runs now. None: a slider sets the value, with no time in it.
struct Running {
  bool timed = false;
  bool own = false;
};
Running g_set;

// ---- False clocks ---------------------------------------------------------------------------------------------------------
//
// Some scripts count seconds without looking at a clock: in every frame they add Game Time Scale / 6000, a 60th of a second.
// Read 2026-12-28 from the scripts of all levels and characters: only Dr. Krankcase's goo does (GooSplat, in his level and for
// him in the trap): when a puddle gives its shock, and how soon the same one can be hurt again. What the boss fights change per
// second goes through frame_step_hook.cpp, which gives "X * Game Time Scale" and "Game Time Scale / 60" the frame's time already,
// so those two aren't followed here.
// Always set-value ops right after one another: V = Game Time Scale / 6000, in one or two steps, then C = C plus or minus V.
//
// The step stays whole, and the op that adds it runs only in as many frames as there are 60ths of a second. In the others it is
// left out, as if V were 0. So C goes through the very values it has at 60 FPS. Smaller steps wouldn't do that.
// Nothing else in these scripts counts on C moving in every frame: they only ask whether it is past a time.

// Whether a new 60th of a second begins in this frame. All these clocks step in the same frames.
double g_sixtieths = 0.0;
bool g_new_sixtieth = true;

// What the set-value op before this one made of Game Time Scale: V, which is it divided by so much (0: nothing).
struct Step {
  uint32_t item = 0, name = 0;
  float by = 0;
};
Step g_step;

// Whether the op adds a 60th of a second to something, in a frame in which none begins.
bool LeaveOut(const SetOp& op) {
  const Step step = std::exchange(g_step, {});
  if (!op.known) return false;
  if (op.left.slow && op.sign == 3 && op.constant > 0 && !op.sixty) {
    g_step = {op.target.item, op.target.name, op.constant};
    return false;
  }
  if (step.by == 0) return false;
  const auto is_step = [&](const Side& side) { return side.item == step.item && side.name == step.name; };
  if (op.adds) {
    return is_step(op.right) && std::abs(step.by - 6000.0f) < 0.5f && !g_new_sixtieth && REXCVAR_GET(fix_frame_steps) &&
           REXCVAR_GET(frame_rate_limit) > 60;
  }
  // V = V / 60, V = V * 0.01
  if ((op.sign == 2 || op.sign == 3) && op.constant > 0 && is_step(op.left) && is_step(op.target)) {
    g_step = {step.item, step.name, op.sign == 3 ? step.by * op.constant : step.by / op.constant};
  }
  return false;
}

// ---- The turns --------------------------------------------------------------------------------------------------------------

struct Angles {
  float at[3] = {};  // facing, tilt, roll
};

// The thing's angles, by the game's own getters. `scratch` is guest stack the hook has set aside.
Angles Read(PPCContext& ctx, uint8_t* base, uint32_t thing, uint32_t scratch) {
  Angles out;
  constexpr GuestFunction kGetters[] = {__imp__sub_8226B088, __imp__sub_8226B1C8, __imp__sub_8226B308};
  for (int i = 0; i < 3; ++i) {
    store_and_swap<uint32_t>(base + scratch, thing);
    ctx.r3.u64 = scratch;
    kGetters[i](ctx, base);
    out.at[i] = load_and_swap<float>(base + scratch);
  }
  return out;
}

// What was turned lately. Kinds 0 to 2 are the relative turns, 3 to 5 the sets of an angle to itself plus something.
struct Thing {
  uint32_t object = 0;
  uint32_t seen = 0;          // the frame of its last turn
  uint32_t turned[6] = {};    // the frame of each kind's last turn
  bool steady[6] = {};        // whether that one was a step
  uint32_t changed[3] = {};   // the frame in which something else was found to have set the angle
  Angles left;                // the angles the last turn left
  double owed[3] = {};        // what a turn left out to stop at 0 degrees, for the next one
  // log_turn_steps
  std::chrono::steady_clock::time_point since{};
  double degrees[6] = {};
  int calls[6] = {};
};

Thing& Find(uint32_t object) {
  constexpr uint32_t kThings = 2048, kWays = 4;
  static std::unique_ptr<Thing[]> things(new Thing[kThings]());
  Thing* row = &things[((object * 2654435761u) >> 21) & ~(kWays - 1)];
  Thing* oldest = row;
  for (uint32_t i = 0; i < kWays; ++i) {
    if (row[i].object == object) return row[i];
    if (row[i].seen < oldest->seen) oldest = &row[i];
  }
  *oldest = Thing{};
  oldest->object = object;
  return *oldest;
}

void Log(Thing& thing, int kind, double degrees, double factor) {
  static constexpr const char* kKinds[] = {"relative facing", "relative tilt", "relative roll", "facing", "tilt", "roll"};
  const auto now = std::chrono::steady_clock::now();
  const double seconds = std::chrono::duration<double>(now - thing.since).count();
  if (seconds > 1.5) {  // it stood still: a new count
    std::fill(std::begin(thing.degrees), std::end(thing.degrees), 0.0);
    std::fill(std::begin(thing.calls), std::end(thing.calls), 0);
    thing.since = now;
  } else if (seconds >= 1.0) {
    for (int k = 0; k < 6; ++k) {
      if (!thing.calls[k]) continue;
      REXLOG_INFO("Turn step {:08X} {}: {:.2f} degrees a second, {} calls in {:.3f} s, factor {:.3f}", thing.object, kKinds[k],
                  thing.degrees[k] / seconds, thing.calls[k], seconds, factor);
      thing.degrees[k] = 0;
      thing.calls[k] = 0;
    }
    thing.since = now;
  }
  thing.degrees[kind] += degrees;
  ++thing.calls[kind];
}

// The part of a step this frame counts for.
double FrameFactor() {
  if (!REXCVAR_GET(fix_frame_steps) || REXCVAR_GET(frame_rate_limit) <= 60) return 1.0;
  const double steps = g_seconds * 60.0;
  // A frame at 60 FPS is a little shorter or longer than a 60th: that is a whole step still. Never nothing.
  return steps >= 0.95 ? 1.0 : std::max(steps, 0.01);
}

// Turned back: some scripts turn a thing by X and right after it the things that hang on it by minus X, so that they stay as they
// are (the wheels with platforms in The Ultimate Weapon, #47). What carries them has changed their angle in between, so they are no
// steps by the rule above. Whole turns against parts of one would tip them over a little more in every frame. They get exactly what
// the thing before them was turned by, the other way round.
struct Carrier {
  uint32_t frame = 0;
  int kind = 0;
  double step = 0, turned = 0;  // what the script asked for, and what it got
};
Carrier g_carrier;

// Whether the scripts have to be watched at all.
bool Watching() { return (REXCVAR_GET(fix_frame_steps) && REXCVAR_GET(frame_rate_limit) > 60) || REXCVAR_GET(log_turn_steps); }

// Instead of a setter: r3 points to the value, r4 to the thing's address (with its lowest bit set: its angles').
void Turn(PPCContext& ctx, uint8_t* base, int axis, bool relative, GuestFunction setter) {
  const double factor = FrameFactor();
  if (!Watching()) return setter(ctx, base);
  if (g_set.timed || (!relative && !g_set.own)) return setter(ctx, base);

  const uint64_t thing_register = ctx.r4.u64, stack = ctx.r1.u64;
  const float value = load_and_swap<float>(base + ctx.r3.u32);
  const uint32_t object = load_and_swap<uint32_t>(base + ctx.r4.u32);
  // Room of our own on the guest's stack: the value may be a script's constant, which has to stay as it is.
  ctx.r1.u64 = stack - 0x90;
  const uint32_t scratch = ctx.r1.u32 + 0x70;

  const Angles before = Read(ctx, base, object, scratch);
  Thing& thing = Find(object);
  if (thing.seen + 1 >= g_frame) {
    for (int i = 0; i < 3; ++i) {
      // Not to the last digit: a body the physics moves gets its angles back from a matrix.
      if (std::abs(std::remainder(before.at[i] - thing.left.at[i], 360.0f)) > 0.01f) thing.changed[i] = g_frame;
    }
  }
  const int kind = axis + (relative ? 0 : 3);
  const double step = relative ? value : double(value) - before.at[axis];
  if (thing.turned[kind] != g_frame) {
    thing.steady[kind] = thing.turned[kind] + 1 == g_frame && thing.changed[axis] != g_frame;
    thing.turned[kind] = g_frame;
  }
  const bool back = !thing.steady[kind] && g_carrier.frame == g_frame && g_carrier.kind == kind && std::abs(step) < 45.0 &&
                    std::abs(step + g_carrier.step) < 0.01;
  const bool scaled = back || (thing.steady[kind] && std::abs(step) < 45.0);
  double turned = back ? -g_carrier.turned : scaled ? step * factor : step;
  if (back) {
    thing.owed[axis] = 0.0;
  } else if (scaled && factor != 1.0) {
    // Whole steps come by 0 degrees exactly when they divide the circle, and a script may wait for that (Trap Team's
    // "Round 2" banner goes away at 0). Parts of a step stop there too; the rest is added to the next one.
    turned += std::exchange(thing.owed[axis], 0.0);
    const double at = before.at[axis], to = at + turned;
    if (at > 0.0 && at < 360.0 && (to > 360.0 || to < 0.0) && std::abs(std::remainder(360.0, step)) < 0.001) {
      const double end = to < 0.0 ? 0.0 : 360.0;
      thing.owed[axis] = to - end;
      turned = end - at;
    }
  } else {
    thing.owed[axis] = 0.0;
  }
  if (!back) g_carrier = {g_frame, kind, step, turned};
  store_and_swap<float>(base + scratch, scaled && factor != 1.0 ? float(relative ? turned : before.at[axis] + turned) : value);

  ctx.r3.u64 = scratch;
  ctx.r4.u64 = thing_register;
  setter(ctx, base);
  const uint64_t result = ctx.r3.u64;
  thing.left = Read(ctx, base, object, scratch);
  thing.seen = g_frame;
  if (REXCVAR_GET(log_turn_steps) && thing.steady[kind]) Log(thing, kind, turned, factor);
  ctx.r1.u64 = stack;
  ctx.r3.u64 = result;
  ctx.r4.u64 = thing_register;
}

}  // namespace

namespace trapteamrecomp {

void TurnStepFrame(double seconds) {
  ++g_frame;
  if (seconds > 0.0) g_seconds = seconds;
  // A frame of a 60th or longer is one step, as in the game. What it has too much counts for the next, but never more than one.
  g_sixtieths = std::min(g_sixtieths + std::max(seconds, 0.0) * 60.0, 2.0);
  g_new_sixtieth = g_sixtieths >= 1.0;
  if (g_new_sixtieth) g_sixtieths -= 1.0;
}

}  // namespace trapteamrecomp

// The set-value op's execute (vtable 0x8210B728, slot 26), r3 = the op: whether its value has the time in it, for the setters it
// calls and for the variable it sets.
REX_HOOK_RAW(sub_82284A08) {
  if (!Watching()) return __imp__sub_82284A08(ctx, base);
  const SetOp& op = Look(base, ctx.r3.u32);
  const Running outer = g_set;
  // Of an angle set to itself plus X, X alone is asked.
  g_set = {op.own ? HasTime(op.right) : HasTime(op), op.own};
  Remember(op.target, HasTime(op));
  if (LeaveOut(op)) {
    // Safe: all the op does is find its target and set it (sub_822877A8). 0 is what it gives back when it finds no target.
    ctx.r3.u64 = 0;
  } else {
    __imp__sub_82284A08(ctx, base);
  }
  g_set = outer;
}

// The six setters, found 2026-12-28 where the game registers these properties by name (sub_8226ADE0).
REX_HOOK_RAW(sub_8226B448) { Turn(ctx, base, 0, true, __imp__sub_8226B448); }   // relative facing
REX_HOOK_RAW(sub_8226B540) { Turn(ctx, base, 1, true, __imp__sub_8226B540); }   // relative tilt
REX_HOOK_RAW(sub_8226B638) { Turn(ctx, base, 2, true, __imp__sub_8226B638); }   // relative roll
REX_HOOK_RAW(sub_8226B0E8) { Turn(ctx, base, 0, false, __imp__sub_8226B0E8); }  // facing
REX_HOOK_RAW(sub_8226B228) { Turn(ctx, base, 1, false, __imp__sub_8226B228); }  // tilt
REX_HOOK_RAW(sub_8226B368) { Turn(ctx, base, 2, false, __imp__sub_8226B368); }  // roll
