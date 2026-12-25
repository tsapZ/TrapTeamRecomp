// The shop character in the Academy, only in a Soul Gem run with the shop (run_soul_gems, run_shop and run_seller, all off by
// default). Who he is: kCharacters below, one line each. When he comes and who has the shop is the library's
// (portal_rex/run_seller.h), the page too (run_shop.h); here is only what Trap Team does for it. Without such a run every hook
// here goes straight on to the game's own function.
//
// Read in the recompiled code, in the hub's own scripts (the unpacked Level_Hub_2014_02 and _03) and in a memory snapshot of the
// first hub (2026-12-24). What a run has to show is in the route tt_seller_page.txt.
//
// Kaos. The Academy's second and third stage (Level_Hub_2014_02, _03) have an object "Kaos" with the script NPC_Kaos.ai. It
// looks at the finished chapters: after chapters 6 to 9 and 12 to 16 he walks about and has three lines to say, at any other
// time he takes himself out of the level at once. So he needs no copy: his own script runs, and four of its checks get another
// answer (kKaosChecks):
// - the last of the chapter checks (`check value == 16`) is true, so he stays when the story has no part for him;
// - `player.distance <= 25` is true and `player.distance > 28` is false: he stands, with his idle animation, instead of walking
//   his round. In the second stage the level has him 3 steps from Flynn, whose button starts the next chapter: both buttons lay
//   over each other and a press beside the two went to Kaos (seen 2026-12-25). So he stands where the third stage has him (Settle);
// - `status.activated > 0`, "was his button pressed", is false for his script, so he never starts his lines. We look at the
//   status ourselves (Pressed).
// His button is the one his own script makes ("Level - Prompt - Create", range 25). Before the second stage there is no Kaos,
// only his statue: there Auric, the shop keeper, stands in. His script is in all three stages. A second one of him comes to the
// place where the third stage has Kaos; his button is made and asked the same way. His script takes him away while fewer than
// two chapters are finished, a check that gets "no" for the copy only.
//
// The parts of the game this uses:
// - An object of a level (tfbActorInfo, vtable 820F0430): +0x08 the name (bit 0 a tag), +0x24 the place it starts at and +0x3C
//   the place now, both {x, y up, z, ?, turn in degrees, ?}, +0x54 the state (0 and 1 play, 2 sleeps with no Skylander near, 3
//   and 4 are gone, 5 is a template).
// - sub_8226E870(object, place, facing): what the scripts' spawn calls, a new object like the old one, playing. Facing is an
//   expression, its value function at +0x14; one that gives nothing leaves the old one's turn. sub_8226ED70(object, 3): what the
//   scripts' remove calls; the object's own SHUTDOWN takes the button away. Both were used 73 times without a fault in the
//   online tests with two copies (2026-12-17).
// - sub_82285C88: the scripts' check of a value. r3 is the op: +0x1C the path, +0x20 the comparison (0 <=, 1 ==, 3 <, 4 >),
//   +0x24 the right side, +0x1A how many ops a "no" skips. The number of the next op is at 0x8284E2F4, the object whose script
//   runs at 0x8288CAE0 (set and cleared by its update, sub_8226B730).
// - The button's status, a script structure (vtable 8210B5F0, its fields' list at +0x18) with `activated` (a value, at +0x20)
//   and `activator` (a reference, at +0x1C): the button's own loop (Dialogue_UI.ai, "Prompt Internal - Update") sets both on a
//   press, for one button and one player at a time, and never in a talk, a cutscene, a menu or a level change. As long as
//   `activated` stays 1 it takes no other press anywhere. That is how he is muted: it stays 1 while a player has the shop, and
//   the hook sets it back to 0 when the page is closed, as his own script would.

#include "hooks/seller_hook.h"

#include <array>
#include <bitset>
#include <cstring>
#include <span>
#include <string>
#include <unordered_map>

#include <rex/cvar.h>
#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/memory/utils.h>
#include <rex/system/kernel_state.h>
#include <rex/system/xmemory.h>

#include "hooks/script_objects.h"
#include "portal_rex/run_seller.h"
#include "portal_rex/run_shop.h"

// The library's (portal_rex/run_rules.cpp).
REXCVAR_DECLARE(bool, run_soul_gems);
REXCVAR_DECLARE(bool, run_shop);
REXCVAR_DECLARE(bool, run_seller);

extern "C" void __imp__sub_82285C88(PPCContext& __restrict ctx, uint8_t* base);
extern "C" void sub_8226E870(PPCContext& __restrict ctx, uint8_t* base);  // copy(object, place, facing) -> the new object
extern "C" void sub_8226ED70(PPCContext& __restrict ctx, uint8_t* base);  // set state(object, state)

namespace trapteamrecomp {
namespace {

// Whether a page of the game's memory is there, from the SDK's own table (as where_hook.cpp asks). Not script::Readable: that asks
// Windows, which counts through all the like pages behind the address, 0.2 to 4 ms for one question in a heap of 64 to 448 MB
// (measured 2026-12-25); with him the hub ran at 30 instead of 36 FPS.
bool PageThere(uint32_t address) {
  auto* memory = rex::system::kernel_state() ? rex::system::kernel_memory() : nullptr;
  auto* heap = memory ? memory->LookupHeap(address) : nullptr;
  rex::memory::HeapAllocationInfo info{};
  return heap && heap->QueryRegionInfo(address, &info) && (info.state & rex::memory::kMemoryAllocationCommit) &&
         (info.protect & rex::memory::kMemoryProtectRead);
}

// Asked once per frame and page (SellerFrame forgets them, the game may give memory back).
std::bitset<1u << 20> g_pages;  // of 4 KB

const uint8_t* Readable(uint8_t* base, uint32_t address, uint32_t size) {
  if (address < 0x10000 || address > 0xFFFFFFFFu - size) return nullptr;
  for (const uint32_t at : {address, address + size - 1}) {
    if (g_pages[at >> 12]) continue;
    if (!PageThere(at)) return nullptr;
    g_pages.set(at >> 12);
  }
  return base + address;
}

bool ReadU32(uint8_t* base, uint32_t address, uint32_t& out) {
  const uint8_t* p = Readable(base, address, 4);
  if (p) out = rex::memory::load_and_swap<uint32_t>(p);
  return p != nullptr;
}

// Whether the name pointer at `address` points to exactly `text`.
bool NameIs(uint8_t* base, uint32_t address, const char* text) {
  uint32_t string = 0;
  if (!ReadU32(base, address, string)) return false;
  const uint32_t size = uint32_t(std::strlen(text)) + 1;
  const uint8_t* p = Readable(base, string & ~1u, size);  // the tag bit off
  return p && std::memcmp(p, text, size) == 0;
}

// ---- Who sells -------------------------------------------------------------------------------------------------------------

enum class Answer : uint8_t {
  kNatural,
  kYes,
  kNo,
  kStay,   // yes, and he has to be taken away again when the run is switched off
  kPress,  // look for a press, then no
};
struct Check {
  uint32_t compare, number;          // the op's comparison and the whole number on its right side
  std::array<const char*, 2> path;   // its left side: one name, or two (kAny: whatever it is)
  Answer answer;
};
constexpr const char* kAny = "";

constexpr Check kKaosChecks[] = {
    {4, 0, {"status", "activated"}, Answer::kPress},
    {0, 25, {"player", kAny}, Answer::kYes},
    {4, 28, {"player", kAny}, Answer::kNo},
    {1, 16, {"check value", nullptr}, Answer::kStay},
};
constexpr Check kAuricChecks[] = {
    {4, 0, {"status", "activated"}, Answer::kPress},
    {3, 2, {"Levels_Completed", nullptr}, Answer::kNo},
};

struct Character {
  const char* name;                // the hub's object
  bool copy;                       // a second one of him at `place`, else he himself is put there
  std::array<float, 3> place;
  float turn;
  std::span<const Check> checks;   // of his script
};
// One line per character; the first one the hub has is the seller.
constexpr Character kCharacters[] = {
    {"Kaos", false, {-11.70f, -5.91f, -16.20f}, 0, kKaosChecks},   // Academy stages 2 and 3
    {"Auric", true, {-11.70f, -5.91f, -16.20f}, 0, kAuricChecks},  // stage 1
};

// ----------------------------------------------------------------------------------------------------------------------------

constexpr uint32_t kActor = 0x820F0430;      // the vtables, see the top
constexpr uint32_t kStructure = 0x8210B5F0;
constexpr uint32_t kValue = 0x82109360;
constexpr uint32_t kReference = 0x82109610;  // a script reference to somebody or something in the level
constexpr uint32_t kScriptReference = 0x821095A8;
constexpr uint32_t kName = 0x08, kPutPlace = 0x24, kPlace = 0x3C, kState = 0x54, kActorSize = 0xA0;
constexpr uint32_t kTurn = 0x10;  // of a place
constexpr uint32_t kGone = 3;     // from this state on
constexpr uint32_t kNoValue = 0x822ADCC0;  // the game's own `li r3,0; blr`

constexpr uint32_t kNextOp = 0x8284E2F4;
constexpr uint32_t kRunning = 0x8288CAE0;

// Script variables of the data that is loaded once at the start (Global.bld). Read only.
script::Named g_known[] = {{kReference, "Minion - Player 1"},  // the Skylanders on the field, target at +0x1C
                           {kReference, "Minion - Player 2"},
                           {kValue, "Cutscene State"}};  // 0 when none plays
constexpr size_t kPlayers = 2, kScene = 2;               // of g_known
uint32_t g_frames_to_look = 0;  // until they are looked for again (frames, no clock: two linked copies do the same)

bool g_watch = false;                                 // in the hub, in a run with the shop and the seller
std::array<uint32_t, std::size(kCharacters)> g_met{};  // the hub's objects of the table, as their updates came by
bool g_scene = false;                                 // LogWait's: a scene runs
uint32_t g_waited = 0;                                // LogWait's: frames without him
uint32_t g_seller = 0;                                // the one who sells
uint32_t g_name = 0;                                  // his name's address, to tell him from another object in the same memory
size_t g_character = 0;                               // his line in the table
uint32_t g_ours = 0, g_ours_name = 0;                 // who is there only because of us: a copy, or Kaos when he stays
std::array<uint32_t, 12> g_home{};                    // both places of one who was moved, for Leave
bool g_moved = false;                                 // g_home is his
std::string g_level;                                  // the hub's stage all this is about
bool g_open = false;                                  // a player has the shop: the press is not taken back yet
uint32_t g_player = 0, g_visit = 0;                   // who, for g_open

struct Status {
  uint32_t structure = 0, activated = 0, activator = 0;
};
Status g_status;  // of his button

struct Seen {
  uint32_t path;
  const Check* check;
};
std::unordered_map<uint32_t, Seen> g_checks;  // per op of the script: what it is, so its names are read once

uint32_t Load(uint8_t* base, uint32_t at) { return rex::memory::load_and_swap<uint32_t>(base + at); }
void Store(uint8_t* base, uint32_t at, uint32_t v) { rex::memory::store_and_swap<uint32_t>(base + at, v); }
void StoreFloat(uint8_t* base, uint32_t at, float v) { rex::memory::store_and_swap<float>(base + at, v); }
bool HeapPointer(uint32_t v) { return v >= 0x40000000 && v < 0xC0000000; }

bool IsActor(uint8_t* base, uint32_t actor) {
  return HeapPointer(actor) && Readable(base, actor, kActorSize) && Load(base, actor) == kActor;
}
bool Plays(uint8_t* base, uint32_t actor) { return IsActor(base, actor) && Load(base, actor + kState) < kGone; }

bool AtOrigin(uint8_t* base, uint32_t place) {
  return Load(base, place) == 0 && Load(base, place + 4) == 0 && Load(base, place + 8) == 0;
}

// A player's Skylander on the field, 0 for none.
uint32_t Skylander(uint8_t* base, size_t player) {
  if (!g_known[player].Valid(base)) return 0;
  const uint32_t actor = Load(base, g_known[player].at + 0x1C);
  return actor && Plays(base, actor) ? actor : 0;
}

bool InCutscene(uint8_t* base) {
  return g_known[kScene].Valid(base) && Load(base, g_known[kScene].at + 0x20) != 0;
}

// Calls into the game from a hook, on a frame below the caller's; every register and the floating-point mode are as before
// afterwards.
class GuestCall {
 public:
  explicit GuestCall(PPCContext& ctx) : ctx_(ctx), saved_(ctx) { ctx_.r1.u64 = saved_.r1.u64 - 512; }
  ~GuestCall() {
    ctx_ = saved_;
    ctx_.fpscr.restoreGuestBits(saved_.fpscr.csr);
  }
  GuestCall(const GuestCall&) = delete;
  GuestCall& operator=(const GuestCall&) = delete;
  uint32_t scratch() const { return saved_.r1.u32 - 256; }  // 256 bytes

 private:
  PPCContext& ctx_;
  PPCContext saved_;
};

// ---- Place and remove ------------------------------------------------------------------------------------------------------

uint32_t Copy(PPCContext& ctx, uint8_t* base, uint32_t model, const Character& character) {
  uint32_t made;
  {
    GuestCall call(ctx);
    const uint32_t place = call.scratch(), facing = place + 0x20;
    for (uint32_t k = 0; k < 3; ++k) StoreFloat(base, place + 4 * k, character.place[k]);
    for (uint32_t k = 0; k < 0x20; k += 4) Store(base, facing + k, 0);
    Store(base, facing + 0x14, kNoValue);
    ctx.r3.u64 = model;
    ctx.r4.u64 = place;
    ctx.r5.u64 = facing;
    sub_8226E870(ctx, base);
    made = ctx.r3.u32;
  }
  if (!Plays(base, made)) return 0;
  for (const uint32_t which : {kPutPlace, kPlace}) StoreFloat(base, made + which + kTurn, character.turn);
  return made;
}

// Keeps one who is no copy at his line's place, in every frame, as his script may set it again. Only the numbers of his two
// places are written, as Copy does with the turn. Not seen in the game yet whether his button comes along (2026-12-25).
void Settle(uint8_t* base) {
  const Character& character = kCharacters[g_character];
  if (!g_seller || character.copy) return;
  if (!g_moved) {
    for (uint32_t k = 0; k < g_home.size(); ++k) g_home[k] = Load(base, g_seller + kPutPlace + 4 * k);
    g_moved = true;
  }
  for (const uint32_t which : {kPutPlace, kPlace}) {
    for (uint32_t k = 0; k < 3; ++k) StoreFloat(base, g_seller + which + 4 * k, character.place[k]);
    StoreFloat(base, g_seller + which + kTurn, character.turn);
  }
}

// The first character of the table that this hub has.
void PlaceSeller(PPCContext& ctx, uint8_t* base) {
  for (size_t k = 0; k < std::size(kCharacters); ++k) {
    const Character& character = kCharacters[k];
    const uint32_t model = g_met[k];
    if (!model || !IsActor(base, model) || !NameIs(base, model + kName, character.name)) continue;
    if (!character.copy && !Plays(base, model)) continue;  // the story took him away before the run was switched on
    const uint32_t seller = character.copy ? Copy(ctx, base, model, character) : model;
    if (!seller) {
      REXLOG_WARN("Seller: the game made no copy of {}", character.name);
      continue;
    }
    g_seller = seller;
    g_name = Load(base, seller + kName);
    g_character = k;
    if (character.copy) g_ours = seller, g_ours_name = g_name;
    g_status = {};
    g_moved = false;
    Settle(base);
    REXLOG_INFO("Seller: placed at {:.2f} {:.2f} {:.2f} ({}{})", rex::memory::load_and_swap<float>(base + seller + kPlace),
                rex::memory::load_and_swap<float>(base + seller + kPlace + 4),
                rex::memory::load_and_swap<float>(base + seller + kPlace + 8), character.name,
                character.copy ? ", a second one" : g_ours == seller ? ", who would not be here now" : "");
    return;
  }
}

// The status structure of his button, as long as it is one.
bool StatusThere(uint8_t* base) {
  return g_status.structure && Readable(base, g_status.structure, 0x20) && Load(base, g_status.structure) == kStructure &&
         Readable(base, g_status.activated, 0x24) && Load(base, g_status.activated) == kValue;
}

// The button takes presses again.
void Unmute(uint8_t* base) {
  if (g_open && StatusThere(base)) Store(base, g_status.activated + 0x20, 0);
  g_open = false;
}

// For the log only: a scene's start and end (no press counts in one), and once per stay why nobody is there yet after 900 frames.
void LogWait(const skylanders::run::SellerSight& sight, bool idle, bool skylander) {
  if (sight.cutscene != g_scene) {
    g_scene = sight.cutscene;
    REXLOG_INFO("Seller: a scene {}", g_scene ? "begins" : "is over");
  }
  if (sight.there) {
    g_waited = 0;
  } else if (g_waited < 900 && ++g_waited == 900) {
    REXLOG_INFO("Seller: nobody there yet, the game {}, {} Skylander, {}", idle ? "loads nothing" : "still loads",
                skylander ? "a" : "no", g_scene ? "in a scene" : "no scene");
  }
}

// The run is off, or this hub is gone. Switched off in the hub, the game takes him away, unless he belongs there: then he goes
// back to his round at his script's next check.
void Leave(PPCContext& ctx, uint8_t* base, bool in_hub) {
  Unmute(base);
  if (in_hub && g_moved && g_seller && Plays(base, g_seller) && Load(base, g_seller + kName) == g_name) {
    for (uint32_t k = 0; k < g_home.size(); ++k) Store(base, g_seller + kPutPlace + 4 * k, g_home[k]);
  }
  g_moved = false;
  if (in_hub && g_ours && Plays(base, g_ours) && Load(base, g_ours + kName) == g_ours_name) {
    GuestCall call(ctx);
    ctx.r3.u64 = g_ours;
    ctx.r4.u64 = kGone;
    sub_8226ED70(ctx, base);
    REXLOG_INFO("Seller: taken away");
  }
  g_met = {};
  g_seller = g_name = g_ours = g_ours_name = 0;
  g_status = {};
  g_checks.clear();
  g_pages.reset();
  g_scene = false;
  g_waited = 0;
}

// ---- The press -------------------------------------------------------------------------------------------------------------

// The status structure behind the op's path `status.activated` and its two fields. The path's first name is a parameter of the
// macro that asked for the button just before ("Level - Prompt - Check"): +0x38 the macro, +0x28 which of its parameters; the
// macro's list at +0x30 has a reference there (its target at +0x1C) to the button's own structure. Memory only: the game has
// just read the same way (sub_82268468, sub_82279EC0). Its resolver sub_82283140 is no way to the structure, the structure's
// own function goes on to the field at once (sub_8227F058; seen in the first run, 2026-12-24).
bool FindStatus(uint8_t* base, uint32_t op) {
  uint32_t items = 0, item = 0, macro = 0, index = 0, list = 0, entries = 0, structure = 0;
  if (!ReadU32(base, Load(base, op + 0x1C) + 0x14, items) || !ReadU32(base, items, item) ||
      !ReadU32(base, item + 0x38, macro) || !ReadU32(base, item + 0x28, index) || index > 63 ||
      !ReadU32(base, macro + 0x30, list) || !ReadU32(base, list + 0x14, entries) ||
      !ReadU32(base, entries + 4 * index, structure)) {
    return false;
  }
  for (int k = 0; k < 4 && Readable(base, structure, 0x20) && Load(base, structure) == kScriptReference; ++k) {
    if (!ReadU32(base, structure + 0x1C, structure)) return false;
  }
  if (!structure) return false;
  const bool again = structure == g_status.structure;  // looked at before: no second warning, but it may be filled by now
  if (again && g_status.activator) return StatusThere(base);
  Unmute(base);  // of the old one, if there was one
  g_status = {structure, 0, 0};
  uint32_t count = 0;
  if (!Readable(base, structure, 0x20) || Load(base, structure) != kStructure ||
      !ReadU32(base, structure + 0x18, list) || !ReadU32(base, list + 8, count) || count > 16 ||
      !ReadU32(base, list + 0x14, items)) {
    if (!again) {
      REXLOG_WARN("Seller: {:08X} ({:08X}) is not a button's status", structure,
                  Readable(base, structure, 4) ? Load(base, structure) : 0);
    }
    return false;
  }
  for (uint32_t k = 0; k < count; ++k) {
    uint32_t field = 0;
    if (!ReadU32(base, items + 4 * k, field) || !Readable(base, field, 0x24)) continue;
    if (NameIs(base, field + kName, "activated")) g_status.activated = field;
    if (NameIs(base, field + kName, "activator")) g_status.activator = field;
  }
  const bool found = g_status.activator && StatusThere(base);
  if (found || !again) {
    REXLOG_INFO("Seller: his button's status is at {:08X}{}", structure, found ? "" : ", without the fields of a press");
  }
  return found;
}

// His script asks whether his button was pressed (`op`).
void Pressed(uint8_t* base, uint32_t op) {
  if (!FindStatus(base, op) || Load(base, g_status.activated + 0x20) == 0) return;
  if (g_open) {
    if (!skylanders::run::SellerHolds(g_player, g_visit)) Unmute(base);
    return;
  }
  g_open = true;
  const uint32_t by = Load(base, g_status.activator + 0x1C);
  for (uint32_t player = 0; player < kPlayers; ++player) {
    if (!by || by != Skylander(base, player)) continue;
    const auto answer = skylanders::run::SellerTalkedTo(player);
    if (!answer.open) break;
    g_player = player;
    g_visit = answer.visit;
    skylanders::run::OpenShopPage(player, answer.visit);
    return;
  }
  if (!by || (by != Skylander(base, 0) && by != Skylander(base, 1))) {
    REXLOG_WARN("Seller: talked to by {:08X}, which is no player's Skylander", by);
  }
  Unmute(base);
}

// ---- The checks of his script ----------------------------------------------------------------------------------------------

// A name in a path: a macro's parameter and a script's own variable have it at +0x1C, everything else at +0x08.
bool ItemIs(uint8_t* base, uint32_t item, const char* name) {
  return item && (name[0] == 0 || NameIs(base, item + 0x1C, name) || NameIs(base, item + kName, name));
}

const Check* Classify(uint8_t* base, uint32_t op, std::span<const Check> checks) {
  const uint32_t path = Load(base, op + 0x1C), right = Load(base, op + 0x24);
  uint32_t literal = 0, count = 0, items = 0;
  if (!Readable(base, path, 0x18) || !ReadU32(base, right + 8, literal) || !Readable(base, literal, 0x28) ||
      Load(base, literal + 8) != 0) {  // no number, but something to look up
    return nullptr;
  }
  count = Load(base, path + 8);
  items = Load(base, path + 0x14);
  if (count == 0 || count > 2 || !Readable(base, items, 4 * count)) return nullptr;
  for (const Check& check : checks) {
    if (check.compare != Load(base, op + 0x20) || check.number != Load(base, literal + 0x24) ||
        (check.path[1] ? 2u : 1u) != count) {
      continue;
    }
    bool fits = true;
    for (uint32_t k = 0; fits && k < count; ++k) fits = ItemIs(base, Load(base, items + 4 * k), check.path[k]);
    if (fits) return &check;
  }
  return nullptr;
}

// The check this op is for the character whose script runs now, null for any other op and any other object.
const Check* Find(uint8_t* base, uint32_t op) {
  const uint32_t self = Load(base, kRunning);
  if (!self) return nullptr;
  size_t character = std::size(kCharacters);
  if (self == g_seller) {
    character = g_character;
  } else {
    // One who stays himself: from his first op on, long before he is the seller, or he would be gone by then.
    for (size_t k = 0; k < std::size(kCharacters); ++k) {
      if (!kCharacters[k].copy && self == g_met[k]) character = k;
    }
  }
  if (character == std::size(kCharacters)) return nullptr;
  const uint32_t path = Load(base, op + 0x1C);
  if (const auto it = g_checks.find(op); it != g_checks.end() && it->second.path == path) return it->second.check;
  const Check* check = Classify(base, op, kCharacters[character].checks);
  g_checks[op] = {path, check};
  return check;
}

}  // namespace

void SellerFrame(PPCContext& ctx, uint8_t* base, const std::string& level, bool idle) {
  const bool in_hub = level.starts_with("Level_Hub_");
  if (g_watch && in_hub && level != g_level) Leave(ctx, base, false);  // straight from one stage to the next
  g_level = level;
  if (!in_hub || !REXCVAR_GET(run_seller) || !REXCVAR_GET(run_shop) || !REXCVAR_GET(run_soul_gems)) {
    if (!g_watch) return;
    Leave(ctx, base, in_hub);
    g_watch = false;
    skylanders::run::SellerFrame({});
    return;
  }
  g_watch = true;
  if (g_frames_to_look) {
    --g_frames_to_look;
  } else if (!g_known[0].Valid(base) || !g_known[1].Valid(base) || !g_known[kScene].Valid(base)) {
    g_frames_to_look = 600;
    if (script::FindNamed(base, g_known)) {
      REXLOG_INFO("Seller: the players' Skylanders are told at {:08X} and {:08X}, cutscenes at {:08X}", g_known[0].at, g_known[1].at,
                  g_known[kScene].at);
    }
  }
  g_pages.reset();
  if (g_seller && (!Plays(base, g_seller) || Load(base, g_seller + kName) != g_name)) {
    REXLOG_INFO("Seller: the game took the character away");
    Unmute(base);
    g_seller = 0;
    g_moved = false;
  }
  Settle(base);
  // The game's own state only, no clock of the PC's: two linked copies place him in the same frame.
  skylanders::run::SellerSight sight;
  const uint32_t first = Skylander(base, 0);
  sight.in_hub = true;
  sight.cutscene = InCutscene(base);
  sight.calm = idle && first && !sight.cutscene;
  sight.there = g_seller != 0;
  sight.may_open = idle && !sight.cutscene;  // the button's own loop lets no press through in a talk or a menu
  sight.players = (first ? 1u : 0u) | (Skylander(base, 1) ? 2u : 0u);
  LogWait(sight, idle, first != 0);
  if (skylanders::run::SellerFrame(sight).make && sight.calm) PlaceSeller(ctx, base);
}

void SellerActor(uint8_t* base, uint32_t actor) {
  if (!g_watch || !actor || actor == g_seller || Load(base, actor) != kActor) return;
  const uint32_t name = Load(base, actor + kName) & ~1u;
  if (!HeapPointer(name)) return;
  for (size_t k = 0; k < std::size(kCharacters); ++k) {
    if (g_met[k] == actor) return;
    // The first letters by a plain read, the game has just used the object, and there are hundreds of them.
    if (std::memcmp(base + name, kCharacters[k].name, 4) == 0 && NameIs(base, actor + kName, kCharacters[k].name)) {
      // Beside the level's own one there is an object of the same name at 0 0 0, which nobody sees. And the first one found
      // stays it, or two of a name would take turns in every frame.
      if (AtOrigin(base, actor + kPutPlace) && AtOrigin(base, actor + kPlace)) return;
      if (g_met[k] && Plays(base, g_met[k]) && NameIs(base, g_met[k] + kName, kCharacters[k].name)) return;
      g_met[k] = actor;
      g_checks.clear();  // maybe another stage's, with other ops at the same addresses
      return;
    }
  }
}

}  // namespace trapteamrecomp

// The scripts' check of a value (OpCheckValue, see the top). The game's own function always runs, a later op may ask for the
// value it read; only which op comes next is ours, and only for the ops of kCharacters while that character's script runs.
REX_HOOK_RAW(sub_82285C88) {
  using namespace trapteamrecomp;
  const uint32_t op = ctx.r3.u32;
  const Check* check = g_watch ? Find(base, op) : nullptr;
  if (!check) {
    __imp__sub_82285C88(ctx, base);
    return;
  }
  const uint32_t self = Load(base, kRunning);
  if (check->answer == Answer::kPress && self != g_seller) {
    __imp__sub_82285C88(ctx, base);
    return;
  }
  const uint32_t next = Load(base, kNextOp);
  __imp__sub_82285C88(ctx, base);
  const bool yes = Load(base, kNextOp) == next;
  if (check->answer == Answer::kPress) Pressed(base, op);  // after the game's own look, which finds the button's status
  const bool want = check->answer == Answer::kYes || check->answer == Answer::kStay;
  if (check->answer == Answer::kStay && !yes) {
    g_ours = self;
    g_ours_name = Load(base, self + kName);
    REXLOG_INFO("Seller: he stays in the hub, though the story has no part for him now");
  }
  if (want != yes) {
    Store(base, kNextOp, want ? next : next + rex::memory::load_and_swap<uint16_t>(base + op + 0x1A));
  }
}
