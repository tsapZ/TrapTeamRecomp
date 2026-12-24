// A question mark in the Soul Gems while they bring random Skylanders (skylanders-portal's run_gem_random), and the
// message at the pickup names the one who joins. Built like GiantsRecomp's, the engine is the same.
//
// The picture. A gem shows its Skylander's "ColorMap#2014_<name>_soulgem#11", a 128 x 128 texture with a cut-out portrait,
// in the level's own scene (36 of them on the disc, one per Skylander of this game, 2026-12-24). Every texture the game
// loads is an igImage2 (vtable 8214D008): its name at +8, the size at +0x30 and +0x32, its GPU texture's handle at +0x50,
// -1 until the first draw makes it. That is done in sub_8241F5A0 (r4 the visual context, r5 the igImage2). sub_823E8078
// (r3 the context, r4 the handle; a leaf that only walks the pool's blocks) gives the texture's record: a D3D texture
// object at +8, whose fetch constant is at record +0x24, where SetTexture (sub_82539750, called by sub_823F1720 with
// record +8) reads the six words at every draw. Those words are all that changes (skylanders-portal gem_mark.h).
//
// The question mark: no picture of one was found on the disc, so it is the title font's (game_fonts.cpp), white and cut out
// like the portraits.
//
// The message. The texts are the level's StringInfo objects (vtable 82107D38: key at +8, the text in UTF-16 at +0x18);
// sub_8227D128 (r3 the StringInfo) gives each one its text while the level loads. The gem's script
// (ChampionUpgradeToken.lvl) hands two of them to the report on the screen (UI_TheatricalReports_SoulGem.lvl, "minion name
// ref" and "upgrade name ref"): "CU_New_SoulGem" ("Soul Gem found! New power available:") and "<toy id>_<name>_Upgrade",
// the power's name; the report adds "UI TR Soul Gem New Power" ("New upgrade unlocked"). While random Soul Gems are on, the
// first is the game's own shorter "CU_New_YouFoundSoulGem_PreNari" ("You found a Soul Gem!"), the second the name of who
// joins and the third empty. The preview's question after it stays: its movie is that one's, and so is the power the save
// gets. With nobody left to join, or the switch off, the game's texts are back.
//
// The objects go with the level and their memory is used again: before a pointer is written, the object's vtable, its
// key's pointer and the text pointer must be what was seen here. Seen in memory pictures of Level_302 (2026-12-16): the
// image object with its name, all texts named here, and who of the two scripts takes which. Guesses until a run has shown
// them: that the report reads the texts' pointers when it comes up, and how it looks with one line empty.

#include "hooks/gem_mark_hook.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstring>
#include <mutex>
#include <string>
#include <string_view>

#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/memory/utils.h>
#include <rex/ppc/context.h>
#include <rex/system/kernel_state.h>

#include "hooks/script_objects.h"
#include "portal/gem_picture.h"
#include "portal_rex/gem_mark.h"
#include "portal_rex/portal_menu.h"
#include "portal_rex/run_rules.h"
#include "portal_rex/soul_gems.h"

extern "C" void __imp__sub_8241F5A0(PPCContext& __restrict ctx, uint8_t* base);
extern "C" void __imp__sub_8227D128(PPCContext& __restrict ctx, uint8_t* base);
extern "C" void sub_823E8078(PPCContext& __restrict ctx, uint8_t* base);

namespace {

constexpr std::string_view kPortraitStart = "ColorMap#2014_";
constexpr std::string_view kPortraitEnd = "_soulgem#11";
constexpr uint32_t kSide = 128;

constexpr uint32_t kImageName = 0x08;  // in an igImage2
constexpr uint32_t kImageHandle = 0x50;
constexpr uint32_t kRecordFetch = 0x24;  // the fetch constant in a texture's record

constexpr uint32_t kStringInfo = 0x82107D38;  // vtable
constexpr uint32_t kStringKey = 0x08;
constexpr uint32_t kStringText = 0x18;

uint32_t Word(const uint8_t* base, uint32_t address) { return rex::memory::load_and_swap<uint32_t>(base + address); }
bool GuestPointer(uint32_t v) { return v >= 0x40000000 && v < 0xC0000000; }

// A name of the object the game works on right now (the pointer's lowest bit is a tag); at most 160 characters.
std::string_view NameAt(const uint8_t* base, uint32_t field) {
  const uint32_t name = Word(base, field) & ~1u;
  if (!GuestPointer(name)) return {};
  const char* text = reinterpret_cast<const char*>(base + name);
  return {text, strnlen(text, 160)};
}

// The texts of the level loaded last. (The loader and the scripts may be on two threads.)
struct Text {
  uint32_t object = 0;  // the StringInfo, 0: none
  uint32_t key = 0;     // its key's pointer
  uint32_t was = 0;     // the text the game gave it
  uint32_t ours = 0;    // the text it has from us, 0: the game's
};
constexpr int kFirstToy = 450, kToys = 36;  // Gusto to Blackout, the toy ids of Trap Team's own Skylanders
std::mutex g_mutex;
Text g_found;                       // CU_New_SoulGem
Text g_short;                       // CU_New_YouFoundSoulGem_PreNari
Text g_power;                       // UI TR Soul Gem New Power
std::array<Text, kToys> g_upgrade;  // <toy id>_<name>_Upgrade

// The level's text object has got its text.
void TextGiven(const uint8_t* base, uint32_t object) {
  if (!GuestPointer(object)) return;
  const std::string_view key = NameAt(base, object + kStringKey);
  if (key.size() < 12) return;
  Text* text = nullptr;
  if (key == "CU_New_SoulGem") {
    text = &g_found;
  } else if (key == "CU_New_YouFoundSoulGem_PreNari") {
    text = &g_short;
  } else if (key == "UI TR Soul Gem New Power") {
    text = &g_power;
  } else if (key[0] == '4' && key[3] == '_' && key.ends_with("_Upgrade")) {
    const int toy = 400 + (key[1] - '0') * 10 + (key[2] - '0') - kFirstToy;
    if (toy >= 0 && toy < kToys) text = &g_upgrade[size_t(toy)];
  }
  if (!text) return;
  std::lock_guard lock(g_mutex);
  *text = {object, Word(base, object + kStringKey), Word(base, object + kStringText), 0};
}

// Whether the object still is what was seen; forgets it when it isn't.
bool Still(uint8_t* base, Text& text) {
  if (!text.object) return false;
  const uint8_t* object = trapteamrecomp::script::Readable(base, text.object, kStringText + 4);
  if (object && Word(object, 0) == kStringInfo && Word(object, kStringKey) == text.key &&
      Word(object, kStringText) == (text.ours ? text.ours : text.was)) {
    return true;
  }
  text = {};
  return false;
}

// Gives the object `wanted` as its text (0: the game's own back). True when that changed something.
bool PutText(uint8_t* base, Text& text, uint32_t wanted) {
  if (!Still(base, text) || text.ours == wanted) return false;
  rex::memory::store_and_swap<uint32_t>(base + text.object + kStringText, wanted ? wanted : text.was);
  text.ours = wanted;
  return true;
}

// The names of who joins, one place per toy, in the game's memory (UTF-16, the high byte first); after them the empty line.
constexpr uint32_t kNameBytes = 128;
uint32_t g_names = 0;
std::array<std::string, kToys + 1> g_written;

// The guest address of `name` in place `place`, 0 when it can't be shown there (the catalog's names are plain ASCII).
uint32_t NameText(uint8_t* base, size_t place, const std::string& name) {
  if (name.empty() || name.size() * 2 + 2 > kNameBytes) return 0;
  for (const char c : name) {
    if (uint8_t(c) >= 0x80) return 0;
  }
  if (!g_names) g_names = rex::system::kernel_state()->memory()->SystemHeapAlloc(kNameBytes * uint32_t(g_written.size()));
  if (!g_names) return 0;
  const uint32_t at = g_names + uint32_t(place) * kNameBytes;
  if (g_written[place] != name) {
    for (size_t i = 0; i <= name.size(); ++i) {
      base[at + 2 * i] = 0;
      base[at + 2 * i + 1] = i < name.size() ? uint8_t(name[i]) : 0;
    }
    g_written[place] = name;
  }
  return at;
}

// The message's texts for the switch as it is now.
void Texts(uint8_t* base, bool random) {
  static const std::array<std::string, kToys> gems = [] {
    std::array<std::string, kToys> out;
    for (int i = 0; i < kToys; ++i) out[size_t(i)] = skylanders::SkylanderWithId(uint16_t(kFirstToy + i));
    return out;
  }();
  std::lock_guard lock(g_mutex);
  bool any = false;
  for (size_t i = 0; i < gems.size(); ++i) {
    const uint32_t name = random ? NameText(base, i, skylanders::GemJoiner(gems[i])) : 0;
    PutText(base, g_upgrade[i], name);
    any = any || g_upgrade[i].ours;
  }
  const uint32_t found = any && Still(base, g_short) ? g_short.was : 0;
  if (PutText(base, g_found, found)) {
    REXLOG_INFO("Soul Gem mark: the pickup's message {}", found ? "names who joins" : "is the game's again");
  }
  PutText(base, g_power, any ? NameText(base, kToys, " ") : 0);
}

}  // namespace

namespace trapteamrecomp {

void InstallGemMark(const skylanders::GameFonts& fonts) {
  constexpr std::array<uint8_t, 3> kWhite = {255, 255, 255}, kBlack = {0, 0, 0};
  if (!fonts.title) return;
  for (const skylanders::GameFontGlyph& glyph : fonts.title->glyphs) {
    if (glyph.codepoint != '?' || glyph.page < 0 || size_t(glyph.page) >= fonts.title->pages.size()) continue;
    const skylanders::GameFontPage& page = fonts.title->pages[size_t(glyph.page)];
    std::vector<uint8_t> mark = skylanders::portal::ShapePicture(page.alpha, page.width, glyph.x, glyph.y, glyph.width,
                                                                 glyph.height, int(kSide), 0.8f, kWhite, kBlack);
    skylanders::portal::CutOut(mark, kWhite);
    skylanders::SetGemQuestionMark(int(kSide), int(kSide), std::move(mark));
    return;
  }
  REXLOG_WARN("Soul Gem mark: the title font has no question mark, the gems keep their portraits");
}

void GemMarkFrame(uint8_t* base) {
  using Clock = std::chrono::steady_clock;
  static bool last = false;
  static Clock::time_point next{};
  const bool random = skylanders::run::GemsAreRandom();
  skylanders::GemMarkFrame(base);
  const Clock::time_point now = Clock::now();
  if (random == last && (!random || now < next)) return;
  Texts(base, random);
  last = random;
  next = now + std::chrono::seconds(1);
}

}  // namespace trapteamrecomp

// The game makes a picture's GPU texture (at its first draw).
REX_HOOK_RAW(sub_8241F5A0) {
  const uint32_t context = ctx.r4.u32, image = ctx.r5.u32;
  const bool made_before = Word(base, image + kImageHandle) != 0xFFFFFFFF;
  __imp__sub_8241F5A0(ctx, base);
  const uint32_t handle = Word(base, image + kImageHandle);
  if (made_before || handle == 0xFFFFFFFF) return;
  const std::string_view name = NameAt(base, image + kImageName);
  if (!name.starts_with(kPortraitStart) || !name.ends_with(kPortraitEnd)) return;
  PPCContext call = ctx;  // its own registers: the game's code goes on with what sub_8241F5A0 left
  call.r3.u64 = context;
  call.r4.u64 = handle;
  sub_823E8078(call, base);
  if (const uint32_t record = call.r3.u32) {
    skylanders::GemTextureMade(base, record + kRecordFetch, kSide, kSide, std::string(name));
  }
}

// The level's loader gives a StringInfo its text.
REX_HOOK_RAW(sub_8227D128) {
  const uint32_t object = ctx.r3.u32;
  __imp__sub_8227D128(ctx, base);
  TextGiven(base, object);
}
