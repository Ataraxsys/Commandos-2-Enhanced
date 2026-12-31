# comm2enhanced

Unofficial mod for the original **Commandos 2: Men of Courage, released in 2001**. It adds resolutions up to 3840x2160 and draws the characters from their 3D models at that resolution.

It does not work with *Commandos 2 - HD Remaster* (2020), which is a separate game.

[Download the latest release](https://github.com/Ataraxsys/comm2enhanced/releases/latest) or jump to [Install](#install), [Settings](#settings), [Build](#build).

![Savo Island, whole map in 4K](images/savo_4k.jpg)

The GOG version of the 2001 game stops at 1280x1024. People got widescreen by hex-editing `comm2.exe`, but 1920x1080 done that way came with severe bugs and a tiny interface. [Commandos2-ModernPatch](https://github.com/TweenzY-Y/Commandos2-ModernPatch) by TweenzY-Y is another mod for the 2001 game, and it also runs in Full HD.

| | 2001 game (GOG) | With the mod |
|---|---|---|
| Highest resolution | 1280x1024 | 3840x2160 |
| 16:9 | hex-edited exe, 1280x720 in practice | up to 3840x2160 |
| Mouse, camera and zoom | 25 fps | screen refresh rate |
| Character movement | 25 fps | up to the screen refresh rate |
| Game speed | 25 fps | 25 fps |

Here is Savo Island in both, zoomed out as far as each one allows:

![2001 game and mod, whole map](images/savo_full.jpg)

## Install

> [!WARNING]
> I have only run this on Linux, with GE-Proton11-3 and an AMD RX 9070 XT. Nobody has tried it on Windows yet. It should need Windows 10 or later and OpenGL 3 or later. If you try it, please open an [issue](https://github.com/Ataraxsys/comm2enhanced/issues) to say whether it worked.

You need the GOG `comm2.exe` of the 2001 game (version 1.20). It isn't included here, and the mod leaves the file untouched.

1. Download the zip from the [latest release](https://github.com/Ataraxsys/comm2enhanced/releases/latest).
2. Put `dinput.dll` and `comm2enhanced.dll` next to `comm2.exe`.
3. On Linux, add this to the Steam launch options. Without it the game starts unmodded.

   ```
   WINEDLLOVERRIDES="dinput=n,b" %command%
   ```

   In another launcher, set the same `WINEDLLOVERRIDES` environment variable.

The first time you start the game, the mod picks the largest resolution your screen can show and an interface size to match. If your `comm2.exe` is a different version, a message says so and the game runs without the mod.

<details>
<summary>SHA-256 of the supported comm2.exe</summary>

```
f4ca330c86ad3fad293a26ba2d3425dbb69002494e6fb524e13936fcb60253be
```
</details>

To uninstall, delete `dinput.dll` and every file whose name starts with `comm2enhanced`.

## Features

### Picture

The 2001 game renders its 3D characters at low resolution and pastes them onto the map. The mod renders the same models and textures at screen resolution, along with the portraits, interiors, water and hover outlines. The sniper scope is redrawn too, at the size of the cursor. Cutscenes that play inside a mission use the full resolution and keep their original framing.

All filters are off by default. You can turn on linear, sharp bilinear or FSR 1 separately for the textures, the 3D and the 2D.

### Playing in 4K

- The interface can be enlarged up to 4.5 times in 4K. The cursor has its own size setting.
- Missions start with the original field of view, so soldiers stay easy to see. You can zoom out to the whole map from there.
- The mouse, the camera and the wheel zoom move at your screen's refresh rate.
- Characters move smoothly between the 25 game frames per second, as far as your computer has time to spare. Below the `max` 3D level their gestures stay at 25 fps, to keep the look of the original. Rain and the ring under the map cursor also move at the screen refresh rate. Water, other effects and vision cones stay at 25 fps.
- The pause menu keeps the game's resolution. The 2001 game switches to 640x480 for it.
- The save and load screens and the multiplayer waiting message are enlarged to suit the resolution.
- Zooming out stops when the map fills the screen. A map smaller than your resolution is enlarged until it does. Interiors still have black around them, like in 2001.
- The mission keeps running when you alt-tab.
- The graphics options page follows the language of your game (English, French, German or Spanish, and English for any other).

The smooth movement and the full-screen pause menu are ideas taken from [Commandos2-ModernPatch](https://github.com/TweenzY-Y/Commandos2-ModernPatch) by TweenzY-Y (see [Credits](#credits)).

### Fixes

With the view zoomed, an explosion at the edge of the screen could crash the game. That is fixed.

On some Linux setups the game crashed at startup while Wine was listing the sound devices. The mod now works around it.

Sound is output at 44 kHz, up from 22 kHz. The original sounds stay the same, but you can now use better music files.

### Optional changes to the game

You can have the life bars shown by default, use the medical kit in water, or have a character's death treated as in normal difficulty when playing the harder ones. There is also a fix for a multiplayer crash during item trades. All of these are off until you [turn them on](#optional-changes).

## Controls

| Action | Control |
|---|---|
| Smooth zoom | mouse wheel |
| Zoom by steps | \+ and - |
| Move the camera | hold the middle button and drag |

The 2001 game already lets you save and load in multiplayer with Ctrl+S and Ctrl+L, without leaving the session.

## More pictures

These are crops of the two whole-map screenshots above, enlarged to the same size.

![Village](images/village.jpg)
![Anti-aircraft gun](images/gun.jpg)
![Seaplane](images/plane.jpg)

Characters:

![Characters](images/characters.jpg)

Inside a submarine:

![Interior](images/interior.jpg)

A whole interior in 4K, with `render_3d=4`:

![Interior in 4K, max 3D level](images/interior_4k.jpg)

The sniper scope:

![Sniper scope](images/sniper_scope.jpg)

## Settings

The graphics settings are in the game under Options > Graphics options. They are saved in `comm2enhanced.ini`, which you can also edit by hand.

![Graphics options page](images/graphics_options.jpg)

| Setting | Values |
|---|---|
| `resolution` | `640x480`, `800x600`, `1024x768`, `1280x720`, `1920x1080`, `2560x1440`, `3840x2160` |
| `render_3d` | `0` original, `1` x1.25, `2` x1.5, `3` x2, `4` max |
| `interface_scale`, `cursor_scale` | percent, for example `300`; `9900` is the largest that fits |
| `filter_textures`, `filter_3d`, `filter_2d` | `0` off, `1` linear, `2` sharp bilinear, `3` FSR 1 |
| `smooth_movement` | `1` characters move at the screen refresh rate (default), `0` at 25 fps |
| `hd_pause_menu` | `1` pause menu at the game's resolution (default), `0` in 640x480 |

The last two are only in the file. Restart the game after changing them.

I only have the French game, so the English, German and Spanish pages were checked by faking the language.

### 3D rendering levels

`render_3d` sets how finely the 3D models are drawn. Low values keep the pixels of the 2001 game and `4` uses the full screen resolution. The pictures show levels 0, 1, 2 and 4 on the same scene in 4K.

No filter (default):

![3D rendering levels, no filter](images/render_3d.png)

Sharp bilinear (`filter_textures=2`, `filter_3d=2`):

![3D rendering levels, sharp bilinear](images/render_3d_sharp_bilinear.jpg)

### Optional changes

Set these to `1` in `comm2enhanced.ini` and restart the game. In multiplayer, every player should use the same values.

| Setting | Effect |
|---|---|
| `show_health_bars` | shows the strip with portraits and life bars by default |
| `death_as_normal` | in the two harder difficulties, a dead character can be healed and the mission goes on, as in normal |
| `medkit_in_water` | the medical kit works while swimming and diving |
| `trade_crash_fix` | fixes a crash when trading items in multiplayer |

## Problems

Open an [issue](https://github.com/Ataraxsys/comm2enhanced/issues) and attach `comm2enhanced.log`. After a crash, add `comm2enhanced_crash.txt` as well. Both files are next to `comm2.exe`.

Multiplayer games can still go out of sync, as they did in 2001.

## Build

With a 32-bit MinGW-w64 compiler (`i686-w64-mingw32-gcc`), run:

```sh
./build.sh
```

This puts the two DLLs in `build/`.

| File | Contents |
|---|---|
| `src/dinput.c` | loader that checks the exe, starts the mod and passes DirectInput calls to the system |
| `src/comm2enhanced.c` | rendering, display, interface, zoom and options |
| `src/pause.h` | pause menu at the game's resolution |
| `src/progress.h` | save and load screens at the game's resolution |
| `src/rain.h`, `src/ring.h` | rain and map cursor ring at the screen refresh rate |
| `src/portrait.h` | fix for the portrait animation loop |
| `src/audio.h` | workaround for the startup crash with Wine sound devices |
| `src/page_options.h` | builds the options page from the menu pictures and fonts in your copy of the game |
| `src/patches.h` | the optional changes |

Many names in the code are in French. The comments are in English.

## Modding tools

The Python 3 scripts in [`tools/`](tools) read the files of the 2001 game.

| Script | Use |
|---|---|
| `pck.py` | lists and extracts the files in `DATA.PCK` |
| `grl.py` | converts `.GRL` pictures (menus, interface) to PNG and packs edited ones into a new `.GRL` |
| `fnc.py` | exports `.FNC` fonts to PNG |

```sh
python3 tools/pck.py extract DATA.PCK extracted "DATA/MENUS/*.GRL"
python3 tools/grl.py unpack extracted/DATA/MENUS/OPTIONS.GRL options
python3 tools/grl.py pack extracted/DATA/MENUS/OPTIONS.GRL options OPTIONS_NEW.GRL
```

`grl.py` and `fnc.py` need `numpy` and `Pillow`. The scripts never write to the original files. Please don't share what you extract, since it belongs to the owners of the game.

## Credits

[Commandos2-ModernPatch](https://github.com/TweenzY-Y/Commandos2-ModernPatch) by TweenzY-Y (MIT licence) had smooth rendering and a full-screen HD pause menu first. Both ideas come from it, and so do some of the `comm2.exe` addresses used for the pause menu. The code was written for this mod.

The FSR 1 filter is adapted from AMD's code (MIT licence).

## Legal

This is a fan project with no link to the owners of Commandos. You need your own copy of the game, because no game file is included. The screenshots show the game and belong to its owners.

The code is under the [MIT licence](LICENSE).
