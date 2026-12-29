// The rings on the water at the right speed at any frame rate (TrapTeamRecomp #43).
//
// The game keeps the waves around the players in one small texture (CWaterSimulation, 256 x 256, 8 bits per channel) and
// moves them on in four little render passes, once per picture: the step itself, the new rings, a blur, and the normals the
// water is drawn with. Every step counts the same 0.03 s (0x820EB504), right for the console's 30 FPS: at 60 FPS the rings
// spread twice as fast and are gone in half the time, at 120 four times.
//
// A shorter step per picture is no way out: 8 bits would round it away, and the blur would still wipe the rings out as often
// as there are pictures. So the waves move on 30 times a second. In the pictures between, the update's step and the first
// three passes are left out, and the texture stays as it is; the normals are made again from it. New rings are collected in
// every picture (a foot reports one only every so often, in a single picture) and wait in the game's own list until the next
// step. At 30 FPS and below nothing changes.

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstring>

#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/memory/utils.h>
#include <rex/ppc/context.h>
#include <rex/system/kernel_state.h>

REXCVAR_DEFINE_BOOL(fix_water_ripples, true, "Game",
                    "Above 30 FPS, keep the rings on the water at their speed (the game moves them on once per picture, "
                    "tuned for 30 FPS)");

namespace {

using rex::memory::load_and_swap;

// Whether this picture leaves the waves alone: set by the update, read by the passes later in the same picture.
std::atomic<bool> g_between{false};

// Whether the waves move on in this picture. Only the game's thread asks, once per picture.
bool StepNow() {
  using Clock = std::chrono::steady_clock;
  constexpr double kStep = 1.0 / 30.0;
  static Clock::time_point last{};
  static double waiting = 0.0;
  const auto now = Clock::now();
  const double passed = last == Clock::time_point{} ? kStep : std::chrono::duration<double>(now - last).count();
  last = now;
  waiting = std::min(waiting + passed, 2.0 * kStep);
  // A tenth of tolerance: at 30 FPS a picture that comes a little early still gets its step.
  if (waiting < 0.9 * kStep) return false;
  waiting -= kStep;
  return true;
}

// The passes that move the waves on. The names come from the game's own renderer file; the fourth pass,
// waterSimulationGenerateNormals, still runs.
bool MovesTheWaves(const char* name) {
  return !std::strcmp(name, "waterSimulation") || !std::strcmp(name, "newWaterRipples") ||
         !std::strcmp(name, "blurWaterSimulation");
}

}  // namespace

// Inside CWaterSimulation's update, behind the collecting of the new rings: true leaves the step out.
bool WaterRippleHook() {
  const bool between = REXCVAR_GET(fix_water_ripples) && !StepNow();
  g_between.store(between, std::memory_order_relaxed);
  return between;
}

// The start of the call that draws one render pass, `pass` the igRenderPass (its name at +8): true leaves the pass out.
bool WaterPassHook(PPCRegister& pass) {
  if (!g_between.load(std::memory_order_relaxed) || !pass.u32) return false;
  const uint8_t* base = rex::system::kernel_state()->memory()->virtual_membase();
  const uint32_t name = load_and_swap<uint32_t>(base + pass.u32 + 8) & ~1u;  // the lowest bit is a mark
  if (!name || !MovesTheWaves(reinterpret_cast<const char*>(base + name))) return false;
  static std::atomic<bool> logged{false};
  if (!logged.exchange(true)) REXLOG_INFO("Water: the rings move on 30 times a second");
  return true;
}
