// The run's shop in the game's own shop menu: a press on the seller (seller_hook.cpp) opens what a press on the real Auric opens,
// with the run's Skylanders on the cards, their price, and the run's coins as the purse. As in Giants (its file of the same name),
// whose scripts Trap Team's grew from; read in the recompiled code and in a memory picture with the shop open (2026-12-25).
//
// The shop is all script. A script is one flat list of ops (the list at 0x8284DFF8, the position of the next op at 0x8284E2F4);
// adding to the position jumps forward, and the blocks that end before it are dropped by the game itself.
//
// - The seller is a second Auric, with a script and a list of items of his own ("Store Strings"). On a press the script plays a
//   cutscene with the question, and waits in its next loop until it is over; then `check Dialogue Last YesNo Accepted == 1` and
//   `use macro System - Store UI - Show Menu`. Here it goes from the press straight to that loop, and the answer is yes.
//   Left out on the way is `Set Save Param`, which notes in the save that Auric was met.
// - `Store UI - Define Store UI` goes through the items the menu has loaded (`store item scr`) and asks each one's check macro
//   whether it is unavailable, if it has one: `check reference store item scr.item check macro`, then `check unavailable > 0`. At
//   the first of the two it is decided here: the first items that fit become the run's (name, text, price, picture, no check
//   macro and none on purchase), all others are left out.
// - The purse is the toy's: `Portal - Save - Get/Set Tag Save Val` with "pp_Money". A get answers the run's coins. The only set
//   while the menu is open is `Buy Confirm Reduce Money`, with the money less the price: that is the purchase (run::Buy), and the
//   macro is left before it writes anything to the toy. The game then makes the menu again from the same items, without what was
//   sold.
// - The menu is over when `Store UI - Clear Store UI` is used. The items get their own things back then.
//
// The three items that are always there (Arena, Lock Puzzle Key, Skystone Cheat) have a picture of their own right behind their
// sprite, 341x341 DXT5: a round frame, the picture in it and a key or a card over the edge. The frame stays, the Skylander's card
// from the collection screens goes into it. Hats and trinkets have no picture there yet; they are never taken.

#include "hooks/shop_store_hook.h"

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstring>
#include <future>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/memory.h>
#include <rex/memory/utils.h>
#include <rex/system/kernel_state.h>

#include "alchemy/xenos_dxt.h"
#include "game/toy_portraits.h"
#include "hooks/script_objects.h"
#include "portal/figure_info.h"
#include "portal/run_logic.h"
#include "portal_rex/menu_draw.h"
#include "portal_rex/menu_parts.h"
#include "portal_rex/portal_menu.h"
#include "portal_rex/run_rules.h"
#include "portal_rex/run_seller.h"
#include "portal_rex/run_shop.h"

extern "C" void __imp__sub_8227A830(PPCContext& __restrict ctx, uint8_t* base);  // the op `check reference`
extern "C" void sub_82268468(PPCContext& __restrict ctx, uint8_t* base);         // a macro parameter's op r3 -> its variable

namespace trapteamrecomp {
namespace {

namespace run = skylanders::run;
using script::NameIs;
using script::Readable;
using script::StackItem;
using Clock = std::chrono::steady_clock;

constexpr uint32_t kList = 0x8284DFF8, kPosition = 0x8284E2F4;  // of the running script
constexpr uint32_t kRunning = 0x8288CAE0;                       // the actor whose script it is
constexpr uint32_t kFrame = 0x8284DDC0;                         // the running macro's own variables, their list at +0x14
constexpr uint32_t kPathAt = 0x8284DF84;                        // the step of the path that is being followed, 0: none
constexpr uint32_t kSkip = 0x1A;                                // of an op: how many ops it leaves out
constexpr uint32_t kUseOp = 0x8210B158, kLoopOp = 0x8210A240, kCheckOp = 0x8210B9D8, kParameterOp = 0x8210B0E0, kLocalOp = 0x821098A0;  // vtables
constexpr uint32_t kOpName = 0x1C, kOpSlot = 0x28;              // of a parameter's and a local variable's op
constexpr uint32_t kName = 0x08, kNumber = 0x20, kTarget = 0x1C;  // of a variable
constexpr uint32_t kFromParameters = 20;                        // from the save macro's first parameter to its last check, in ops
constexpr uint32_t kReference = 0x821095A8;                       // a variable that stands for another thing
constexpr uint32_t kText = 0x82107D38, kTextSize = 0x28, kTextChars = 0x18;     // a text object, its characters in UTF-16
constexpr uint32_t kTexture = 0x8214D008, kTextureSize = 0x30, kTextureData = 0x48;
constexpr uint32_t kIcon = 341;  // the width and height of an item's picture
constexpr size_t kLine = 200;  // characters of a text of ours

uint32_t Load(const uint8_t* base, uint32_t at) { return rex::memory::load_and_swap<uint32_t>(base + at); }
void Store(uint8_t* base, uint32_t at, uint32_t v) { rex::memory::store_and_swap<uint32_t>(base + at, v); }

using Picture = std::vector<uint8_t>;  // as the GPU reads it

// One of the shop's items, ours while the menu is up. What it had is kept as {where, was, ours}.
struct Offer {
  uint32_t item = 0;
  std::string skylander;
  bool sold = false;
  std::vector<std::array<uint32_t, 3>> changed;
  uint32_t pixels = 0;
  Picture own, portrait;
};

enum class Step { kClosed, kPressed, kAsking, kOpen };
Step g_step = Step::kClosed;
uint32_t g_seller = 0, g_player = 0, g_visit = 0;
Clock::time_point g_since, g_used;
std::vector<Offer> g_offers;
std::vector<std::string> g_wares;
std::vector<std::future<skylanders::alchemy::RgbaImage>> g_pictures;  // of g_wares, kIcon wide, bottom row first

// A future of std::async waits for its work when it goes; the game's thread doesn't: what isn't ready yet is kept until it is.
void DropPictures() {
  static decltype(g_pictures) working;
  for (auto& picture : g_pictures) {
    if (picture.valid()) working.push_back(std::move(picture));
  }
  g_pictures.clear();
  std::erase_if(working,
                [](const auto& picture) { return picture.wait_for(std::chrono::seconds(0)) == std::future_status::ready; });
}

uint32_t g_chosen = 0;  // the item a script of the menu looked at last
uint32_t g_texts = 0;   // our text objects and their characters

struct Ops {
  uint32_t items = 0, count = 0;
};

Ops Running(uint8_t* base) {
  const uint32_t list = Load(base, kList);
  if (!Readable(base, list, 0x18)) return {};
  const uint32_t group = Load(base, list + 0x14);
  if (!Readable(base, group, 0x18)) return {};
  const Ops ops{Load(base, group + 0x14), Load(base, group + 8)};
  return ops.count < 65536 && Readable(base, ops.items, 4 * ops.count) ? ops : Ops{};
}

uint32_t OpAt(uint8_t* base, const Ops& ops, uint32_t index) { return index < ops.count ? Load(base, ops.items + 4 * index) : 0; }

// The variable behind a parameter's op.
uint32_t Parameter(PPCContext& ctx, uint8_t* base, uint32_t op) {
  const PPCContext saved = ctx;
  const uint32_t path = Load(base, kPathAt);
  Store(base, kPathAt, 0);  // else the call puts its answer into that path
  ctx.r1.u64 = saved.r1.u64 - 512;
  ctx.r3.u64 = op;
  sub_82268468(ctx, base);
  const uint32_t variable = ctx.r3.u32;
  ctx = saved;
  ctx.fpscr.restoreGuestBits(saved.fpscr.csr);
  Store(base, kPathAt, path);
  return Readable(base, variable, 0x24) ? variable : 0;
}

// The variable of the parameter `name` whose op stands in [from, to) of the running script, the last one first.
uint32_t ParameterNamed(PPCContext& ctx, uint8_t* base, const Ops& ops, uint32_t from, uint32_t to, const char* name) {
  for (uint32_t k = std::min(to, ops.count); k > from; --k) {
    const uint32_t op = OpAt(base, ops, k - 1);
    if (Readable(base, op, 0x2C) && Load(base, op) == kParameterOp && NameIs(base, op + kOpName, name)) return Parameter(ctx, base, op);
  }
  return 0;
}

// What an op's path is, when it is one of these. Kept per op, with its path to tell another level's op at
// the same address from it.
enum class Asks : uint8_t { kOther, kAccepted, kHasCheck, kSet, kVal, kItem };
Asks PathOf(uint8_t* base, uint32_t op) {
  struct Seen {
    uint32_t path;
    Asks asks;
  };
  static std::unordered_map<uint32_t, Seen> seen;
  const uint32_t path = Load(base, op + 0x1C);
  if (const auto it = seen.find(op); it != seen.end() && it->second.path == path) return it->second.asks;
  Asks asks = Asks::kOther;
  const uint32_t steps = Readable(base, path, 0x18) ? Load(base, path + 8) : 0;
  if (steps == 1 || steps == 2) {
    if (const uint32_t step = StackItem(base, op + 0x1C, 0); step && Readable(base, step, 0x2C)) {
      const uint32_t second = steps == 2 ? StackItem(base, op + 0x1C, 1) : 0;
      if (steps == 2) {
        if (Load(base, step) == kLocalOp && NameIs(base, step + kOpName, "store item scr") && Readable(base, second, 0x2C) &&
            NameIs(base, second + kOpName, "item check macro")) {
          asks = Asks::kHasCheck;
        }
      } else if (Load(base, step) == kLocalOp) {
        if (NameIs(base, step + kOpName, "store item def")) asks = Asks::kItem;
      } else if (Load(base, step) == kParameterOp) {  // the names end with a blank, the game's own way to tell them from the caller's
        if (NameIs(base, step + kOpName, "set ")) asks = Asks::kSet;
        if (NameIs(base, step + kOpName, "val ")) asks = Asks::kVal;
      } else if (NameIs(base, step + kName, "Dialogue Last YesNo Accepted")) {
        asks = Asks::kAccepted;
      }
    }
  }
  if (seen.size() > 16384) seen.clear();
  seen[op] = {path, asks};
  return asks;
}

bool UsesMacro(uint8_t* base, uint32_t op, const char* name) {
  const uint32_t macro = script::LastItem(base, op + 0x1C);
  return macro && NameIs(base, macro + kName, name);
}

// What a variable stands for in the end.
uint32_t Meant(uint8_t* base, uint32_t variable) {
  for (int k = 0; k < 5 && Readable(base, variable, 0x24) && Load(base, variable) == kReference; ++k) variable = Load(base, variable + kTarget);
  return Readable(base, variable, 0x24) ? variable : 0;
}

// What the running macro's own variable stands for, the first step of `op`'s path.
uint32_t LocalMeant(uint8_t* base, uint32_t op) {
  const uint32_t step = StackItem(base, op + 0x1C, 0), frame = Load(base, kFrame);
  if (!Readable(base, step, 0x2C) || !Readable(base, frame, 0x18)) return 0;
  const uint32_t slot = Load(base, step + kOpSlot), variables = Load(base, frame + 0x14);
  if (slot > 255 || !Readable(base, variables + 4 * slot, 4)) return 0;
  return Meant(base, Load(base, variables + 4 * slot));
}

// The Skylander's card, scaled to go into the round frame: without its own frame, bottom row first as the game keeps its pictures.
skylanders::alchemy::RgbaImage Portrait(const skylanders::portal::SkylanderInfo* sky) {
  const auto image = sky ? PortraitOf(sky->id, sky->variant) : nullptr;
  if (!image || image->width < 2 || image->height < 2) return {};
  constexpr int size = int(kIcon);
  constexpr float kZoom = 0.86f;  // the card's frame is left out
  skylanders::alchemy::RgbaImage big{size, size, std::vector<uint8_t>(size_t(size) * size * 4)};
  const auto along = [](int at, int length) {
    return std::clamp(((at + 0.5f) / size - 0.5f) * kZoom * length + length / 2.0f - 0.5f, 0.0f, float(length - 1));
  };
  for (int y = 0; y < size; ++y) {
    const float fy = along(y, image->height);
    const int y0 = int(fy), y1 = std::min(y0 + 1, image->height - 1);
    for (int x = 0; x < size; ++x) {
      const float fx = along(x, image->width);
      const int x0 = int(fx), x1 = std::min(x0 + 1, image->width - 1);
      for (int c = 0; c < 4; ++c) {
        const auto at = [&](int px, int py) { return float(image->rgba[(size_t(py) * image->width + px) * 4 + c]); };
        const float top = at(x0, y0) + (at(x1, y0) - at(x0, y0)) * (fx - x0);
        const float bottom = at(x0, y1) + (at(x1, y1) - at(x0, y1)) * (fx - x0);
        big.pixels[(size_t(y) * size + x) * 4 + c] = uint8_t(top + (bottom - top) * (fy - y0) + 0.5f);
      }
    }
  }
  skylanders::alchemy::FlipVertically(big);
  return big;
}

// The item's own picture with the Skylander in its frame. The key or the card over the edge is on the right side, so the frame's
// right half is taken from its left one.
Picture Framed(const skylanders::alchemy::RgbaImage& own, const skylanders::alchemy::RgbaImage& portrait) {
  constexpr int size = int(kIcon);
  constexpr float kMiddle = 170.5f, kInner = 132, kInsideFrame = 134, kAside = 45;
  skylanders::alchemy::RgbaImage out = own;
  for (int y = 0; y < size; ++y) {
    for (int x = 0; x < size; ++x) {
      const float dx = x + 0.5f - kMiddle, dy = y + 0.5f - kMiddle, r = std::sqrt(dx * dx + dy * dy);
      const size_t to = (size_t(y) * size + x) * 4;
      if (dx > -kAside) {
        const float from_x = -std::min(std::max(std::fabs(dx), kAside), r), from_y = std::copysign(std::sqrt(std::max(0.0f, r * r - from_x * from_x)), dy);
        const int sx = std::clamp(int(kMiddle + from_x), 0, size - 1), sy = std::clamp(int(kMiddle + from_y), 0, size - 1);
        std::memcpy(&out.pixels[to], &own.pixels[(size_t(sy) * size + sx) * 4], 4);
      }
      if (r < kInsideFrame) {
        const float mine = std::min(1.0f, (kInsideFrame - r) / (kInsideFrame - kInner));
        for (int c = 0; c < 3; ++c) out.pixels[to + c] = uint8_t(portrait.pixels[to + c] * mine + out.pixels[to + c] * (1 - mine) + 0.5f);
        out.pixels[to + 3] = std::max(out.pixels[to + 3], uint8_t(255 * mine));
      }
    }
  }
  // Blocks of 4 pixels: the picture's 341 are filled up to 344 with its last row and column.
  constexpr int full = (size + 3) & ~3;
  skylanders::alchemy::RgbaImage padded{full, full, std::vector<uint8_t>(size_t(full) * full * 4)};
  for (int y = 0; y < full; ++y) {
    for (int x = 0; x < full; ++x) {
      const size_t from = (size_t(std::min(y, size - 1)) * size + std::min(x, size - 1)) * 4;
      std::memcpy(&padded.pixels[(size_t(y) * full + x) * 4], &out.pixels[from], 4);
    }
  }
  return skylanders::alchemy::EncodeXenosDxt5(padded, true);
}

// The members of an item (a script structure: its list at +0x18), 0 for one it doesn't have.
uint32_t Member(uint8_t* base, uint32_t item, const char* name) {
  if (!Readable(base, item, 0x1C)) return 0;
  const uint32_t list = Load(base, item + 0x18);
  if (!Readable(base, list, 0x18)) return 0;
  const uint32_t count = Load(base, list + 8), items = Load(base, list + 0x14);
  if (count > 64 || !Readable(base, items, 4 * count)) return 0;
  for (uint32_t k = 0; k < count; ++k) {
    const uint32_t member = Load(base, items + 4 * k);
    if (Readable(base, member, 0x24) && NameIs(base, member + kName, name)) return member;
  }
  return 0;
}

// The memory of an item's picture: its texture stands right behind the sprite. {address, bytes}, {} when a portrait doesn't fit.
std::pair<uint32_t, uint32_t> IconPixels(uint8_t* base, uint32_t icon) {
  const uint32_t sprite = icon ? Load(base, icon + kTarget) : 0;
  if (!Readable(base, sprite, 0x300)) return {};
  for (uint32_t at = sprite + 0xC0; at < sprite + 0x300 - 0x50; at += 4) {
    if (Load(base, at) != kTexture) continue;
    const uint32_t data = Load(base, at + kTextureData);
    if (Load(base, at + kTextureSize) != (kIcon << 16 | kIcon) || !Readable(base, data, 8)) return {};
    // One byte per pixel in rows of 384 and no smaller copies: DXT5, as all three are.
    constexpr uint32_t kBytes = 384 * 384;
    const uint32_t pixels = Load(base, data + 4);
    if ((Load(base, data) & 0xFFFFFF) != kBytes || !Readable(base, pixels, kBytes)) return {};
    return {pixels, kBytes};
  }
  return {};
}

std::string With(std::string text, std::string_view mark, std::string_view value) {
  if (const size_t at = text.find(mark); at != std::string::npos) text.replace(at, mark.size(), value);
  return text;
}

// A text object like `model` with our line; the game counts who uses it, and it is never let go. `which`: its place in our memory.
uint32_t Text(uint8_t* base, uint32_t model, size_t which, std::string_view text) {
  const uint32_t at = g_texts + uint32_t(which * (kTextSize + 8 + (kLine + 1) * 2)), chars = at + kTextSize + 8;
  std::memcpy(base + at, base + model, kTextSize);
  Store(base, at + 4, (Load(base, model + 4) & 0xFFFF0000u) | 0x1000);
  Store(base, at + kTextChars, chars);
  size_t out = 0;
  for (size_t k = 0; k < text.size() && out < kLine; ++out) {
    const uint8_t c = uint8_t(text[k]);
    uint32_t code = c;
    size_t more = 0;
    if (c >= 0xE0) {
      code = c & 0x0F, more = 2;
    } else if (c >= 0xC0) {
      code = c & 0x1F, more = 1;
    }
    for (++k; more > 0 && k < text.size(); --more, ++k) code = code << 6 | (uint8_t(text[k]) & 0x3F);
    rex::memory::store_and_swap<uint16_t>(base + chars + 2 * out, uint16_t(code));
  }
  rex::memory::store_and_swap<uint16_t>(base + chars + 2 * out, 0);
  return at;
}

// Makes `item` a card of the run's ware, true when it fits.
bool Dress(uint8_t* base, uint32_t item, size_t ware) {
  const uint32_t name = Member(base, item, "name"), text = Member(base, item, "description"), cost = Member(base, item, "cost"),
                 icon = Member(base, item, "icon"), image = Member(base, item, "image"),
                 bought = Member(base, item, "item purchase macro"), check = Member(base, item, "item check macro");
  if (!name || !text || !cost || !icon || !bought || !check || (image && Load(base, image + kTarget))) return false;
  const uint32_t name_text = Load(base, name + kTarget), more_text = Load(base, text + kTarget);
  if (!Readable(base, name_text, kTextSize) || Load(base, name_text) != kText || !Readable(base, more_text, kTextSize) ||
      Load(base, more_text) != kText) {
    return false;
  }
  const auto [pixels, bytes] = IconPixels(base, icon);
  if (!pixels) return false;
  if (!g_texts) {
    g_texts = rex::system::kernel_state()->memory()->SystemHeapAlloc(
        uint32_t(2 * skylanders::portal::run::kShopSize * (kTextSize + 8 + (kLine + 1) * 2)));
    if (!g_texts) return false;
  }
  Offer offer;
  offer.item = item;
  offer.skylander = g_wares[ware];
  const auto* sky = skylanders::menu_draw::FigureOfCharacter(offer.skylander);
  std::string line = skylanders::menu_draw::GermanText()
                         ? "Element %e. Schlie\xC3\x9Ft sich f\xC3\xBCr %c M\xC3\xBCnzen deinem Durchlauf an."
                         : "%e Skylander. Joins your run for %c coins.";
  line = With(line, "%e", sky ? skylanders::menu_draw::ElementWord(skylanders::portal::FigureElement(*sky)) : "?");
  line = With(line, "%c", std::to_string(skylanders::portal::run::kShopPrice));
  const auto change = [&](uint32_t at, uint32_t to) {
    offer.changed.push_back({at, Load(base, at), to});
    Store(base, at, to);
  };
  change(name + kTarget, Text(base, name_text, 2 * ware, offer.skylander));
  change(text + kTarget, Text(base, more_text, 2 * ware + 1, line));
  change(cost + kNumber, skylanders::portal::run::kShopPrice);
  change(bought + kTarget, 0);
  change(check + kTarget, 0);
  if (g_pictures.size() > ware && g_pictures[ware].valid()) {
    offer.own.assign(base + pixels, base + pixels + bytes);
    const auto portrait = g_pictures[ware].get();
    const auto own = skylanders::alchemy::DecodeXenosDxt(offer.own.data(), offer.own.size(), int(kIcon), int(kIcon),
                                                         skylanders::alchemy::Dxt::kDxt5, true);
    if (own && portrait.width == int(kIcon)) offer.portrait = Framed(*own, portrait);
  }
  if (offer.portrait.size() == bytes) {
    offer.pixels = pixels;
    std::memcpy(base + pixels, offer.portrait.data(), bytes);
  } else {
    REXLOG_WARN("Shop: no portrait of {}", offer.skylander);
  }
  REXLOG_INFO("Shop: {} on a card of the game's shop (item {:08X}, picture {:08X})", offer.skylander, item, pixels);
  g_offers.push_back(std::move(offer));
  return true;
}

// Whether the menu shows this item.
bool Shown(uint8_t* base, uint32_t item) {
  for (const Offer& offer : g_offers) {
    if (offer.item == item) return !offer.sold;
  }
  return g_offers.size() < g_wares.size() && Dress(base, item, g_offers.size());
}

// The items as the game had them, where nobody else has changed them since: their memory may be gone with the menu.
void Undress(uint8_t* base) {
  for (const Offer& offer : g_offers) {
    for (const auto& [at, was, ours] : offer.changed) {
      if (Readable(base, at, 4) && Load(base, at) == ours) Store(base, at, was);
    }
    if (offer.pixels && Readable(base, offer.pixels, uint32_t(offer.own.size())) &&
        std::memcmp(base + offer.pixels, offer.portrait.data(), offer.portrait.size()) == 0) {
      std::memcpy(base + offer.pixels, offer.own.data(), offer.own.size());
    }
  }
  g_offers.clear();
}

void Close(uint8_t* base, const char* why) {
  if (g_step == Step::kClosed) return;
  REXLOG_INFO("Shop: the game's shop is closed ({})", why);
  Undress(base);
  g_step = Step::kClosed;
  g_chosen = 0;
  DropPictures();
  run::SellerClosed(g_player, g_visit);
}

// The page of our own instead.
void OpenOwnPage() {
  g_step = Step::kClosed;
  DropPictures();
  run::OpenShopPage(g_player, g_visit);
}

void Buy() {
  for (Offer& offer : g_offers) {
    if (offer.item != g_chosen || offer.sold) continue;
    offer.sold = run::Buy(offer.skylander);
    REXLOG_INFO("Shop: {} {}, {} coins left", offer.skylander, offer.sold ? "bought" : "not bought", run::CurrentChoices().coins);
    return;
  }
  REXLOG_WARN("Shop: a purchase of an item that isn't the run's ({:08X})", g_chosen);
}

}  // namespace

bool StoreOpens(uint8_t* base, uint32_t actor, uint32_t player, uint32_t visit) {
  if (g_step != Step::kClosed) Close(base, "a new visit");
  g_wares.clear();
  DropPictures();
  for (const run::SellerWare& ware : run::SellerWares()) {
    if (g_wares.size() == skylanders::portal::run::kShopSize) break;
    g_wares.push_back(ware.skylander);
    g_pictures.push_back(std::async(std::launch::async, Portrait, skylanders::menu_draw::FigureOfCharacter(ware.skylander)));
  }
  if (g_wares.empty()) return false;
  g_seller = actor;
  g_player = player;
  g_visit = visit;
  g_step = Step::kPressed;
  g_since = g_used = Clock::now();
  return true;
}

void StoreFrame(uint8_t* base, bool hub) {
  if (!hub) {
    Close(base, "the hub is left");
    return;
  }
  if (g_step == Step::kClosed) return;
  const auto now = Clock::now();
  if (now - g_used > std::chrono::seconds(5)) {
    g_used = now;
    run::SellerUsed(g_player, g_visit);
  }
  if (g_offers.empty() && now - g_since > std::chrono::seconds(20)) Close(base, "it did not open");
}

uint32_t StoreVisitor() { return g_step == Step::kClosed ? 0 : 1u << g_player; }

bool StoreUses(uint8_t* base, uint32_t op) {
  if (g_step == Step::kClosed) return false;
  if (g_step == Step::kOpen) {
    if (!g_offers.empty() && UsesMacro(base, op, "Store UI - Clear Store UI")) Close(base, "by the player");
    return false;
  }
  if (Load(base, kRunning) != g_seller) return false;
  const uint32_t position = Load(base, kPosition), after = position + rex::memory::load_and_swap<uint16_t>(base + op + kSkip);
  if (g_step == Step::kAsking) {
    if (UsesMacro(base, op, "Set Save Param")) {
      Store(base, kPosition, after);
      return true;
    }
    if (UsesMacro(base, op, "System - Store UI - Show Menu")) {
      g_step = Step::kOpen;
      REXLOG_INFO("Shop: the game's shop opens for player {}, {} ware(s), {} coins", g_player + 1, g_wares.size(),
                  run::CurrentChoices().coins);
    }
    return false;
  }
  // The seller's script, right after the press: on to the loop that opens the menu.
  const Ops ops = Running(base);
  uint32_t loop = 0;
  for (uint32_t k = position; k < ops.count; ++k) {
    const uint32_t next = OpAt(base, ops, k);
    if (!Readable(base, next, 0x40)) continue;
    if (Load(base, next) == kLoopOp) loop = k;
    if (!loop || Load(base, next) != kUseOp || !UsesMacro(base, next, "System - Store UI - Show Menu")) continue;
    REXLOG_INFO("Shop: the seller's script goes on at {} instead of {}", loop, position);
    g_step = Step::kAsking;
    Store(base, kPosition, loop);
    return true;
  }
  REXLOG_WARN("Shop: the seller's script opens no menu, the page of our own opens");
  Store(base, kPosition, after);
  OpenOwnPage();
  return true;
}

void StoreChecked(PPCContext& ctx, uint8_t* base, uint32_t op, uint32_t before) {
  if (g_step == Step::kAsking) {
    if (Load(base, kRunning) == g_seller && PathOf(base, op) == Asks::kAccepted) Store(base, kPosition, before);
    return;
  }
  if (g_step != Step::kOpen) return;
  const Asks asks = PathOf(base, op);
  if (asks != Asks::kSet && asks != Asks::kVal) return;
  const Ops ops = Running(base);
  if (!before || OpAt(base, ops, before - 1) != op) return;
  // The menu looks at `val` too, against the price, right after it asked for the money. Only the save macro has its look at `set`
  // three ops before.
  if (asks == Asks::kVal) {
    const uint32_t set = before > 4 ? OpAt(base, ops, before - 4) : 0;
    if (!Readable(base, set, 0x24) || PathOf(base, set) != Asks::kSet) return;
  }
  const uint32_t yes = before;
  // The macro's own parameters stand right before: all macros of a level share one long list.
  const uint32_t about = Meant(base, ParameterNamed(ctx, base, ops, before > kFromParameters ? before - kFromParameters : 0, before, "save param"));
  if (!about || !NameIs(base, about + kName, "pp_Money")) return;
  if (asks == Asks::kSet) {
    if (Load(base, kPosition) != yes) return;  // it is to be written
    const uint32_t money = ParameterNamed(ctx, base, ops, 0, before, "return value");
    if (!money) return;
    const uint32_t coins = run::CurrentChoices().coins;
    static bool told = false;
    if (!told) REXLOG_INFO("Shop: the purse has {} coins (the toy's {:08X})", coins, Load(base, money + kNumber));
    told = true;
    Store(base, money + kNumber, coins);
    return;
  }
  // The menu writes the coins less the price. Anything else is another player's gold meanwhile, reckoned from the coins the
  // get above answered: not a purchase, and not to be written either.
  const uint32_t val = Meant(base, ParameterNamed(ctx, base, ops, before > kFromParameters ? before - kFromParameters : 0, before, "val"));
  const uint32_t number = val ? Load(base, val + kNumber) : 0;
  const int32_t left = int32_t(run::CurrentChoices().coins) - int32_t(skylanders::portal::run::kShopPrice);
  if (val && int32_t(number) != left && std::bit_cast<float>(number) != float(left)) {
    REXLOG_INFO("Shop: {:08X} to be saved as gold is no purchase ({} would be), left out", number, left);
  } else {
    if (!val) REXLOG_WARN("Shop: the value to be saved was not found, taken for the purchase");
    Buy();
  }
  Store(base, kPosition, yes);  // "the value is there already": nothing is written
}

}  // namespace trapteamrecomp

// The scripts' check of a reference. The menu's scripts look at an item before they work with it (`store item def`): the last one
// before the money goes is the one that is bought. And where the menu's cards are made it is decided here who gets one.
REX_HOOK_RAW(sub_8227A830) {
  using namespace trapteamrecomp;
  const uint32_t op = ctx.r3.u32;
  const Asks asks = g_step == Step::kOpen ? PathOf(base, op) : Asks::kOther;
  if (asks == Asks::kItem) {
    // A card of the menu; the item it was made of is what the question gets along (`additional data to add to confirm page`).
    const uint32_t card = LocalMeant(base, op), extra = card ? Member(base, card, "confirm prompt extra") : 0;
    if (const uint32_t item = extra ? Meant(base, Load(base, extra + kTarget)) : 0) g_chosen = item;
  }
  if (asks != Asks::kHasCheck) return __imp__sub_8227A830(ctx, base);
  const uint32_t item = LocalMeant(base, op), before = Load(base, kPosition);
  const bool shown = item && Shown(base, item);
  __imp__sub_8227A830(ctx, base);
  const Ops ops = Running(base);
  if (OpAt(base, ops, before - 1) != op) return;
  const uint32_t card = before + rex::memory::load_and_swap<uint16_t>(base + op + kSkip);  // as for an item without a check macro
  if (shown) {
    Store(base, kPosition, card);
    return;
  }
  // As after a check macro that says so: the op behind `check unavailable > 0`.
  for (uint32_t k = before; k < card; ++k) {
    const uint32_t check = OpAt(base, ops, k), step = Readable(base, check, 0x24) ? StackItem(base, check + 0x1C, 0) : 0;
    if (step && Load(base, check) == kCheckOp && Readable(base, step, 0x2C) && NameIs(base, step + kOpName, "unavailable")) {
      Store(base, kPosition, k + 1);
      return;
    }
  }
  REXLOG_WARN("Shop: an item that isn't the run's stays in the menu ({:08X})", item);
}
