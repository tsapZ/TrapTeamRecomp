# Menus and keys

Everything the port adds on top of the game, reachable with a controller or the keyboard. The
menus come from the `feature/portal-menu` branch of the skylanders-portal fork
(`thirdparty/skylanders-portal/src/portal_rex/`), the same in all six ports; they share one look
and hide all input from the game while they are open. They speak the language the game runs in.

| What | Controller | Keyboard | Setting |
|---|---|---|---|
| Portal menu: put Skylanders, traps and items on the portal | Guide (Xbox), Back + Start, hold Back | F6 | `portal_menu_open_buttons`, `bind_portal_menu` |
| Portal overview: what is on the portal, taken off one by one (the item too) without lifting the Skylander | Back + Y | F5 | `portal_item_off_buttons`, `bind_portal_item_off` |
| Quick swap: the Skylander played before goes back on the portal | Back + X | F2 | `portal_quick_swap_buttons` |
| Swap wheel: hold the button, point at one of the last or pinned Skylanders with the right stick, let go | none set, F4 > Controls | | `portal_swap_wheel_buttons`, `portal_swap_wheel_place` |
| Player menu: which controller is which player | L3 + R3, or F4 > Portal > "Open the player menu" | F9 | `player_menu_buttons`, `bind_player_menu` |
| Photo mode: the game stands still, the camera flies freely, pictures go to Pictures\Skylanders\Trap Team | F4 > Game > "Photo mode" | F1 | `bind_photo_mode`, `photo_mode_range`, `photo_mode_walls` |
| Free camera (experimental, off at first): a third-person camera, or one you turn with the right stick | F4 > Camera > "Free camera" | | `free_camera`, `free_camera_mode` |
| Settings menu (also over the portal or player menu, which then closes as with B) | Back + RB | F4 | `settings_menu_buttons`, `bind_settings_menu` |
| Achievements | F4 > Game > Achievements | F7 | `bind_achievements` |
| Quit or restart the game (both ask first, "No" chosen) | F4 > Game > "Quit the game" / "Restart the game" | Alt+F4 | |
| All settings (developer list of the SDK) | from the settings menu, last page | F11 | `bind_settings` |
| Portal developer tools (put any figure on, a trap with a villain inside) | | F8 | `bind_portal_overlay` |
| Debug overlay (FPS) | | F3 | `bind_debug_overlay` |

Button entries are comma-separated: a button (`guide`, `back`, `start`, `a`, `b`, `x`, `y`, `lb`,
`rb`, `ls`, `rs`, `up`, `down`, `left`, `right`), a chord joined with `+`, or `hold_<button>`.
System buttons that start an entry (Back, Start, Guide, the stick clicks) are kept from the game
for a moment, so Back doesn't also open the game's own menu; gameplay buttons never are. The
settings menu's own buttons have no "off" choice, so a controller can always get back to it.

## Portal menu

The chosen Skylander stands in a stone portal, the others in a column per element. LT/RT picks the game, LB/RB what
of it: Skylanders, magic items, crystals, vehicles, traps (what the game has). X shows the details. "Classic menus" on F4 > Portal
(`portal_menu_classic`) keeps the earlier look with framed cards, for the F4 menus too. *Menu animations*
(`portal_menu_animations`) off keeps the portal's light still. R3 pins a Skylander under
Recent; the pinned ones keep their place on the swap wheel. `portal_swap_row` can also show three of them small above the
health bar (`swap`: a few seconds after a swap, `always`); it is off and has no entry on F4.

A trap goes on next to the player's Skylander and doesn't lift it (one trap at a time, a new
one replaces the old one). The old sidekicks are Minis here and go on as a player's Skylander
(#11).

Opens by itself when the game asks a player for a Skylander (see [portal.md](portal.md)), or with
the buttons above. It lists the figures of Spyro's Adventure, Giants, Swap Force and Trap Team by game and element, with this game's own
pictures, read at run time from the owner's disc:

- **Portraits:** the game's portrait of every Skylander, variant, trap and magic item
  (`src/game/toy_portraits.cpp`); the element symbols and the game's gold.
- **Names:** the magic items and adventure packs as the game calls them, in its language
  (`src/game/game_text.cpp`: the items' own texts, then the game's toy lists in
  `character/Init_Setup.bld` for this game's own items and the level names for its adventure
  packs).
- **Details (X):** the upgrades as the game's upgrade screen lists them, with names, descriptions,
  prices and pictures, the bought ones marked (`src/game/toy_upgrades.cpp`); the hat with the
  game's name, picture and bonuses (`src/game/toy_hats.cpp`).
- **Who talks from a trap** (#10): while a trapped villain's voice comes from the portal speaker
  (the PC's speakers with the emulated portal), the villain's picture from the game's villain
  vault shows at the bottom left with a green ring pulsing to the voice
  (skylanders-portal `speaker_overlay.cpp`; F4 > Portal > "Zeigen, wer spricht").

The full description of the menu (its layout, the details view, the options on Start) is in
SwapForceRecomp's [menus.md](https://github.com/tsapZ/SwapForceRecomp/blob/main/docs/menus.md).

## Portal check

Opens by itself on the game's "too many" screens (too many Skylanders or magic items on the
Traptanium Portal): it lists the figures on the emulated portal, A marks
one to take off, Continue takes them off. See [portal.md](portal.md#portal-check).

## Settings menu

`portal_rex/settings_menu.cpp` draws the menu; `src/settings_pages.cpp` describes its pages:

- **Graphics:** preset (As on the console: 1x without sharpening, 30 FPS, #72; Performance: scale 1 + FSR, base resolution Original; Quality: scale 2 + Automatic sharpening + base resolution Full; Best: scale 3, the same),
  resolution (`resolution_scale`), the base resolution (`scene_size`, Full),
  sharpening (`present_effect`, Automatic: CAS, FSR 1 when enlarging) and its strength (`present_cas_additional_sharpness`), smooth sky and fog (`present_dither`, on), distance sharpness (`anisotropic_override`), crisp edges (`fxaa_follow_resolution_scale`), extra smooth edges (`swap_post_effect`), glow (`bloom_strength`), motion blur (`motion_blur_strength`),
  fullscreen, the screen it opens on (`monitor`), window size.
- **Frame rate:** the frame rate (`frame_rate_limit`: 30 as on the console, 60 by default, more;
  this game already presents every frame, so the limit alone sets it), VSync, graphics accuracy,
  graphics card, DirectX or Vulkan (`gpu_backend`).
- **Game:** language (automatic, English, German, French, Spanish, Italian), skip logos, skip intro movie, the figure intro ("Short": `figure_intro_seconds`),
  achievements, quit and restart the game.
- **Portal:** virtual / both / USB / none (`portal_mode`), open menu automatically, show only my figures, *Shared progress* (`portal_shared_progress`, off: all versions of a Skylander have the same level, gold and upgrades; while it is on, don't swap or sync the figure files by hand, restoring a backup in the menu or in Core of Light is safe), figures from later games, the player menu, the portal speaker (`portal_audio`) and its
  volume (`portal_speaker_volume`), showing who talks from a trap (`portal_speaker_overlay`).
- **Controls:** the menu buttons, each with a few choices that don't clash, keyboard and mouse,
  which player the keyboard is; the info panel shows the buttons on the game's own controller
  picture.
- **Keyboard, Controller:** the keyboard's key for each controller button; what each controller
  button does in the game (`pad_map_a` ... `pad_map_rs`, e.g. a shoulder button doing B's job) and
  how strongly each player's controller vibrates (`pad_rumble_p1` / `_p2`, 10 % steps, the
  controller buzzes at each change; SwapForceRecomp #71, #73).
- **Extras:** unlock Nightmare mode (`nightmare_from_start`, off); the cheats (achievements don't
  unlock while one is on): invincible (`cheat_no_health_loss`, off), villain time only drops on
  hits (`cheat_villain_time_hits_only`, off, #18).
- **Advanced:** opens the SDK's list of every setting (F11, keyboard and mouse).

LB / RB or LT / RT switch the page, up / down pick a setting, left / right (or A) change it, B or
Start close. **Y saves** into `trapteamrecomp.toml` (only the changed lines). Settings that only apply at
start-up say so and get a gold dot when changed. For test runs `--config_file=<path>` makes the app
use another settings file.
