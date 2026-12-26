<div align="center">

<img src="https://thirteenag.github.io/screens/re5/main2.jpg" width="760" alt="Resident Evil 5 Fusion Fix">

**Resident Evil 5 Fusion Fix** puts the HUD at the edges of wide screens, fixes camera near clipping in co-op and the menus' side panels, and adds modern controls, a knife parry, a colour filter switch, more detailed distant models, a depth of field switch, separate field of view settings for walking and aiming, a side-by-side split screen layout, intro skipping, window modes, play in the background and Logitech RGB lighting.

[Website](https://thirteenag.github.io/wfp#re5) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/ResidentEvil5.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **Uroboros Mkono** — In Chapter 5-2, the weak spots open after the same flamethrower time at higher frame rates as at 30 FPS.
- **Co-op camera** — Correct near clipping that lets the camera see through walls.
- **Widescreen HUD** — On screens wider than 16:9 the game keeps its whole HUD in a centred 16:9 box. The fix moves the life gauges, ammo, partner status, action buttons, prompts (boxes and their text together), the chapter title and the saving notice to the screen's edges, keeping their size. The inventory, map and menus stay centred as the game draws them; markers placed over characters and items stay on them.
- **Menu side panels** — The black panels beside the 16:9 menus covered only part of the sides at most resolutions; they now cover them fully.
- **Resolution limit** — The game's window could not be larger than 4096x4096, so wider or taller resolutions (5120x1440, 7680x2160, supersampled modes) were cut down to 4096. Larger sizes now work.
- **Resolution list** — The game left out display modes whose width isn't a multiple of eight, such as 1366x768. The list now offers every mode the graphics card reports, and the real modes always fit in it.
- **Cutscene edge line** — With cutscene borders off a thin black line crossed the lower part of cutscenes and the opening movie. It is gone.
- **Subtitles in short scenes** — Subtitles were far too high when the camera briefly shows something in the level, such as the broken ladder in Chapter 1-2. They are now at the same height as in gameplay or, with the bars above and below, as in other cutscenes.
- **Cutscene subtitles on ultrawide screens** — With the bars above and below, subtitles in cutscenes were hidden under the lower bar. They are now inside the picture, at the same height as on a 16:9 screen.
- **Keyboard menus** — The inventory, the pause menu and the shop and item management screens between chapters took only the arrow keys and Enter. The keys you bound to move forward, back, left and right now move the cursor there too, and your Contextual Action key selects and puts down an item you are moving, so your hand can stay on the movement keys. Arrows, Enter and Space still work (and put down a moved item too), and your own key bindings are followed.
- **Opening movie** — On screens between 16:9 and 2.35:1 (e.g. 21:9) the game enlarged the 2.35:1 opening movie past the screen's sides; it now shows the whole picture.
- **Dying screen** — With a changed field of view the dying screen effect keeps its look and covers the whole screen.
- **Movies above 30 fps** — Replaced movies with 60 fps could keep cutting to black, and the opening's subtitles and credits ran at double speed over them. The picture no longer cuts to black, and the text comes at the right time.
- **Display lost error** — When another program took over the screen or the display mode changed while the game was restoring its picture (after alt-tab, for example), the game could quit with a "D3DERR_DEVICELOST : getDevice()->Reset" error. It now waits until the picture can be restored and carries on.
- **High polling rate mice** — With a 4000 or 8000 Hz mouse the frame rate dropped to a few frames per second, or the picture froze, while the mouse moved. The game now runs at its full frame rate, and mouse look keeps exactly the same speed.

## Options

- **Field of view** — Adjusts the gameplay view. Aiming has its own setting; scopes and cutscenes keep their original framing.
- **Aiming field of view** — Adjusts the view while a gun or the knife is raised; 1.0x keeps the game's own aiming view. The view changes between the two with the game's own aiming movement.
- **Aiming mouse sensitivity** — Multiplies the mouse speed while a gun or the knife is raised, scopes included, on top of the game's mouse speed, with the classic and the modern controls alike; the camera's speed outside the aim stays the game's. 1.0x keeps the game's speed.
- **HUD aspect ratio** — Auto spreads the HUD across the whole screen; 4:3, 16:9, 21:9 or 32:9 keep it in a centred box of that shape.
- **Cutscene borders** — Letterbox keeps the game's bars above and below, Pillarbox keeps cutscenes inside the 16:9 area with bars at the sides on wider screens, Both (default) does both, as the game looks on a 16:9 screen, and Off fills the screen. With Off or Pillarbox, the picture fills the height and keeps its framing. Subtitles use the same position and size as in gameplay. Wider views show more at the sides.
- **Split screen layout** — Game keeps the game's own split screen (one player above the other, its split mode option chooses the size). Side by side gives each player the left or right half; on a 32:9 screen that is a 16:9 view per player. Each player's HUD sits at the edges of their half (inside the HUD aspect ratio box of that half), at the size it has in single player where the half is wide enough; prompts, subtitles and the pause menu stay centred in the half.
- **Frame rate limit** — 60 FPS by default, Unlimited, monitor refresh rate or a chosen rate. This works alongside the game’s own frame rate option.
- **Menu language** — Choose the Plugins-page language in FusionFixHub or the settings file; Auto follows the game. Reopen the page to apply it.
- **Confine cursor** — On or Off; applies while playing.
- **Pause when unfocused** — Off keeps the game running while another window is active (windowed and borderless); it still ignores keys, mouse and pad meant for other windows.
- **Check for updates** — Off by default; when on, a newer version is announced in the Plugins list and FusionFixHub opens after the game exits.
- **Skip intro** — Skip the logos and the logo movie at start-up and confirm the start-up notices that only have an OK button ("Load successful", the auto-save notice); story movies stay.
- **Skip title prompt** — Go past the PRESS ANY KEY screen at start-up.
- **Responsive menus** — Menu pages and transitions open almost instantly: the fades between pages and the blink of a chosen row take a few frames, and menu sounds and music play as before. In split screen the Organize and Buy screens keep their usual pace.
- **Start on Ready** — The item management screen (Organize, Buy, Ready) shown before a chapter and after a continue opens with the cursor on Ready instead of Organize, so confirming repeatedly starts the game. In split screen it does so for both players. Item Management in the main menu still starts on Organize.
- **Local by default** — The Network screen shown before a chapter (Continue and Chapter Select) opens with Network Selection on Local instead of Online. Online can still be chosen there.
- **Auto Continue** — After a death in local play, automatically choose Yes to continue from the last checkpoint.
- **Window mode** — Windowed or borderless when the game's full screen option is off.
- **RGB lighting** — Support [Logitech G LIGHTSYNC RGB Lighting](https://www.logitechg.com/innovation/lightsync-rgb.html).
- **Shadow resolution** — Sharper shadows: the game's High shadow quality uses 2048 or 4096 shadow maps instead of 1024. Needs a restart.
- **Water resolution** — Sharper reflections in the water and a sharper view below its surface: 1024 or 2048 textures instead of the level's own, which are mostly 128. Needs a restart.
- **Colour filter** — Off removes the yellow-orange colour grade of the levels; the game's own Special Settings filters still work.
- **Increase level of detail** — Characters, enemies, objects and scenery keep their most detailed models at any distance instead of switching to simpler ones far away, whatever the game's LOD option is set to.
- **Depth of field** — Off keeps the whole picture sharp in cutscenes and the gameplay scenes that blur the background or foreground.
- **Modern controls** — Controls like Resident Evil 6, for pad and keyboard/mouse:
  - The over-the-shoulder camera turns behind you while you run. Use the right stick or mouse to look around freely. It uses the game's own camera rig and wall handling; the mouse turns the view 1:1 in the same frame (the game's camera smoothing stays for the pad).
  - Movement relative to the camera; walking, running and stopping are the game's own.
  - Aiming turns the character to where the camera looks; the crosshair/laser is the game's.
  - Walking while aiming and shooting, with the knife out, while reloading and while switching weapons: the legs play the weapon's own walk clips while the upper body keeps the aim, shot, reload or switch. Reloading or switching outside the aim, the character also turns with the stick and runs (the weapon's run clip) when the run button is held, and the camera stays free.
  - One-button reload on the move: X on the pad when no X prompt is up (the keyboard's reload key already works outside the aim).
  - Quick turn: A with the stick toward the camera (keyboard: the quick turn key); the camera swings behind. With RE6 movement on, A with the stick toward the camera walks backwards instead.
  - Dodges: while aiming, A with the stick to a side or back (keyboard: the quick turn key with a direction) plays the game's avoid actions (the dodges of the QTEs): a side roll or a jump back.
- **RE6 movement** — Dives, slides and fighting from the ground, as in Resident Evil 6. Needs modern controls.
  - Dive: while aiming a gun, A with the stick in any direction (keyboard: the quick turn key with a direction). Release the aim to land on your feet, or keep it held to stay down. It replaces the dodges of modern controls. With the knife raised, dives to the sides and forward end on your feet, and back is still the jump back.
  - Crouch: while aiming a gun, A without the stick (keyboard: the quick turn key) ducks for a moment. On the pad, X reloads while aiming instead of A.
  - On the ground: aim, shoot, reload and switch weapons as usual. Hold a direction to crawl; flick the stick left, right or back to roll. On the keyboard W crawls forward, A, D and S roll, and holding Left Ctrl (when no action of the game is assigned to it) crawls in any direction. Release the aim to get up, with a direction held straight into a run.
  - Slide: hold the run button and a direction and press the aim, on the run or from standing. Steer with the stick or the aim; pull the stick back early in the slide to turn around. Keep the aim held to stay on the ground; release it to run on, or to get up when no direction is held.
  - Shooting and reloading work from the second part of a dive or slide on.
  - The keyboard keys of Resident Evil 6 work too when they aren't assigned in the game's own key settings: Z, C, X and 3 dive left, right, back and forward and 2 crouches, with or without the aim, and Space works like the quick turn key while aiming. With the game's default keys only Z is free.
  - Enemy attacks do no damage during the moving part of a dive or slide; on the ground, while crouching and while rolling they do. A light hit leaves the character on the ground; a grab, a rescue or a cutscene ends the move.
  - It works in single player, local split screen and online co-op. Online, both players need this fix and the option on; with any other partner the moves are off, and in versus they always are.
- **Controller icons** — Auto, Xbox, PlayStation or Nintendo button symbols in the prompts and the action buttons; Auto and Xbox keep the game's own.
- **Laser sight with keyboard/mouse** — Keyboard/mouse aiming shows the weapon's laser sight instead of the crosshair (the sniper scope keeps its reticle). The laser ends where the shots land and its dot shows there on walls, the ground and objects as well as on enemies, including enemies the weapon's own laser would pass through.
- **Input change message** — Off (default) hides the message the game shows at the top left when you switch between a controller and keyboard/mouse ("Control scheme changed to controller."). The button prompts still change to the device you use.
- **Turn with the keyboard** — For keyboard and mouse with the game's control Type A: the left and right keys turn the character at Type B's speeds instead of sidestepping, standing, walking, running and backing up, and the mouse keeps turning too. Off by default. Gamepads and Type B are not affected; with modern controls it doesn't apply.
- **Turn speed while moving** — How fast the character turns while walking and running, with the mouse or a stick. The game turns much slower on the move than standing still, slowest while running; 1.0x keeps the game's speed, higher values turn faster. With modern controls the camera turns freely, so this doesn't apply there.
- **Knife parry** — Raise or swing the knife just before a Majini's melee attack or grab lands to block it: no damage (a grab doesn't latch on), the character plays the game's guard reaction (or keeps swinging) and the enemy reels as from a head shot, which opens the usual melee prompt for a follow-up.

---

## Installation

1. Download the fix archive from this release.
2. Extract the archive into the game folder, beside the game executable, preserving the folders in the archive.
3. Launch the game once to create `scripts/ResidentEvil5.FusionFix.cfg`.
4. Configure the fix in the game's Options (GAME SETTINGS and PLUGINS), on fusionfix.io or in FusionFixHub. Restart the game when an option requires it.

## Settings

The game's Options menu (at the title screen and in the pause menu) has the fix's settings: **GAME SETTINGS** gets
Field of view, Aiming field of view, Modern controls, RE6 movement, Laser sight with keyboard/mouse and Knife parry under the game's own rows (its Restore
to default resets them too), and the added **PLUGINS** row lists the fix and every other loaded plugin with settings.
Each plugin's page has its preset, its settings or a row per category that opens them, and Restore defaults for that page. Click the left arrow to decrease a value and the right arrow to increase it. The lists scroll with the mouse wheel too, and Back returns to the row you came from. FusionFixHub and fusionfix.io change
the same settings; the first launch creates `scripts/ResidentEvil5.FusionFix.cfg`. **Vanilla** shows the logos; **Recommended** skips them, opens the item management screen on Ready and keeps the most detailed models at any distance; **Enhanced** also turns off the colour filter and depth of field and makes the menus respond almost instantly, and adds RE6 movement to modern controls. Modern controls, turn with the keyboard, laser sight, turn speed while moving, aiming mouse sensitivity and knife parry remain player choices. The field of view, aiming field of view, aiming mouse sensitivity, HUD aspect ratio, cutscene borders, split screen layout, controller icons, frame rate limit, cursor confinement, pause when unfocused, colour filter, level of detail, depth of field, modern
controls, RE6 movement, turn with the keyboard, laser sight, turn speed while moving, knife parry, start on Ready, responsive menus and update check apply at once. Reopen the Plugins page after changing its language;
window mode, intro skipping and RGB lighting apply after a restart. The window mode and update check are the player's choice.

## Known limits

- The fix is made for the current Steam release of Resident Evil 5 Gold Edition (`re5dx9.exe`). The older Games for Windows Live release is not supported: the fix shows a message and the game closes.
- The game is already Hor+ at any aspect.
- Movies keep their proportions as the game fits them (the 16:9 logo movies with black bars at the sides on wider
  screens; the 2.35:1 opening movie with its baked bars zoomed past), so there is no movie setting.
- The PAUSED label stays where the game places it in the 16:9 area.
- The fix doesn't force a window mode: **Window mode** applies when the game's own full screen option is off.
- The controls are the game's own (tutorial texts still describe the original controls), and the controller diagrams in the options keep their Xbox labels.
- Modern controls: the camera and the legs are local. In online co-op the partner's game sees the character's actions,
  position and facing as usual; walking while aiming, reloading or switching is off online (the partner's game would
  not move the character), so these stand still there as in the original game. RE6's quick shot is not added: RE5 has
  no unaimed shot animation. Dodges use the QTE dodge animations (side steps and a back step);
  RE6 movement replaces them with dives.
- Walking while aiming uses the forward, back and strafe clips of the weapon in hand; diagonals play the nearest one,
  turned toward the real direction. There are no footstep effects for these steps.
- Knife parry: only the Majini family's melee attacks (punches, kicks, weapon swings, shield and spear attacks, Plaga
  whips) and grab attempts; a grab that already holds the character, kill moves, knock-downs, fire and explosions, bosses and other enemies hit as usual. Off in online
  sessions (the enemy's reaction belongs to the machine that owns it). No extra spark effect: the feedback is the
  guard reaction, the enemy's flinch and pad rumble.
- The camera's up/down follows the game's camera invert option; the up/down range is the game's own look-up and
  look-down camera poses.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>
