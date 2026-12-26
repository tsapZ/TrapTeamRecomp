// Gold and experience gained right before a change of Skylander aren't lost.
//
// The game's portal script ("Save - Manage Portal Tags") keeps a struct per figure on the portal. A changed value puts it into
// the set "tags data changed", and four times a second the script writes those whose "next save request time" has come: 30 s after
// the figure's last save or its arrival (SAVE_DELAY_TIME), at once only with a new level or 100 gold since the last save. Our
// portal menu and the quick swap take the figure off faster than that.
//
// Before the scripts run, the menu (skylanders-portal portal/save_wait.h) hears of each figure whether something waits, a write
// under way included. When the menu waits to take that figure off, three times become 0, "long ago": the figure's "next save
// request time", its "last save time" (for the script's rule of 2 s between two saves, SAVE_MAX_FREQUENCY) and the portal's
// "save on timer next check time". The script then writes in the same frame, by its own path. Nothing else is written here, and
// in ordinary play nothing is saved earlier than before.
//
// The struct "portal save control" is in the data that is loaded once at the start, and is the only one of its class and name
// (memory pictures). It lies somewhere else in every language, so it is looked for by class and name (script_objects.h), and
// its fields by theirs. Read in the script lists and the memory pictures on 2026-12-26: a struct's list of members is at +0x18
// and its definition at +0x1C, a set's list at +0x18, a list's count at +8 and its items at +0x14, a value at +0x20, a
// reference's target at +0x1C. The figure's number is in
// a struct of its own, "header". Safe: every object is checked to be readable and of its class each time, a field's
// name again before it is written, and the script itself sets these three times.

#include "hooks/save_now_hook.h"

#include <array>
#include <cstdint>
#include <iterator>

#include <rex/logging.h>
#include <rex/memory/utils.h>

#include "portal/save_wait.h"
#include "hooks/script_objects.h"

namespace trapteamrecomp {
namespace {

// The vtables of the classes.
constexpr uint32_t kStructure = 0x8210B5F0;  // ScriptStructure
constexpr uint32_t kValue = 0x82109360;      // ValueInfo
constexpr uint32_t kReference = 0x821095A8;  // ScriptReference
constexpr uint32_t kSet = 0x82109B48;        // ScriptSet
constexpr uint32_t kObjectSize = 0x24;    // the smallest that covers what is read of any of them

script::Named g_control[] = {{kStructure, "portal save control"}};
uint32_t g_frames_to_look = 0;
uint32_t g_looks = 0;
constexpr uint32_t kMostLooks = 20;  // it is there from the start; a disc without it isn't searched for ever

uint32_t Load(uint8_t* base, uint32_t at) { return rex::memory::load_and_swap<uint32_t>(base + at); }

bool Is(uint8_t* base, uint32_t at, uint32_t vtable) {
  return at >= 0x40000000 && at < 0xC0000000 && !(at & 3) && script::Readable(base, at, kObjectSize) && Load(base, at) == vtable;
}

// Entry `index` of the list at `field` of an object (its count into `count`), or 0.
uint32_t Entry(uint8_t* base, uint32_t object, uint32_t index, uint32_t& count) {
  count = 0;
  const uint32_t list = Load(base, object + 0x18);
  uint32_t items = 0, entry = 0;
  if (!script::ReadU32(base, list + 8, count) || count > 400) count = 0;
  if (index >= count || !script::ReadU32(base, list + 0x14, items) || !script::ReadU32(base, items + 4 * index, entry)) return 0;
  return entry;
}

// A field of the structs of one definition: where it stands in their lists is looked up by name once.
struct Field {
  const char* name;
  uint32_t vtable;
  uint32_t definition = 0;
  uint32_t index = 0;

  uint32_t In(uint8_t* base, uint32_t structure) {
    if (!structure) return 0;
    const uint32_t its = Load(base, structure + 0x1C);
    if (!its) return 0;
    uint32_t count = 0;
    if (its != definition) {
      definition = 0;
      Entry(base, structure, 0, count);
      for (uint32_t i = 0; i < count; ++i) {
        const uint32_t one = Entry(base, structure, i, count);
        if (!Is(base, one, vtable) || !script::NameIs(base, one + 8, name)) continue;
        definition = its;
        index = i;
        break;
      }
      if (!definition) return 0;
    }
    const uint32_t one = Entry(base, structure, index, count);
    return Is(base, one, vtable) ? one : 0;
  }

  // `value` into the number; its name is asked for again.
  void Set(uint8_t* base, uint32_t structure, float value) {
    const uint32_t one = In(base, structure);
    if (one && script::NameIs(base, one + 8, name)) rex::memory::store_and_swap<float>(base + one + 0x20, value);
  }
};

Field g_changed{"tags data changed", kSet};
Field g_figures{"tags", kSet};
Field g_loading{"loading tag", kReference};  // the figure that is read or written just now
Field g_next_check{"save on timer next check time", kValue};
Field g_requests{"save requests", kSet};
Field g_loaded{"initial load complete", kValue};
Field g_next_save{"next save request time", kValue};
Field g_last_save{"last save time", kValue};
Field g_header{"header", kStructure};
Field g_serial{"toy serial", kValue};  // in the header: the first four bytes of the figure, the lowest first

}  // namespace

void SaveNowFrame(uint8_t* base, bool idle) {
  if (!g_control[0].Valid(base)) {
    if (g_frames_to_look) {
      --g_frames_to_look;
    } else if (idle && g_looks < kMostLooks) {
      g_frames_to_look = 600;
      ++g_looks;
      if (script::FindNamed(base, g_control)) {
        REXLOG_INFO("Saves: the portal's save control is at {:08X}", g_control[0].at);
        g_looks = 0;
      } else if (g_looks == kMostLooks) {
        REXLOG_WARN("Saves: no portal save control found, a change of Skylander doesn't wait for a save");
      }
    }
    return;
  }
  const uint32_t control = g_control[0].at;
  const uint32_t figures = g_figures.In(base, control);
  const uint32_t changed = g_changed.In(base, control);
  const uint32_t loading = g_loading.In(base, control);
  if (!figures || !changed || !loading) return;
  const uint32_t under_way = Load(base, loading + 0x1C);

  uint32_t count = 0, changes = 0;
  Entry(base, figures, 0, count);
  for (uint32_t i = 0; i < count; ++i) {
    const uint32_t figure = Entry(base, figures, i, count);
    if (!Is(base, figure, kStructure)) continue;
    const uint32_t number = g_serial.In(base, g_header.In(base, figure));
    if (!number) continue;
    const uint32_t serial = Load(base, number + 0x20);
    if (!serial) continue;
    bool waits = false;
    Entry(base, changed, 0, changes);
    for (uint32_t k = 0; k < changes && !waits; ++k) waits = Entry(base, changed, k, changes) == figure;
    bool unsaved = waits;
    if (!unsaved) {
      const uint32_t loaded = g_loaded.In(base, figure), requests = g_requests.In(base, figure);
      if (loaded && Load(base, loaded + 0x20) && requests) {
        uint32_t requested = 0;
        Entry(base, requests, 0, requested);
        unsaved = requested || under_way == figure;
      }
    }
    if (!skylanders::portal::GameFigureSaves().Report(serial, unsaved) || !waits) continue;
    g_next_save.Set(base, figure, 0.0f);
    g_last_save.Set(base, figure, 0.0f);
    g_next_check.Set(base, control, 0.0f);
  }
}

}  // namespace trapteamrecomp
