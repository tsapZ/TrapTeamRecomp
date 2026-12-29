// A thing that slides back and forth keeps doing so at every frame rate (Core of Light #367).
//
// The levels' scripts slide a value to a target over some seconds (the op "slide value", with an ease at both ends), wait until
// the value is there, and start the next slide back: the blocks in the wall of Drill-X's Big Rig. The wait takes a value
// 0.0001 from the target for the target itself, so the next slide can begin while the last one still has a frame to go. Two
// slides of one value then run, the newer one first in every frame (sub_821E9788). The older one is meant to see that somebody
// else moved the value and to end, but it only sees a change of more than 0.0001 as well. A slide begins slowly: 20 units in
// 5 s, a quarter of it easing, are 0.0006 in the first frame at 60 FPS and 0.0001 at 146, 2 units in the same time are 0.0001 at 46.
// Above that the older slide goes on, sets the target once more and is done; the newer one sees that change, ends, and the script waits for ever.
//
// Found 2026-12-29: at 140 FPS on the owner's PC one block stood still from its first way back on, another one after two
// minutes, both waiting for a slide that was gone. At 60 to 98 FPS all went on.
//
// So a slide whose value now is exactly what a newer slide of the same value has just written ends, however small the change
// was, as it does on the console. The hook sits at that comparison (0x8228511C, config/default.toml); it is only reached with a
// value that isn't the slide's own any more. With a limit up to 30, the console's, nothing changes.

#include <cstdint>

#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/memory/utils.h>
#include <rex/ppc/context.h>
#include <rex/system/kernel_state.h>

#include "script_objects.h"

REXCVAR_DECLARE(int32_t, frame_rate_limit);

REXCVAR_DEFINE_BOOL(fix_slides, true, "Game",
                    "Platforms and other things the levels slide back and forth keep moving at every frame rate");

namespace {

using trapteamrecomp::script::LastItem;
using trapteamrecomp::script::Readable;
using trapteamrecomp::script::ReadU32;
using rex::memory::load_and_swap;

constexpr uint32_t kSliders = 0x8288CAA8;  // Slider's _sliderList: how many at +0, the array at +8, the newest last
// A Slider: the path to its value, the object the path begins at, what it wrote last.
constexpr uint32_t kPath = 0x28, kOwner = 0x2C, kLast = 0x48;

}  // namespace

// r31 = the slide, f13 = its value now, which isn't what it wrote last. True ends it.
bool SlideHandoverHook(PPCRegister& r31, PPCRegister& f13) {
  if (REXCVAR_GET(frame_rate_limit) <= 30 || !REXCVAR_GET(fix_slides)) return false;
  uint8_t* const base = rex::system::kernel_state()->memory()->virtual_membase();
  uint32_t count = 0, slides = 0, owner = 0;
  const uint32_t value = LastItem(base, r31.u32 + kPath);
  if (!value || !ReadU32(base, r31.u32 + kOwner, owner) || !ReadU32(base, kSliders, count) || !ReadU32(base, kSliders + 8, slides) ||
      !count || count > 4096 || !Readable(base, slides, 4 * count)) {
    return false;
  }
  for (uint32_t i = count; i-- > 0;) {
    const uint32_t slide = load_and_swap<uint32_t>(base + slides + 4 * i);
    if (slide == r31.u32) return false;  // only older ones are left
    uint32_t its_owner = 0;
    if (!Readable(base, slide, kLast + 4) || !ReadU32(base, slide + kOwner, its_owner) || its_owner != owner ||
        double(load_and_swap<float>(base + slide + kLast)) != f13.f64 || LastItem(base, slide + kPath) != value) {
      continue;
    }
    static uint32_t ended = 0;  // the game's thread only
    if (++ended <= 3) REXLOG_INFO("Slide: a newer one has the value at {:08X} now, the older one ends ({})", value, ended);
    return true;
  }
  return false;
}
