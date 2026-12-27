// Core of Light #230 (a player's report, 2026-12-12, Trap Team 0.10.0-beta.1 at frame_rate_limit 120): in Midnight
// Museum (Level_308_NiteLite) the ball on the middle ramp of the ball puzzle fell back or circled the ramp's top edge,
// so the puzzle couldn't be finished, and the level's balls rolled faster and flew farther. At 60 FPS the same player
// finished it and the balls behaved. The game steps its update and Havok by the measured frame time
// (frame_time_hook.cpp; a kit diag of 2026-12-12 had Havok's time at 1.00-1.02 per real second both at 60 and at
// 240), so it is something the balls get once a frame, not scaled by the frame time, that adds up faster at more
// frames: the pull of the level's holes and magnets, found 2026-12-27 and scaled since then (hooks/ball_pull_hook.cpp).
//
// Until that is measured in the level at 120, it runs at most 60 updates a second: the game's per-frame update
// (sub_821D3110, the where hook) waits before it starts when the last one began less than 1/60 s ago, as the SDK's own
// pacing in VdSwap does for the limit (xboxkrnl_video.cpp ThrottleGuestTickRate: absolute deadlines, a coarse sleep
// and a short spin). The
// frame_rate_limit setting itself is never touched: a value set at run time is one the SDK's "Save to config" writes
// into the settings file (a review of the first try, 2026-12-12), and the F4 menu would show the cap as the player's.
// With a limit of 60 or less (30 is the console's; 0 paces the guest at 30) nothing waits: the SDK's pacing is enough,
// and two pacers at one rate would only add jitter. Above 60 the F4 menu offers 120 to 240: VdSwap's deadline (1/limit,
// 8.3 ms or less) then always lies behind the 1/60 s rhythm set here, so it resyncs and never sleeps unless a frame's
// rendering gets more than 8 ms quicker than the last one's; a hand-set limit between 61 and 119 can now and then add
// a wait of a few ms there (code review 2026-12-12). The kit's `fps` (presented guest frames) shows the rate that
// comes out: route tt_level_cap.

#include "game/level_frame_cap.h"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <thread>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

#include <rex/cvar.h>
#include <rex/logging.h>

// Off for a test: a fix of 2026-12-17 (8e8d597, slow bodies no longer come to rest too early above 30 FPS) may have cured
// the balls as well, but no script gets as far as the puzzle. Read at every level change.
REXCVAR_DEFINE_BOOL(frame_rate_hold, true, "Graphics",
                    "At most 60 FPS in Midnight Museum, whose rolling balls went wrong above it. Off: your own limit there too, from "
                    "the next level on");
REXCVAR_DECLARE(int32_t, frame_rate_limit);

namespace trapteamrecomp {
namespace {

using Clock = std::chrono::steady_clock;

constexpr int kCap = 60;
constexpr std::string_view kCappedLevels[] = {"Level_308_NiteLite"};
const Clock::duration kPeriod = std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(1.0 / kCap));

// The game's thread only (the where hook).
bool g_capped = false;
std::optional<Clock::time_point> g_next;

// Until `deadline`: a coarse sleep to about 1 ms before it (a high-resolution waitable timer on Windows: Sleep() and
// sleep_until overshoot by 1-2.5 ms), then a spin with yields (the SDK's PreciseSleepUntil, not exported).
void SleepUntil(Clock::time_point deadline) {
  const auto coarse = deadline - std::chrono::microseconds(1000);
  if (Clock::now() < coarse) {
#if defined(_WIN32)
    thread_local HANDLE timer =
        CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    LARGE_INTEGER due;
    due.QuadPart = -std::chrono::duration_cast<std::chrono::duration<int64_t, std::ratio<1, 10000000>>>(
                        coarse - Clock::now()).count();
    if (timer && due.QuadPart < 0 && SetWaitableTimerEx(timer, &due, 0, nullptr, nullptr, nullptr, 0)) {
      WaitForSingleObject(timer, INFINITE);
    } else {
      std::this_thread::sleep_until(coarse);
    }
#else
    std::this_thread::sleep_until(coarse);
#endif
  }
  while (Clock::now() < deadline) std::this_thread::yield();
}

}  // namespace

void CapFrameRateForLevel(const std::string& level) {
  const bool capped = REXCVAR_GET(frame_rate_hold) &&
                      std::find(std::begin(kCappedLevels), std::end(kCappedLevels), level) != std::end(kCappedLevels);
  if (capped == g_capped) return;
  g_capped = capped;
  g_next.reset();
  if (capped) {
    REXLOG_INFO("Frame rate: at most {} in {} (its rolling balls need it, Core of Light #230); the setting stays {}",
                kCap, level, REXCVAR_GET(frame_rate_limit));
  } else {
    REXLOG_INFO("Frame rate: the setting's {} again", REXCVAR_GET(frame_rate_limit));
  }
}

void PaceCappedLevel() {
  if (!g_capped) return;
  if (REXCVAR_GET(frame_rate_limit) <= kCap) {
    g_next.reset();
    return;
  }
  const auto now = Clock::now();
  if (!g_next) {
    g_next = now + kPeriod;
  } else if (now < *g_next) {
    SleepUntil(*g_next);
    *g_next += kPeriod;
  } else if (now - *g_next < kPeriod) {
    *g_next += kPeriod;  // a little late: keep the cadence
  } else {
    g_next = now + kPeriod;  // far behind (a load): start anew, no catching up
  }
}

}  // namespace trapteamrecomp
