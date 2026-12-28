// The free camera's place in this game (skylanders-portal portal_rex/free_camera.h; Core of Light #328).
//
// The camera: sub_8230F3D8, the tfbScriptDrivenCamera's update, once a frame (r3 the camera): the view at +0x70, the
// projection at +0xB0, the same two for the sky at +0x100 and +0x140, the angle across at +0x30 in degrees. All four are
// replaced right after it, so the level's culling follows too.
//
// The player: the Skylander on the field is the tfbActorInfo player_place_hook.cpp finds by its figure's name, its place
// (+0x3C) at its feet. Its name says whether it is the figure's player 1 has on: the
// characters in the game's scenes are such objects too.
//
// Talks and cutscenes: the scripts' "Cutscene State"; the game's camera stays while it is set.
//
// The ray: sub_8229F350(from, to, normal, 0, 0, 0), the distance in f1.
//
// The pad: sub_82591450 is XInputGetState (r3 the player, r4 the X_INPUT_STATE).

#include "hooks/free_camera_hook.h"

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <string_view>

#include <rex/hook.h>
#include <rex/logging.h>

#include "hooks/script_objects.h"
#include "portal_rex/free_camera.h"
#include "portal_rex/free_camera_guest.h"
#include "portal_rex/player_places.h"

namespace camera = skylanders::free_camera;

extern "C" void __imp__sub_8229F350(PPCContext& __restrict ctx, uint8_t* base);
extern "C" void __imp__sub_82591450(PPCContext& __restrict ctx, uint8_t* base);

namespace {

constexpr camera::Space kSpace{true, true, 1.0f};
constexpr uint32_t kAngle = 0x30, kView = 0x70, kProjection = 0xB0, kSkyView = 0x100, kSkyProjection = 0x140;

using Clock = std::chrono::steady_clock;

// Player 1's: the one whose name is the figure's on the portal, of two the nearer to where it was last.
struct Skylander {
  bool seen = false;
  camera::Vec3 place;
  float distance = 0;
  bool sure = false;  // by its name
};
Skylander g_now, g_last;  // the game's thread only
Clock::time_point g_seen_at;

// "Cutscene State", the scripts' own value: not 0 in a cutscene and in a talk with its box (photo_mode_hook.cpp). Looking for it
// takes some tens of milliseconds, so only once in a while until it is there.
bool SceneRuns(uint8_t* base) {
  static trapteamrecomp::script::Named state[] = {{0x82109360, "Cutscene State"}};
  static int frames_to_look = 0;
  constexpr uint32_t kNumber = 0x20;
  if (!state[0].Valid(base)) {
    if (frames_to_look > 0) {
      --frames_to_look;
      return false;
    }
    frames_to_look = 600;
    if (!trapteamrecomp::script::FindNamed(base, state)) return false;
  }
  return camera::Load32(base, state[0].at + kNumber) != 0;
}

}  // namespace

namespace trapteamrecomp {

void NoteSkylander(std::string_view name, float x, float y, float z) {
  const auto match = skylanders::MatchFigure(name, 0);
  if (match == skylanders::FigureMatch::kNo) return;
  const bool sure = match == skylanders::FigureMatch::kYes;
  const camera::Vec3 place = kSpace.ToWorld({x, y, z}), last = g_last.place;
  const float distance = std::hypot(place.x - last.x, place.y - last.y, place.z - last.z);
  if (!g_now.seen || (sure && !g_now.sure) || (sure == g_now.sure && distance < g_now.distance)) {
    g_now = {true, place, distance, sure};
  }
}

void TurnFreeCamera(PPCContext& ctx, uint8_t* base, uint32_t place) {
  if (!camera::HeapPointer(place) || !camera::Wanted()) return;
  const auto now = Clock::now();
  if (g_now.seen) g_last = g_now, g_seen_at = now;
  g_now = {};
  camera::Frame frame;
  const camera::Matrix view = camera::LoadMatrix(base, place + kView);
  frame.game = camera::CameraOf(view, kSpace);
  frame.game.across = camera::LoadFloat(base, place + kAngle);
  // The Skylander isn't updated in every drawn frame (the game runs at 30): the last place counts a moment.
  frame.have_player = g_last.seen && now - g_seen_at < std::chrono::milliseconds(300);
  frame.player = g_last.place;
  frame.held = SceneRuns(base);
  frame.ray = [&](const camera::Vec3& from, const camera::Vec3& to) {
    return camera::CastTfbRay(ctx, base, kSpace, from, to, &__imp__sub_8229F350);
  };
  camera::View mine;
  if (!camera::Update(frame, mine)) return;
  const float zoom = camera::ZoomBetween(frame.game.across, mine.across);
  const camera::Matrix turned = camera::ViewOf(mine, kSpace);
  // The sky's view may stand at its own place (a sky drawn around the camera): only its turn then.
  camera::Matrix sky = camera::LoadMatrix(base, place + kSkyView);
  const bool same = std::fabs(sky.m[12] - view.m[12]) + std::fabs(sky.m[13] - view.m[13]) + std::fabs(sky.m[14] - view.m[14]) < 0.01f;
  for (int i = 0; i < 12; ++i) sky.m[i] = turned.m[i];
  if (same) sky = turned;
  camera::StoreMatrix(base, place + kView, turned);
  camera::StoreMatrix(base, place + kSkyView, sky);
  for (const uint32_t at : {kProjection, kSkyProjection}) {
    camera::StoreMatrix(base, place + at, camera::Widened(camera::LoadMatrix(base, place + at), zoom));
  }
  camera::StoreFloat(base, place + kAngle, mine.across);
}

}  // namespace trapteamrecomp

REX_HOOK_RAW(sub_82591450) {
  const uint32_t player = ctx.r3.u32, state = ctx.r4.u32;
  __imp__sub_82591450(ctx, base);
  if (ctx.r3.u32 == 0 && player == 0 && state) camera::FilterPad(base + state + 4);
}
