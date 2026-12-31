<div align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/rdr/main.webp" width="760" alt="The title screen of Red Dead Redemption">

**Red Dead Redemption Fusion Fix** skips the startup logos and, if you want, the title screen, and fixes stutter with high polling rate mice.

[Website](https://thirteenag.github.io/wfp#rdr) · [Source Code](https://github.com/ThirteenAG/WidescreenFixesPack/blob/master/source/RedDeadRedemption.FusionFix/dllmain.cpp)

</div>

---

## Fixes

- **Frame pacing** - the game's Framerate Cap spaces frames more evenly during gameplay when V-Sync and DLSS Frame Generation are off. Choose the rate under Options > Graphics
- **High polling rate mice** - mice with up to 8000 Hz no longer stall frames, and none of their movement is lost
- **Mouse pointer** - hidden while you play with a controller; it comes back as soon as you move or click the mouse

---

## New Options

The game has a new tab: **Options > Plugins**, on the title screen and in the pause menu.

<table>
<tr>
<td width="58%" valign="middle">

- **Skip intro** - starts at the title screen, past the Rockstar Games and Double Eleven logos. On by default
- **Skip menu** - continues your latest story save right away, without the title screen and the list of game modes. Without a save, the game asks what to do. Main Menu in the pause menu still shows the title screen with Hardcore and Undead Nightmare. Off by default

</td>
<td width="42%" valign="middle" align="center">

<img src="https://raw.githubusercontent.com/ThirteenAG/FusionFixPreviews/main/readme/rdr/menu.webp" width="360" alt="The page of the fix under Options, Plugins">

Options > Plugins

</td>
</tr>
</table>

- **Preset** - Vanilla shows the logos and the title screen, Recommended skips the logos, Enhanced skips both
- **Check for updates** - off by default. On asks fusionfix.io once per start whether a newer version is out and names it in the help line of the Plugins list; FusionFixHub opens when you close the game. Off makes no network request

Skip intro and Skip menu need a restart. The texts of the fix are in English, French, German, Italian and Spanish.

---

## Known limits

- The game keeps its original frame rate choices of 30, 60, 90, 120 and 144 FPS
- The PC version already has widescreen, window modes, a resolution list, anti-aliasing and controller support, so the fix adds nothing there
- The "Precompiling shaders" screen still appears when the game needs it

---

## Installation

1. Download the `.zip` from this release.
2. Extract it into the game folder, beside `RDR.exe`, keeping the folders of the archive.
3. Launch the game as usual. Change the settings under **Options > Plugins**, on fusionfix.io or in FusionFixHub. The fix creates `plugins/RedDeadRedemption.FusionFix.cfg` on its first start.

<details>
  <summary> Non-Windows users (Proton/Wine) - click to expand </summary>
<br>

Wine has to be told to load the `dinput8.dll` that comes with this fix.

**Method 1**: set the `WINEDLLOVERRIDES` variable. On the command line, put this in front of the usual start command:

```
WINEDLLOVERRIDES="dinput8=n,b"
```

In Steam, open the properties of the game and set `LAUNCH OPTIONS` to `WINEDLLOVERRIDES="dinput8=n,b" %command%`.

**Method 2**: run `winecfg` with the Wine prefix of the game, open the `Libraries` tab, add `dinput8` and check that the list shows it with the `(native, builtin)` suffix.

</details>

---

## Support the project

This project is only possible because of Fusion Fix sponsors. If you would like to see further updates and improvements, consider supporting it.

<p align="center"> <a href="https://patreon.fusionfix.io/" target="_blank"><picture><source media="(max-width: 768px) and (prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark&layout=mobile"><source media="(max-width: 768px)" srcset="https://fusionfix.io/credits/supporters.svg?layout=mobile"><source media="(prefers-color-scheme: dark)" srcset="https://fusionfix.io/credits/supporters.svg?theme=dark"><img width="100%" src="https://fusionfix.io/credits/supporters.svg"></picture></a> <br /> <a href="https://github.com/sponsors/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/github-dark.svg"><img src="https://thirteenag.github.io/img/buttons/github.svg" width="250"></picture></a> <a href="https://ko-fi.com/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/kofi-dark.svg"><img src="https://thirteenag.github.io/img/buttons/kofi.svg" width="250"></picture></a> <a href="https://paypal.me/SergeyP13"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/paypal-dark.svg"><img src="https://thirteenag.github.io/img/buttons/paypal.svg" width="250"></picture></a> <a href="https://www.patreon.com/ThirteenAG"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/patreon-dark.svg"><img src="https://thirteenag.github.io/img/buttons/patreon.svg" width="250"></picture></a> <a href="https://boosty.to/thirteenag"><picture><source media="(prefers-color-scheme: dark)" srcset="https://thirteenag.github.io/img/buttons/boosty-dark.svg"><img src="https://thirteenag.github.io/img/buttons/boosty.svg" width="250"></picture></a><br><br> </p>
