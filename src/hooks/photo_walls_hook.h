// What the photo camera stops at and stays around in this game (skylanders-portal portal/photo_walls.h): photo_walls_hook.cpp.

#pragma once

#include <cstdint>

#include <rex/ppc/context.h>

#include "portal/photo_camera.h"
#include "portal/photo_walls.h"

namespace trapteamrecomp {

struct PhotoSurroundings {
  skylanders::portal::PhotoVec middle;  // the Skylander, or a point in front of the game's camera without one
  skylanders::portal::PhotoWalls walls;
};

// The mode has just opened with the game's camera at `first`. The game's thread, as the other two.
void BeginPhotoWalls(const skylanders::portal::PhotoPose& first);

// For this frame; `near_plane` in the photo camera's units. `ctx` has to live until the camera was asked.
PhotoSurroundings PhotoWallsNow(PPCContext& ctx, uint8_t* base, float near_plane);

// A Skylander on the field, every frame of play (player_place_hook.cpp): his feet in the engine's axes.
void NotePhotoFigure(uint32_t object, float x, float y, float z);

}  // namespace trapteamrecomp
