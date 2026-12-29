// The rings on the water at the right speed at any frame rate (TrapTeamRecomp #43).
//
// The game keeps the waves around the players in one small texture (CWaterSimulation, 256 x 256, 8 bits per channel) and
// moves them on in four little render passes, once per picture. Every time by the same 0.03 s (0x820EB504), right for the
// console's 30 FPS: at 60 FPS the rings spread twice as fast and are gone in half the time, at 120 four times.
//
// A shorter step per picture is no way out, 8 bits would round it away. So the waves move on 30 times a second, and for the
// pictures in between the update is left out: the passes still run, with a step of no time, no new rings and no shift of the
// texture. New rings wait in the game's own list until the next step. At 30 FPS and below nothing changes.

#include <algorithm>
#include <chrono>
#include <cstdint>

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
using rex::memory::store_and_swap;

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

}  // namespace

// The start of CWaterSimulation's update, `simulation` the object: true leaves the update out.
bool WaterRippleHook(PPCRegister& simulation) {
  if (!REXCVAR_GET(fix_water_ripples) || StepNow()) return false;
  uint8_t* base = rex::system::kernel_state()->memory()->virtual_membase();
  const uint32_t object = simulation.u32;
  const uint32_t values = load_and_swap<uint32_t>(base + object + 8);
  const uint32_t pool = load_and_swap<uint32_t>(base + object + 48);
  if (!values || !pool) return false;

  // The shader's numbers: acceleration, velocity and damping of a step that takes no time, and no shift of the texture.
  store_and_swap<float>(base + values + 0x30, 0.0f);
  store_and_swap<float>(base + values + 0x34, 0.0f);
  store_and_swap<float>(base + values + 0x38, 1.0f);
  store_and_swap<float>(base + values + 0x40, 0.0f);
  store_and_swap<float>(base + values + 0x44, 0.0f);

  // The last step's new rings are in the texture already: hide them, as the update does with the ones it no longer needs.
  const int32_t shown = std::clamp(load_and_swap<int32_t>(base + object + 40), 0, 100);
  if (shown > 0) {
    const uint32_t sprites = load_and_swap<uint32_t>(base + pool + 20);
    for (int32_t i = 0; sprites && i < shown; ++i) {
      const uint32_t sprite = load_and_swap<uint32_t>(base + sprites + 4 * i);
      if (!sprite) continue;
      base[sprite + 149] = 1;
      base[sprite + 169] = 1;
    }
    store_and_swap<int32_t>(base + object + 40, 0);
  }

  static bool logged = false;
  if (!logged) {
    logged = true;
    REXLOG_INFO("Water: the rings move on 30 times a second");
  }
  return true;
}
