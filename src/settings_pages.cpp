#include "portal_rex/movie_skip.h"
#include "settings_pages.h"

#include "localization.h"

#include <string>
#include <utility>

#include <rex/cvar.h>

#include "portal_rex/achievements_ui.h"
#include "portal_rex/button_prompts.h"
#include "portal_rex/discord_presence.h"
#include "portal_rex/player_menu.h"
#include "portal_rex/settings_schema.h"
#include "portal_rex/mods.h"

namespace trapteamrecomp {
namespace {

using skylanders::Setting;
using skylanders::SettingOption;
using skylanders::SettingsPage;

// UTF-8 is written as escapes, split where a hex digit follows ("n\xC3\xA4" "chsten").

// Resolution scale and present effect together. The FPS are the hub measurements of 2026-10-19
// (#50: 2560x1440 output, RTV, no frame rate limit): scale 1 + FSR 169, scale 2 + CAS 83,
// scale 3 + CAS 40.
Setting PresetSetting() {
  Setting s;
  s.en = "Preset";
  s.de = "Voreinstellung";
  s.help_en =
      "Sets the internal resolution and sharpening together.\n"
      "Performance: the game's own 720p picture, upscaled with FSR. For weaker PCs.\n"
      "Quality (recommended): twice the resolution, sharpened. Sharp on a 1440p screen; on a 4K "
      "screen FSR enlarges it, much faster than Best.\n"
      "Best: three times the resolution, for 4K screens. Needs a strong graphics card.\n"
      "\n"
      "Each step up roughly halves the frame rate.";
  s.help_de =
      "Stellt Aufl\xC3\xB6sung und Sch\xC3\xA4rfe zusammen ein.\n"
      "Leistung: das 720p-Bild des Spiels, mit FSR hochgerechnet. F\xC3\xBCr schw\xC3\xA4" "chere "
      "PCs.\n"
      "Qualit\xC3\xA4t (empfohlen): doppelte Aufl\xC3\xB6sung, nachgesch\xC3\xA4rft. Scharf auf "
      "einem 1440p-Bildschirm; auf einem 4K-Bildschirm vergr\xC3\xB6\xC3\x9F" "ert es FSR, viel "
      "schneller als Beste.\n"
      "Beste: dreifache Aufl\xC3\xB6sung, f\xC3\xBCr 4K-Bildschirme. Braucht eine starke "
      "Grafikkarte.\n"
      "\n"
      "Jede Stufe h\xC3\xB6her halbiert ungef\xC3\xA4hr die Bildrate.";
  s.options = {{"fastest", "Fastest", "Schnellste"},
               {"performance", "Performance", "Leistung"},
               {"quality", "Quality", "Qualit\xC3\xA4t"},
               {"best", "Best", "Beste"}};
  s.restart = true;
  s.current = [] {
    const std::string scale = rex::cvar::GetFlagByName("resolution_scale");
    const std::string effect = rex::cvar::GetFlagByName("present_effect");
    if (scale == "1" && effect == "fsr") return std::string("performance");
    if (scale == "2" && (effect == "cas" || effect == "fsr")) return std::string("quality");
    if (scale == "3" && (effect == "cas" || effect == "fsr")) return std::string("best");
    return std::string();
  };
  s.preset = [](const std::string& value) -> std::vector<std::pair<std::string, std::string>> {
    if (value == "fastest") return {{"resolution_scale", "1"}, {"present_effect", "bilinear"}, {"scene_size", "960x544"}};
    if (value == "performance") return {{"resolution_scale", "1"}, {"present_effect", "fsr"}, {"scene_size", ""}};
    if (value == "best") return {{"resolution_scale", "3"}, {"present_effect", "fsr"}, {"scene_size", "1280x720"}};
    return {{"resolution_scale", "2"}, {"present_effect", "fsr"}, {"scene_size", "1280x720"}};
  };
  // "As on the console" (Core of Light #72): the Xbox 360's picture, its 720p unsharpened without the
  // native 3D picture, 30 FPS, no extra edge smoothing, glow and motion blur as in the game (motion
  // blur where the game has the setting). Another preset after it puts the frame rate back to 60.
  // "Fastest": for graphics built into the processor (measured on an Iris Xe, 2026-12-23: about 1.4 times the frame rate of the
  // Native 3D picture at 1x). The scene is a little smaller than the Xbox 360's 1040x620.
  s.help_en += "\nFastest: for laptops and PCs without a graphics card of their own. A bit softer than on the Xbox 360.";
  s.help_de += "\nSchnellste: f\xC3\xBCr Laptops und PCs ohne eigene Grafikkarte. Etwas weicher als auf der Xbox 360.";
  s.options.push_back({"console", "As on the console", "Wie auf der Konsole"});
  s.help_en += "\nAs on the console: the Xbox 360's 720p picture without sharpening, at 30 FPS.";
  s.help_de += "\nWie auf der Konsole: das 720p-Bild der Xbox 360 ohne Nachsch\xC3\xA4rfen, mit 30 FPS.";
  s.current = [base = s.current] {
    if (rex::cvar::GetFlagByName("resolution_scale") == "1" && rex::cvar::GetFlagByName("present_effect") == "bilinear" &&
        rex::cvar::GetFlagByName("scene_size") == "960x544") {
      return std::string("fastest");
    }
    if (rex::cvar::GetFlagByName("resolution_scale") == "1" && rex::cvar::GetFlagByName("present_effect") == "bilinear" &&
        rex::cvar::GetFlagByName("frame_rate_limit") == "30") {
      return std::string("console");
    }
    return base();
  };
  s.preset = [base = s.preset](const std::string& value) -> std::vector<std::pair<std::string, std::string>> {
    if (value == "console") {
      std::vector<std::pair<std::string, std::string>> look = {
          {"resolution_scale", "1"}, {"present_effect", "bilinear"}, {"scene_size", ""},
          {"frame_rate_limit", "30"}, {"swap_post_effect", "none"},  {"bloom_strength", "1"}};
      if (rex::cvar::GetFlagInfo("motion_blur_strength")) look.push_back({"motion_blur_strength", "1"});
      return look;
    }
    std::vector<std::pair<std::string, std::string>> settings = base(value);
    if (rex::cvar::GetFlagByName("frame_rate_limit") == "30") settings.push_back({"frame_rate_limit", "60"});
    return settings;
  };
  return s;
}

SettingsPage GraphicsPage() {
  SettingsPage page{"Graphics", "Grafik", {}};
  page.settings.push_back(PresetSetting());
  page.settings.push_back(
      {"resolution_scale", "Internal resolution", "Interne Aufl\xC3\xB6sung",
       "How finely the game draws its 3D scenes, as a multiple of its own 1280x720.\n"
       "2x: right for a 1440p screen.\n"
       "3x: right for a 4K screen.\n"
       "\n"
       "Higher is sharper but costs a lot: each step roughly halves the frame rate.",
       "Wie fein das Spiel seine 3D-Szenen zeichnet, als Vielfaches seiner eigenen 1280x720.\n"
       "2x: passt zu einem 1440p-Bildschirm.\n"
       "3x: passt zu einem 4K-Bildschirm.\n"
       "\n"
       "H\xC3\xB6her ist sch\xC3\xA4rfer, kostet aber viel: Jede Stufe halbiert ungef\xC3\xA4hr die "
       "Bildrate.",
       {{"1", "1x (720p)", "1x (720p)"},
        {"2", "2x (1440p)", "2x (1440p)"},
        {"3", "3x (4K)", "3x (4K)"},
        {"4", "4x", "4x"}}});
  Setting scene{"scene_size", "Native 3D picture",
                "Natives 3D-Bild",
                "Draws the 3D scene at the screen's size instead of a smaller one.\n"
                "Off: as on the Xbox 360, the scene at 1040x620 stretched to 720p, a bit soft.\n"
                "Native: the scene at 1264x704, just under the 1280x720 screen. Sharper at every "
                "internal resolution.\n"
                "\n"
                "At 2x it costs about a fifth of the frame rate, at 1x almost nothing. The Performance preset turns it off. Needs D3D12.",
                "Zeichnet die 3D-Szene in Bildschirmgr\xC3\xB6\xC3\x9F" "e statt kleiner.\n"
                "Aus: wie auf der Xbox 360, die Szene in 1040x620 auf 720p gestreckt, etwas weich.\n"
                "Nativ: die Szene in 1264x704, knapp unter den 1280x720 des Bildschirms. "
                "Sch\xC3\xA4rfer bei jeder internen Aufl\xC3\xB6sung.\n"
                "\n"
                "Kostet bei 2x etwa ein F\xC3\xBCnftel der Bildrate, bei 1x fast nichts. Die Voreinstellung Leistung schaltet es aus. Braucht D3D12.",
                {{"960x544", "Small (960x544)", "Klein (960x544)"},
                 {"", "Off (1040x620)", "Aus (1040x620)"},
                 {"1280x720", "Native (720p)", "Nativ (720p)"}}};
  scene.restart = true;
  page.settings.push_back(scene);
  page.settings.push_back(
      {"present_effect", "Sharpening", "Sch\xC3\xA4rfe",
       "How the finished picture is scaled to your window.\n"
       "Soft: plain scaling, no sharpening.\n"
       "Sharpened (CAS): best when the internal resolution fits your screen.\n"
       "Automatic: sharpened like CAS when the picture fits the window, enlarged with FSR 1 "
       "when the window is bigger (1x, or a 4K screen at 2x).\n"
       "\n"
       "Costs almost nothing.",
       "Wie das fertige Bild auf dein Fenster skaliert wird.\n"
       "Weich: einfaches Skalieren ohne Sch\xC3\xA4rfen.\n"
       "Gesch\xC3\xA4rft (CAS): am besten, wenn die interne Aufl\xC3\xB6sung zum Bildschirm passt.\n"
       "Automatisch: gesch\xC3\xA4rft wie CAS, wenn das Bild ins Fenster passt, mit FSR 1 "
       "vergr\xC3\xB6\xC3\x9F" "ert, wenn das Fenster gr\xC3\xB6\xC3\x9F" "er ist (1x oder 4K-Bildschirm bei 2x).\n"
       "\n"
       "Kostet fast nichts.",
       {{"bilinear", "Soft", "Weich"},
        {"cas", "Sharpened (CAS)", "Gesch\xC3\xA4rft (CAS)"},
        {"fsr", "Automatic (FSR 1 when enlarging)", "Automatisch (FSR 1 beim Vergr\xC3\xB6\xC3\x9F" "ern)"}}});
  // Two of the SDK's presenter settings the menu didn't offer (presenter.cpp): CAS's strength and
  // dithering the 10-bit picture down to the window's 8 bits.
  Setting cas_strength{"present_cas_additional_sharpness", "Sharpening strength", "Sch\xC3\xA4rfe-St\xC3\xA4rke",
                       "How strongly Sharpened (CAS) sharpens.\n"
                       "Normal: gentle.\n"
                       "More: brings out texture detail and edges.\n"
                       "Maximum: can look grainy.",
                       "Wie stark \xE2\x80\x9EGesch\xC3\xA4rft (CAS)\xE2\x80\x9C sch\xC3\xA4rft.\n"
                       "Normal: sanft.\n"
                       "Mehr: holt Details und Kanten heraus.\n"
                       "Maximal: kann k\xC3\xB6rnig wirken.",
                       {{"0", "Normal", "Normal"}, {"0.5", "More", "Mehr"}, {"1", "Maximum", "Maximal"}}};
  cas_strength.restart = true;
  page.settings.push_back(cas_strength);
  Setting dither{"present_dither", "Smooth gradients (dithering)", "Farbverl\xC3\xA4ufe gl\xC3\xA4tten (Dithering)",
                 "Hides colour bands in skies and fog.\n"
                 "On: noise too fine to see smooths them out.\n"
                 "Off: skies and fog can fall into visible bands.\n"
                 "\n"
                 "The game draws in 10 bits per colour, the window shows 8.",
                 "Verdeckt Farbstreifen in Himmel und Nebel.\n"
                 "An: unsichtbar feines Rauschen gl\xC3\xA4ttet sie.\n"
                 "Aus: Himmel und Nebel k\xC3\xB6nnen in sichtbare Streifen zerfallen.\n"
                 "\n"
                 "Das Spiel rechnet mit 10 Bit pro Farbe, das Fenster zeigt 8."};
  dither.restart = true;
  page.settings.push_back(dither);
  page.settings.push_back(
      {"anisotropic_override", "Texture filtering", "Texturfilter",
       "Keeps floors and walls sharp when you look at them at a shallow angle.\n"
       "Off: they blur in the distance.\n"
       "16x (recommended): sharp into the distance.\n"
       "\n"
       "Costs about 1 % of the frame rate.",
       "H\xC3\xA4lt B\xC3\xB6" "den und W\xC3\xA4nde scharf, wenn man flach darauf schaut.\n"
       "Aus: Sie verschwimmen in der Ferne.\n"
       "16x (empfohlen): scharf bis in die Ferne.\n"
       "\n"
       "Kostet etwa 1 % Bildrate.",
       {{"0", "Off", "Aus"}, {"3", "4x", "4x"}, {"4", "8x", "8x"}, {"5", "16x", "16x"}}});
  page.settings.push_back(skylanders::HdTexturesSetting());  // the pack's on / off (all six games)
  page.settings.push_back(
      {"fxaa_follow_resolution_scale", "Game's edge smoothing, sharp", "Kantengl\xC3\xA4ttung des "
       "Spiels, scharf",
       "The game smooths jagged edges itself (FXAA).\n"
       "On (recommended): at the internal resolution, so the picture stays sharp at 2x and 3x.\n"
       "Off: as on the console, blurry from 2x on.\n"
       "\n"
       "Costs nothing.",
       "Das Spiel gl\xC3\xA4ttet Treppenkanten selbst (FXAA).\n"
       "An (empfohlen): in der internen Aufl\xC3\xB6sung, so bleibt das Bild bei 2x und 3x scharf.\n"
       "Aus: wie auf der Konsole, ab 2x unscharf.\n"
       "\n"
       "Kostet nichts."});
  page.settings.push_back(
      {"swap_post_effect", "Extra edge smoothing", "Zus\xC3\xA4tzliche Kantengl\xC3\xA4ttung",
       "A second edge smoothing over the whole picture, on top of the game's own.\n"
       "Off (recommended).\n"
       "FXAA, FXAA strong: smoother edges, but for now also a darker, paler picture (a known bug).",
       "Eine zweite Kantengl\xC3\xA4ttung \xC3\xBC" "ber das ganze Bild, zus\xC3\xA4tzlich zu der "
       "des Spiels.\n"
       "Aus (empfohlen).\n"
       "FXAA, FXAA stark: glattere Kanten, aber zurzeit auch ein dunkleres, blasseres Bild "
       "(bekannter Fehler).",
       {{"none", "Off", "Aus"}, {"fxaa", "FXAA", "FXAA"}, {"fxaa_extreme", "FXAA strong",
                                                         "FXAA stark"}}});
  page.settings.push_back(
      {"bloom_strength", "Glow (bloom)", "Leuchten (Bloom)",
       "The soft glow the game puts around bright areas and lights.\n"
       "Off: a clearer, slightly darker picture.\n"
       "As in the game: the console's look.\n"
       "Strong: more glow.\n"
       "\n"
       "Costs nothing.",
       "Der weiche Schein, den das Spiel um helle Stellen und Lichter legt.\n"
       "Aus: ein klareres, etwas dunkleres Bild.\n"
       "Wie im Spiel: der Look der Konsole.\n"
       "Stark: mehr Schein.\n"
       "\n"
       "Kostet nichts.",
       {{"0", "Off", "Aus"},
        {"0.5", "Weak", "Schwach"},
        {"1", "As in the game", "Wie im Spiel"},
        {"1.5", "Strong", "Stark"}}});
  page.settings.push_back(
      {"motion_blur_strength", "Motion blur", "Bewegungsunsch\xC3\xA4rfe",
       "Smears fast movement and the whole picture when the camera turns quickly.\n"
       "Off (default): above 30 FPS it mostly blurs.\n"
       "As in the game: makes 30 FPS look smoother.\n"
       "\n"
       "Costs nothing.",
       "Verwischt schnelle Bewegungen und das ganze Bild bei schnellen Kameradrehungen.\n"
       "Aus (Standard): \xC3\x9C" "ber 30 FPS verwischt sie vor allem.\n"
       "Wie im Spiel: l\xC3\xA4sst 30 FPS fl\xC3\xBCssiger wirken.\n"
       "\n"
       "Kostet nichts.",
       {{"0", "Off", "Aus"}, {"0.5", "Half", "Halb"}, {"1", "As in the game", "Wie im Spiel"}}});
  Setting fullscreen{"fullscreen", "Fullscreen", "Vollbild",
                     "Starts the game in fullscreen or in a window.",
                     "Startet das Spiel im Vollbild oder im Fenster."};
  fullscreen.restart = true;
  page.settings.push_back(fullscreen);
  page.settings.push_back(skylanders::MonitorSetting());  // which screen (all six, Core of Light #75)
  page.settings.push_back(
      {"resolution", "Window size", "Fenstergr\xC3\xB6\xC3\x9F" "e",
       "The window's size outside fullscreen, and the picture size the game works with.\n"
       "Wider than 16:9 (ultrawide): shows more to the sides.",
       "Die Gr\xC3\xB6\xC3\x9F" "e des Fensters au\xC3\x9F" "erhalb des Vollbilds, zugleich die "
       "Bildgr\xC3\xB6\xC3\x9F" "e, mit der das Spiel arbeitet.\n"
       "Breiter als 16:9 (Ultrawide): zeigt an den Seiten mehr.",
       {{"", "Automatic", "Automatisch"},
        {"1280x720", "1280x720", "1280x720"},
        {"1920x1080", "1920x1080", "1920x1080"},
        {"2560x1080", "2560x1080 (21:9)", "2560x1080 (21:9)"},
        {"2560x1440", "2560x1440", "2560x1440"},
        {"3440x1440", "3440x1440 (21:9)", "3440x1440 (21:9)"},
        {"3840x1600", "3840x1600 (24:10)", "3840x1600 (24:10)"},
        {"3840x2160", "3840x2160", "3840x2160"},
        {"5120x1440", "5120x1440 (32:9)", "5120x1440 (32:9)"}}});
  page.settings.push_back(
      {"ultrawide_hud", "HUD on ultrawide", "HUD bei Ultrawide",
       "For windows wider than 16:9 (ultrawide).\n"
       "On: the HUD and the menus in their own proportions at the window's edges instead of "
       "stretched.\n"
       "Off: stretched to the window's width.",
       "F\xC3\xBCr Fenster breiter als 16:9 (Ultrawide).\n"
       "An: HUD und Men\xC3\xBCs in ihren eigenen Proportionen an den Fensterr\xC3\xA4ndern statt "
       "gestreckt.\n"
       "Aus: auf die Fensterbreite gestreckt."});
  // For the few who need them: how the game is drawn, and on what.
  page.settings.push_back(
      {"render_target_path_d3d12", "Render path", "Renderpfad",
       "How the Xbox 360's graphics memory is emulated.\n"
       "Automatic: Fast, but Exact on Intel graphics older than Arc (UHD, Iris), where Fast "
       "draws wrong textures.\n"
       "Fast (RTV): the most frames.\n"
       "Exact (ROV): bit for bit, about a third fewer frames.",
       "Wie der Grafikspeicher der Xbox 360 nachgebildet wird.\n"
       "Automatisch: Schnell, aber Genau auf Intel-Grafik vor Arc (UHD, Iris), wo Schnell "
       "falsche Texturen zeichnet.\n"
       "Schnell (RTV): die meisten Bilder.\n"
       "Genau (ROV): Bit f\xC3\xBCr Bit, rund ein Drittel weniger Bilder.",
       // "auto" (or nothing set): the SDK picks (render_target_cache.cpp); older settings files said "rtv"
       // and get "auto" once (skylanders-portal settings_schema.h: UpdateOldSettings, Core of Light #240).
       {{"auto", "Automatic", "Automatisch"},
        {"rtv", "Fast (RTV)", "Schnell (RTV)"},
        {"rov", "Exact (ROV)", "Genau (ROV)"}}});
  page.settings.push_back(
      {"d3d12_adapter", "Graphics card", "Grafikkarte",
       "Which graphics card draws the game, for PCs with more than one.",
       "Welche Grafikkarte das Spiel darstellt, f\xC3\xBCr PCs mit mehreren Grafikkarten.",
       {{"-1", "Automatic", "Automatisch"}, {"0", "GPU 1", "GPU 1"}, {"1", "GPU 2", "GPU 2"}}});
  page.settings.push_back(
      {"gpu_backend", "Graphics interface", "Grafikschnittstelle",
       "How the game talks to the graphics card.\n"
       "D3D12: the tested one, and the only one with the render path above.\n"
       "Vulkan: just as fast, to try if D3D12 causes trouble (crashes, graphics errors).\n"
       "Native Vulkan (experimental): a different renderer, faster on weak graphics cards and "
       "handhelds. Not every effect may be right yet, and it has no PlayStation button pictures.",
       "Wie das Spiel mit der Grafikkarte spricht.\n"
       "D3D12: getestet, und nur damit gibt es den Renderpfad von oben.\n"
       "Vulkan: genauso schnell, zum Ausprobieren, falls D3D12 Probleme macht (Abst\xC3\xBCrze, "
       "Grafikfehler).\n"
       "Natives Vulkan (experimentell): ein anderer Renderer, schneller auf schwachen Grafikkarten "
       "und Handhelds. Vielleicht stimmt noch nicht jeder Effekt, und PlayStation-Tastenbilder "
       "gibt es damit nicht.",
       {{"any", "Automatic (D3D12)", "Automatisch (D3D12)"}, {"d3d12", "D3D12", "D3D12"},
        {"vulkan", "Vulkan", "Vulkan"},
        {"native", "Native Vulkan (experimental)", "Natives Vulkan (experimentell)"}}});
  return page;
}

SettingsPage FrameRatePage() {
  SettingsPage page{"Frame rate", "Bildrate", {}};
  // The game swaps with presentation interval 1 already; its 30 FPS come from the emulated vblank,
  // which the SDK runs at 30 Hz without a limit and at the limit's rate with one (measured in
  // Chapter 1, 2026-10-21: 59.6 FPS with 60, 96-110 with 144). The game counts every frame as at
  // least 1/120 s, so above 120 FPS it ran too fast (TrapTeamRecomp #25); src/hooks/frame_time_hook.cpp
  // moves that bound with the limit: the Skylander walks as far in 2 s of stick at 170 FPS as at 30
  // and 60 (2026-11-12). A figure's arrival finishes about a second sooner (it loads the figure).
  // docs/STATUS.md.
  page.settings.push_back(
      {"frame_rate_limit", "Frame rate limit", "Bildraten-Limit",
       "The game was made for 30 FPS and keeps its normal speed at higher rates.\n"
       "Best: your screen's refresh rate. If your PC can't reach it, the game simply runs as "
       "fast as it can.",
       "Das Spiel ist f\xC3\xBCr 30 FPS gemacht und l\xC3\xA4uft auch mit mehr FPS normal schnell.\n"
       "Am besten: die Bildwiederholrate deines Bildschirms. Schafft dein PC das nicht, l\xC3\xA4uft "
       "das Spiel einfach so schnell, wie er kann.",
       {{"30", "30 (as on the console)", "30 (wie auf der Konsole)"},
        {"60", "60", "60"},
        {"120", "120", "120"},
        {"144", "144", "144"},
        {"165", "165", "165"},
        {"200", "200", "200"},
        {"240", "240", "240"}}});
  page.settings.push_back({"vsync", "VSync", "VSync",
                           "Waits for the screen before showing a frame.\n"
                           "On: the picture never tears in two when the camera moves.\n"
                           "Off: reacts a tiny bit faster but may tear; with a FreeSync or G-Sync screen it follows "
                           "the game's frame rate instead.",
                           "Wartet vor jedem Bild auf den Bildschirm.\n"
                           "An: Das Bild rei\xC3\x9Ft bei Kamerabewegungen nie in zwei Teile.\n"
                           "Aus: reagiert minimal schneller, kann aber rei\xC3\x9F" "en; mit einem FreeSync- "
                           "oder G-Sync-Bildschirm folgt er dann der Bildrate des Spiels."});
  skylanders::AddFrameRateDisplay(page);
  return page;
}

SettingsPage GamePage() {
  SettingsPage page{"Game", "Spiel", {}};
  // The languages the disc's SKU offers (src/localization.cpp: the European disc EU1 has English and
  // German, a Nordic one the Nordic four, ...); "auto" follows the Windows display language if the disc
  // offers it, else the disc's own.
  Setting language{"language", "Language", "Sprache",
                   "Text and voices: the ones your disc has.\n"
                   "Automatic: the language of Windows, if the disc has it.",
                   "Texte und Stimmen: die deiner Disc.\n"
                   "Automatisch: die Sprache von Windows, wenn die Disc sie hat.",
                   {{"auto", "Automatic", "Automatisch"}}};
  for (const std::string& name : trapteamrecomp::DiscLanguages()) {
    const char* label = trapteamrecomp::LanguageLabel(name);
    language.options.push_back({name, label, label});
  }
  language.restart = true;
  page.settings.push_back(language);
  Setting intro{"skip_intro", "Skip logo movies", "Logo-Videos \xC3\xBC" "berspringen",
                "Skips the Activision and Toys for Bob logo videos at start-up.",
                "\xC3\x9C" "berspringt die Logo-Videos von Activision und Toys for Bob beim Start."};
  intro.restart = true;
  page.settings.push_back(intro);
  page.settings.push_back({"skip_opening_movie", "Skip the opening movie",
                           "Er\xC3\xB6" "ffnungsfilm \xC3\xBC" "berspringen",
                           "Skips the long movie at the start of a new game.",
                           "\xC3\x9C" "berspringt den langen Film beim Start eines neuen Spiels."});
  // hooks/nightmare_hook.cpp: a cutscene's or talk line's "skippable" read as yes (as Giants').
  page.settings.push_back({"skip_talks", "Let B skip every talk",
                           "Gespr\xC3\xA4" "che mit B \xC3\xBC" "berspringbar",
                           "The skip button skips every cutscene and talk in the levels, also the ones "
                           "the game only lets you skip when you play a level again. Nothing is skipped "
                           "without a press.",
                           "Die \xC3\x9C" "berspringen-Taste \xC3\xBC" "berspringt jede Zwischensequenz und "
                           "jedes Gespr\xC3\xA4" "ch in den Leveln, auch die, die das Spiel sonst erst beim "
                           "erneuten Spielen eines Levels \xC3\xBC" "berspringen l\xC3\xA4" "sst. Ohne "
                           "Tastendruck wird nichts \xC3\xBC" "bersprungen."});
  page.settings.push_back(
      {"figure_intro_seconds", "Skylander intro", "Skylander-Vorstellung",
       "When a Skylander comes onto the portal, the game shows it with its name before you can "
       "play.\n"
       "As in the game: about 4.5 seconds.\n"
       "Short: 1.5 seconds, the figure change is about 3 seconds quicker.",
       "Wenn ein Skylander aufs Portal kommt, zeigt ihn das Spiel mit Namen, bevor man spielen "
       "kann.\n"
       "Wie im Spiel: etwa 4,5 Sekunden.\n"
       "Kurz: 1,5 Sekunden, der Figurwechsel ist etwa 3 Sekunden schneller.",
       {{"0", "As in the game", "Wie im Spiel"}, {"1.5", "Short", "Kurz"}}});
  page.settings.push_back(skylanders::MovieSkipSetting());
  page.settings.push_back(skylanders::AchievementsSetting());
  page.settings.push_back(skylanders::DiscordPresenceSetting());
  // Spiel beenden / neu starten: a controller alone can't press Alt+F4.
  skylanders::AddQuitSettings(page);
  return page;
}

SettingsPage PortalPage() {
  SettingsPage page{"Portal", "Portal", {}};
  Setting mode{"portal_mode", "Portal used", "Benutztes Portal",
               "Where the figures come from.\n"
               "Automatic: the portal menu (Xbox button) puts figures on, and a real Portal of "
               "Power works as soon as it's plugged in, for the figures you have and the ones you "
               "don't.\n"
               "Virtual: only the menu; a real portal is ignored.\n"
               "USB only: just the real portal.\n"
               "None: no portal at all.\n"
               "\n"
               "Real figures are backed up in figures\\real before the game writes to them.",
               "Woher die Figuren kommen.\n"
               "Automatisch: Das Portal-Men\xC3\xBC (Xbox-Taste) stellt Figuren auf, und ein echtes "
               "Portal of Power geht, sobald es eingesteckt ist, f\xC3\xBCr die Figuren, die du hast, "
               "und die, die du nicht hast.\n"
               "Virtuell: nur das Men\xC3\xBC; ein echtes Portal wird nicht benutzt.\n"
               "Nur USB: nur das echte Portal.\n"
               "Keins: gar kein Portal.\n"
               "\n"
               "Echte Figuren werden in figures\\real gesichert, bevor das Spiel auf sie schreibt.",
               {{"hybrid", "Automatic (menu + real portal)", "Automatisch (Men\xC3\xBC + echtes Portal)"},
                {"software", "Virtual (menu only)", "Virtuell (nur Men\xC3\xBC)"},
                {"usb", "Real USB portal only", "Nur echtes USB-Portal"},
                {"none", "None", "Keins"}}};
  mode.restart = true;
  page.settings.push_back(mode);
  page.settings.push_back(
      {"portal_menu_auto_open", "Menu opens by itself", "Men\xC3\xBC \xC3\xB6" "ffnet sich selbst",
       "When the game asks for a Skylander, the portal menu comes up for that player.",
       "Wenn das Spiel nach einem Skylander fragt, \xC3\xB6" "ffnet sich das Portal-Men\xC3\xBC "
       "f\xC3\xBCr diesen Spieler."});
  page.settings.push_back(
      {"portal_menu_take_off", "Take the Skylander off", "Skylander abnehmen",
       "What opening the portal menu during play does.\n"
       "Off: your Skylander stays on and the game pauses.\n"
       "On: your Skylander comes off, as if you lifted the toy, and the game shows its own portal screen. "
       "Closing the menu puts it back on.",
       "Was beim \xC3\x96" "ffnen des Portal-Men\xC3\xBCs im Spiel passiert.\n"
       "Aus: Dein Skylander bleibt auf dem Portal und das Spiel pausiert.\n"
       "Ein: Dein Skylander kommt herunter, als h\xC3\xA4ttest du die Figur abgenommen, und das Spiel zeigt "
       "seinen eigenen Portal-Bildschirm. Beim Schlie\xC3\x9F" "en des Men\xC3\xBCs kommt er wieder drauf."});
  page.settings.push_back(
      {"portal_menu_classic", "Classic menus", "Klassische Men\xC3\xBCs",
       "How the portal menu, these settings and the other menus on F4 look.\n"
       "Off: in the portal menu a column per element, and the chosen Skylander stands in a stone portal.\n"
       "On: the earlier look, framed cards with names, one element at a time.",
       "Wie das Portal-Men\xC3\xBC, diese Einstellungen und die anderen Men\xC3\xBCs unter F4 aussehen.\n"
       "Aus: im Portal-Men\xC3\xBC eine Spalte je Element, der gew\xC3\xA4hlte Skylander steht in einem Steinportal.\n"
       "Ein: die fr\xC3\xBChere Ansicht, gerahmte Karten mit Namen, ein Element nach dem anderen."});
  page.settings.push_back(
      {"portal_menu_animations", "Menu animations", "Men\xC3\xBC-Animationen",
       "The moving light of the portal in the portal menu.\n"
       "Off: it stands still. The menu costs next to no speed either way.",
       "Das bewegte Licht des Portals im Portal-Men\xC3\xBC.\n"
       "Aus: Es steht still. Das Men\xC3\xBC kostet so oder so kaum Leistung."});
  page.settings.push_back(
      {"portal_menu_owned_only", "Only my figures", "Nur eigene Figuren",
       "The portal menu lists only the figures you have a figure file for, in "
       "Documents\\Skylanders\\Figures (for example dumps of your own toys).\n"
       "Off: every Skylander of the game.",
       "Das Portal-Men\xC3\xBC zeigt nur die Figuren, f\xC3\xBCr die du eine Figurendatei hast, in "
       "Dokumente\\Skylanders\\Figures (zum Beispiel Dumps deiner eigenen Figuren).\n"
       "Aus: jeder Skylander des Spiels."});
  page.settings.push_back(
      {"portal_menu_ask_version", "Ask which version", "Nach der Version fragen",
       "For a Skylander with several versions (Series 2, LightCore and so on).\n"
       "On: the portal menu asks which one goes on.\n"
       "Off: the one on the card goes on at once. That is the version you picked last, or else the highest series you have a "
       "figure file for. Y (P on the keyboard) opens the list.",
       "F\xC3\xBCr einen Skylander mit mehreren Versionen (Serie 2, LightCore und so weiter).\n"
       "Ein: Das Portal-Men\xC3\xBC fragt, welche aufs Portal soll.\n"
       "Aus: Die Version auf der Karte kommt sofort drauf. Das ist die zuletzt gew\xC3\xA4hlte, sonst die h\xC3\xB6" "chste Serie, "
       "f\xC3\xBCr die du eine Figurendatei hast. Y (P auf der Tastatur) \xC3\xB6" "ffnet die Liste."});
  page.settings.push_back(
      {"portal_menu_later_versions", "Later games' figures", "Figuren sp\xC3\xA4terer Spiele",
       "Also shows the tabs of later games, with figures of the Skylanders this game knows.\n"
       "\n"
       "Those figures are among each Skylander's versions (Y) anyway; the game plays them as its "
       "own.",
       "Zeigt auch die Reiter sp\xC3\xA4terer Spiele, mit Figuren der Skylander, die dieses Spiel "
       "kennt.\n"
       "\n"
       "Diese Figuren stehen ohnehin bei den Versionen jedes Skylanders (Y); das Spiel spielt sie "
       "wie seine eigenen."});
  // Trap Team's portal has a speaker (the trapped villains talk through it, TrapTeamRecomp #10).
  page.settings.push_back(
      {"portal_audio", "Portal speaker", "Portal-Lautsprecher",
       "Trapped villains talk through the portal's speaker.\n"
       "On: on your real portal's own speaker when it has one (Real USB portal only, or "
       "Automatic with a Trap Team portal), else on the PC's speakers.\n"
       "PC speakers: always on the PC, also with Real USB portal only.\n"
       "Off: silent.",
       "Gefangene Schurken sprechen \xC3\xBC" "ber den Lautsprecher des Portals.\n"
       "An: aus dem Lautsprecher deines echten Portals, wenn es einen hat (Nur echtes USB-Portal "
       "oder Automatisch mit einem Trap-Team-Portal), sonst aus den Lautsprechern des PCs.\n"
       "PC-Lautsprecher: immer aus dem PC, auch mit Nur echtes USB-Portal.\n"
       "Aus: stumm.",
       {{"auto", "On", "An"}, {"pc", "PC speakers", "PC-Lautsprecher"}, {"off", "Off", "Aus"}}});
  Setting speaker_volume{"portal_speaker_volume", "Portal speaker volume", "Lautst\xC3\xA4rke des Portals",
                         "How loud the portal speaker plays: on the PC's speakers, and on a real "
                         "PS3/Wii U portal's own speaker (lower it if the portal's sound distorts).",
                         "Wie laut der Portal-Lautsprecher spielt: aus den Lautsprechern des PCs und "
                         "aus dem Lautsprecher eines echten PS3-/Wii-U-Portals (leiser stellen, wenn "
                         "das Portal verzerrt klingt).",
                         {{"1", "100 %", "100 %"}, {"0.75", "75 %", "75 %"}, {"0.5", "50 %", "50 %"},
                          {"0.25", "25 %", "25 %"}}};
  speaker_volume.restart = true;  // the PC's speaker stream takes it when the portal is made
  page.settings.push_back(speaker_volume);
  page.settings.push_back(
      {"portal_speaker_overlay", "Show who talks", "Zeigen, wer spricht",
       "While a trapped villain talks through the PC's speakers, its picture shows at the bottom "
       "left with a ring that pulses to its voice.",
       "Wenn ein gefangener Schurke \xC3\xBC" "ber die Lautsprecher des PCs spricht, erscheint unten "
       "links sein Bild mit einem Ring, der zu seiner Stimme pulsiert."});
  // The trap light of a real Trap Team portal (Core of Light #153): the Xbox 360 game's way, or the Wii U / Xbox One
  // way built from the 360 game's own flashes (skylanders-portal portal_trap_light; Automatic mode only).
  page.settings.push_back(
      {"portal_trap_light", "Trap light", "Fallenlicht",
       "The trap light of a real Trap Team portal (Automatic mode).\n"
       "Xbox 360: full white while a trap sits in it, as the Xbox 360 game does.\n"
       "Wii U: dark while the trap just sits there, flashing when your villain is summoned or talks, as on "
       "the Wii U and Xbox One.",
       "Das Fallenlicht eines echten Trap-Team-Portals (Modus Automatisch).\n"
       "Xbox 360: wei\xC3\x9F, solange eine Falle darin steckt, wie im Xbox-360-Spiel.\n"
       "Wii U: dunkel, solange die Falle nur steckt, und es blinkt, wenn dein Schurke gerufen wird oder "
       "spricht, wie auf Wii U und Xbox One.",
       {{"x360", "Xbox 360", "Xbox 360"}, {"wiiu", "Wii U", "Wii U"}}});
  return page;
}

// The menus' controller buttons. Each choice is a value of the *_buttons settings; the info
// panel shows it on the controller picture (Setting::buttons). They count for every controller and
// apply at once. The choices keep apart from each other and from the game's own use of a button
// alone (Back: Skylander stats, Start: pause), so no two menus share a chord.
Setting ButtonSetting(const char* cvar, const char* en, const char* de, const char* help_en,
                      const char* help_de, std::vector<SettingOption> options) {
  Setting s{cvar, en, de, help_en, help_de, std::move(options)};
  s.buttons = true;
  return s;
}

SettingsPage ControlsPage() {
  SettingsPage page{"Controls", "Steuerung", {}};
  Setting overview;
  overview.en = "Button overview";
  overview.de = "Tasten\xC3\xBC" "bersicht";
  overview.help_en =
      "Every menu button on the controller. The game's own buttons (jump, attacks) are shown by "
      "the game: Pause > Options > Controls.";
  overview.help_de =
      "Alle Men\xC3\xBC-Tasten am Controller. Die Tasten des Spiels selbst (Sprung, Angriffe) "
      "zeigt das Spiel: Pause > Optionen > Steuerung.";
  overview.buttons = true;
  page.settings.push_back(std::move(overview));
  page.settings.push_back(ButtonSetting(
      "portal_menu_open_buttons", "Portal menu", "Portal-Men\xC3\xBC",
      "What opens the portal menu on a controller (keyboard: F6). Applies to every controller.\n"
      "\n"
      "If the Xbox button also opens the Xbox Game Bar, turn the Game Bar off in Windows.",
      "Womit sich das Portal-Men\xC3\xBC am Controller \xC3\xB6" "ffnet (Tastatur: F6). Gilt f\xC3\xBCr jeden "
      "Controller.\n"
      "\n"
      "Wenn die Xbox-Taste auch die Xbox Game Bar \xC3\xB6" "ffnet, schalte die Game Bar in Windows aus.",
      {{"guide,back+start,hold_back", "Xbox, Back+Start, hold Back",
        "Xbox, Back+Start, Back halten"},
       {"guide", "Xbox button only", "Nur Xbox-Taste"},
       {"back+start,hold_back", "Back+Start, hold Back", "Back+Start, Back halten"},
       {"back+start", "Back+Start only", "Nur Back+Start"}}));
  page.settings.push_back(ButtonSetting(
      "portal_item_off_buttons", "Portal overview", "Portal-\xC3\x9C" "bersicht",
      "Opens the portal overview: see what is on the portal and take each figure or the magic "
      "item off on its own (keyboard: F5).",
      "\xC3\x96" "ffnet die Portal-\xC3\x9C" "bersicht: Du siehst, was auf dem Portal steht, und kannst jede Figur "
      "und das magische Objekt einzeln herunternehmen (Tastatur: F5).",
      {{"back+y", "Back+Y", "Back+Y"}, {"back+b", "Back+B", "Back+B"}, {"", "Off", "Aus"}}));
  page.settings.push_back(ButtonSetting(
      "portal_quick_swap_buttons", "Quick swap", "Schnelltausch",
      "Puts the Skylander you played before back on the portal without opening the portal menu; "
      "press it again to swap back (keyboard: F2).",
      "Stellt den Skylander, den du vorher gespielt hast, wieder aufs Portal, ohne das "
      "Portal-Men\xC3\xBC zu \xC3\xB6" "ffnen; ein zweiter Druck tauscht zur\xC3\xBC" "ck (Tastatur: F2).",
      {{"back+x", "Back+X", "Back+X"}, {"", "Off", "Aus"}}));
  skylanders::AddSwapWheelSettings(page);  // Core of Light #280
  page.settings.push_back(ButtonSetting(
      "player_menu_buttons", "Player menu", "Spieler-Men\xC3\xBC",
      "Opens the player menu: which controller plays as which player (keyboard: F9).",
      "\xC3\x96" "ffnet das Spieler-Men\xC3\xBC: welcher Controller welcher Spieler ist "
      "(Tastatur: F9).",
      {{"ls+rs", "L3+R3 (press both sticks)", "L3+R3 (beide Sticks dr\xC3\xBC" "cken)"},
       {"back+lb", "Back+LB", "Back+LB"},
       {"", "Off", "Aus"}}));
  // The player menu from here too (its buttons can be switched off).
  page.settings.push_back(skylanders::PlayerMenuSetting());
  page.settings.push_back(ButtonSetting(
      "settings_menu_buttons", "Settings menu", "Einstellungsmen\xC3\xBC",
      "Opens this menu (keyboard: F4). With Back+X, Quick swap has no button.", "\xC3\x96" "ffnet dieses Men\xC3\xBC (Tastatur: F4). Mit Back+X hat der Schnelltausch keine Taste.",
      {{"back+rb", "Back+RB", "Back+RB"}, {"back+x", "Back+X", "Back+X"}}));
  // No "Aus" here (it was until 2026-10-23): with it a controller could no longer open this
  // menu, nor its Erfolge or Spiel beenden.
  page.settings.push_back(
      {"mnk_mode", "Keyboard and mouse", "Tastatur und Maus",
       "Play with the keyboard as a controller.", "Mit der Tastatur als Controller spielen."});
  Setting keyboard_player{
      "keyboard_player", "Keyboard plays as", "Tastatur spielt als",
      "Which player the keyboard is. Controllers are assigned in the player menu (L3 + R3).",
      "Welcher Spieler die Tastatur ist. Controller teilst du im Spieler-Men\xC3\xBC zu (L3 + R3).",
      {{"1", "Player 1", "Spieler 1"},
       {"2", "Player 2", "Spieler 2"}}};
  keyboard_player.enabled_by = "mnk_mode";  // greyed while the keyboard is off
  page.settings.push_back(keyboard_player);
  // PlayStation or Nintendo button prompts where the game's prompt textures are known (skylanders-portal
  // button_prompts.h); nothing for a game without.
  skylanders::AddButtonPromptsSetting(page, "Trap Team");
  return page;
}

}  // namespace

// Extras: the Nightmare unlock and, as they come, cheats (skylanders::CheatSetting: achievements
// don't unlock while one is on). The unlock is no cheat: Nightmare makes the game harder.
SettingsPage ExtrasPage() {
  SettingsPage page{"Extras", "Extras", {}};
  // As in Swap Force (#74): src/hooks/nightmare_hook.cpp.
  page.settings.push_back(
      {"nightmare_from_start", "Nightmare from the start", "Albtraum von Anfang an",
       "The hardest difficulty can be picked right away, without finishing Story Mode first.\n"
       "\n"
       "Your save stays as it is: with this off, Nightmare is locked again until you unlock it.",
       "Der schwerste Schwierigkeitsgrad ist sofort w\xC3\xA4hlbar, ohne den Story-Modus erst "
       "durchzuspielen.\n"
       "\n"
       "Dein Spielstand bleibt, wie er ist: Schaltest du das aus, ist Albtraum wieder gesperrt, "
       "bis du ihn freispielst."});
  // The owner's wish (2026-11-03): every cheat below can be hidden (and is switched off then).
  page.settings.push_back(skylanders::ShowCheatsSetting());
  // Off: achievements unlock with cheats on too (on by default; Core of Light Discussion #79).
  page.settings.push_back(skylanders::CheatsPauseAchievementsSetting());
  // As in Spyro's Adventure, same setting name: src/hooks/script_cheats_hook.cpp keeps a hit's
  // damage off the player's health in the On Hurt script.
  page.settings.push_back(skylanders::CheatSetting(
      {"cheat_no_health_loss", "No health loss", "Keine Lebenspunkte verlieren",
       "Your Skylanders don't lose health when they get hit. Only the first hit after a Skylander "
       "comes in still counts: that's how the game tells your Skylander from the enemies.",
       "Deine Skylander verlieren keine Lebenspunkte, wenn sie getroffen werden. Nur der erste "
       "Treffer, nachdem ein Skylander dazukommt, z\xC3\xA4hlt noch: daran erkennt das Spiel deinen "
       "Skylander unter den Gegnern."}));
  // #20: src/hooks/nightmare_hook.cpp reads the Guardian Crystal powerup's master switch as on.
  page.settings.push_back(skylanders::CheatSetting(
      {"cheat_traptanium_boost", "Traptanium boost always on", "Traptanium-Boost immer an",
       "Trap Masters always have their Traptanium boost: their weapon glows and grows, and their hits "
       "do 1.5 times the damage, not only in the fights where the game turns it on.",
       "Trap Master haben ihren Traptanium-Boost immer: Ihre Waffe leuchtet und w\xC3\xA4" "chst, und "
       "ihre Treffer machen 1,5-mal so viel Schaden, nicht nur in den K\xC3\xA4mpfen, in denen das "
       "Spiel ihn einschaltet."}));
  // CoL #48, #20: src/hooks/attribute_cheats_hook.cpp, the On Hurt script's crit and zone checks.
  page.settings.push_back(skylanders::CheatSetting(
      {"cheat_always_crit", "Always crit", "Immer kritisch",
       "Every hit of your Skylanders is a critical hit.",
       "Jeder Treffer deiner Skylander ist ein kritischer Treffer."}));
  page.settings.push_back(skylanders::CheatSetting(
      {"cheat_elemental_power", "Elemental power everywhere", "Elementarkraft \xC3\xBC" "berall",
       "Your Skylanders get their element's bonus in every area, as if each area were theirs.",
       "Deine Skylander bekommen den Bonus ihres Elements in jedem Gebiet, als w\xC3\xA4re jedes "
       "Gebiet ihres."}));
  // #18: src/hooks/script_cheats_hook.cpp skips the script's per-second drain; hits still count.
  page.settings.push_back(skylanders::CheatSetting(
      {"cheat_villain_time_hits_only", "Villain time only drops on hits", "Schurkenzeit sinkt nur bei Treffern",
       "A villain you play from a trap no longer runs out of time by itself: its bar only goes down "
       "when it gets hit, like a health bar.",
       "Die Zeit eines Schurken aus einer Falle l\xC3\xA4uft nicht mehr von selbst ab: Sein Balken "
       "sinkt nur, wenn er getroffen wird, wie eine Lebensleiste."}));
  page.settings.push_back(skylanders::FullGoldCheatSetting());
  // CoL #48: src/hooks/multiplier_cheats_hook.cpp, the Award Money / Award Experience scripts.
  page.settings.push_back(skylanders::GoldMultiplierCheatSetting());
  page.settings.push_back(skylanders::XpMultiplierCheatSetting());
  return page;
}

std::vector<SettingsPage> BuildSettingsPages(std::function<void()> open_all_settings) {
  std::vector<SettingsPage> pages = {GraphicsPage(), FrameRatePage(), GamePage(), PortalPage(),
                                     ControlsPage(), ExtrasPage(), skylanders::ModsPage("trapteam")};
  SettingsPage advanced{"Advanced", "Erweitert", {}};
  Setting all;
  all.en = "All settings (for developers)";
  all.de = "Alle Einstellungen (f\xC3\xBCr Entwickler)";
  all.help_en =
      "The SDK's full list of every setting (F11). Its \"Save to config\" button rewrites the "
      "whole settings file and drops its comments; this menu saves only what you change.";
  all.help_de =
      "Die vollst\xC3\xA4ndige Liste aller Einstellungen des SDK (F11). Sein \"Save to config\" "
      "schreibt die ganze Einstellungsdatei neu und verwirft ihre Kommentare; dieses Men\xC3\xBC "
      "speichert nur, was du \xC3\xA4nderst.";
  all.action = std::move(open_all_settings);
  advanced.settings.push_back(std::move(all));
  pages.push_back(std::move(advanced));
  return pages;
}

}  // namespace trapteamrecomp
