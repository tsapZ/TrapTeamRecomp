// The photo mode: the game stands still without its display, and the camera flies (skylanders-portal portal_rex/photo_mode.h
// has the menu, the controls and the pictures).
//
// All of it is the game's own, found in the recompiled code and its class lists (2026-12-24/25), and the same as in Giants, the
// older brother:
//   - Its time: seven systems (the scripts, the bodies, the sprites, the camera ...) ask sub_82291130 once a frame for the frame's
//     time (r3 = where to), the game's speed (r4 = where to) and whether its logic runs (the answer). The pause menu makes it
//     answer 0, "stopped". While the mode is open all seven get 0, 0 and "stopped".
//   - Its camera, the tfbScriptDrivenCamera, is brought up to date once a frame by sub_8230F3D8, which makes from the scripts'
//     camera the view matrix (_viewMatrix +0x70, for the sky without its place at +0x100), the picture's angle (_fov +0x30, in degrees) and with the
//     game's sub_823B1AF0 the projection (_projectionMatrix +0xB0, for the sky at +0x140 with the far plane a million away).
//     While the mode is open all of these are the photo camera's right after it. The engine's second axis is up; the
//     game's scripts, the levels' places and the photo camera count that one last (x y z = the engine's third, first, second).
//   - Its display, all sprites (health, coins, prompts, names, fades): the list at +60 of [0x8284E968], drawn every frame by
//     sub_822E9C88 with one call of sub_822E9110 for each. While the mode is open none is drawn.

#include "hooks/free_camera_hook.h"
#include "hooks/photo_marks_hook.h"
#include "hooks/photo_mode_hook.h"
#include "hooks/photo_walls_hook.h"

#include <atomic>
#include <cstdint>

#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/memory/utils.h>
#include <rex/ppc/context.h>

#include "dev/where.h"
#include "hooks/script_objects.h"
#include "portal/photo_view.h"
#include "portal_rex/photo_mode.h"

extern "C" void __imp__sub_82291130(PPCContext& __restrict ctx, uint8_t* base);
extern "C" void __imp__sub_8230F3D8(PPCContext& __restrict ctx, uint8_t* base);
extern "C" void __imp__sub_822E9110(PPCContext& __restrict ctx, uint8_t* base);
extern "C" void __imp__sub_823B1AF0(PPCContext& __restrict ctx, uint8_t* base);

namespace {

constexpr uint32_t kPlace = 0x24, kAngle = 0x30, kShape = 0x34, kNear = 0x58, kFar = 0x5C;
constexpr uint32_t kView = 0x70, kProjection = 0xB0, kFarView = 0x100, kFarProjection = 0x140;
constexpr float kFarAway = 1000000;  // as sub_8230F3D8 has it
constexpr float kUnits = 1;          // as large as in Spyro's Adventure
constexpr float kDegrees = 57.2957795f;

float LoadFloat(uint8_t* base, uint32_t address) { return rex::memory::load_and_swap<float>(base + address); }
void StoreFloat(uint8_t* base, uint32_t address, float v) { rex::memory::store_and_swap<float>(base + address, v); }

// The logic ran at the last question: no pause menu, no load.
std::atomic<bool> g_runs{false};
// "Cutscene State", a value of the scripts that are loaded once at the start: 1 in a cutscene and in a talk with its box, 0 in play
// (four heap snapshots of 2026-12-16: 1 with a cutscene running and at a question, 0 twice without; seller_hook.cpp asks it too).
// Asked once after the mode has opened, on the game's thread; the first time it has to be looked for, which takes some tens of
// milliseconds.
enum class Scene { kNotAsked, kNone, kRuns };
std::atomic<Scene> g_scene{Scene::kNotAsked};
trapteamrecomp::script::Named g_scene_state[] = {{0x82109360, "Cutscene State"}};
constexpr uint32_t kNumber = 0x20;  // of a script's value
// The mode is on: time stopped, display away, the camera ours.
std::atomic<bool> g_active{false};
std::atomic<bool> g_left_out{false};  // logged once

// The camera's thread only.
uint32_t g_camera = 0;
skylanders::portal::PhotoPose g_first;

// The engine's axes to the photo camera's (x y z = third, first, second) and back: a matrix' first three rows change places,
// which keeps it a turn.
void ToPhoto(const float in[16], float out[16]) {
  constexpr int kFrom[4] = {2, 0, 1, 3};
  for (int row = 0; row < 4; ++row)
    for (int i = 0; i < 4; ++i) out[4 * row + i] = in[4 * kFrom[row] + i];
}
void FromPhoto(const float in[16], float out[16]) {
  constexpr int kFrom[4] = {1, 2, 0, 3};
  for (int row = 0; row < 4; ++row)
    for (int i = 0; i < 4; ++i) out[4 * row + i] = in[4 * kFrom[row] + i];
}

// A talk or a cutscene runs. The game's thread.
bool SceneRuns(uint8_t* base) {
  if (!trapteamrecomp::script::FindNamed(base, g_scene_state)) {
    REXLOG_WARN("Photo mode: the scripts' scene state isn't there");
    return false;
  }
  return rex::memory::load_and_swap<uint32_t>(base + g_scene_state[0].at + kNumber) != 0;
}

// Starts from the camera the game has just made. False if it can't be read.
bool Begin(uint8_t* base, uint32_t camera) {
  using namespace skylanders::portal;
  float game[16], view[16];
  for (uint32_t i = 0; i < 16; ++i) game[i] = LoadFloat(base, camera + kView + 4 * i);
  ToPhoto(game, view);
  const float angle = LoadFloat(base, camera + kAngle), shape = LoadFloat(base, camera + kShape);
  if (!PoseOfView(view, kUnits, g_first) || !(angle > 1 && angle < 175) || !(shape > 0.2f && shape < 10)) {
    skylanders::EndPhotoMode("the camera can't be read");
    return false;
  }
  g_first.fov = VerticalFov(angle / kDegrees, shape);
  g_camera = camera;
  g_active = true;
  REXLOG_INFO("Photo mode: the game's time stands still, camera {:08X} at {} {} {}, {} degrees", camera, g_first.eye.x,
              g_first.eye.y, g_first.eye.z, g_first.fov);
  trapteamrecomp::BeginPhotoWalls(g_first);
  trapteamrecomp::BeginPhotoMarks();
  return true;
}

// The projection as sub_8230F3D8 makes it; the registers are back afterwards.
void Projection(PPCContext& ctx, uint8_t* base, uint32_t out, float angle, float shape, float near_plane, float far_plane) {
  const PPCContext saved = ctx;
  const uint32_t sp = (saved.r1.u32 - 0x100) & ~0xFu;
  rex::memory::store_and_swap<uint32_t>(base + sp, saved.r1.u32);  // the back chain, as stwu leaves it
  ctx.r1.u64 = sp;
  ctx.r3.u64 = out;
  ctx.f1.f64 = angle, ctx.f2.f64 = -1.0 / 57.29577951308232, ctx.f3.f64 = shape;
  ctx.f4.f64 = near_plane, ctx.f5.f64 = far_plane;
  __imp__sub_823B1AF0(ctx, base);
  ctx = saved;
  ctx.fpscr.restoreGuestBits(saved.fpscr.csr);
}

void Frame(PPCContext& ctx, uint8_t* base) {
  using namespace skylanders::portal;
  const auto around = trapteamrecomp::PhotoWallsNow(ctx, base, LoadFloat(base, g_camera + kNear));
  const PhotoPose pose = skylanders::PhotoCameraFrame(g_first, around.middle, around.walls);
  float view[16], ours[16];
  ViewOfPose(pose, kUnits, view);
  FromPhoto(view, ours);
  for (uint32_t i = 0; i < 16; ++i) {
    StoreFloat(base, g_camera + kView + 4 * i, ours[i]);
    if (i < 12) StoreFloat(base, g_camera + kFarView + 4 * i, ours[i]);
  }
  StoreFloat(base, g_camera + kPlace, pose.eye.y);
  StoreFloat(base, g_camera + kPlace + 4, pose.eye.z);
  StoreFloat(base, g_camera + kPlace + 8, pose.eye.x);
  const float shape = LoadFloat(base, g_camera + kShape), angle = HorizontalFov(pose.fov, shape);
  const float near_plane = LoadFloat(base, g_camera + kNear);
  StoreFloat(base, g_camera + kAngle, angle * kDegrees);
  Projection(ctx, base, g_camera + kProjection, angle, shape, near_plane, LoadFloat(base, g_camera + kFar));
  Projection(ctx, base, g_camera + kFarProjection, angle, shape, near_plane, kFarAway);
}

}  // namespace

namespace trapteamrecomp {

bool PhotoModeCanOpen() { return g_runs && skylanders::dev::HasPlayer(); }

}  // namespace trapteamrecomp

// The frame's time, the game's speed, and whether its logic runs.
REX_HOOK_RAW(sub_82291130) {
  const uint32_t step = ctx.r3.u32, speed = ctx.r4.u32;
  // The first to see that the mode has closed: the camera's hook below may not come any more (a load began).
  if (g_active && !skylanders::PhotoModeOpen()) {
    g_active = false;
    REXLOG_INFO("Photo mode: the game's time goes on");
  }
  __imp__sub_82291130(ctx, base);
  if (!g_active) {
    g_runs = (ctx.r3.u32 & 0xFF) != 0;
    if (!skylanders::PhotoModeOpen()) {
      g_scene = Scene::kNotAsked;
    } else if (g_scene == Scene::kNotAsked) {
      g_scene = SceneRuns(base) ? Scene::kRuns : Scene::kNone;
      if (g_scene == Scene::kRuns) skylanders::EndPhotoMode("a talk or a cutscene runs", true);
    }
    return;
  }
  StoreFloat(base, step, 0);
  StoreFloat(base, speed, 0);
  ctx.r3.u64 = 0;
}

void NoteSceneCamera(uint8_t* base, uint32_t camera);  // player_place_hook.cpp

// The camera's frame: r3 = the tfbScriptDrivenCamera.
REX_HOOK_RAW(sub_8230F3D8) {
  const uint32_t camera = ctx.r3.u32;
  __imp__sub_8230F3D8(ctx, base);  // from the scripts' camera every time: nothing of ours stays in it
  // The free camera, also in the frame the photo mode starts from.
  if (!g_active || !skylanders::PhotoModeOpen()) trapteamrecomp::TurnFreeCamera(ctx, base, camera);
  if (skylanders::PhotoModeOpen() && (g_active || (g_scene == Scene::kNone && Begin(base, camera))) && camera == g_camera) {
    Frame(ctx, base);
  }
  NoteSceneCamera(base, camera);
}

// One sprite of the display.
REX_HOOK_RAW(sub_822E9110) {
  if (g_active) {
    if (!g_left_out.exchange(true)) REXLOG_INFO("Photo mode: the display is left out");
    return;
  }
  __imp__sub_822E9110(ctx, base);
}
