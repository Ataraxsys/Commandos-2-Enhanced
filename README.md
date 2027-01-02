# Commandos 2 Enhanced

Unofficial mod for the original **Commandos 2: Men of Courage, released in 2001**. It adds resolutions up to 3840x2160 and draws the characters from their 3D models at that resolution.

It does not work with *Commandos 2 - HD Remaster* (2020), which is a separate game.

[Download the latest release](https://github.com/Ataraxsys/Commandos-2-Enhanced/releases/latest) or jump to [Install](#install), [Settings](#settings), [Build](#build).

![Savo Island, whole map in 4K](images/savo_4k.jpg)

| | 2001 game (GOG) | With the mod |
|---|---|---|
| Highest resolution | 1280x1024 | 3840x2160 |
| Mouse, camera and zoom | 25 fps | screen refresh rate |
| Character movement | 25 fps | up to the screen refresh rate |

Here is Savo Island in both, zoomed out as far as each one allows:

![2001 game and mod, whole map](images/savo_full.jpg)

## Install

> [!WARNING]
> Only tested on Linux (GE-Proton11-3, AMD card). On Windows it should need Windows 10 or later and OpenGL 3 or later. If you try it there, please open an [issue](https://github.com/Ataraxsys/Commandos-2-Enhanced/issues) to say whether it worked.

You need the GOG `comm2.exe` of the 2001 game (version 1.20). It isn't included here, and the mod leaves the file untouched.

1. Download the zip from the [latest release](https://github.com/Ataraxsys/Commandos-2-Enhanced/releases/latest).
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

The 2001 game renders its 3D characters at low resolution and pastes them onto the map. The mod renders the same models and textures at screen resolution, along with the portraits, interiors, water and hover outlines. The sniper scope is redrawn too, at the size of the cursor.

The picture is enlarged with sharp bilinear by default. You can choose no filter, linear, sharp bilinear or FSR 1 separately for the textures, the 3D and the 2D ([which one to pick](#filters)).

### Playing in 4K

- The interface can be enlarged up to 4.5 times in 4K. The cursor has its own size setting.
- Missions start with the original field of view, so soldiers stay easy to see. You can zoom out to the whole map from there.
- The mouse, the camera and the wheel zoom move at your screen's refresh rate.
- Characters and the noise waves on the ground move smoothly between game frames.
- The pause menu keeps the game's resolution. The 2001 game switches to 640x480 for it.
- Zooming out stops when the map fills the screen. A map smaller than your resolution is enlarged until it does. Interiors still have black around them, like in 2001.
- The mission keeps running when you alt-tab.
- Sound is output at 44 kHz, up from 22 kHz, so you can use [better music files](#bonus-the-gog-soundtrack-in-the-game).
- The graphics options page follows the language of your game (English, French, German or Spanish, and English for any other).

Smooth movement and the HD pause menu are ideas from [Commandos2-ModernPatch](#credits).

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

![Village](images/village.jpg)
![Anti-aircraft gun](images/gun.jpg)
![Seaplane](images/plane.jpg)

Characters:

![Characters](images/characters.jpg)

Inside a submarine:

![Interior](images/interior.jpg)

A whole interior in 4K, with `render_3d=9900`:

![Interior in 4K, max 3D level](images/interior_4k.jpg)

The sniper scope, with `fine_effects=1`:

![Sniper scope](images/sniper_scope.jpg)

## Settings

The graphics settings are in the game under Options > Graphics options. They are saved in `comm2enhanced.ini`, which you can also edit by hand.

![Graphics options page](images/graphics_options.jpg)

| Setting | Values |
|---|---|
| `resolution` | `640x480`, `800x600`, `1024x768`, `1280x720`, `1920x1080`, `2560x1440`, `3840x2160` |
| `render_3d` | percent: `100` original, `9900` max. The `0` to `4` levels of older versions still work |
| `interface_scale`, `cursor_scale` | percent: `100` smallest, `9900` max |
| `filter_textures`, `filter_3d`, `filter_2d` | `0` off, `1` linear, `2` sharp bilinear (default), `3` FSR 1 |
| `smooth_movement` | `1` characters move at the screen refresh rate (default), `0` at 25 fps |
| `hd_pause_menu` | `1` pause menu at the game's resolution (default), `0` in 640x480 |
| `fine_effects` | noise and explosion waves, sniper scopes, binoculars: `0` with the pixels of the 2001 game (default), `1` as fine as `render_3d` |
| `zoom_to_cursor` | `0` the mouse wheel zooms towards the middle of the screen (default), `1` towards the cursor |

The last four are only in the file. Restart the game after changing them.

In the game, the sliders for 3D rendering, interface size and cursor size have 22 steps in every resolution above 640x480, up to the largest value that resolution allows.

### 3D rendering levels

`render_3d` sets how finely the 3D models are drawn. `100` keeps the pixels of the 2001 game and `9900` uses the full screen resolution. The pictures show original, x1.25, x1.5 and max on the same scene in 4K.

Why so many steps? The maps are low-resolution 2D pictures, and I find that characters at max stand out too much against them. I didn't want to give the maps an ugly upscale like the 2020 HD Remaster. Here you can set how sharp the characters are instead. The steps are closer together at the low end, where the choice matters most.

No filter:

![3D rendering levels, no filter](images/render_3d.png)

Sharp bilinear (default):

![3D rendering levels, sharp bilinear](images/render_3d_sharp_bilinear.jpg)

### Filters

I recommend sharp bilinear, the default. It stays close to the look of the 2001 game, but the picture is cleaner and loses less detail when it is enlarged.

FSR 1 is available, but I don't recommend it: it looks ugly on the map. It might pass on the 3D models (`filter_3d=3`), and even there I prefer sharp bilinear.

### Optional changes

Set these to `1` in `comm2enhanced.ini` and restart the game. In multiplayer, every player should use the same values.

| Setting | Effect |
|---|---|
| `show_health_bars` | shows the strip with portraits and life bars by default |
| `death_as_normal` | in the two harder difficulties, a dead character can be healed and the mission goes on, as in normal |
| `medkit_in_water` | the medical kit works while swimming and diving |
| `trade_crash_fix` | fixes a crash when trading items in multiplayer |

## Bonus: the GOG soundtrack in the game

The music of the 2001 game is in 22 kHz. GOG gives the soundtrack in 44 kHz as an extra with the game, and `tools/music.py` uses it to rebuild 31 of the game's 44 pieces of music. This is the music I play with.

1. Download the soundtrack from the game's extras in your GOG library (`Commandos2Soundtrack.zip`).
2. Install Python 3, `numpy` and [ffmpeg](https://ffmpeg.org).
3. Download this repository (Code > Download ZIP) and run:

   ```sh
   python3 tools/music.py "path/to/Commandos 2" Commandos2Soundtrack.zip
   ```

It writes about 500 MB of `M_*.WAV` files in `DATA/SONIDOS`, next to `comm2.exe`. Each piece keeps the length and volume of the original, so it still loops at the right place. The other 13 pieces have no good match in the soundtrack and stay as they are.

To go back to the original music, delete these files. The mod has to be installed, because the 2001 game only outputs sound at 22 kHz.

## Problems

Open an [issue](https://github.com/Ataraxsys/Commandos-2-Enhanced/issues) and attach `comm2enhanced.log`. After a crash, add `comm2enhanced_crash.txt` as well. Both files are next to `comm2.exe`.

Multiplayer games can still go out of sync, as they did in 2001.

## Build

With a 32-bit MinGW-w64 compiler (`i686-w64-mingw32-gcc`), run:

```sh
./build.sh
```

This puts the two DLLs in `build/`.

## Modding tools

The Python 3 scripts in [`tools/`](tools) read the files of the 2001 game.

| Script | Use |
|---|---|
| `pck.py` | lists and extracts the files in `DATA.PCK` |
| `grl.py` | converts `.GRL` pictures (menus, interface) to PNG and packs edited ones into a new `.GRL` |
| `fnc.py` | exports `.FNC` fonts to PNG |
| `music.py` | rebuilds the game's music from the [GOG soundtrack](#bonus-the-gog-soundtrack-in-the-game) |

<details>
<summary>Examples</summary>

```sh
python3 tools/pck.py extract DATA.PCK extracted "DATA/MENUS/*.GRL"
python3 tools/grl.py unpack extracted/DATA/MENUS/OPTIONS.GRL options
python3 tools/grl.py pack extracted/DATA/MENUS/OPTIONS.GRL options OPTIONS_NEW.GRL
```
</details>

`grl.py` and `fnc.py` need `numpy` and `Pillow`. The scripts never write to the original files. Please don't share what you extract, since it belongs to the owners of the game.

## Credits

[Commandos2-ModernPatch](https://github.com/TweenzY-Y/Commandos2-ModernPatch) by TweenzY-Y (MIT licence) had smooth rendering and a full-screen HD pause menu first. Both ideas come from it, and so do some of the `comm2.exe` addresses used for the pause menu. The code was written for this mod.

The FSR 1 filter is adapted from AMD's code (MIT licence).

## Legal

This is a fan project with no link to the owners of Commandos. You need your own copy of the game, because no game file is included. The screenshots show the game and belong to its owners.

The code is under the [MIT licence](LICENSE).
