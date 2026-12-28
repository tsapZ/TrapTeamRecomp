// Opens the portal menu when the game asks a player for a Skylander.
//
// Like Giants (GiantsRecomp src/game/portal_prompt_watch.cpp), this game runs its portal screens
// from a game script, and its script variables are ScriptReference objects: here vtable
// 0x821095A8, +8 the name, +0x1C the value. Unlike Giants' "portal error string", which stays 0 at
// this game's first prompt, the variable that says it is "player state macro": it exists while the
// portal UI runs a player's state machine ("Portal - UI - Player State Macro") and holds the state,
// whose name (+8 of the value) is "Player State - Need Toy" while the game waits for a Skylander.
// In play the variable is gone (its memory holds other variables). Found 2026-10-21 by comparing
// guest memory snapshots of the script heap (input script `save`, B6000000 + 64 MB) at the prompt
// in two runs and in play: the object was at 0xB6B9F5DC in both prompt snapshots.
// Names are pooled strings, and the pointers to them are tagged: the string's address + 1 (seen
// on every name, "player state macro" at 0xB7842BF2 is referenced as 0xB7842BF3).
//
// The variable only lives while the prompt is up, so it is looked for by a scan of the physical
// heap (class and name) every half second until it is found, and checked again on every poll.
// Polling instead of a mid-asm hook keeps the generated code untouched and costs a few guest reads
// every 30 ms. It only reads.
//
// The variable doesn't say whose prompt it is: at player 2's (player 1 playing, player 2 pressing
// A) the game makes a second one with the same state, and both point to the same state object
// (2026-10-21). The menu therefore opens for the first player without a Skylander on the emulated
// portal (skylanders::AutoOpenPortalMenuForPlayerWithoutFigure), the order in which the game itself
// hands figures to players: player 1 at the first prompt, player 2 while player 1 plays.
//
// The same variable tells when the game is busy with a figure change, for the portal menu's magic
// items (skylanders::SetGameBusyProvider): after a figure arrives the state goes from "Need Toy" to
// "Player State - Clear" for the Skylander's arrival (about 7 s in the logs of 2026-10-21: placed
// at 10.6 s, "Clear" at 11.0 s, the variable gone at 18.2 s), and the variable goes away when the
// player is back in play. So the game counts as busy while the variable has a state.
//
// The "too many" screens ("Es befinden sich zu viele Skylander / Magische Objekte auf dem
// Traptanium Portal") open the portal check, as in the other games. Giants' "portal error string"
// exists here too but stays 0 on them; the variable that says it is "portal state - tag state"
// (a ScriptReference like the other, at 0xB6BC17FC in the runs of 2026-10-23), 0 in play and on
// such a screen the tag state, an object named after it (+8): "too many minions" for a second
// Skylander of one player, "too many items" for a second magic item. Found 2026-10-23 by comparing
// the script heap's variables (input script `save`, B6000000 + 64 MB) in play, with a second
// Skylander and with a second magic item on the emulated portal (blank figure files); "cur mode"
// went from "world" to "portal tag error" at the same time. The script's other tag states, the
// objects next to these: "too many minions P1" / "P2", "too many traps", "too many tags", "tag
// error", "tag not usable", "data mismatch" (kTagErrors; only the two measured).
//
// The trap request ("Stecke eine Wasser-Falle ins Portal", to catch a beaten villain) is the same
// player state variable with the state "Player State - Vault Capture", from the request until the
// trap is on ("Player State - Clear" then). Found 2026-10-25 in the owner's capture with a trace of
// every script variable about traps, villains and the mode (the villain in "trapping monster
// definition", e.g. "009 - tutorial ally"; "cur mode" went "world to portal" -> "idle"). The menu
// opens on the traps then without lifting the Skylander (skylanders::
// AutoOpenPortalMenuForCompanion): opened with the button it lifted the Skylander, the game
// switched to "Need Toy" and forgot the request, and the trap that went on afterwards only caught
// the villain when the game asked again (TrapTeamRecomp #12).
//
// Which element's trap it wants: the script variable "trapping monster definition" holds the
// villain to catch, an object named "<villain number> - <name>" ("009 - tutorial ally" in the
// owner's capture of 2026-10-25, where the game asked for a water trap). The number is the
// villain's id as the traps keep it (skylanders-portal trap_villain.h: 9 Gulper, whose trap is toy
// 211, Water), so the menu opens on that element's traps. The variable lives at the request only
// (at 0xBBBC63DC in that capture); without it the menu opens on the traps as a whole.
//
// In the story levels a beaten villain's trap request is another script ("Portal - Trap - Capture
// Sequence"), without a player state: "Put a Life Trap in the portal to trap this Villain." stands
// over the caged villain, and B lets it go at once, with no second question. Until 0.10.0-beta.8 the
// menu knew nothing of it: a player opened it by hand, its pause (Start) did nothing there, and the
// B it presses on closing let every villain go (Core of Light #249). The variable for it is
// "decision cycle moodbox", the green light pulsing around the picture: it lives only while the
// question stands, and its value names the element, "Defeat_Moodbox_4_DecisionMoment_07_Life(1)".
// Found 2026-12-16 at Sheep Creep in Soda Springs by comparing the script heap before the fight, in
// it, at the question and after it. The ten elements' names are in global.bld; Kaos has none, so his
// request would open the menu on the traps as a whole (not seen yet).
//
// A Skylander out of health: the game's text key for it is "304_PortalError_NeedsRemoval_Minion"
// ("this Skylander needs a break, take it off", in global.bld's portal error keys, as in Giants).
// Giants shows its portal texts through the script variable "portal error string" (its StringInfo,
// +8 the key); this game has the variable too. While it holds a 304 key the portal menu opens, to
// swap the Skylander for another (the owner, 2026-10-25: in every game). It never does here: through a real
// fall the variable stayed empty (measured 2026-12-23, and no player's report has a value either). What says
// it is "cur mode", the script's mode: "world" in play, "object idle - defeated" from the fall on, all the time
// the screen asks to take the Skylander off. Found by comparing every script variable in a fight and on that
// screen. It doesn't say whose Skylander it is; player_health.h does, about 3 s before: the script's list of the
// players whose Skylander is falling. With one player that isn't needed (OnlySkylanderTired).

#include "player_health.h"
#include "portal_prompt_watch.h"
#include "script_vars.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

#include <rex/input/device.h>
#include <rex/logging.h>

#include "dev/where.h"
#include "portal/figure_catalog.h"
#include "portal/figure_info.h"
#include "portal/trap_villain.h"
#include "portal_rex/free_camera.h"
#include "portal_rex/portal_menu.h"

namespace trapteamrecomp {
namespace {

using Clock = std::chrono::steady_clock;

using script::IsVariable;
using script::ValueName;

constexpr std::string_view kStateVariable = "player state macro";
constexpr std::string_view kNeedToyState = "Player State - Need Toy";
constexpr std::string_view kNeedTrapState = "Player State - Vault Capture";
constexpr std::string_view kTagStateVariable = "portal state - tag state";
constexpr std::string_view kTrappingVariable = "trapping monster definition";
constexpr std::string_view kDecisionVariable = "decision cycle moodbox";
constexpr std::string_view kDecisionValue = "Defeat_Moodbox_4_DecisionMoment";
constexpr std::string_view kErrorVariable = "portal error string";
constexpr std::string_view kModeVariable = "cur mode";
constexpr std::string_view kDefeatedMode = "object idle - defeated";
constexpr std::string_view kNeedsBreakKey = "304_";
constexpr std::string_view kWantedBackKey = "301_";
// How long the trap request may wait for the villain's variable before the menu opens without it.
constexpr auto kTrapElementWait = std::chrono::milliseconds(1200);

// The portal check's reasons (Swap Force's EMagicMomentReason values, which the library uses).
constexpr uint32_t kCheckReasonOther = 0;
constexpr uint32_t kCheckReasonTooManySkylanders = 1;
constexpr uint32_t kCheckReasonTooManyItems = 2;

struct TagError {
  std::string_view state_prefix;
  uint32_t reason;
};
// The tag states that are a "too many" or figure error screen, by their name's start.
constexpr TagError kTagErrors[] = {
    {"too many minions", kCheckReasonTooManySkylanders},  // measured; also "... P1", "... P2"
    {"too many items", kCheckReasonTooManyItems},         // measured
    {"too many traps", kCheckReasonOther},
    {"too many tags", kCheckReasonOther},
    {"tag error", kCheckReasonOther},
    {"tag not usable", kCheckReasonOther},
    {"data mismatch", kCheckReasonOther},
};
// The error screen must stay this long before the portal check opens, and if it was closed with
// the error still up, it comes back after a while.
constexpr auto kErrorDelay = std::chrono::milliseconds(400);
constexpr auto kErrorRepeat = std::chrono::seconds(8);
constexpr auto kRescanInterval = std::chrono::milliseconds(500);
// While only the trap question's variable is missing, which is so for all of a level but the captures.
// It is there 5 s before the question stands (the villain's fall and the cage come first).
constexpr auto kDecisionRescanInterval = std::chrono::milliseconds(2000);
// How long the game must keep waiting before the menu opens, so it comes up with the prompt
// rather than during a one-frame flicker.
constexpr auto kOpenDelay = std::chrono::milliseconds(100);
// How long the menu the rest screen opened stays after it: the "Need Toy" state that follows is found by a search twice a
// second. Closing it in between would put a Skylander that was lifted for the choice (portal_menu_take_off) back on, and
// the game would show the rest screen again.
constexpr auto kRestHold = std::chrono::milliseconds(1500);

std::thread g_thread;
std::atomic<bool> g_stop{false};
std::atomic<bool> g_busy{false};  // the player state variable had a state at the last poll

// Which players' Skylanders fell, for the rest screen that comes about 3 s later. UI thread only.
struct Fallen {
  uint32_t user;
  uint16_t toy;
  Clock::time_point when;
};
std::vector<Fallen> g_fallen;
uint32_t g_fallen_visit = 0;  // dev::LevelVisits then: in a new level everybody is well again
// Two falls further apart than this don't share a rest screen: an older one left here is over.
constexpr auto kSameRest = std::chrono::seconds(10);

bool HasToy(uint32_t user, uint32_t toy) {
  const std::vector<uint16_t> toys = skylanders::ToysOfPlayer(user);
  return std::find(toys.begin(), toys.end(), toy) != toys.end();
}

// Every player with a Skylander on the software portal. UI thread only.
std::vector<uint32_t> UsersWithSkylander() {
  std::vector<uint32_t> users;
  for (uint32_t user = 0; user < rex::input::kMaxGuestUsers; ++user) {
    if (!skylanders::ToysOfPlayer(user).empty()) users.push_back(user);
  }
  return users;
}

// The player whose Skylander the game says fell, by the toy; the game's player number decides only between two with the
// same toy (nothing shows yet that it is always the menu's). Nobody when no one has that toy on: a wrong mark would take
// a Skylander out of a Nuzlocke run for good. UI thread only.
std::optional<uint32_t> UserOfFall(const PlayerHealth& fell) {
  std::vector<uint32_t> fits;
  for (const uint32_t user : UsersWithSkylander()) {
    if (HasToy(user, fell.toy)) fits.push_back(user);
  }
  if (fits.size() == 1) return fits.front();
  for (const uint32_t user : fits) {
    if (user == fell.player) return user;
  }
  return std::nullopt;
}

// A Skylander fell just now and still lies on the portal: with several players it is marked at once, so no quick swap
// gets around it. One player's is marked at the rest screen, as ever.
void NoteFall(const PlayerHealth& fell) {
  skylanders::CallInMenuThread([fell] {
    const uint32_t visit = skylanders::dev::LevelVisits();
    const auto now = Clock::now();
    std::erase_if(g_fallen, [&](const Fallen& f) { return visit != g_fallen_visit || now - f.when > kSameRest; });
    g_fallen_visit = visit;
    if (UsersWithSkylander().size() < 2) return;
    const std::optional<uint32_t> user = UserOfFall(fell);
    if (!user) {
      REXLOG_WARN("Portal prompt: toy {} fell, but which player has it on the portal isn't clear (not marked)", fell.toy);
      return;
    }
    REXLOG_INFO("Portal prompt: the one that fell is player {}'s on the portal", *user + 1);
    g_fallen.push_back({*user, uint16_t(fell.toy), now});
    skylanders::PlayerSkylanderTired(*user);
  });
}

// The rest screen is up: the menu of the player whose Skylander fell. After two at once the second player's menu waits in
// the library until the first one closes; if the game changes its screen in between, the next one opens it.
void OpenForFallen() {
  skylanders::CallInMenuThread([] {
    bool known = false;
    if (g_fallen_visit == skylanders::dev::LevelVisits() && UsersWithSkylander().size() > 1) {
      for (const Fallen& fallen : g_fallen) {
        if (!HasToy(fallen.user, fallen.toy)) continue;  // swapped already
        REXLOG_INFO("Portal prompt: the rest screen is for player {} (their menu opens)", fallen.user + 1);
        // Again at each rest screen, as with one player: the same Skylander put on once more was refused, its mark stays.
        skylanders::PlayerSkylanderTired(fallen.user);
        skylanders::AutoOpenPortalMenu(fallen.user);
        known = true;
      }
    }
    if (!known) skylanders::OnlySkylanderTired();  // one player: marks it and opens their menu; several: nobody's
  });
}

bool IsStateVariable(rex::memory::Memory* memory, uint32_t object) {
  return IsVariable(memory, object, kStateVariable);
}

const TagError* FindTagError(const std::string& tag_state) {
  for (const TagError& error : kTagErrors) {
    if (tag_state.starts_with(error.state_prefix)) return &error;
  }
  return nullptr;
}

struct Variables {
  uint32_t state = 0;     // "player state macro"
  uint32_t tag = 0;       // "portal state - tag state"
  uint32_t trapping = 0;  // "trapping monster definition"
  uint32_t error = 0;     // "portal error string"
  uint32_t decision = 0;  // "decision cycle moodbox"
  uint32_t mode = 0;      // "cur mode"
};

// Scans the physical heap for the variables. Takes a few tens of milliseconds.
Variables FindVariables(rex::memory::Memory* memory) {
  const std::vector<uint32_t> found =
      script::FindVariables(memory, {kStateVariable, kTagStateVariable, kTrappingVariable, kErrorVariable,
                                     kDecisionVariable, kModeVariable});
  return {found[0], found[1], found[2], found[3], found[4], found[5]};
}

// The element in a story level's trap question, "Defeat_Moodbox_4_DecisionMoment_07_Life(1)", or kNone.
skylanders::portal::Element DecisionElement(const std::string& value) {
  using skylanders::portal::Element;
  // The game's own order of the elements, as in these names.
  constexpr Element kOrder[] = {Element::kMagic, Element::kWater, Element::kAir,  Element::kUndead, Element::kTech,
                                Element::kFire,  Element::kEarth, Element::kLife, Element::kDark,   Element::kLight};
  const size_t at = kDecisionValue.size();
  if (!value.starts_with(kDecisionValue) || value.size() < at + 3 || value[at] != '_') return Element::kNone;
  const int tens = value[at + 1] - '0', ones = value[at + 2] - '0';
  if (tens < 0 || tens > 9 || ones < 0 || ones > 9) return Element::kNone;
  const size_t index = size_t(tens * 10 + ones);
  return index < std::size(kOrder) ? kOrder[index] : Element::kNone;
}

// The element of the trap the game asks for, from the villain to catch, or kNone. The tutorial's
// is "009 - tutorial ally" (villain 9, Gulper, a water trap); the villain vault's are 1000 plus the
// villain ("1020 - sheep": 20, Sheep Creep, a life trap; measured 2026-10-27, the owner's route),
// so the thousands go.
skylanders::portal::Element TrapElementWanted(rex::memory::Memory* memory, uint32_t trapping) {
  namespace portal = skylanders::portal;
  if (!trapping) return portal::Element::kNone;
  const std::string name = ValueName(memory, trapping);
  int id = 0;
  size_t digits = 0;
  while (digits < name.size() && digits < 4 && name[digits] >= '0' && name[digits] <= '9') {
    id = id * 10 + (name[digits] - '0');
    ++digits;
  }
  id %= 1000;
  if (!digits || id <= 0 || id > 255) return portal::Element::kNone;
  const portal::TrapVillain* villain = portal::FindTrapVillain(uint8_t(id), false);
  if (!villain) return portal::Element::kNone;
  for (const portal::SkylanderInfo& sky : portal::AllSkylanders()) {
    if (sky.id == villain->trap_id && sky.category == "Traps") {
      REXLOG_INFO("Portal prompt: the trap is for \"{}\" ({}): {} trap", name, villain->name,
                  portal::ElementName(portal::TrapElement(sky)));
      return portal::TrapElement(sky);
    }
  }
  return portal::Element::kNone;
}

void Watch(rex::memory::Memory* memory) {
  Variables vars;
  std::optional<Clock::time_point> last_scan;
  std::string last_state, last_tag, last_error;
  std::optional<uint32_t> waiting_for;  // player whose prompt is up
  Clock::time_point since{};
  bool opened = false;
  bool trap_request = false, trap_opened = false;
  Clock::time_point trap_since{};
  std::string last_trapping, last_decision;
  bool defeated = false;  // the screen that asks to take the fallen Skylander off
  bool asked_defeated = false;  // the request waited for now is that screen's
  std::chrono::steady_clock::time_point rest_seen{};
  bool decision_up = false;  // a story level's trap question stands
  skylanders::portal::Element decision_element = skylanders::portal::Element::kNone;
  std::optional<Clock::time_point> error_since, check_shown;
  FallWatch falls;
  while (!g_stop.load()) {
    const auto now = Clock::now();
    if (vars.state && !IsStateVariable(memory, vars.state)) vars.state = 0;
    if (vars.tag && !IsVariable(memory, vars.tag, kTagStateVariable)) vars.tag = 0;
    if (vars.trapping && !IsVariable(memory, vars.trapping, kTrappingVariable)) vars.trapping = 0;
    if (vars.error && !IsVariable(memory, vars.error, kErrorVariable)) vars.error = 0;
    if (vars.decision && !IsVariable(memory, vars.decision, kDecisionVariable)) vars.decision = 0;
    if (vars.mode && !IsVariable(memory, vars.mode, kModeVariable)) vars.mode = 0;
    const bool soon =
        !vars.state || !vars.tag || !vars.error || !vars.mode || (trap_request && !vars.trapping);
    if ((soon || !vars.decision) &&
        (!last_scan || now - *last_scan >= (soon ? kRescanInterval : kDecisionRescanInterval))) {
      const Variables found = FindVariables(memory);
      last_scan = now;
      if (!vars.state && found.state) {
        vars.state = found.state;
        REXLOG_INFO("Portal prompt: the player state variable is at {:08X}", vars.state);
      }
      if (!vars.tag && found.tag) {
        vars.tag = found.tag;
        REXLOG_INFO("Portal prompt: the tag state variable is at {:08X}", vars.tag);
      }
      if (!vars.trapping && found.trapping) {
        vars.trapping = found.trapping;
        REXLOG_INFO("Portal prompt: the trapping variable is at {:08X}", vars.trapping);
      }
      if (!vars.error && found.error) {
        vars.error = found.error;
        REXLOG_INFO("Portal prompt: the portal error variable is at {:08X}", vars.error);
      }
      if (!vars.decision && found.decision) {
        vars.decision = found.decision;
        REXLOG_INFO("Portal prompt: the trap question's variable is at {:08X}", vars.decision);
      }
      if (!vars.mode && found.mode) {
        vars.mode = found.mode;
        REXLOG_INFO("Portal prompt: the mode variable is at {:08X}", vars.mode);
      }
    }
    if (vars.mode) falls.Poll(memory, NoteFall);  // once the script's data is there
    const bool was_defeated = defeated;
    defeated = vars.mode && ValueName(memory, vars.mode) == kDefeatedMode;
    if (defeated != was_defeated) {
      REXLOG_INFO("Portal prompt: {}", defeated ? "a Skylander fell and has to rest" : "the rest screen is gone");
    }
    const std::string state = vars.state ? ValueName(memory, vars.state) : std::string();
    if (state != last_state) {
      REXLOG_INFO("Portal prompt: player state \"{}\"", state);
      last_state = state;
    }
    // The villain to catch, logged when it changes (which villain names the traps' elements, #12).
    const std::string trapping = vars.trapping ? ValueName(memory, vars.trapping) : std::string();
    if (trapping != last_trapping) {
      REXLOG_INFO("Portal prompt: trapping monster definition \"{}\"", trapping);
      last_trapping = trapping;
    }
    // A story level's trap question: up from the first mood box seen until the variable is gone (the value may change
    // while the light pulses).
    const std::string decision = vars.decision ? ValueName(memory, vars.decision) : std::string();
    if (decision != last_decision) {
      REXLOG_INFO("Portal prompt: trap question \"{}\"", decision);
      last_decision = decision;
    }
    if (!vars.decision) {
      decision_up = false;
      decision_element = skylanders::portal::Element::kNone;
    } else if (decision.starts_with(kDecisionValue)) {
      decision_up = true;
      if (const auto element = DecisionElement(decision); element != skylanders::portal::Element::kNone) {
        decision_element = element;
      }
    }
    const std::string tag = vars.tag ? ValueName(memory, vars.tag) : std::string();
    if (tag != last_tag) {
      REXLOG_INFO("Portal prompt: tag state \"{}\"", tag);
      last_tag = tag;
    }
    if (const TagError* error = FindTagError(tag)) {
      if (!error_since) error_since = now;
      if (now - *error_since >= kErrorDelay && (!check_shown || now - *check_shown >= kErrorRepeat)) {
        REXLOG_INFO("Portal prompt: the game shows \"{}\", opening the portal check", tag);
        skylanders::ShowPortalCheck(error->reason);
        check_shown = now;
      }
    } else if (error_since) {
      if (check_shown) skylanders::ClosePortalCheck();
      error_since.reset();
      check_shown.reset();
    }
    const std::string error_key = vars.error ? ValueName(memory, vars.error) : std::string();
    if (error_key != last_error) {
      REXLOG_INFO("Portal prompt: portal error \"{}\"", error_key);
      if (error_key.starts_with(kNeedsBreakKey)) skylanders::PlayerSkylanderTired(0);
      // "Put the Skylander back on the portal" (301_PortalError_ToyMissing, measured in Giants: a
      // figure taken off in a shop or a talk is wanted back and no other is taken): the menu says
      // which one and puts it back. Not measured here yet; player 1's, as above.
      if (error_key.starts_with(kWantedBackKey)) skylanders::PlayerSkylanderWantedBack(0);
      last_error = error_key;
    }
    g_busy.store(!state.empty());
    skylanders::free_camera::HoldForScene(!state.empty());
    std::optional<uint32_t> player;
    if (state == kNeedToyState || error_key.starts_with(kNeedsBreakKey) || defeated) player = 0;
    if (defeated) rest_seen = now;
    const bool held = !player && waiting_for && asked_defeated && now - rest_seen < kRestHold;
    if (held) player = waiting_for;
    if (player != waiting_for) {
      if (waiting_for && opened) skylanders::CloseAutoOpenedPortalMenu();
      waiting_for = player;
      since = now;
      opened = false;
    } else if (player && !held && defeated != asked_defeated) {  // from the rest screen to "Need Toy", or back
      since = now;
      opened = false;
    }
    if (!held) asked_defeated = defeated;
    if (waiting_for && !held && !opened && now - since >= kOpenDelay) {
      if (defeated) {
        OpenForFallen();
      } else if (error_key.starts_with(kNeedsBreakKey)) {
        // The tired Skylander is still on the portal: player 1's menu, to swap it.
        REXLOG_INFO("Portal prompt: a Skylander needs a break (the menu opens for player 1)");
        skylanders::AutoOpenPortalMenu(0);
      } else {
        REXLOG_INFO("Portal prompt: the game asks for a Skylander (the menu opens for the first "
                    "player without one)");
        skylanders::AutoOpenPortalMenuForPlayerWithoutFigure();
      }
      opened = true;
    }
    // The trap request: the menu on the traps, the Skylander stays on. The trap is shared, so the
    // menu is player 1's; the element row is the player's to pick (the game's text names it).
    const bool trap_wanted = state == kNeedTrapState || decision_up;
    if (trap_wanted != trap_request) {
      trap_request = trap_wanted;
      trap_since = now;
      trap_opened = false;
      // At once, the menu only below (its element takes up to 1.2 s): a menu the player opened before that pressed Start
      // and B as its pause and held the chosen trap back for up to 10 s, as this request counts as busy (Core of Light
      // #249, villains let go at every trap).
      if (trap_wanted) skylanders::CompanionRequestNoticed();
      if (!trap_wanted) skylanders::CompanionRequestEnded();
    }
    // On the requested element's traps: once the villain is known, or after a moment without it.
    if (trap_request && !trap_opened && now - trap_since >= kOpenDelay) {
      const skylanders::portal::Element element =
          decision_up ? decision_element : TrapElementWanted(memory, vars.trapping);
      if (element != skylanders::portal::Element::kNone || now - trap_since >= kTrapElementWait) {
        if (element == skylanders::portal::Element::kNone) {
          REXLOG_INFO("Portal prompt: no element from the trapping variable at {:08X} (\"{}\") or the question \"{}\"",
                      vars.trapping, trapping, decision);
        }
        REXLOG_INFO("Portal prompt: the game asks for a trap (the menu opens on the traps)");
        skylanders::AutoOpenPortalMenuForCompanion(0, element);
        trap_opened = true;
      }
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(30));
  }
}

}  // namespace

void StartPortalPromptWatch(rex::memory::Memory* memory) {
  if (!memory || g_thread.joinable()) return;
  g_stop.store(false);
  g_thread = std::thread(Watch, memory);
}

void StopPortalPromptWatch() {
  g_stop.store(true);
  if (g_thread.joinable()) g_thread.join();
}

bool PortalPromptActive() { return g_busy.load(); }

}  // namespace trapteamrecomp
