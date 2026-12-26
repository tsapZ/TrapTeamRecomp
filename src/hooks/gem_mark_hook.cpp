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
// A gem whose Skylander the player doesn't own yet has another message (run of 2026-12-26, Tuff Luck's in Level_302): the
// short text and the Skylander's NAME. The names are StringInfos too, one per Skylander, in the table of the toys that is
// loaded with the game (all under the key "hold vals", so they are told apart by their text), and everything takes a name
// from there, the health bar as well. So a gem's name is another one only while its message stands: from the macro that
// makes it ("UI - Theatrical Report - Soul Gem - Create", soul_gem_hook.cpp) until a second after the last "... - Update".
// That one never comes through sub_82268AF8, only the binding of its parameters shows it (level_finish_hook.cpp; run of
// 2026-12-26: the name was back after one second, with the message still up).
//
// The objects go with the level and their memory is used again: before a pointer is written, the object's vtable, its
// key's pointer and the text pointer must be what was seen here. Seen in memory pictures of Level_302 (2026-12-16): the
// image object with its name, all texts named here, and who of the two scripts takes which. Guesses until a run has shown
// them: that the report reads the texts' pointers when it comes up, and how it looks with one line empty.

#include "hooks/gem_mark_hook.h"

#include <algorithm>
#include <array>
#include <atomic>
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
std::array<Text, kToys> g_toy;      // the Skylander's name in the table of the toys
std::chrono::steady_clock::time_point g_message{};  // the message's last sign of life, 0: no message
std::atomic<bool> g_stands{false};                  // the same as a yes or no, for GemMessageStands

const std::array<std::string, kToys>& Gems() {
  static const std::array<std::string, kToys> gems = [] {
    std::array<std::string, kToys> out;
    for (int i = 0; i < kToys; ++i) out[size_t(i)] = skylanders::SkylanderWithId(uint16_t(kFirstToy + i));
    return out;
  }();
  return gems;
}

// `name` (UTF-8, as the catalog has it) in UTF-16; empty when a letter needs more than two bytes there.
std::u16string Wide(std::string_view name) {
  std::u16string out;
  for (size_t i = 0; i < name.size(); ++i) {
    const uint8_t c = uint8_t(name[i]);
    if (c < 0x80) {
      out.push_back(char16_t(c));
    } else if ((c & 0xE0) == 0xC0 && i + 1 < name.size()) {
      out.push_back(char16_t(((c & 0x1F) << 6) | (uint8_t(name[++i]) & 0x3F)));
    } else {
      return {};
    }
  }
  return out;
}

// Which of the 36 the text at `text` names, -1: none. (The catalog has "Deja Vu", the game writes it with the accents.)
int GemOfText(const uint8_t* base, uint32_t text) {
  static const std::array<std::u16string, kToys> names = [] {
    std::array<std::u16string, kToys> out;
    for (size_t i = 0; i < out.size(); ++i) out[i] = Wide(Gems()[i]);
    return out;
  }();
  for (size_t i = 0; i < names.size(); ++i) {
    size_t at = 0;
    const auto letter = [&] {
      const uint32_t c = uint32_t(base[text + 2 * at] << 8) | base[text + 2 * at + 1];
      return char16_t(c == 0xE9 ? 'e' : c == 0xE0 ? 'a' : c);
    };
    while (at < names[i].size() && letter() == names[i][at]) ++at;
    if (at && at == names[i].size() && letter() == 0) return int(i);
  }
  return -1;
}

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

constexpr uint32_t kNameBytes = 128;  // a name's place in the game's memory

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

// The same for a Skylander's own name in the table that is loaded with the game: when its key or text lies elsewhere since, it is
// still the one as long as it says that Skylander's name.
bool StillToy(uint8_t* base, size_t toy) {
  Text& text = g_toy[toy];
  const uint32_t at = text.object;
  if (!at) return false;
  const uint8_t* object = trapteamrecomp::script::Readable(base, at, kStringText + 4);
  if (object && Word(object, 0) == kStringInfo && Word(object, kStringText) != text.ours) {
    const uint32_t says = Word(object, kStringText);
    if (GuestPointer(says) && trapteamrecomp::script::Readable(base, says, kNameBytes) && GemOfText(base, says) == int(toy)) {
      text = {at, Word(object, kStringKey), says, 0};
      return true;
    }
  }
  return Still(base, text);
}

// Finds the 36 names: StringInfo objects with the key "hold vals" in the table of the toys, which comes with the game's script data and
// gets its texts there, not from sub_8227D128. The table is loaded once with the game (0xB6C6....; the range leaves room for the title
// update and other languages), so this runs once, a few milliseconds when the first gem's message comes up. (g_mutex is held.)
void FindToys(uint8_t* base) {
  constexpr uint32_t kFrom = 0xB6000000, kTo = 0xB8000000, kPage = 0x1000;
  uint8_t vtable[4];
  rex::memory::store_and_swap<uint32_t>(vtable, kStringInfo);
  for (uint32_t page = kFrom; page < kTo; page += kPage) {
    const uint8_t* p = trapteamrecomp::script::Readable(base, page, kPage);
    if (!p) continue;
    for (uint32_t at = 0; at < kPage; at += 4) {
      if (std::memcmp(p + at, vtable, 4) != 0) continue;
      const uint32_t object = page + at;
      if (!trapteamrecomp::script::Readable(base, object, kStringText + 4)) continue;
      const uint32_t key = Word(base, object + kStringKey) & ~1u, text = Word(base, object + kStringText);
      if (!GuestPointer(key) || !GuestPointer(text) || !trapteamrecomp::script::Readable(base, key, 16) ||
          !trapteamrecomp::script::Readable(base, text, kNameBytes) || NameAt(base, object + kStringKey) != "hold vals") {
        continue;
      }
      const int gem = GemOfText(base, text);
      if (gem >= 0 && !g_toy[size_t(gem)].object) g_toy[size_t(gem)] = {object, Word(base, object + kStringKey), text, 0};
    }
  }
}

// Gives the object `wanted` as its text (0: the game's own back). True when that changed something.
bool PutText(uint8_t* base, Text& text, uint32_t wanted) {
  if (!Still(base, text) || text.ours == wanted) return false;
  rex::memory::store_and_swap<uint32_t>(base + text.object + kStringText, wanted ? wanted : text.was);
  text.ours = wanted;
  return true;
}

// The names of who joins, one place per toy, in the game's memory (UTF-16, the high byte first); after them the empty line.
// The Skylanders' names of the other message have their own places behind those: they stay as they were when it came up.
uint32_t g_names = 0;
constexpr size_t kEmptyLine = kToys, kToyNames = kToys + 1;
std::array<std::string, kToys * 2 + 1> g_written;

// The guest address of `name` in place `place`, 0 when it can't be shown there.
uint32_t NameText(uint8_t* base, size_t place, const std::string& name) {
  const std::u16string wide = Wide(name);
  if (wide.empty() || wide.size() * 2 + 2 > kNameBytes) return 0;
  if (!g_names) g_names = rex::system::kernel_state()->memory()->SystemHeapAlloc(kNameBytes * uint32_t(g_written.size()));
  if (!g_names) return 0;
  const uint32_t at = g_names + uint32_t(place) * kNameBytes;
  if (g_written[place] != name) {
    for (size_t i = 0; i <= wide.size(); ++i) {
      const char16_t letter = i < wide.size() ? wide[i] : char16_t(0);
      base[at + 2 * i] = uint8_t(letter >> 8);
      base[at + 2 * i + 1] = uint8_t(letter);
    }
    g_written[place] = name;
  }
  return at;
}

// As NameText; one of Trap Team's own has the text the game has for them. (g_mutex is held.)
uint32_t JoinerText(uint8_t* base, size_t place, const std::string& name) {
  const auto& gems = Gems();
  const size_t own = size_t(std::find(gems.begin(), gems.end(), name) - gems.begin());
  if (!name.empty() && own < gems.size() && StillToy(base, own)) return g_toy[own].was;
  return NameText(base, place, name);
}

// The message's texts for the switch as it is now.
void Texts(uint8_t* base, bool random) {
  const std::array<std::string, kToys>& gems = Gems();
  std::lock_guard lock(g_mutex);
  bool any = false;
  for (size_t i = 0; i < gems.size(); ++i) {
    const uint32_t name = random ? JoinerText(base, i, skylanders::GemJoiner(gems[i])) : 0;
    PutText(base, g_upgrade[i], name);
    any = any || g_upgrade[i].ours;
  }
  const uint32_t found = any && Still(base, g_short) ? g_short.was : 0;
  if (PutText(base, g_found, found)) {
    REXLOG_INFO("Soul Gem mark: the pickup's message {}", found ? "names who joins" : "is the game's again");
  }
  PutText(base, g_power, any ? NameText(base, kEmptyLine, " ") : 0);
}

// The Skylanders' names back once the message is gone.
void NamesBack(uint8_t* base) {
  std::lock_guard lock(g_mutex);
  if (g_message == std::chrono::steady_clock::time_point{} ||
      std::chrono::steady_clock::now() - g_message < std::chrono::seconds(1)) {
    return;
  }
  g_message = {};
  g_stands.store(false, std::memory_order_relaxed);
  for (Text& name : g_toy) PutText(base, name, 0);
  REXLOG_INFO("Soul Gem mark: the message is gone, the Skylanders have their names again");
}

}  // namespace

namespace trapteamrecomp {

void GemMessage(uint8_t* base, bool comes_up) {
  if (!skylanders::run::GemsAreRandom()) {
    // The gem's own Skylander: the message names them, the menu's line would only cover its heading.
    if (comes_up) skylanders::GemBoxNames(skylanders::kGemBoxAnyone);
    return;
  }
  std::lock_guard lock(g_mutex);
  if (comes_up) {
    int named = 0, seen = 0, there = 0, joining = 0;
    for (size_t i = 0; i < g_toy.size(); ++i) there += StillToy(base, i);
    if (there < kToys) FindToys(base);
    there = 0;
    for (size_t i = 0; i < g_toy.size(); ++i) {
      seen += g_toy[i].object != 0;
      there += StillToy(base, i);
      const std::string joins = skylanders::GemJoiner(Gems()[i]);
      joining += !joins.empty();
      if (const uint32_t name = JoinerText(base, kToyNames + i, joins)) named += PutText(base, g_toy[i], name);
    }
    REXLOG_INFO("Soul Gem mark: the message comes up, {} names are who joins ({} seen, {} there, {} gems with somebody)", named, seen,
                there, joining);
    if (joining && named == joining) skylanders::GemBoxNames(skylanders::kGemBoxAnyone);
  } else if (g_message == std::chrono::steady_clock::time_point{}) {
    return;
  }
  g_message = std::chrono::steady_clock::now();
  g_stands.store(true, std::memory_order_relaxed);
}

bool GemMessageStands() { return g_stands.load(std::memory_order_relaxed); }

void InstallGemMark(const skylanders::GameFonts& fonts) {
  constexpr std::array<uint8_t, 3> kWhite = {255, 255, 255}, kBlack = {0, 0, 0};
  if (!fonts.title) return;
  for (const skylanders::GameFontGlyph& glyph : fonts.title->glyphs) {
    if (glyph.codepoint != '?' || glyph.page < 0 || size_t(glyph.page) >= fonts.title->pages.size()) continue;
    const skylanders::GameFontPage& page = fonts.title->pages[size_t(glyph.page)];
    std::vector<uint8_t> mark = skylanders::portal::ShapePicture(page.alpha, page.width, glyph.x, glyph.y, glyph.width,
                                                                 glyph.height, int(kSide), 0.8f, kWhite, kBlack);
    skylanders::portal::CutOut(mark, kWhite);
    skylanders::portal::Edged(mark, int(kSide), 5, {58, 16, 110});  // the gem's dark violet; the message's disc is white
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
  NamesBack(base);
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
