// The photo camera stops at walls and the ground (skylanders-portal portal/photo_walls.h does the way, this file only answers
// what is between two places).
//
// The game's own question, the same as in Giants, read from the recompiled code (2026-12-26): sub_8229F350 sends a ray through
// its Havok world, the object behind the pointer at 0x8284EB50. r3 from and r4 to (four floats, on 16 bytes, the engine's axes
// and units, y up), r5 the surface's normal, r6 its material and r7 its object (where to, 0 allowed), r8 an object to leave out
// or 0; back comes the distance in f1, 3.4e38 for none (also outside of the world's box and without a world).
//   - It hits the level and nothing that walks: the ray is in collision layer 12, and the game's table of layers
//     (sub_8229DCC0 fills it) lets that one meet 0, the level's own bodies, and 1, objects that count as ground.
//     Skylanders, enemies and loose things are in others.
//   - A triangle is hit from both sides, its normal turned to where the ray came from (sub_8262E148): two_sided below.
//   - It only reads: the query and what it collects lie on its own stack, no lock, nothing to give back. The world is moved by
//     sub_82296E18, on this same thread and not at all while the mode holds the time.
//
// It is called where photo_mode_hook.cpp gets the camera, on the thread of the game's update (seen in the log of a run: the
// "Where:" line comes from the update, the photo mode's from the camera). The registers are a copy, so the game's stay.

#include "hooks/photo_walls_hook.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <mutex>

#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/memory/utils.h>

extern "C" void __imp__sub_8229F350(PPCContext& __restrict ctx, uint8_t* base);

namespace {

using skylanders::portal::PhotoHit;
using skylanders::portal::PhotoVec;
using Clock = std::chrono::steady_clock;

constexpr float kAhead = 15;      // without a Skylander the camera stays around the point this far in front of it
constexpr float kFarthest = 45;   // a Skylander further from the game's camera isn't the one in the picture
constexpr float kClearance = 0.5f;
constexpr int kLogged = 12;       // surfaces named in the log after opening

float LoadFloat(uint8_t* base, uint32_t address) { return rex::memory::load_and_swap<float>(base + address); }
void StoreFloat(uint8_t* base, uint32_t address, float v) { rex::memory::store_and_swap<float>(base + address, v); }
uint32_t Load32(uint8_t* base, uint32_t address) { return rex::memory::load_and_swap<uint32_t>(base + address); }
void Store32(uint8_t* base, uint32_t address, uint32_t v) { rex::memory::store_and_swap<uint32_t>(base + address, v); }

PhotoVec Minus(PhotoVec a, PhotoVec b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
float Dot(PhotoVec a, PhotoVec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
float Length(PhotoVec a) { return std::sqrt(Dot(a, a)); }

// The engine's axes to the photo camera's (x y z = third, first, second) and back, as in photo_mode_hook.cpp.
PhotoVec ToPhoto(float first, float second, float third) { return {third, first, second}; }
void StorePlace(uint8_t* base, uint32_t at, PhotoVec v) {
  StoreFloat(base, at, v.y), StoreFloat(base, at + 4, v.z), StoreFloat(base, at + 8, v.x), StoreFloat(base, at + 12, 0);
}

// The Skylanders of the last frames: up to four players, and who was changed.
struct Figure {
  uint32_t object = 0;
  PhotoVec place;
  Clock::time_point at;
};
std::mutex g_mutex;
Figure g_figures[6];

// The game's thread only.
PhotoVec g_middle;
bool g_player = false;  // the middle is a Skylander
bool g_started = false;
int g_log = 0;
uint32_t g_logged_object = 0;
PhotoVec g_logged_normal;

bool Ray(PPCContext& ctx, uint8_t* base, PhotoVec from, PhotoVec to, PhotoHit& hit, uint32_t& object) {
  const PhotoVec way = Minus(to, from);
  const float length = Length(way);
  if (!(length > 1e-4f)) return false;
  PPCContext call = ctx;
  const uint32_t sp = (ctx.r1.u32 - 0x100) & ~0xFu;
  Store32(base, sp, ctx.r1.u32);  // the back chain, as stwu leaves it
  const uint32_t start = sp + 0x60, end = start + 0x10, normal = start + 0x20, found = start + 0x30;
  StorePlace(base, start, from);
  StorePlace(base, end, to);
  for (uint32_t i = 0; i < 5; ++i) Store32(base, normal + 4 * i, 0);
  call.r1.u64 = sp;
  call.r3.u64 = start, call.r4.u64 = end, call.r5.u64 = normal;
  call.r6.u64 = 0, call.r7.u64 = found, call.r8.u64 = 0;
  __imp__sub_8229F350(call, base);
  ctx.fpscr.restoreGuestBits(ctx.fpscr.csr);
  const float distance = float(call.f1.f64);
  if (!(distance >= 0 && distance <= length * 1.01f)) return false;
  const float part = distance / length;
  hit.point = {from.x + way.x * part, from.y + way.y * part, from.z + way.z * part};
  hit.normal = ToPhoto(LoadFloat(base, normal), LoadFloat(base, normal + 4), LoadFloat(base, normal + 8));
  object = Load32(base, found);
  return true;
}

// Kept to every surface: the corners of the picture's near plane stay in front of it, also zoomed out (90 degrees up and down).
float Clearance(float near_plane) {
  if (!(near_plane > 0 && near_plane < 10)) return kClearance;
  return std::clamp(near_plane * std::sqrt(2 + 16.0f / 9 * 16 / 9) * 1.15f, kClearance, 1.5f);
}

}  // namespace

namespace trapteamrecomp {

void NotePhotoFigure(uint32_t object, float x, float y, float z) {
  const auto now = Clock::now();
  std::lock_guard lock(g_mutex);
  Figure* slot = &g_figures[0];
  for (Figure& f : g_figures) {
    if (f.object == object) {
      slot = &f;
      break;
    }
    if (f.at < slot->at) slot = &f;
  }
  *slot = {object, ToPhoto(x, y, z), now};
}

void BeginPhotoWalls(const skylanders::portal::PhotoPose& first) {
  g_middle = {first.eye.x + first.forward.x * kAhead, first.eye.y + first.forward.y * kAhead,
              first.eye.z + first.forward.z * kAhead};
  g_player = false;
  g_started = true;
  // The one nearest to the middle of the picture, of those the last second of play still had (the game may have stood still for a
  // while before, behind a menu).
  const PhotoVec ahead = g_middle;
  float best = 1e9f;
  std::lock_guard lock(g_mutex);
  Clock::time_point last;
  for (const Figure& f : g_figures) last = std::max(last, f.at);
  for (const Figure& f : g_figures) {
    if (!f.object || last - f.at > std::chrono::seconds(1) || Length(Minus(f.place, first.eye)) > kFarthest) continue;
    if (const float away = Length(Minus(f.place, ahead)); away < best) {
      best = away;
      g_middle = f.place;
      g_player = true;
    }
  }
}

PhotoSurroundings PhotoWallsNow(PPCContext& ctx, uint8_t* base, float near_plane) {
  PhotoSurroundings now;
  now.middle = g_middle;
  now.walls.clearance = Clearance(near_plane);
  // Behind a wall when the mode opens, the camera may go towards the Skylander until it sees him. That needs his real place: a
  // point in front of the camera can lie in the ground.
  now.walls.two_sided = g_player;
  if (g_started) {
    g_started = false;
    g_log = kLogged;
    g_logged_object = 0;
    REXLOG_INFO("Photo mode: the picture starts {:.3f} in front of the camera, which keeps {:.2f} to the level", near_plane,
                now.walls.clearance);
    REXLOG_INFO("Photo mode: it stays around ({:.2f}, {:.2f}, {:.2f}), {}", g_middle.x, g_middle.y, g_middle.z,
                g_player ? "the Skylander" : "no Skylander found");
  }
  now.walls.ray = [&ctx, base](PhotoVec from, PhotoVec to, PhotoHit& hit) {
    uint32_t object = 0;
    if (!Ray(ctx, base, from, to, hit, object)) return false;
    if (g_log > 0 && (object != g_logged_object || Dot(g_logged_normal, hit.normal) < 0.9f)) {
      --g_log;
      g_logged_object = object;
      g_logged_normal = hit.normal;
      REXLOG_INFO("Photo mode: a surface at ({:.2f}, {:.2f}, {:.2f}), normal ({:.2f}, {:.2f}, {:.2f}), object {:08X}, seen from "
                  "({:.2f}, {:.2f}, {:.2f})",
                  hit.point.x, hit.point.y, hit.point.z, hit.normal.x, hit.normal.y, hit.normal.z, object, from.x, from.y, from.z);
    }
    return true;
  };
  return now;
}

}  // namespace trapteamrecomp
