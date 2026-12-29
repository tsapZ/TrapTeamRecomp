#include "portal_rex/photo_mode.h"
#include "portal_rex/movie_skip.h"
#include "settings_pages.h"

#include "localization.h"

#include <string>
#include <utility>

#include <rex/cvar.h>

#include "portal_rex/achievements_ui.h"
#include "portal/picture_preset.h"
#include "portal_rex/button_prompts.h"
#include "portal_rex/discord_presence.h"
#include "portal_rex/free_camera_page.h"
#include "portal_rex/player_menu.h"
#include "portal_rex/settings_schema.h"
#include "portal_rex/shared_progress_play.h"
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
      "Sets the most important picture settings for you, all at once.\n"
      "Performance: for weaker PCs.\n"
      "Full HD: for 1080p screens and older graphics cards, about one and a half times the frame rate of Quality.\n"
      "Quality (recommended): for most gaming PCs. Sharp on screens up to 1440p, and much faster than Best on a 4K "
      "screen.\n"
      "Best: for 4K screens and a strong graphics card.";
  s.help_de =
      "Stellt die wichtigsten Bild-Einstellungen auf einmal f\xC3\xBCr dich ein.\n"
      "Leistung: f\xC3\xBCr schw\xC3\xA4" "chere PCs.\n"
      "Full HD: f\xC3\xBCr 1080p-Bildschirme und \xC3\xA4ltere Grafikkarten, etwa die anderthalbfache Bildrate von Qualit\xC3\xA4t.\n"
      "Qualit\xC3\xA4t (empfohlen): f\xC3\xBCr die meisten Gaming-PCs. Scharf auf Bildschirmen bis 1440p und auf "
      "einem 4K-Bildschirm viel schneller als Beste.\n"
      "Beste: f\xC3\xBCr 4K-Bildschirme und eine starke Grafikkarte.";
  s.options = {{"fastest", "Fastest", "Schnellste"},
               {"performance", "Performance", "Leistung"},
               {"fullhd", "Full HD", "Full HD"},
               {"quality", "Quality", "Qualit\xC3\xA4t"},
               {"best", "Best", "Beste"}};
  s.restart = true;
  // What each one sets, and which one the settings are now: portal/picture_preset.h, the same in all six games and what the
  // setup writes. The row says "Custom" when they are no preset's (1x with the native 3D picture isn't Performance).
  static constexpr const char* kSmallScene = "960x544";
  s.current = [] {
    return skylanders::PresetOfPicture({rex::cvar::GetFlagByName("resolution_scale"), rex::cvar::GetFlagByName("present_effect"),
                                        rex::cvar::GetFlagByName("scene_size")},
                                       rex::cvar::GetFlagByName("frame_rate_limit"), kSmallScene);
  };
  s.preset = [](const std::string& value) { return skylanders::SettingsOfPreset(value, kSmallScene); };
  // "As on the console" (Core of Light #72): the Xbox 360's picture, its 720p unsharpened without the
  // full base resolution, 30 FPS, no extra edge smoothing, glow and motion blur as in the game (motion
  // blur where the game has the setting). Another preset after it puts the frame rate back to 60.
  // "Fastest": for graphics built into the processor (measured on an Iris Xe, 2026-12-23: about 1.4 times the frame rate of the
  // full base resolution at 1x). The scene is a little smaller than the Xbox 360's 1040x620.
  s.help_en += "\nFastest: for laptops and PCs without a graphics card of their own. A bit softer than on the Xbox 360.";
  s.help_de += "\nSchnellste: f\xC3\xBCr Laptops und PCs ohne eigene Grafikkarte. Etwas weicher als auf der Xbox 360.";
  s.options.push_back({"console", "As on the console", "Wie auf der Konsole"});
  s.help_en += "\n"
               "As on the console: the picture of the Xbox 360, at 30 FPS.\n"
               "\n"
               "From Performance to Quality to Best, each step roughly halves the frame rate.";
  s.help_de += "\n"
               "Wie auf der Konsole: das Bild der Xbox 360, mit 30 FPS.\n"
               "\n"
               "Von Leistung zu Qualit\xC3\xA4t zu Beste halbiert jede Stufe ungef\xC3\xA4hr die Bildrate.";
  s.preset = [base = s.preset, current = s.current](const std::string& value) -> std::vector<std::pair<std::string, std::string>> {
    if (value == "console") {
      std::vector<std::pair<std::string, std::string>> look = base(value);
      look.insert(look.end(), {{"frame_rate_limit", "30"}, {"swap_post_effect", "none"}, {"bloom_strength", "1"}});
      if (rex::cvar::GetFlagInfo("motion_blur_strength")) look.push_back({"motion_blur_strength", "1"});
      return look;
    }
    std::vector<std::pair<std::string, std::string>> settings = base(value);
    if (current() == "console") settings.push_back({"frame_rate_limit", "60"});
    return settings;
  };
  return s;
}

SettingsPage GraphicsPage() {
  SettingsPage page{"Graphics", "Grafik", {}};
  page.settings.push_back(PresetSetting());
  page.settings.push_back(
      {"resolution_scale", "Resolution", "Aufl\xC3\xB6sung",
       "How finely the game draws its picture. 1x is close to the console.\n"
       "2x: sharp on screens up to 1440p.\n"
       "3x: for 4K screens.\n"
       "\n"
       "Higher is sharper but slower: each step roughly halves the frame rate.",
       "Wie fein das Spiel sein Bild zeichnet. 1x ist fast wie auf der Konsole.\n"
       "2x: scharf auf Bildschirmen bis 1440p.\n"
       "3x: f\xC3\xBCr 4K-Bildschirme.\n"
       "\n"
       "H\xC3\xB6her ist sch\xC3\xA4rfer, aber langsamer: Jede Stufe halbiert ungef\xC3\xA4hr die Bildrate.",
       {{"1", "1x (720p)", "1x (720p)"},
        {"2", "2x (1440p)", "2x (1440p)"},
        {"3", "3x (4K)", "3x (4K)"},
        {"4", "4x", "4x"}}});
  Setting scene{"scene_size", "Base resolution",
                "Grundaufl\xC3\xB6sung",
                "How large the game draws its 3D world, before \"Resolution\" makes it larger.\n"
                "Low: softer, for weak PCs.\n"
                "Original: as on the Xbox 360, a bit soft.\n"
                "Full: sharper at every step of \"Resolution\".\n"
                "\n"
                "Full costs about a fifth of the frame rate at 2x, and up to a third on graphics inside the processor. "
                "It doesn't work with Vulkan (the picture is then Original), New Vulkan can do it.",
                "Wie gro\xC3\x9F das Spiel seine 3D-Welt zeichnet, bevor \xE2\x80\x9E" "Aufl\xC3\xB6sung\xE2\x80\x9C "
                "sie vergr\xC3\xB6\xC3\x9F" "ert.\n"
                "Niedrig: weicher, f\xC3\xBCr schwache PCs.\n"
                "Original: wie auf der Xbox 360, etwas weich.\n"
                "Voll: sch\xC3\xA4rfer, bei jeder Stufe von \xE2\x80\x9E" "Aufl\xC3\xB6sung\xE2\x80\x9C.\n"
                "\n"
                "Voll kostet bei 2x etwa ein F\xC3\xBCnftel der Bildrate, auf Grafik im Prozessor bis zu einem Drittel. "
                "Mit Vulkan geht es nicht (das Bild ist dann Original), mit Neues Vulkan schon.",
                {{"960x544", "Low (960x544)", "Niedrig (960x544)"},
                 {"", "Original (1040x620)", "Original (1040x620)"},
                 {"1280x720", "Full (720p)", "Voll (720p)"}}};
  scene.restart = true;
  page.settings.push_back(scene);
  page.settings.push_back(
      {"present_effect", "Sharpening", "Nachsch\xC3\xA4rfen",
       "Makes the finished picture crisper.\n"
       "Off: a softer picture.\n"
       "On: sharper.\n"
       "Automatic (recommended): sharper too, and better than On when your screen is larger than the picture.\n"
       "\n"
       "Costs almost nothing. The methods behind it are called CAS and FSR.",
       "Macht das fertige Bild knackiger.\n"
       "Aus: ein weicheres Bild.\n"
       "An: sch\xC3\xA4rfer.\n"
       "Automatisch (empfohlen): auch sch\xC3\xA4rfer, und besser als An, wenn dein Bildschirm "
       "gr\xC3\xB6\xC3\x9F" "er ist als das Bild.\n"
       "\n"
       "Kostet fast nichts. Die Verfahren dahinter hei\xC3\x9F" "en CAS und FSR.",
       {{"bilinear", "Off", "Aus"},
        {"cas", "On", "An"},
        {"fsr", "Automatic", "Automatisch"}}});
  // Two of the SDK's presenter settings the menu didn't offer (presenter.cpp): CAS's strength and
  // dithering the 10-bit picture down to the window's 8 bits.
  Setting cas_strength{"present_cas_additional_sharpness", "Sharpening strength", "Sch\xC3\xA4rfegrad",
                       "How strongly \"Sharpening\" works.\n"
                       "Normal: gentle.\n"
                       "High: shows more fine detail.\n"
                       "Maximum: can look grainy.\n"
                       "\n"
                       "Changes nothing while \"Sharpening\" is off, or while Automatic enlarges the picture (for "
                       "example 2x on a 4K screen).",
                       "Wie stark \xE2\x80\x9ENachsch\xC3\xA4rfen\xE2\x80\x9C wirkt.\n"
                       "Normal: sanft.\n"
                       "Hoch: zeigt mehr feine Details.\n"
                       "Maximal: kann k\xC3\xB6rnig wirken.\n"
                       "\n"
                       "\xC3\x84ndert nichts, solange \xE2\x80\x9ENachsch\xC3\xA4rfen\xE2\x80\x9C aus ist oder "
                       "Automatisch das Bild vergr\xC3\xB6\xC3\x9F" "ert (zum Beispiel 2x auf einem 4K-Bildschirm).",
                       {{"0", "Normal", "Normal"}, {"0.5", "High", "Hoch"}, {"1", "Maximum", "Maximal"}}};
  cas_strength.restart = true;
  page.settings.push_back(cas_strength);
  Setting dither{"present_dither", "Smooth sky and fog", "Himmel und Nebel gl\xC3\xA4tten",
                 "The colours of skies and fog fade softly into each other.\n"
                 "Off: you may see stripes in them.",
                 "Die Farben von Himmel und Nebel gehen weich ineinander \xC3\xBC" "ber.\n"
                 "Aus: Du siehst darin vielleicht Streifen."};
  dither.restart = true;
  page.settings.push_back(dither);
  page.settings.push_back(
      {"anisotropic_override", "Distance sharpness", "Sch\xC3\xA4rfe in der Ferne",
       "Keeps floors and walls sharp, also far away from you.\n"
       "Off: they blur in the distance.\n"
       "16x (recommended): sharp all the way.\n"
       "\n"
       "Costs about 1 % of the frame rate. Many games call this texture filtering.",
       "H\xC3\xA4lt B\xC3\xB6" "den und W\xC3\xA4nde auch weit weg von dir scharf.\n"
       "Aus: Sie verschwimmen in der Ferne.\n"
       "16x (empfohlen): scharf bis ganz hinten.\n"
       "\n"
       "Kostet etwa 1 % der Bildrate. In vielen Spielen hei\xC3\x9Ft das Texturfilter.",
       {{"0", "Off", "Aus"}, {"3", "4x", "4x"}, {"4", "8x", "8x"}, {"5", "16x", "16x"}}});
  page.settings.push_back(
      {"fxaa_follow_resolution_scale", "Crisp edges", "Scharfe Kanten",
       "The game smooths jagged edges by itself.\n"
       "On (recommended): the picture stays sharp while it does, also at a resolution of 2x and more.\n"
       "Off: as on the console, but blurry from 2x on.\n"
       "\n"
       "Costs nothing.",
       "Das Spiel gl\xC3\xA4ttet Treppenkanten von selbst.\n"
       "An (empfohlen): Das Bild bleibt dabei scharf, auch bei einer Aufl\xC3\xB6sung von 2x und mehr.\n"
       "Aus: wie auf der Konsole, aber ab 2x unscharf.\n"
       "\n"
       "Kostet nichts."});
  page.settings.push_back(
      {"swap_post_effect", "Extra smooth edges", "Kanten extra gl\xC3\xA4tten",
       "Smooths jagged edges once more, over the whole picture.\n"
       "Off (recommended).\n"
       "On, Strong: smoother edges, but for now the picture also gets darker and paler (a known bug).",
       "Gl\xC3\xA4ttet Treppenkanten noch einmal, \xC3\xBC" "ber das ganze Bild.\n"
       "Aus (empfohlen).\n"
       "An, Stark: glattere Kanten, aber zurzeit wird das Bild auch dunkler und blasser (bekannter Fehler).",
       {{"none", "Off", "Aus"}, {"fxaa", "On", "An"}, {"fxaa_extreme", "Strong", "Stark"}}});
  page.settings.push_back(
      {"bloom_strength", "Glow", "Leuchten",
       "The soft shine around bright places and lights.\n"
       "Off: a clearer, slightly darker picture.\n"
       "Original: as on the console.\n"
       "Strong: more shine.\n"
       "\n"
       "Costs nothing. Many games call this bloom.",
       "Der weiche Schein um helle Stellen und Lichter.\n"
       "Aus: ein klareres, etwas dunkleres Bild.\n"
       "Original: wie auf der Konsole.\n"
       "Stark: mehr Schein.\n"
       "\n"
       "Kostet nichts. In vielen Spielen hei\xC3\x9Ft das Bloom.",
       {{"0", "Off", "Aus"},
        {"0.5", "Weak", "Schwach"},
        {"1", "Original", "Original"},
        {"1.5", "Strong", "Stark"}}});
  page.settings.push_back(
      {"motion_blur_strength", "Motion blur", "Bewegungsunsch\xC3\xA4rfe",
       "Smears the picture when something moves fast or the camera turns quickly.\n"
       "Off (default): best above 30 FPS.\n"
       "Original: as on the console, makes 30 FPS look smoother.\n"
       "\n"
       "Costs nothing.",
       "Verwischt das Bild, wenn sich etwas schnell bewegt oder die Kamera sich schnell dreht.\n"
       "Aus (Standard): am besten bei mehr als 30 FPS.\n"
       "Original: wie auf der Konsole, l\xC3\xA4sst 30 FPS fl\xC3\xBCssiger wirken.\n"
       "\n"
       "Kostet nichts.",
       {{"0", "Off", "Aus"}, {"0.5", "Reduced", "Verringert"}, {"1", "Original", "Original"}}});
  Setting fullscreen{"fullscreen", "Fullscreen", "Vollbild",
                     "The game fills the whole screen.\nOff: it runs in a window.",
                     "Das Spiel f\xC3\xBCllt den ganzen Bildschirm.\n"
                     "Aus: Es l\xC3\xA4uft in einem Fenster."};
  fullscreen.restart = true;
  page.settings.push_back(fullscreen);
  page.settings.push_back(skylanders::MonitorSetting());  // which screen (all six, Core of Light #75)
  page.settings.push_back(
      {"resolution", "Window size", "Fenstergr\xC3\xB6\xC3\x9F" "e",
       "How large the window is when fullscreen is off.\n"
       "Automatic (recommended): in fullscreen the game takes the shape of your screen.\n"
       "Wider than 16:9 (ultrawide): shows more to the sides, in fullscreen too.\n"
       "\n"
       "A larger window doesn't make the picture finer, \"Resolution\" does that.",
       "Wie gro\xC3\x9F das Fenster ist, wenn Vollbild aus ist.\n"
       "Automatisch (empfohlen): Im Vollbild richtet sich das Spiel nach der Form deines Bildschirms.\n"
       "Breiter als 16:9 (Ultrawide): zeigt an den Seiten mehr, auch im Vollbild.\n"
       "\n"
       "Ein gr\xC3\xB6\xC3\x9F" "eres Fenster macht das Bild nicht feiner, das macht \xE2\x80\x9E" "Aufl\xC3\xB6sung\xE2\x80\x9C.",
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
      {"ultrawide_hud", "Ultrawide: menus not stretched", "Ultrawide: Men\xC3\xBCs unverzerrt",
       "Only for screens and windows wider than 16:9 (ultrawide).\n"
       "On: health bars and menus keep their normal shape, at the edges of the picture.\n"
       "Off: they are stretched to the full width.",
       "Nur f\xC3\xBCr Bildschirme und Fenster, die breiter als 16:9 sind (Ultrawide).\n"
       "An: Lebensleisten und Men\xC3\xBCs behalten ihre normale Form, an den R\xC3\xA4ndern des Bildes.\n"
       "Aus: Sie werden auf die volle Breite gestreckt."});
  // For the few who need them: how the game is drawn, and on what.
  page.settings.push_back(
      {"render_target_path_d3d12", "Graphics accuracy", "Grafikgenauigkeit",
       "How exactly your PC copies the graphics of the Xbox 360.\n"
       "Automatic (recommended): picks what suits your graphics card.\n"
       "Fast: the highest frame rate.\n"
       "Exact: worth a try when surfaces look wrong. Costs about a third of the frame rate, much more on Intel graphics.\n"
       "\n"
       "Only works with DirectX 12.",
       "Wie genau dein PC die Grafik der Xbox 360 nachbildet.\n"
       "Automatisch (empfohlen): nimmt, was zu deiner Grafikkarte passt.\n"
       "Schnell: die h\xC3\xB6" "chste Bildrate.\n"
       "Genau: einen Versuch wert, wenn Oberfl\xC3\xA4" "chen falsch aussehen. Kostet rund ein Drittel der "
       "Bildrate, auf Intel-Grafik viel mehr.\n"
       "\n"
       "Geht nur mit DirectX 12.",
       // "auto" (or nothing set): the SDK picks (render_target_cache.cpp); older settings files said "rtv"
       // and get "auto" once (skylanders-portal settings_schema.h: UpdateOldSettings, Core of Light #240).
       {{"auto", "Automatic", "Automatisch"},
        {"rtv", "Fast", "Schnell"},
        {"rov", "Exact", "Genau"}}});
  page.settings.push_back(
      {"d3d12_adapter", "Graphics card", "Grafikkarte",
       "Which graphics card draws the game, for PCs with more than one.\n"
       "Automatic: the fastest one.\n"
       "GPU 1 is usually the one your screen is plugged into, on laptops often the slow one.\n"
       "\n"
       "Only works with DirectX 12.",
       "Welche Grafikkarte das Spiel darstellt, f\xC3\xBCr PCs mit mehreren.\n"
       "Automatisch: die schnellste.\n"
       "GPU 1 ist meist die, an der dein Bildschirm h\xC3\xA4ngt, bei Laptops oft die langsame.\n"
       "\n"
       "Geht nur mit DirectX 12.",
       {{"-1", "Automatic", "Automatisch"}, {"0", "GPU 1", "GPU 1"}, {"1", "GPU 2", "GPU 2"}}});
  page.settings.push_back(
      {"gpu_backend", "DirectX or Vulkan", "DirectX oder Vulkan",
       "Ways for the game to use your graphics card. If all is well, leave it on Automatic.\n"
       "DirectX 12: tested the most.\n"
       "Vulkan: about as fast. Worth a try when the game crashes or the picture looks wrong.\n"
       "New Vulkan (experimental, was called Native Vulkan): faster on weak graphics cards and "
       "handhelds. Some effects may look wrong.\n"
       "\n"
       "With both Vulkans the game keeps its Xbox button icons.",
       "Wege, wie das Spiel deine Grafikkarte nutzt. L\xC3\xA4uft alles gut, lass es auf Automatisch.\n"
       "DirectX 12: am meisten getestet.\n"
       "Vulkan: etwa gleich schnell. Einen Versuch wert, wenn das Spiel abst\xC3\xBCrzt oder das Bild "
       "falsch aussieht.\n"
       "Neues Vulkan (experimentell, hie\xC3\x9F Natives Vulkan): schneller auf schwachen Grafikkarten "
       "und Handhelds. Manche Effekte k\xC3\xB6nnen falsch aussehen.\n"
       "\n"
       "Mit beiden Vulkans beh\xC3\xA4lt das Spiel seine Xbox-Tastensymbole.",
       {{"any", "Automatic (DirectX 12)", "Automatisch (DirectX 12)"}, {"d3d12", "DirectX 12", "DirectX 12"},
        {"vulkan", "Vulkan", "Vulkan"},
        {"native", "New Vulkan (experimental)", "Neues Vulkan (experimentell)"}}});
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
       "How many pictures a second the game shows at most: more looks smoother. The game was made for 30 and keeps "
       "its normal speed above that.\n"
       "Best: as many as your screen can show (60, 144 ...). If your PC can't reach that, the game runs as fast as "
       "it can.\n"
       "In Midnight Museum it stays at 60: only then do the balls there roll right.",
       "Wie viele Bilder pro Sekunde das Spiel h\xC3\xB6" "chstens zeigt: Mehr wirkt fl\xC3\xBCssiger. Das Spiel ist "
       "f\xC3\xBCr 30 gemacht und l\xC3\xA4uft auch dar\xC3\xBC" "ber normal schnell.\n"
       "Am besten: so viele, wie dein Bildschirm zeigen kann (60, 144 ...). Schafft dein PC das nicht, l\xC3\xA4uft "
       "das Spiel so schnell, wie er kann.\n"
       "Im Mitternachts-Museum bleibt es bei 60: Nur so rollen die Kugeln dort richtig.",
       {{"30", "30 (original)", "30 (original)"},
        {"60", "60", "60"},
        {"120", "120", "120"},
        {"144", "144", "144"},
        {"165", "165", "165"},
        {"200", "200", "200"},
        {"240", "240", "240"}}});
  page.settings.push_back({"vsync", "VSync", "VSync",
                           "Keeps the picture from tearing.\n"
                           "On: the picture never splits in two when the camera moves.\n"
                           "Off: reacts a tiny bit faster, but the picture can tear. Good with a FreeSync or G-Sync "
                           "screen.",
                           "Verhindert, dass das Bild zerrei\xC3\x9Ft.\n"
                           "An: Das Bild teilt sich nie, wenn sich die Kamera bewegt.\n"
                           "Aus: reagiert minimal schneller, aber das Bild kann zerrei\xC3\x9F" "en. Gut mit einem "
                           "FreeSync- oder G-Sync-Bildschirm."});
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
  page.settings.push_back(skylanders::MenuLanguageSetting());  // our menus in French also without a French disc
  Setting intro{"skip_intro", "Skip logos", "Logos \xC3\xBC" "berspringen",
                "Skips the Activision and Toys for Bob logo videos at start-up.",
                "\xC3\x9C" "berspringt die Logo-Videos von Activision und Toys for Bob beim Start."};
  intro.restart = true;
  page.settings.push_back(intro);
  page.settings.push_back({"skip_opening_movie", "Skip intro movie",
                           "Intro \xC3\xBC" "berspringen",
                           "Skips the long movie at the start of a new game.",
                           "\xC3\x9C" "berspringt den langen Film beim Start eines neuen Spiels."});
  // hooks/nightmare_hook.cpp: a cutscene's or talk line's "skippable" read as yes (as Giants').
  page.settings.push_back({"skip_talks", "Skip dialogue with B",
                           "Dialoge mit B \xC3\xBC" "berspringen",
                           "The skip button skips all cutscenes and dialogue in the levels, even those "
                           "the game only lets you skip when you play a level again. Nothing is skipped "
                           "without a press.",
                           "Die \xC3\x9C" "berspringen-Taste \xC3\xBC" "berspringt jede Zwischensequenz und "
                           "jedes Gespr\xC3\xA4" "ch in den Leveln, auch die, die das Spiel sonst erst beim "
                           "erneuten Spielen eines Levels \xC3\xBC" "berspringen l\xC3\xA4" "sst. Ohne "
                           "Tastendruck wird nichts \xC3\xBC" "bersprungen."});
  page.settings.push_back(
      {"figure_intro_seconds", "Skylander intro", "Skylander-Vorstellung",
       "When a Skylander comes onto the portal, the game shows it with its name before you can play.\n"
       "Original: about 4.5 seconds.\n"
       "Short: 1.5 seconds. Changing figures is about 3 seconds quicker.\n"
       "Off: no intro. Your Skylander only jumps into the level.",
       "Wenn ein Skylander aufs Portal kommt, zeigt ihn das Spiel mit Namen, bevor man spielen "
       "kann.\n"
       "Original: etwa 4,5 Sekunden.\n"
       "Kurz: 1,5 Sekunden, der Figurwechsel ist etwa 3 Sekunden schneller.\n"
       "Aus: keine Vorstellung, dein Skylander springt nur noch ins Level.",
       {{"0", "Original", "Original"}, {"1.5", "Short", "Kurz"}, {"0.1", "Off", "Aus"}}});
  page.settings.push_back(skylanders::MovieSkipSetting());
  page.settings.push_back(skylanders::AchievementsSetting());
  page.settings.push_back(skylanders::DiscordPresenceSetting());
  // Spiel beenden / neu starten: a controller alone can't press Alt+F4.
  skylanders::AddQuitSettings(page);
  // F1 opens it too; src/hooks/photo_mode_hook.cpp.
  page.settings.push_back(skylanders::PhotoModeSetting());
  return page;
}

SettingsPage PortalPage() {
  SettingsPage page{"Portal", "Portal", {}};
  Setting mode{"portal_mode", "Portal", "Portal",
               "Where the figures come from.\n"
               "Automatic: the portal menu (Xbox button) has every figure, and a real Portal of Power works too as "
               "soon as it's plugged in.\n"
               "Virtual: only the menu; a real portal is ignored.\n"
               "Real portal only: no menu.\n"
               "None: no portal at all.\n"
               "\n"
               "Automatic keeps a copy of each real figure in Documents\\Skylanders\\Figures\\real before "
               "the game writes to it. Real portal only makes no copies.\n"
               "\n"
               "Changes when you close this menu: your Skylanders come off the portal for a moment.",
               "Woher die Figuren kommen.\n"
               "Automatisch: Das Portal-Men\xC3\xBC (Xbox-Taste) hat jede Figur, und ein echtes Portal of Power "
               "funktioniert auch, sobald es eingesteckt ist.\n"
               "Virtuell: nur das Men\xC3\xBC; ein echtes Portal wird nicht benutzt.\n"
               "Nur echtes Portal: ohne Men\xC3\xBC.\n"
               "Keins: gar kein Portal.\n"
               "\n"
               "Automatisch legt von jeder echten Figur eine Kopie in Dokumente\\Skylanders\\Figures\\real "
               "ab, bevor das Spiel auf sie schreibt. Nur echtes Portal macht keine Kopien.\n"
               "\n"
               "Gilt, sobald du dieses Men\xC3\xBC schlie\xC3\x9Ft: Deine Skylander kommen kurz vom Portal.",
               {{"hybrid", "Automatic (menu + real portal)", "Automatisch (Men\xC3\xBC + echtes Portal)"},
                {"software", "Virtual (menu only)", "Virtuell (nur Men\xC3\xBC)"},
                {"usb", "Real portal only", "Nur echtes Portal"},
                {"none", "None", "Keins"}}};
  page.settings.push_back(mode);
  page.settings.push_back(
      {"portal_menu_auto_open", "Open menu automatically", "Men\xC3\xBC automatisch \xC3\xB6" "ffnen",
       "When the game asks for a Skylander, the portal menu comes up for that player.",
       "Wenn das Spiel nach einem Skylander fragt, \xC3\xB6" "ffnet sich das Portal-Men\xC3\xBC "
       "f\xC3\xBCr diesen Spieler."});
  page.settings.push_back(
      {"portal_menu_take_off", "Menu takes Skylander off", "Men\xC3\xBC nimmt Skylander ab",
       "What happens when you open the portal menu while playing.\n"
       "Off: your Skylander stays on and the game pauses.\n"
       "On: your Skylander comes off, as if you lifted the toy, and the game shows its own portal screen. Closing "
       "the menu puts it back on.",
       "Was passiert, wenn du das Portal-Men\xC3\xBC beim Spielen \xC3\xB6" "ffnest.\n"
       "Aus: Dein Skylander bleibt auf dem Portal, und das Spiel pausiert.\n"
       "An: Dein Skylander kommt herunter, als h\xC3\xA4ttest du die Figur weggenommen, und das Spiel zeigt seinen "
       "eigenen Portal-Bildschirm. Schlie\xC3\x9Ft du das Men\xC3\xBC, kommt er wieder drauf."});
  page.settings.push_back(
      {"portal_menu_classic", "Classic menus", "Klassische Men\xC3\xBCs",
       "How the portal menu, these settings and the other menus look.\n"
       "Off: the new look. The portal menu has a column per element, and the chosen Skylander stands in a stone "
       "portal.\n"
       "On: the earlier look, framed cards with names, one element at a time.",
       "Wie das Portal-Men\xC3\xBC, diese Einstellungen und die anderen Men\xC3\xBCs aussehen.\n"
       "Aus: das neue Aussehen. Das Portal-Men\xC3\xBC hat eine Spalte je Element, und der gew\xC3\xA4hlte Skylander "
       "steht in einem Steinportal.\n"
       "An: das fr\xC3\xBChere Aussehen, gerahmte Karten mit Namen, ein Element nach dem anderen."});
  page.settings.push_back(
      {"portal_menu_animations", "Menu animations", "Men\xC3\xBC-Animationen",
       "The moving light of the portal in the portal menu.\n"
       "Off: it stands still. The menu costs next to no speed either way.",
       "Das bewegte Licht des Portals im Portal-Men\xC3\xBC.\n"
       "Aus: Es steht still. Das Men\xC3\xBC kostet so oder so kaum Leistung."});
  page.settings.push_back(
      {"portal_menu_owned_only", "Show only my figures", "Nur meine Figuren zeigen",
       "The portal menu lists only the figures you have a figure file for, in Documents\\Skylanders\\Figures (for "
       "example copies of your own toys).\n"
       "Off: every Skylander of the game.",
       "Das Portal-Men\xC3\xBC zeigt nur die Figuren, f\xC3\xBCr die du eine Figurendatei hast, in "
       "Dokumente\\Skylanders\\Figures (zum Beispiel Kopien deiner eigenen Figuren).\n"
       "Aus: jeder Skylander des Spiels."});
  page.settings.push_back(skylanders::SharedProgressSetting());
  page.settings.push_back(
      {"portal_menu_ask_version", "Ask which version", "Nach der Version fragen",
       "For a Skylander with several versions (Series 2, LightCore and so on).\n"
       "On: the portal menu asks which one goes on.\n"
       "Off: the card shows one version, and that one goes on at once. Y (P or a right click) changes it to the next one, and "
       "the card keeps it. Before that it is the highest series you have a figure file for.",
       "F\xC3\xBCr einen Skylander mit mehreren Versionen (Serie 2, LightCore und so weiter).\n"
       "An: Das Portal-Men\xC3\xBC fragt, welche aufs Portal soll.\n"
       "Aus: Die Karte zeigt eine Version, und die kommt sofort drauf. Y (P oder Rechtsklick) wechselt "
       "zur n\xC3\xA4" "chsten, und die Karte beh\xC3\xA4lt sie. Vorher ist es die h\xC3\xB6" "chste Serie, f\xC3\xBCr die du eine "
       "Figurendatei hast."});
  page.settings.push_back(
      {"portal_menu_later_versions", "Figures from later games", "Figuren aus sp\xC3\xA4teren Spielen",
       "Also shows the tabs of later games, with figures of the Skylanders this game knows.\n"
       "\n"
       "The game plays them as its own.\n"
       "Off: a Skylander's card has the versions up to this game, and a later one only if you "
       "have a figure file for it.",
       "Zeigt auch die Reiter sp\xC3\xA4terer Spiele, mit Figuren der Skylander, die dieses Spiel "
       "kennt.\n"
       "\n"
       "Das Spiel spielt sie wie seine eigenen.\n"
       "Aus: Auf der Karte eines Skylanders stehen die Versionen bis zu diesem Spiel, eine sp\xC3\xA4tere "
       "nur, wenn du eine Figurendatei daf\xC3\xBCr hast."});
  // Trap Team's portal has a speaker (the trapped villains talk through it, TrapTeamRecomp #10).
  page.settings.push_back(
      {"portal_audio", "Portal speaker", "Portal-Lautsprecher",
       "Trapped villains talk through the portal's speaker.\n"
       "On: on your real portal's own speaker when it has one (Portal on Real portal only, or on Automatic with a "
       "Trap Team portal), else on the PC's speakers.\n"
       "PC speakers: always on the PC, also with Real portal only.\n"
       "Off: silent.",
       "Gefangene Schurken sprechen \xC3\xBC" "ber den Lautsprecher des Portals.\n"
       "An: aus dem Lautsprecher deines echten Portals, wenn es einen hat (Portal auf Nur echtes Portal, oder auf "
       "Automatisch mit einem Trap-Team-Portal), sonst aus den Lautsprechern des PCs.\n"
       "PC-Lautsprecher: immer aus dem PC, auch mit Nur echtes Portal.\n"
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
  // way built from the villain's voice and the 360 game's own flashes (skylanders-portal portal_trap_light; Automatic
  // mode only).
  page.settings.push_back(
      {"portal_trap_light", "Trap light", "Fallenlicht",
       "The trap light of a real Trap Team portal (Automatic mode).\n"
       "Xbox 360: on while your villain talks, as on an Xbox 360.\n"
       "Wii U: fades in and out with its voice, and flashes when it is summoned, as on the Wii U and Xbox One.",
       "Das Fallenlicht eines echten Trap-Team-Portals (Modus Automatisch).\n"
       "Xbox 360: an, solange dein Schurke spricht, wie auf einer Xbox 360.\n"
       "Wii U: wird mit seiner Stimme sanft heller und dunkler und blinkt, wenn er gerufen wird, wie auf "
       "Wii U und Xbox One.",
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
  page.settings.push_back(skylanders::PhotoModeButtonsSetting());
  page.settings.push_back(ButtonSetting(
      "settings_menu_buttons", "Settings menu", "Einstellungsmen\xC3\xBC",
      "Opens this menu (keyboard: F4). With Back+X, Quick swap has no button.", "\xC3\x96" "ffnet dieses Men\xC3\xBC (Tastatur: F4). Mit Back+X hat der Schnelltausch keine Taste.",
      {{"back+rb", "Back+RB", "Back+RB"}, {"back+x", "Back+X", "Back+X"}}));
  // No "Aus" here (it was until 2026-10-23): with it a controller could no longer open this
  // menu, nor its Erfolge or Spiel beenden.
  page.settings.push_back(
      {"mnk_mode", "Keyboard and mouse", "Tastatur und Maus",
       "Play with keyboard and mouse as a controller. The left mouse button is X, the right one "
       "Y (the attacks).",
       "Mit Tastatur und Maus als Controller spielen. Die linke Maustaste ist X, die rechte Y "
       "(die Angriffe)."});
  Setting keyboard_player{
      "keyboard_player", "Keyboard plays as", "Tastatur spielt als",
      "Which player the keyboard controls. Controllers are assigned in the player menu (L3 + R3).",
      "Welchen Spieler die Tastatur steuert. Controller teilst du im Spieler-Men\xC3\xBC zu (L3 + R3).",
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
      {"nightmare_from_start", "Unlock Nightmare mode", "Albtraum-Modus freischalten",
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
      {"cheat_no_health_loss", "Invincible", "Unverwundbar",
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
      {"cheat_always_crit", "Always critical hits", "Immer kritische Treffer",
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
  std::vector<SettingsPage> pages = {GraphicsPage(), FrameRatePage(), GamePage(),
                                     skylanders::free_camera::CameraPage(), PortalPage(),
                                     ControlsPage(), ExtrasPage(), skylanders::ModsPage("trapteam")};
  SettingsPage advanced{"Advanced", "Erweitert", {}};
  Setting all;
  all.en = "All settings (for developers)";
  all.de = "Alle Einstellungen (f\xC3\xBCr Entwickler)";
  all.help_en =
      "The full list of every setting there is, made for developers (F11). Its \"Save to config\" button rewrites "
      "the whole settings file and drops the comments in it; this menu saves only what you change.";
  all.help_de =
      "Die vollst\xC3\xA4ndige Liste aller Einstellungen, f\xC3\xBCr Entwickler gemacht (F11). Ihr Knopf "
      "\xE2\x80\x9ESave to config\xE2\x80\x9C schreibt die ganze Einstellungsdatei neu und verwirft die Kommentare "
      "darin; dieses Men\xC3\xBC speichert nur, was du \xC3\xA4nderst.";
  all.action = std::move(open_all_settings);
  advanced.settings.push_back(std::move(all));
  pages.push_back(std::move(advanced));
  return pages;
}

}  // namespace trapteamrecomp
