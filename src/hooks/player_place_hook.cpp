// Where the Skylanders are in the picture, for the swap wheel over them (Core of Light #280; skylanders-portal
// portal_rex/player_places.h).
//
// The camera: sub_8230F3D8 is the tfbScriptDrivenCamera's update (ultrawide_hook.cpp), r3 the camera, an igRenderCamera
// with _viewMatrix at +0x70 and _projectionMatrix at +0xB0; read after it ran, so a wider window's FOV is in it.
//
// The Skylander: every object placed in a level is a tfbActorInfo, and the game's update loop (sub_821E9788) calls
// sub_8226B730(object, time) once a frame for each one that is awake. +0x04 its reference count in the low 16 bits,
// +0x08 its name (bit 0 is a tag), +0x3C its place now, in the camera's axes (y up). The Skylander on the field is named after
// its figure's folder, "467_Void" for Enigma, and is referenced from everywhere (about 100 times; its parts and the
// folder's templates 9 at most). Found 2026-12-16 with a push of three units into each place that moved with him.
//
// Reads only. The place goes to the photo mode too, which stays around him (photo_walls_hook.cpp), and to the free camera
// while it is on; the rest only while the wheel or the small preview is on.

#include <cstdint>
#include <string_view>

#include <rex/hook.h>
#include <rex/memory/utils.h>
#include <rex/ppc/context.h>

#include "hooks/free_camera_hook.h"
#include "hooks/photo_walls_hook.h"
#include "hooks/seller_hook.h"
#include "portal_rex/free_camera.h"
#include "portal_rex/player_places.h"

namespace {

constexpr uint32_t kView = 0x70, kProjection = 0xB0;
constexpr uint32_t kReferences = 0x04, kName = 0x08, kPlace = 0x3C;
constexpr uint32_t kFewestReferences = 20;
constexpr uint32_t kFewestUnnamed = 60;  // without a number: Skylanders have 84 and more, anything else 45 at most
constexpr float kOverHead = 4.5f;  // over a small Skylander, at a tall one's head; the place is at the feet

uint32_t Load32(uint8_t* base, uint32_t address) { return rex::memory::load_and_swap<uint32_t>(base + address); }
float LoadFloat(uint8_t* base, uint32_t address) { return rex::memory::load_and_swap<float>(base + address); }
bool HeapPointer(uint32_t v) { return v >= 0x40000000 && v < 0xC0000000; }

// The name of an object that is a Skylander ("467_Void", the toy's number first), empty for any other. A few Skylanders have no
// number (Legendary Bash is "RockDragonLegendary"): those are told by how often they are referenced. The portal's manager
// comes that far too with a few sidekicks on, but it lies at 0 0 0.
std::string_view FigureName(uint8_t* base, uint32_t object) {
  const uint32_t name = Load32(base, object + kName) & ~1u;
  if (!HeapPointer(name)) return {};
  const char* text = reinterpret_cast<const char*>(base + name);
  if (text[0] < '0' || text[0] > '9') {
    const uint32_t at = object + kPlace;
    if (!text[0] || (Load32(base, object + kReferences) & 0xFFFF) < kFewestUnnamed ||
        !(Load32(base, at) | Load32(base, at + 4) | Load32(base, at + 8))) {
      return {};
    }
  }
  size_t length = 1;
  while (length < 64 && text[length]) ++length;
  return {text, length};
}

}  // namespace

// From photo_mode_hook.cpp's hook on sub_8230F3D8, after it ran.
void NoteSceneCamera(uint8_t* base, uint32_t camera) {
  if (!HeapPointer(camera) || !skylanders::PlayerPlacesWanted()) return;
  float view[16], projection[16];
  for (uint32_t i = 0; i < 16; ++i) {
    view[i] = LoadFloat(base, camera + kView + 4 * i);
    projection[i] = LoadFloat(base, camera + kProjection + 4 * i);
  }
  skylanders::NoteGameCamera(view, projection);
}

void NoteActorPlace(uint8_t* base, uint32_t object) {
  // The shop character in the hub (seller_hook.cpp) is looked for here; returns at once without a run that has him.
  trapteamrecomp::SellerActor(base, object);
  // The count first: one load for the hundreds of objects that aren't the Skylander.
  if (HeapPointer(object) && (Load32(base, object + kReferences) & 0xFFFF) >= kFewestReferences) {
    if (const std::string_view name = FigureName(base, object); !name.empty()) {
      const float x = LoadFloat(base, object + kPlace), y = LoadFloat(base, object + kPlace + 4),
                  z = LoadFloat(base, object + kPlace + 8);
      trapteamrecomp::NotePhotoFigure(object, x, y, z);
      if (skylanders::free_camera::Wanted()) trapteamrecomp::NoteSkylander(name, x, y, z);
      if (skylanders::PlayerPlacesWanted()) skylanders::NoteFigurePlace(name, x, y + kOverHead, z);
    }
  }
}

#if !defined(SKYLANDERS_DEVKIT)  // a test build hooks this function itself and calls NoteActorPlace
extern "C" void __imp__sub_8226B730(PPCContext& __restrict ctx, uint8_t* base);
REX_HOOK_RAW(sub_8226B730) {
  NoteActorPlace(base, ctx.r3.u32);
  __imp__sub_8226B730(ctx, base);
}
#endif
