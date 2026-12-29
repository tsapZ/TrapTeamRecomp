// Trap Team has two FMOD systems, each with its own mixing thread: the console's sound ("FMOD Xenon Output") and the Traptanium
// Portal's speaker (the game's own output plugin, "TFB XBox 360 Portal Audio Output"). They run the same code, so the SDK, which
// lets the sound callback wait for the mixer on a slow processor (rex/system/mixer_watch.h), saw two and waited for neither: on a
// slow processor Trap Team kept the crackling that is gone in the other five games.
//
// Seen 2026-12-29 at the title (dev kit runs tt_mixers2, tt_mixers3): both threads start at 0x824F31C0, their context is FMOD's
// thread object (vtable, then its name, "FMOD mixer thread" on both). It is a part of the output object, and the output's
// description lies right before it: 0xA4 before the thread object is the pointer to the output's name. The sound callback's
// argument belongs to the first one (FMOD's XAudio code, 0x824B4Bxx).
//
// Safe: only reads, once per thread, and only pages that are there. If the name isn't found nothing is told apart, as before.

#include "hooks/portal_mixer.h"

#include <cstdint>
#include <cstring>

#include <rex/memory.h>
#include <rex/memory/utils.h>
#include <rex/system/kernel_state.h>
#include <rex/system/title_mixer.h>

namespace trapteamrecomp {
namespace {

constexpr uint32_t kOutputName = 0xA4;  // before the thread object
constexpr char kPortalOutput[] = "TFB XBox 360 Portal Audio Output";

const uint8_t* Read(uint32_t address, uint32_t length) {
  auto* memory = rex::system::kernel_state() ? rex::system::kernel_memory() : nullptr;
  auto* heap = memory ? memory->LookupHeap(address) : nullptr;
  rex::memory::HeapAllocationInfo info{};
  if (!heap || !heap->QueryRegionInfo(address, &info)) return nullptr;
  if (!(info.state & rex::memory::kMemoryAllocationCommit) || !(info.protect & rex::memory::kMemoryProtectRead)) return nullptr;
  if (uint64_t(address) + length > uint64_t(info.base_address) + info.region_size) return nullptr;
  return memory->TranslateVirtual<const uint8_t*>(address);
}

bool IsPortalSpeaker(uint32_t thread_object) {
  if (thread_object < 0x40000000 + kOutputName) return false;
  const uint8_t* pointer = Read(thread_object - kOutputName, 4);
  const uint32_t name = pointer ? rex::memory::load_and_swap<uint32_t>(pointer) : 0;
  const uint8_t* text = name ? Read(name, sizeof(kPortalOutput)) : nullptr;
  return text && std::memcmp(text, kPortalOutput, sizeof(kPortalOutput)) == 0;
}

}  // namespace

void InstallPortalMixer() { rex::system::title_mixer::SetOtherOutput(IsPortalSpeaker); }

}  // namespace trapteamrecomp
