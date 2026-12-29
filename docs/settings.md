# Settings in Trap Team

Every setting of the game, page by page, with what it starts with. You find them in two places, and it's the same list:

- **In the game:** F4, or Back + RB on a controller.
- **In Core of Light:** Y (or Tab) on the game's card, before you start it.

You don't have to change anything: the game starts with the *Quality* preset and finds your portal and controller by
itself. "Next start" means the change shows after you start the game again.

## Which settings for my PC?

| Your PC | Set this |
|---|---|
| **Weak or old** (laptop without its own graphics card, handheld) | *Preset* **Performance**. Still not smooth? *Frame rate limit* **30**, that's what the console did. |
| **Normal gaming PC** | *Preset* **Quality**, that's how it starts (on a weak graphics card the setup picks *Performance*). |
| **Strong, with a 4K screen** | *Preset* **Best**. It draws nine times the pixels of the console, so it needs a strong graphics card. |

Turn on *Show FPS* to see what your PC manages, then go one step up or down.

If the picture looks broken, try *DirectX or Vulkan* first, and please [tell me](https://github.com/tsapZ/TrapTeamRecomp/issues)
which card you have.

## Graphics

| Setting | Choices (**bold** = how it starts) | What it does |
|---|---|---|
| **Preset**<br><sub>Next start</sub> | Fastest / Performance / **Quality** / Best / As on the console | Sets the most important picture settings for you, all at once.<br>Performance: for weaker PCs.<br>Quality (recommended): for most gaming PCs. Sharp on screens up to 1440p, and much faster than Best on a 4K screen.<br>Best: for 4K screens and a strong graphics card.<br>Fastest: for laptops and PCs without a graphics card of their own. A bit softer than on the Xbox 360.<br>As on the console: the picture of the Xbox 360, at 30 FPS.<br>From Performance to Quality to Best, each step roughly halves the frame rate. |
| **Resolution**<br><sub>Next start</sub> | 1x (720p) / **2x (1440p)** / 3x (4K) / 4x | How finely the game draws its picture. 1x is close to the console.<br>2x: sharp on screens up to 1440p.<br>3x: for 4K screens.<br>Higher is sharper but slower: each step roughly halves the frame rate. |
| **Base resolution**<br><sub>Next start</sub> | Low (960x544) / Original (1040x620) / **Full (720p)** | How large the game draws its 3D world, before "Resolution" makes it larger.<br>Low: softer, for weak PCs.<br>Original: as on the Xbox 360, a bit soft.<br>Full: sharper at every step of "Resolution".<br>Full costs about a fifth of the frame rate at 2x and almost nothing at 1x. Only works with DirectX 12. |
| **Sharpening**<br><sub>Next start</sub> | Off / On / **Automatic** | Makes the finished picture crisper.<br>Off: a softer picture.<br>On: sharper.<br>Automatic (recommended): sharper too, and better than On when your screen is larger than the picture.<br>Costs almost nothing. The methods behind it are called CAS and FSR. |
| **Sharpening strength**<br><sub>Next start</sub> | **Normal** / High / Maximum | How strongly "Sharpening" works.<br>Normal: gentle.<br>High: shows more fine detail.<br>Maximum: can look grainy.<br>Changes nothing while "Sharpening" is off, or while Automatic enlarges the picture (for example 2x on a 4K screen). |
| **Smooth sky and fog**<br><sub>Next start</sub> | **On** / Off | The colours of skies and fog fade softly into each other.<br>Off: you may see stripes in them. |
| **Distance sharpness** | Off / 4x / 8x / **16x** | Keeps floors and walls sharp, also far away from you.<br>Off: they blur in the distance.<br>16x (recommended): sharp all the way.<br>Costs about 1 % of the frame rate. Many games call this texture filtering. |
| **Crisp edges** | **On** / Off | The game smooths jagged edges by itself.<br>On (recommended): the picture stays sharp while it does, also at a resolution of 2x and more.<br>Off: as on the console, but blurry from 2x on.<br>Costs nothing. |
| **Extra smooth edges**<br><sub>Next start</sub> | **Off** / On / Strong | Smooths jagged edges once more, over the whole picture.<br>Off (recommended).<br>On, Strong: smoother edges, but for now the picture also gets darker and paler (a known bug). |
| **Glow** | Off / Weak / **Original** / Strong | The soft shine around bright places and lights.<br>Off: a clearer, slightly darker picture.<br>Original: as on the console.<br>Strong: more shine.<br>Costs nothing. Many games call this bloom. |
| **Motion blur** | **Off** / Reduced / Original | Smears the picture when something moves fast or the camera turns quickly.<br>Off (default): best above 30 FPS.<br>Original: as on the console, makes 30 FPS look smoother.<br>Costs nothing. |
| **Fullscreen**<br><sub>Next start</sub> | **On** / Off | The game fills the whole screen.<br>Off: it runs in a window. |
| **Monitor**<br><sub>Next start</sub> | Automatic, or one of your monitors | Which screen the game opens on, from the next start.<br>Automatic: the one Windows picks, usually the main screen (1). |
| **Window size**<br><sub>Next start</sub> | **Automatic** / 1280x720 / 1920x1080 / 2560x1080 (21:9) / 2560x1440 / 3440x1440 (21:9) / 3840x1600 (24:10) / 3840x2160 / 5120x1440 (32:9) | How large the window is when fullscreen is off.<br>Automatic (recommended): in fullscreen the game takes the shape of your screen.<br>Wider than 16:9 (ultrawide): shows more to the sides, in fullscreen too.<br>A larger window doesn't make the picture finer, "Resolution" does that. |
| **Ultrawide: menus not stretched** | **On** / Off | Only for screens and windows wider than 16:9 (ultrawide).<br>On: health bars and menus keep their normal shape, at the edges of the picture.<br>Off: they are stretched to the full width. |
| **Graphics accuracy**<br><sub>Next start</sub> | **Automatic** / Fast / Exact | How exactly your PC copies the graphics of the Xbox 360.<br>Automatic (recommended): picks what suits your graphics card.<br>Fast: the highest frame rate.<br>Exact: worth a try when surfaces look wrong. Costs about a third of the frame rate.<br>Only works with DirectX 12. |
| **Graphics card**<br><sub>Next start</sub> | Automatic, or one of your graphics cards | Which graphics card draws the game, for PCs with more than one. |
| **DirectX or Vulkan**<br><sub>Next start</sub> | **Automatic (DirectX 12)** / DirectX 12 / Vulkan / New Vulkan (experimental) | Two ways for the game to use your graphics card. If all is well, leave it on Automatic.<br>DirectX 12: tested the most.<br>Vulkan: just as fast. Worth a try when the game crashes or the picture looks wrong.<br>New Vulkan (experimental, was called Native Vulkan): faster on weak graphics cards and handhelds. Some effects may look wrong, and there are no PlayStation button icons. |

## Frame rate

| Setting | Choices (**bold** = how it starts) | What it does |
|---|---|---|
| **Frame rate limit** | 30 (original) / **60** / 120 / 144 / 165 / 200 / 240 | How many pictures a second the game shows at most: more looks smoother. The game was made for 30 and keeps its normal speed above that.<br>Best: as many as your screen can show (60, 144 ...). If your PC can't reach that, the game runs as fast as it can. |
| **VSync** | **On** / Off | Keeps the picture from tearing.<br>On: the picture never splits in two when the camera moves.<br>Off: reacts a tiny bit faster, but the picture can tear. Good with a FreeSync or G-Sync screen. |
| **Show FPS** | On / **Off** | Shows the game's frame rate in the top left corner. F3 switches it in the game too. |
| **Show FPS details** | On / **Off** | Under the frame rate: the lowest, average and highest of the last five seconds. |

## Game

| Setting | Choices (**bold** = how it starts) | What it does |
|---|---|---|
| **Language**<br><sub>Next start</sub> | **Automatic** / English / Deutsch / Français / Español / Italiano | Text and voices: the ones your disc has.<br>Automatic: the language of Windows, if the disc has it. |
| **Skip logos**<br><sub>Next start</sub> | On / **Off** | Skips the Activision and Toys for Bob logo videos at start-up. |
| **Skip intro movie** | On / **Off** | Skips the long movie at the start of a new game. |
| **Skip dialogue with B** | On / **Off** | The skip button skips all cutscenes and dialogue in the levels, even those the game only lets you skip when you play a level again. Nothing is skipped without a press. |
| **Skylander intro** | **Original** / Short | When a Skylander comes onto the portal, the game shows it with its name before you can play.<br>Original: about 4.5 seconds.<br>Short: 1.5 seconds. Changing figures is about 3 seconds quicker. |
| **Skip movies with a button** | Off / **Start** / A / Start or A | Ends the movie that is playing when you press this button, as if it had played out. Scenes the game draws itself are not movies and play as usual. |
| **Discord status** | **On** / Off | Shows on your Discord profile which Skylanders game you play, with which Skylander and where, while the Discord app runs on this PC.<br>Your Discord friends see it. Switch it off here if you don't want that. |
| **Volume** | Off ... **100 %** | How loud the game is, heard while you change it.<br>Windows' own volume stays as it is. |
| **Sound output**<br><sub>Next start</sub> | Automatic / **Stereo** | Stereo (recommended): you hear every voice with headphones or two speakers, whatever Windows is set to.<br>Automatic: surround sound, for real surround speakers that are set up in Windows. |

## Camera

| Setting | Choices (**bold** = how it starts) | What it does |
|---|---|---|
| **Free camera (experimental)** | On / **Off** | More cameras besides the game's own: pick one below. When the game shows something itself, it takes its camera back.<br>This is new and only tried in the first levels: if the camera gets stuck, switch it off here, and please report where. |
| **Camera** | The game's / **Third person** / Turned | Third person: behind your Skylander, turning with it.<br>Turned: you turn it with the right stick (or the right mouse button), and it keeps its direction while you walk. |
| **Field of view** | Original / 60° / 70° / 80° / 90° / **100°** / 110° / 120° / 130° | How much you see at once with the added cameras. Higher shows more to the sides. The game's own camera stays as it is. |
| **Turning speed** | 0.5x / 0.75x / **1x** / 1.25x / 1.5x / 2x | How fast the right stick turns the camera. |
| **Invert left / right** | On / **Off** | Right on the right stick (or the mouse) turns the camera the other way. |
| **Invert up / down** | On / **Off** | Up on the right stick (or the mouse) turns the camera the other way. |
| **Mouse look** | **On** / Off | Hold the right mouse button and move the mouse to turn the camera. |
| **Third person: distance** | 6 / 8 / **10** / 12 / 15 / 20 | How far the third-person camera stays behind your Skylander. |
| **Third person: camera angle** | 0° / 10° / 15° / **20°** / 25° / 30° / 40° | How far the third-person camera looks down at your Skylander, in degrees. |

## Portal

| Setting | Choices (**bold** = how it starts) | What it does |
|---|---|---|
| **Portal**<br><sub>Next start</sub> | **Automatic (menu + real portal)** / Virtual (menu only) / Real portal only / None | Where the figures come from.<br>Automatic: the portal menu (Xbox button) has every figure, and a real Portal of Power works too as soon as it's plugged in.<br>Virtual: only the menu; a real portal is ignored.<br>Real portal only: no menu.<br>None: no portal at all.<br>Real figures are backed up in figures\\real before the game writes to them. |
| **Open menu automatically** | **On** / Off | When the game asks for a Skylander, the portal menu comes up for that player. |
| **Menu takes Skylander off** | On / **Off** | What happens when you open the portal menu while playing.<br>Off: your Skylander stays on and the game pauses.<br>On: your Skylander comes off, as if you lifted the toy, and the game shows its own portal screen. Closing the menu puts it back on. |
| **Show only my figures** | On / **Off** | The portal menu lists only the figures you have a figure file for, in Documents\\Skylanders\\Figures (for example copies of your own toys).<br>Off: every Skylander of the game. |
| **Figures from later games** | On / **Off** | Also shows the tabs of later games, with figures of the Skylanders this game knows.<br>Those figures are among each Skylander's versions (Y) anyway; the game plays them as its own. |
| **Portal speaker** | **On** / PC speakers / Off | Trapped villains talk through the portal's speaker.<br>On: on your real portal's own speaker when it has one (Portal on Real portal only, or on Automatic with a Trap Team portal), else on the PC's speakers.<br>PC speakers: always on the PC, also with Real portal only.<br>Off: silent. |
| **Portal speaker volume**<br><sub>Next start</sub> | **100 %** / 75 % / 50 % / 25 % | How loud the portal speaker plays: on the PC's speakers, and on a real PS3/Wii U portal's own speaker (lower it if the portal's sound distorts). |
| **Show who talks** | **On** / Off | While a trapped villain talks through the PC's speakers, its picture shows at the bottom left with a ring that pulses to its voice. |
| **Trap light** | **Xbox 360** / Wii U | The trap light of a real Trap Team portal (Automatic mode).<br>Xbox 360: on while your villain talks, as on an Xbox 360.<br>Wii U: fades in and out with its voice, and flashes when it is summoned, as on the Wii U and Xbox One. |

## Menu buttons

| Setting | Choices (**bold** = how it starts) | What it does |
|---|---|---|
| **Portal menu** | **Xbox, Back+Start, hold Back** / Xbox button only / Back+Start, hold Back / Back+Start only | What opens the portal menu on a controller (keyboard: F6). Applies to every controller.<br>If the Xbox button also opens the Xbox Game Bar, turn the Game Bar off in Windows. |
| **Portal overview** | **Back+Y** / Back+B / Off | Opens the portal overview: see what is on the portal and take each figure or the magic item off on its own (keyboard: F5). |
| **Quick swap** | **Back+X** / Off | Puts the Skylander you played before back on the portal without opening the portal menu; press it again to swap back (keyboard: F2). |
| **Player menu** | **L3+R3 (press both sticks)** / Back+LB / Off | Opens the player menu: which controller plays as which player (keyboard: F9). |
| **Settings menu** | **Back+RB** / Back+X | Opens this menu (keyboard: F4). With Back+X, Quick swap has no button. |
| **Keyboard and mouse** | **On** / Off | Play with the keyboard as a controller. |
| **Keyboard plays as** | **Player 1** / Player 2 | Which player the keyboard controls. Controllers are assigned in the player menu (L3 + R3). |

## Extras

| Setting | Choices (**bold** = how it starts) | What it does |
|---|---|---|
| **Unlock Nightmare mode** | On / **Off** | The hardest difficulty can be picked right away, without finishing Story Mode first.<br>Your save stays as it is: with this off, Nightmare is locked again until you unlock it. |
| **Show cheats** | **On** / Off | Off takes every cheat off this page and switches them off; achievements unlock as usual again. |
| **No achievements with cheats** | **On** / Off | On: while a cheat is on, achievements don't unlock.<br>Off: they unlock with cheats too.<br>Your achievements are only on this PC either way. |
| **Invincible** | On / **Off** | Your Skylanders don't lose health when they get hit. Only the first hit after a Skylander comes in still counts: that's how the game tells your Skylander from the enemies.<br>While this is on, achievements don't unlock (unless "No achievements with cheats" is off). |
| **Traptanium boost always on** | On / **Off** | Trap Masters always have their Traptanium boost: their weapon glows and grows, and their hits do 1.5 times the damage, not only in the fights where the game turns it on.<br>While this is on, achievements don't unlock (unless "No achievements with cheats" is off). |
| **Always critical hits** | On / **Off** | Every hit of your Skylanders is a critical hit.<br>While this is on, achievements don't unlock (unless "No achievements with cheats" is off). |
| **Elemental power everywhere** | On / **Off** | Your Skylanders get their element's bonus in every area, as if each area were theirs.<br>While this is on, achievements don't unlock (unless "No achievements with cheats" is off). |
| **Villain time only drops on hits** | On / **Off** | A villain you play from a trap no longer runs out of time by itself: its bar only goes down when it gets hit, like a health bar.<br>While this is on, achievements don't unlock (unless "No achievements with cheats" is off). |
| **Max gold** | On / **Off** | Every Skylander you put on the portal comes with full gold (65000) and keeps it like gold it earned. Its backups (portal menu &gt; details &gt; Y) still have the old amount.<br>While this is on, achievements don't unlock (unless "No achievements with cheats" is off). |
| **Gold multiplier** | **Off** / x2 / x3 / x5 / x10 | Gold your Skylanders pick up counts this many times. The game saves it to the figure like any gold it earns, up to its limit of 65000.<br>While this is on, achievements don't unlock (unless "No achievements with cheats" is off). |
| **XP multiplier** | **Off** / x2 / x3 / x5 / x10 | XP your Skylanders pick up counts this many times, so they level up faster. The game saves the levels to the figure.<br>While this is on, achievements don't unlock (unless "No achievements with cheats" is off). |

## More

- The menu also has a **Keyboard** page (every key of the game, yours to change) and a **Controller** page.
- *Advanced* has the raw list of every setting there is, also on F11. Most of it is for looking into problems.
- Something is unclear or missing here? [Ask](https://github.com/tsapZ/TrapTeamRecomp/issues) or come to the
  [Discord](https://discord.gg/H86sdTmWG7).

<sub>This page is made from the game's own menu texts (Core of Light, `maintainer/settings_doc.py`).</sub>
