# Sixty-Four Samurai · SS64 Enhancements

**English** · [简体中文](README.zh-CN.md)　|　[Download 1.0.1 · Windows x64 MSI](https://github.com/Kyle2077/Sixty-FourSamurai/releases/tag/ss64-enhancements-v1.0.1)

An unofficial upgrade for the **first Samurai Shodown 64**. Switch all 11 regular fighters to toon shading, follow a sword swing through its afterimages, and see footsteps press into snow. Requires a working [Sixty-Four Samurai installation](https://github.com/RaddSpencer/Sixty-FourSamurai/releases).

<p align="center">
  <a href="docs/images/enhancements/winter.png"><img src="docs/images/enhancements/winter.png" width="740" alt="Haohmaru faces Nakoruru on blue ice as snow blows across the village and Mamahaha circles overhead"></a><br>
  <em>Haohmaru vs. Nakoruru · Winter village</em>
</p>

## Enhancements 1.0.1

- **Experimental 60 FPS fights** retain fighter and camera interpolation. Intermediate frames reuse stationary background layers, with fewer repeated projections and grass vertex uploads.
- **Fighter selection and combat** use precompiled fighter shaders to reduce the pause when you confirm a fighter. Toon outlines and stage rendering also do less redundant work.
- **Button combinations** keep each player's bindings. Custom gamepad assignments take priority over conflicting defaults in older layouts. A+B, C+D, B+C and A+B+C default to LB, LT, RB and RT, or O, L, Y and H on player one's keyboard.
- **Upgrading from 1.0.0** requires the same game folder. Close the game and run the new MSI. The installer checks your original backup. Uninstall the old enhancement first if you want to change folders.

## Install and play

1. Install the [original game](https://github.com/RaddSpencer/Sixty-FourSamurai/releases) and launch the first title once. Close it before installing the patch. Tested with **0.1.0 beta 2**.
2. Run `64samurai_enhence.msi` (unsigned). Choose the writable folder that directly contains `SamuraiShodown64.exe`. The installer backs up the original files and adds the complete model and stage pack.
3. Start the game from your usual shortcut. Press **Tab** or **Esc**. The menu starts in Simplified Chinese. Choose **游戏 → 菜单语言 / Menu language → English**.
4. For all effects, play offline with **Display → Graphics → Enhanced**. Open **Display → SS64 Enhancements** to customize the visuals.

The patch keeps your controls, saves and existing preferences. It leaves *Warriors Rage* untouched. It uses your installed game data and includes no ROM archives, BIOS or soundtrack.

## The same frame, two looks

Haohmaru and Genjuro at the same instant in the autumn village. Both captures use the same high-resolution renderer. Look at the fighters’ outlines, the grass along the boundary and the individual leaves underfoot.

| Original models · Stage enhancements off | Toon Shading · Stage enhancements on |
| :---: | :---: |
| ![Original models facing each other on the flat autumn clearing](docs/images/enhancements/maple-off.png) | ![The same pose with outlined fighters, shadows, grass and red maple leaves](docs/images/enhancements/maple-on.png) |

## Combat and stages

| Ukyo · Afterimages | Sogetsu · Water pillar |
| :---: | :---: |
| ![Ukyo leaves a chain of translucent poses behind a blue sword arc](docs/images/enhancements/ukyo.png) | ![Sogetsu summons a column of water and spray on the village street](docs/images/enhancements/sogetsu.png) |
| **Foggy Bridge · Volumetric fog** | **Genjuro’s street · Dust** |
| ![Low fog drifts around Haohmaru and Sogetsu on a wooden suspension bridge](docs/images/enhancements/fog-bridge.png) | ![Haohmaru and Genjuro kick up dust as they rush forward](docs/images/enhancements/dust.png) |

Try a throw on the bridge. The impact opens a gap in the fog while the rest keeps drifting. In the autumn village, a dash scatters leaves that settle in new places. In winter, walking and sidestepping leave tracks in snow while exposed ice stays clear.

## Settings and shortcuts

![The English SS64 Enhancements menu with Toon Shading selected](docs/images/enhancements/menu-en.png)

| Key | In a fight |
| --- | --- |
| `7` | Switch between **Original** and **Toon Shading** |
| `8` | Toggle HD surfaces and vegetation |
| `9` | Toggle atmospheric haze and light scattering |
| `0` | Toggle lighting and shadows |
| `+` / `−` | Adjust weapon trail opacity |

**Missing footprints or moving leaves?** Enable **Enhanced Stages**, **HD Stage Surfaces** and **Environmental Effects** together. The stage master switch remembers your individual choices. Sogetsu’s water pillar also needs **Enhanced Visual Effects** and **Sogetsu Water**.

**Offline play** includes optional **Game → 60 FPS fights (experimental)**. It interpolates 3D poses and leaves combat timing unchanged, with about one refresh of display delay. You can also remap button combinations or enable `236+BC` supers for Haohmaru, Genjuro and Ukyo under **Rules**.

## Restore the base game

Keep the `SS64-Original-20261220` folder inside the game directory. Close the game, then uninstall **Sixty-Four Samurai Enhancements** in **Windows Settings → Apps → Installed apps**. Do this before moving or uninstalling the original game.

<details>
<summary><strong>Build the integrated branch on Windows</strong></summary>

Use your own ROM archives and set `SS64_TOOLS` to the original setup package’s extracted `files` directory. From the repository root, run these PowerShell commands.

```powershell
./build.ps1 -Rom ./sams64.zip -Bios ./hng64.zip
./lab/buildLocal/SamuraiShodown64.exe
```

For full visuals, copy the installed `.d3m`, `.hdm`, `.ground`, `.wood` and `.leaves` files beside the locally built executable. Grass and maple placement headers are included in the source tree.

See the [regression tests](tests/README.md) and [installer project](tools/enhancements). The packaging script uses WiX 4.0.6 and accepts `-Payload`, `-Clang` (MinGW clang++.exe), `-Wix` (wix.dll) and `-WixUI` (WixToolset.UI.wixext.dll).

</details>

## Project and credits

Built on [RaddSpencer’s Sixty-Four Samurai](https://github.com/RaddSpencer/Sixty-FourSamurai). The [original game guide](docs/BASE-GAME.md) covers installation, controls, training and online play. See [upstream credits](docs/BASE-GAME.md#credits-and-licences), the [project license](LICENSE.md) and [third-party licenses](licenses).

This is an independent fan project. SNK and the other rights holders retain their respective trademarks.
