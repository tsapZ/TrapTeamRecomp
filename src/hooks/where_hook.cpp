// Where the player is, for problem reports (skylanders-portal dev/where.h).
//
// The level: the level file the game opened last (rom\level: Level_*, Arena_Challenge_*,
// Challenge_Level_*, Horde_Level_*, Title; not the hub's Lighting and Music parts, the arena meshes
// or ROP_GlobalIncludes, which load beside a level). The game asks for them in lower case; the
// names are spelled as on the disc.
//
// The player: the static word 0x82894490 holds an object whose +0x50 points at the one with the
// player's position at +0xAC (x, y, z, z up). Found 2026-10-29 from memory snapshots in the Academy
// while walking ahead and to the side, the same in a fresh run, in Level_301 and back in the hub.
// That object stays over a level change, with the old level's place while the new one loads (the
// new level's file opens while the old one still plays, and the old place even moves a little after
// the loader is done), so a new level's place counts once the player was put at the level's start
// (a jump of more than 20 in one frame; walking is about 0.13) and has been there for 2 s, or after
// 30 s in the level without one (put somewhere else later, a scene's end or a respawn, it gets one
// more line once it has stayed put for 10 s; the chain follows the camera's cuts in a scene), and
// only while the level loader is idle (no script's archive request waiting at 0x8284E6B8, the
// request holder kept at 0x828940D8 with no name at its +8, as the developer kit's level_loaded).
// The title has no player (the chain shows something else there). Read at the start of
// sub_821D3110, the game's per-frame update (it counts the frames).

#include "hooks/where_hook.h"

#include "game/level_frame_cap.h"

#include <cctype>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <mutex>
#include <regex>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include <rex/hook.h>
#include <rex/logging.h>
#include <rex/memory/utils.h>
#include <rex/ppc/context.h>
#include <rex/system/kernel_state.h>
#include <rex/system/xmemory.h>

#include "dev/where.h"
#include "hooks/ball_pull_hook.h"
#include "hooks/save_now_hook.h"
#include "hooks/seller_hook.h"
#include "hooks/gem_mark_hook.h"
#include "hooks/train_fight_hook.h"
#include "portal/save_stars.h"
#include "portal_rex/soul_gems.h"

namespace {

constexpr uint32_t kPlayerGlobal = 0x82894490;
constexpr uint32_t kPlayerLink = 0x50;
constexpr uint32_t kPlayerPosition = 0xAC;
constexpr uint32_t kPendingArchive = 0x8284E6B8;
constexpr uint32_t kHolderPointer = 0x828940D8;

std::unordered_map<std::string, std::string> g_spelling;  // lower case -> as on the disc; set before the game runs

uint32_t Load32(uint8_t* base, uint32_t address) { return rex::memory::load_and_swap<uint32_t>(base + address); }
float LoadFloat(uint8_t* base, uint32_t address) { return rex::memory::load_and_swap<float>(base + address); }
bool GuestPointer(uint32_t v) { return v >= 0x40000000 && v < 0xC0000000; }

// Committed, readable guest memory: the chain is read beside the game's own code, so a word in it
// may point at a page nobody allocated (an object freed while a level changes), and reading that
// would take the game down.
bool Committed(uint32_t address, uint32_t length) {
  auto* memory = rex::system::kernel_state() ? rex::system::kernel_memory() : nullptr;
  auto* heap = memory ? memory->LookupHeap(address) : nullptr;
  rex::memory::HeapAllocationInfo info{};
  if (!heap || !heap->QueryRegionInfo(address, &info)) return false;
  return (info.state & rex::memory::kMemoryAllocationCommit) && (info.protect & rex::memory::kMemoryProtectRead) &&
         uint64_t(address) + length <= uint64_t(info.base_address) + info.region_size;
}
bool Readable(uint32_t address, uint32_t length) { return GuestPointer(address) && Committed(address, length); }

std::string Lower(std::string s) {
  for (char& c : s) c = char(std::tolower(static_cast<unsigned char>(c)));
  return s;
}

// "D:\level\level_301_the_machine.bld" -> "Level_301_The_Machine"; "" for any other file.
std::string LevelOfArchive(std::string_view path) {
  static const std::regex level(
      R"([\\/]level[\\/]((?!level_hub_\d+_(?:lighting|music))(?:level|arena_challenge|challenge_level|horde_level)_[^\\/.]+|title)\.(?:bld|arc)$)",
      std::regex::icase);
  std::cmatch m;
  if (!std::regex_search(path.data(), path.data() + path.size(), m, level)) return {};
  const std::string name = m[1].str();
  const auto it = g_spelling.find(Lower(name));
  return it != g_spelling.end() ? it->second : name;
}

// The Soul Gem movies (skylanders-portal soul_gems.h): movies\soulGem_<toy id>.mov, one per
// Skylander of this game (450 Gusto ... 485 Blackout).
std::string SoulGemOf(std::string_view path) {
  const std::string_view id = skylanders::AfterPrefix(skylanders::FileStem(path, ".mov"), "soulGem_");
  if (id.empty()) return {};
  uint16_t toy = 0;
  const auto [end, error] = std::from_chars(id.data(), id.data() + id.size(), toy);
  if (error != std::errc() || end != id.data() + id.size()) return {};
  const std::string name = skylanders::SkylanderWithId(toy);
  return name.empty() ? "toy " + std::string(id) : name;
}

// The Soul Gems in the slot saves (skylanders-portal soul_gems.h WatchSoulGemSaves): the movie above opens only when
// the player watches the preview, the save always gets the gem. Save_Slot_N.xsg (1004 bytes) is an array of big-endian
// 32-bit words of bits; the game's 'console save params.collection - upgrade tokens' (the Soul Gems) is {36 fields,
// 1 bit each, bit index 122}, and 'System - Save - Collection Get/Set - Champion Token' takes a Skylander's place in
// 'toy data.sky4 character loads' as its field, a list in toy id order 450..485. So the gem of toy t is bit
// 122 + (t - 450): word bit >> 5, mask 1 << (bit & 31). Found 2026-11-29 in a Soda Springs heap snapshot (the dev
// kit's tools) and checked against the owner's pickup of Blades' gem (453: byte 0x0C, 0x20; a story scroll he took
// just before is bit 100, the first of the next collection down).
std::filesystem::path g_user_data;  // set before the game runs

// The profiles' slot files. Runs on the lib's watcher thread: nothing here may throw (a range-for's ++ on a
// directory_iterator does when an entry goes away during the walk, the save backups come and go).
std::vector<std::filesystem::path> SlotFiles() {
  std::vector<std::filesystem::path> out;
  std::error_code ec;
  for (std::filesystem::directory_iterator it(g_user_data, ec), end; !ec && it != end; it.increment(ec)) {
    const auto slots = it->path() / "41560911" / "00000001";
    std::error_code ec2;
    for (int n = 1; n <= 4; ++n) {
      const std::string name = "Save_Slot_" + std::to_string(n);
      const auto file = slots / name / (name + ".xsg");
      if (std::filesystem::is_regular_file(file, ec2)) out.push_back(file);
    }
  }
  return out;
}

constexpr uint32_t kFirstGemToy = 450, kGemCount = 36, kFirstGemBit = 122;
constexpr size_t kSlotSize = 1004;  // every Trap Team slot file (the four on the owner's disc's saves)

// A whole slot (the lib reads again what isn't: a file the game is still writing, or cut off).
bool WholeSlot(std::span<const uint8_t> slot) { return slot.size() == kSlotSize; }

bool GemBit(std::span<const uint8_t> slot, uint32_t toy) {
  const uint32_t bit = kFirstGemBit + (toy - kFirstGemToy);
  const size_t byte = 4 * (bit >> 5) + (3 - ((bit & 31) >> 3));  // big-endian word: its low byte last
  return byte < slot.size() && (slot[byte] >> (bit & 7) & 1) != 0;
}

std::vector<std::string> GemFinds(std::span<const uint8_t> before, std::span<const uint8_t> after) {
  std::vector<std::string> finds;
  // Whole slots only; `before` is empty for a slot that came later (a new game: compared with nothing).
  if (!WholeSlot(after) || (!before.empty() && !WholeSlot(before))) return finds;
  for (uint32_t toy = kFirstGemToy; toy < kFirstGemToy + kGemCount; ++toy) {
    if (GemBit(after, toy) && !GemBit(before, toy)) {
      const std::string name = skylanders::SkylanderWithId(uint16_t(toy));
      finds.push_back(name.empty() ? "toy " + std::to_string(toy) : name);
    }
  }
  return finds;
}

// The game's Soul Gem Skylanders and the ones a slot holds, with no side effects, for Core of Light's overview
// (skylanders-portal CacheSoulGems, CoL #214): the same bits as GemFinds.
std::string GemName(uint32_t toy) {
  const std::string name = skylanders::SkylanderWithId(uint16_t(toy));
  return name.empty() ? "toy " + std::to_string(toy) : name;
}
std::vector<std::string> AllGems() {
  std::vector<std::string> out;
  for (uint32_t toy = kFirstGemToy; toy < kFirstGemToy + kGemCount; ++toy) out.push_back(GemName(toy));
  return out;
}
std::optional<std::vector<std::string>> GemsInSave(const std::filesystem::path&, std::span<const uint8_t> slot) {
  if (!WholeSlot(slot)) return std::nullopt;
  std::vector<std::string> out;
  for (uint32_t toy = kFirstGemToy; toy < kFirstGemToy + kGemCount; ++toy) {
    if (GemBit(slot, toy)) out.push_back(GemName(toy));
  }
  return out;
}

// The last adventure level seen (LastAdventureLevel), written by the frame hook on a level change.
std::mutex g_adventure_mutex;
std::string g_adventure_level;

}  // namespace

namespace trapteamrecomp {

std::string LastAdventureLevel() {
  std::lock_guard lock(g_adventure_mutex);
  return g_adventure_level;
}

void InstallWhere(const std::filesystem::path& game_data_root, const std::filesystem::path& user_data_root) {
  std::error_code ec;
  for (const auto& e : std::filesystem::directory_iterator(game_data_root / "level", ec)) {
    if (e.path().extension() == ".bld") {
      const std::string stem = e.path().stem().string();
      g_spelling[Lower(stem)] = stem;
    }
  }
  skylanders::dev::WatchLevelArchives(&LevelOfArchive);
  skylanders::WatchSoulGems(&SoulGemOf);
  g_user_data = user_data_root;
  // Core of Light's Soul Gem overview reads this file beside the SDK's achievements\ (CoL #214).
  skylanders::CacheSoulGems(user_data_root / "soul_gems" / "41560911.txt", AllGems(), &GemsInSave);
  // The stars of a run's levels come from the save (portal/save_stars.h).
  skylanders::WatchStarSaves(&skylanders::portal::TrapTeamStars);
  skylanders::WatchSoulGemSaves(&SlotFiles, &GemFinds, &WholeSlot);
}

}  // namespace trapteamrecomp

extern "C" void __imp__sub_821D3110(PPCContext& __restrict ctx, uint8_t* base);

REX_HOOK_RAW(sub_821D3110) {
  using Clock = std::chrono::steady_clock;
  // The game's thread only: since when the loader is idle, the level and the place last seen,
  // when it came, whether and when the player was put somewhere since.
  static Clock::time_point idle_since, level_since, jumped_at, moved_logged;
  static bool was_idle = false, jumped = false, have_last = false, moved = false, reported = false;
  static std::string seen_level;
  static float last[3] = {}, told[3] = {};  // the place last seen, the place last told
  const auto now = Clock::now();
  const uint32_t request_holder = Load32(base, kHolderPointer);
  const bool idle = !Load32(base, kPendingArchive) && Readable(request_holder + 8, 4) && !Load32(base, request_holder + 8);
  if (idle && !was_idle) idle_since = now;
  was_idle = idle;
  const std::string level = skylanders::dev::ArchiveLevel();
  if (!level.empty()) {
    if (level != seen_level) {
      seen_level = level;
      trapteamrecomp::CapFrameRateForLevel(level);
      trapteamrecomp::BallPullLevel(level);
      trapteamrecomp::TrainFightLevel(level);
      if (level.rfind("Level_3", 0) == 0) {
        std::lock_guard lock(g_adventure_mutex);
        g_adventure_level = level;
      }
      level_since = now;
      jumped = false;
      reported = false;
    }
    const uint32_t holder = Load32(base, kPlayerGlobal);
    const uint32_t object = Readable(holder + kPlayerLink, 4) ? Load32(base, holder + kPlayerLink) : 0;
    bool player = false;
    float place[3] = {};
    if (Readable(object + kPlayerPosition, 12)) {
      for (int i = 0; i < 3; ++i) place[i] = LoadFloat(base, object + kPlayerPosition + 4 * i);
      if (have_last && std::fabs(place[0] - last[0]) + std::fabs(place[1] - last[1]) + std::fabs(place[2] - last[2]) > 20) {
        jumped = true;
        jumped_at = now;
        // Put somewhere else after the level's place was told (a respawn, a scene's end; a scene's
        // cuts move it every few seconds): one more line once it stays put for 10 s.
        if (reported) moved = true;
      }
      std::memcpy(last, place, sizeof(last));
      have_last = true;
      const bool settled = (jumped && now - jumped_at >= std::chrono::seconds(2)) ||
                           now - level_since >= std::chrono::seconds(30);
      player = settled && idle && now - idle_since >= std::chrono::seconds(2) && level != "Title";
    }
    skylanders::dev::ReportPlace(level, player, place[0], place[1], place[2]);
    if (moved && player && now - jumped_at >= std::chrono::seconds(10) &&
        now - moved_logged >= std::chrono::seconds(10)) {
      moved = false;
      // Back where it was told (a camera's cut and back): nothing new.
      if (std::fabs(place[0] - told[0]) + std::fabs(place[1] - told[1]) + std::fabs(place[2] - told[2]) > 5) {
        moved_logged = now;
        std::memcpy(told, place, sizeof(told));
        skylanders::dev::LogPlace("moved");
      }
    }
    if (player && !reported) {
      reported = true;
      std::memcpy(told, place, sizeof(told));
    }
  }
  // The shop character in the hub (seller_hook.cpp); returns at once without a run that has him.
  trapteamrecomp::SellerFrame(ctx, base, level, idle);
  // Random Soul Gems (run_gem_random): the question mark in the gems and the pickup's message (gem_mark_hook.cpp).
  trapteamrecomp::GemMarkFrame(base);
  // What the figures still have to save (save_now_hook.cpp).
  trapteamrecomp::SaveNowFrame(base, idle);
  // The trolls of Nightmare Express that never jumped (train_fight_hook.cpp); returns at once in any other level.
  trapteamrecomp::TrainFightFrame(base, idle);
  trapteamrecomp::PaceCappedLevel();
  __imp__sub_821D3110(ctx, base);
}

// The same level once more, for what a run counts per level.
//
// sub_821D04C0, once a frame in the main loop: while nothing loads (0x8288B470 is 0) it takes the name at the request holder's +8
// and opens that archive (sub_821CF010), and once it is there it puts -1 in the name's place. Every level comes this way: the
// scripts' "Level - Load - Load to Level" makes the request, and "Portal - Defeat Action", the restart after everybody fell, asks
// it for the present level. So a request for the level the player is in is a new start. sub_821CF010 alone is no sign: figures
// and scenes ask for their archives there too, hence the look at the name. A respawn at a checkpoint and a fall ask for no level.
// Read from the scripts and the code 2026-12-26. Only looks; it counts once the load is done, so a fall of the old level's last
// moment stays in it.
namespace {

constexpr uint32_t kLoading = 0x8288B470;

// The level a request for an archive names (UTF-16; "Level_302_Chompywurm", or with a folder before it), "" for any other
// archive: the figures' and the scenes' go through the same request.
std::string LevelAsked(uint8_t* base, uint32_t name) {
  constexpr size_t kLongest = 128;
  std::string text;
  // Not only where the game's own objects lie: a name in the SDK's system heap is below 0x40000000.
  if (!Committed(name, 2)) return text;
  for (uint32_t at = name; text.size() < kLongest; at += 2) {
    if (!(at & 0xFFF) && !Committed(at, 2)) return {};
    const uint16_t c = rex::memory::load_and_swap<uint16_t>(base + at);
    if (!c) break;
    if (c > ' ' || !text.empty()) text += c < 128 ? char(c) : '?';
  }
  if (text.find('/') == std::string::npos) text = "level/" + text;  // as the game does
  return LevelOfArchive("/" + text + ".bld");
}

// A level is asked for: true when it is the one the player is in.
bool SameLevelAsked(const std::string& level) {
  const std::string now = skylanders::dev::CurrentLevel();
  REXLOG_INFO("Level start: {} asked for, the level is {}", level, now.empty() ? "none" : now);
  return level == now;
}

}  // namespace

extern "C" void __imp__sub_821D04C0(PPCContext& __restrict ctx, uint8_t* base);

REX_HOOK_RAW(sub_821D04C0) {
  static bool again = false;  // the level loading now is the one it was; the game's thread only
  if (!Load32(base, kLoading) && !again) {
    const uint32_t holder = Load32(base, kHolderPointer);
    const uint32_t name = GuestPointer(holder) ? Load32(base, holder + 8) : 0;
    const std::string next = name && name != ~0u ? LevelAsked(base, name) : std::string();
    const bool same = !next.empty() && SameLevelAsked(next);
    __imp__sub_821D04C0(ctx, base);
    again = same && Load32(base, kLoading);  // 0: the game didn't take the request
    return;
  }
  __imp__sub_821D04C0(ctx, base);
  if (again && !Load32(base, kLoading)) {
    again = false;
    skylanders::dev::LevelStartedAgain("asked for once more");
  }
}
