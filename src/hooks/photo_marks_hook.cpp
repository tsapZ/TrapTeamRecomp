// The photo mode's pictures without the symbols that float over characters and things: the exclamation mark and the arrow over
// whom to talk to, the button to press, the arrows at doors, the icons of a shop or a hint. (Giants has the same with
// other addresses.)
//
// They are no part of the display the photo mode puts away, but actors in the level like a barrel or a sheep (tfbActorInfo:
// "Dialog_Arrow"), and only their model tells: the game has its symbols' models in a folder of their own,
// Content/Models/UI/, and the arrow over a talker is Content/Models/Test/arrow_orient_down.mdl. (Found 2026-12-26 in pictures of
// the game's memory: the arrow over whom to talk to, the question marks, the element icons and the button prompt in the
// Academy.)
//
// What is drawn of an actor: sub_822E07F0 goes once a frame through all actors that are in the scene (the scene's state at
// [0x8284E968], _actorList +0x34) and calls sub_822DFF08 for each (r4 = its model, r8 = its node), which puts the model's
// drawable parts into the frame's lists. It has many ways to leave without a part put in, for an actor that is wholly
// see-through for one, and its callers ask for no answer. So while the mode is open this hook leaves in its place for a symbol,
// and nothing in the game is changed.

#include "hooks/photo_marks_hook.h"

#include <array>
#include <atomic>
#include <cstdint>
#include <string_view>

#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/memory/utils.h>
#include <rex/ppc/context.h>

#include "hooks/script_objects.h"
#include "portal_rex/photo_mode.h"

extern "C" void __imp__sub_822DFF08(PPCContext& __restrict ctx, uint8_t* base);

namespace {

constexpr uint32_t kModelClass = 0x820FF3C0, kName = 8;  // a model's first word, its name

// What was found out about a model, by its address: the lowest bit says symbol. Models lie at even addresses. Several threads
// may draw; two that look the same model up at once find the same.
std::array<std::atomic<uint32_t>, 1024> g_models;
std::atomic<bool> g_left_out{false};  // logged once

bool ContainsNoCase(std::string_view text, std::string_view lower) {
  for (size_t at = 0; at + lower.size() <= text.size(); ++at) {
    size_t i = 0;
    while (i < lower.size() && (text[at + i] >= 'A' && text[at + i] <= 'Z' ? text[at + i] + 32 : text[at + i]) == lower[i]) ++i;
    if (i == lower.size()) return true;
  }
  return false;
}

// By the model's name, the path of its file: "C:/tfb/Content/Models/UI/Exclamation_Point3.mdl".
bool NamedLikeASymbol(uint8_t* base, uint32_t model) {
  uint32_t kind = 0, name = 0;
  if (!trapteamrecomp::script::ReadU32(base, model, kind) || kind != kModelClass ||
      !trapteamrecomp::script::ReadU32(base, model + kName, name)) {
    return false;
  }
  char text[96];
  size_t length = 0;
  for (name &= ~1u; length < sizeof(text); ++length) {  // the lowest bit is a mark
    const uint8_t* c = trapteamrecomp::script::Readable(base, name + uint32_t(length), 1);
    if (!c || !*c) break;
    text[length] = char(*c);
  }
  const std::string_view path(text, length);
  if (ContainsNoCase(path, "models/test/arrow_orient")) return true;
  // The rings under two players' feet tell who is who and lie on the ground, and the experience on its way to the player is no
  // symbol: they stay.
  return ContainsNoCase(path, "models/ui/") && !ContainsNoCase(path, "/playermarker") && !ContainsNoCase(path, "/xpflight");
}

bool IsSymbol(uint8_t* base, uint32_t model) {
  if (!model || (model & 1)) return false;
  const uint32_t first = (model >> 2) * 0x9E3779B1u >> 22;
  for (uint32_t i = 0; i < 8; ++i) {
    std::atomic<uint32_t>& slot = g_models[(first + i) % g_models.size()];
    const uint32_t known = slot.load(std::memory_order_relaxed);
    if ((known & ~1u) == model) return known & 1;
    if (known) continue;
    const bool symbol = NamedLikeASymbol(base, model);
    slot.store(model | uint32_t(symbol), std::memory_order_relaxed);
    if (symbol && !g_left_out.exchange(true)) REXLOG_INFO("Photo mode: the symbols in the level are left out");
    return symbol;
  }
  return NamedLikeASymbol(base, model);  // no place left near by
}

}  // namespace

namespace trapteamrecomp {

void BeginPhotoMarks() {
  for (std::atomic<uint32_t>& slot : g_models) slot.store(0, std::memory_order_relaxed);
}

}  // namespace trapteamrecomp

// One actor's (or sprite's) model into the frame's lists: r4 = the model.
REX_HOOK_RAW(sub_822DFF08) {
  if (skylanders::PhotoModeOpen() && IsSymbol(base, ctx.r4.u32)) return;
  __imp__sub_822DFF08(ctx, base);
}
