// Slowly turning and moving things at any frame rate.
//
// Havok, the physics library in the game, puts a body to rest that hardly moves any more: it remembers where the body
// was, and after every 4th and every 16th physics step looks how far it got since then. Less than 2 cm and about 4.6
// degrees (the squares 0.0004 and 0.0016 of the solver info), and the check counts as "at rest"; a few of those in a
// row, and the body's speeds are set to 0 until something wakes it. The counts are steps, not time, and the game does
// one step per frame (measured 2026-12-17: 0.0167 s long at 60 FPS, 0.033 s at 30): at 60 FPS a body gets half as far
// between two checks as at the console's 30. Found in Swap Force, where a slow wheel of Motleyville stood still at 60
// FPS (Core of Light #256, its src/hooks/physics_rest_hook.cpp); this game has the same library and the same limits.
//
// Here the checks run 30 times a second, as on the console: a step takes part only when a beat of 1/30 s falls into it.
// Every body in a step gets the same answer (the step's own times decide), so it doesn't matter on which thread it is
// integrated. At 30 FPS and below nothing changes.

#include <atomic>
#include <cmath>
#include <cstdint>

#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/memory/utils.h>
#include <rex/ppc/context.h>
#include <rex/system/kernel_state.h>

REXCVAR_DEFINE_BOOL(fix_physics_rest, true, "Game",
                    "Above 30 FPS, keep the physics from stopping things that turn or move slowly (it counts frames "
                    "until something is at rest, tuned for 30 FPS)");

namespace {

// True when the step's count and check are skipped; `step` is the physics step's info: its start, its end and its
// length in seconds.
bool SkipRestCheck(const uint8_t* base, uint32_t step) {
  if (!REXCVAR_GET(fix_physics_rest)) return false;
  const double start = rex::memory::load_and_swap<float>(base + step);
  const double end = rex::memory::load_and_swap<float>(base + step + 4);
  const double length = rex::memory::load_and_swap<float>(base + step + 8);
  constexpr double kRate = 30.0;
  // Nearly the console's step or a longer one: every step, as the game does it. Nonsense isn't ours to correct.
  if (!(length > 0.0) || length * kRate > 0.95 || !(end > start)) return false;
  if (std::floor(start * kRate) != std::floor(end * kRate)) return false;
  static std::atomic<bool> logged{false};
  if (!logged.load(std::memory_order_relaxed) && !logged.exchange(true)) {
    REXLOG_INFO("Physics: at rest is checked 30 times a second (a step is {:.1f} ms long)", length * 1000.0);
  }
  return true;
}

const uint8_t* Base() { return rex::system::kernel_state()->memory()->virtual_membase(); }

}  // namespace

// Where a body's step counter is about to go up, the step's info in a register.
bool PhysicsRestHook(PPCRegister& step) { return SkipRestCheck(Base(), step.u32); }

// The same in the function that keeps the step's info on its stack (r1 + 604).
bool PhysicsRestStackHook(PPCRegister& sp) {
  const uint8_t* base = Base();
  return SkipRestCheck(base, rex::memory::load_and_swap<uint32_t>(base + sp.u32 + 604));
}
