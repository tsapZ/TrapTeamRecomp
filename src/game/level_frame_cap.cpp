// Core of Light #230 (a player's report, 2026-12-12, Trap Team 0.10.0-beta.1 at frame_rate_limit 120): in Midnight
// Museum (Level_308_NiteLite) the ball on the middle ramp of the ball puzzle fell back or circled the ramp's top edge,
// so the puzzle couldn't be finished, and the level's balls rolled faster and flew farther. At 60 FPS the same player
// finished it and the balls behaved. The game steps its update and Havok by the measured frame time
// (frame_time_hook.cpp; a kit diag of 2026-12-12 had Havok's time at 1.00-1.02 per real second both at 60 and at
// 240), so it is something the balls get once a frame, not scaled by the frame time, that adds up faster at more
// frames; not found yet.
//
// Until it is, such a level runs at most 60: on entering it a limit above 60 is set to 60 for this run of the game
// only (rex::cvar::SetFlagByName; the F4 menu writes only the settings the player changes, so the settings file keeps
// the player's value), and the player's is put back on leaving unless they picked another one meanwhile. The SDK reads
// the limit every round (graphics_system.cpp's vblank, xboxkrnl_video.cpp's pacing) and so does frame_time_hook.cpp,
// so it takes hold at once. A limit of 60 or less (30, the console's) is left alone.

#include "game/level_frame_cap.h"

#include <algorithm>
#include <charconv>
#include <iterator>
#include <string>
#include <string_view>

#include <rex/cvar.h>
#include <rex/logging.h>

namespace trapteamrecomp {
namespace {

constexpr int kCap = 60;
constexpr std::string_view kCappedLevels[] = {"Level_308_NiteLite"};

int g_player_limit = 0;  // the player's limit while a capped level runs, else 0 (the game's thread only)

int Limit() {
  const std::string value = rex::cvar::GetFlagByName("frame_rate_limit");
  int limit = 0;
  std::from_chars(value.data(), value.data() + value.size(), limit);
  return limit;
}

}  // namespace

void CapFrameRateForLevel(const std::string& level) {
  const bool capped = std::find(std::begin(kCappedLevels), std::end(kCappedLevels), level) != std::end(kCappedLevels);
  if (capped && !g_player_limit) {
    const int limit = Limit();
    if (limit <= kCap || !rex::cvar::SetFlagByName("frame_rate_limit", std::to_string(kCap))) return;
    g_player_limit = limit;
    REXLOG_INFO("Frame rate: at most {} in {} (its rolling balls need it, Core of Light #230); {} again after it", kCap,
                level, limit);
  } else if (!capped && g_player_limit) {
    if (Limit() == kCap) {
      rex::cvar::SetFlagByName("frame_rate_limit", std::to_string(g_player_limit));
      REXLOG_INFO("Frame rate: {} again", g_player_limit);
    }
    g_player_limit = 0;
  }
}

}  // namespace trapteamrecomp
