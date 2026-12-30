<h1 align="center">comm2enhanced</h1>

<p align="center"><b>Commandos 2: Men of Courage in up to 4K, with characters re-rendered from their 3D models.</b><br>
Unofficial mod. The original art is kept, and every filter is off by default.</p>

<p align="center"><a href="https://github.com/Ataraxsys/comm2enhanced/releases/latest"><b>⬇ Download</b></a> · <a href="#install">Install</a> · <a href="#features">Features</a> · <a href="#settings">Settings</a> · <a href="#build">Build</a></p>

![Savo Island, whole map in 4K](images/savo_4k.jpg)

Until now, widescreen meant hex-editing `comm2.exe`. 1280x720 was the practical limit: 1920x1080 brought severe bugs and a tiny interface.

| | Original game (GOG) | With the mod |
|---|---|---|
| Highest resolution | 1280x1024 | 3840x2160 |
| Widescreen (16:9) | only by hex-editing the exe, up to 1280x720 in practice | yes, up to 3840x2160 |
| Mouse, camera and zoom | 25 frames per second | your screen's refresh rate |
| Game speed and animations | 25 frames per second | 25 frames per second, unchanged |

## Same view, more detail

Both pictures are zoomed out as far as the game allows.

![Original game and mod, whole map](images/savo_full.jpg)

## Install

> [!WARNING]
> **Not tested on Windows yet.** The mod was made and tested on Linux (GE-Proton11-3, AMD RX 9070 XT). It should need Windows 10 or later and OpenGL 3 or later. If you try it, please [tell us how it went](https://github.com/Ataraxsys/comm2enhanced/issues).

You need the **GOG version of `comm2.exe`** (1.20). It is not included, and the mod never modifies it.

1. Download the zip from the [latest release](https://github.com/Ataraxsys/comm2enhanced/releases/latest).
2. Put `dinput.dll` and `comm2enhanced.dll` next to `comm2.exe`.
3. **Linux only**: add this to the game's Steam launch options, otherwise the game starts without the mod:

   ```
   WINEDLLOVERRIDES="dinput=n,b" %command%
   ```

   With another launcher, set the same `WINEDLLOVERRIDES` environment variable.

On first start the mod picks the largest resolution your screen can show. With any other `comm2.exe`, it says so and stays off.

<details>
<summary>Check your <code>comm2.exe</code></summary>

SHA-256 of the supported file:

```
f4ca330c86ad3fad293a26ba2d3425dbb69002494e6fb524e13936fcb60253be
```
</details>

**To uninstall**, delete `dinput.dll` and every file whose name starts with `comm2enhanced`.

## Features

### Picture

- **Resolutions** from 640x480 to 3840x2160, including 16:9.
- **3D models at full resolution**: characters, portraits, interiors, water and hover outlines.
- **Sniper scope** redrawn at screen resolution and as large as the cursor, instead of being tiny in 4K.
- **Cutscenes** played in missions use the full resolution, with their original framing.
- **Optional filters**: linear, sharp bilinear or FSR 1, set separately for textures, 3D and 2D.

### Comfortable to play in 4K

A higher resolution alone would leave you with a tiny interface and tiny soldiers.

- **Readable interface**: panels, portraits, tooltips and cursor are enlarged, up to x4.5 in 4K, with separate sizes for the interface and the cursor.
- **Same field of view as the original game** when a mission starts. Zoom out when you want the whole map.
- **Fluid controls**: the mouse and camera follow your screen's refresh rate, and the wheel zooms smoothly.
- **The camera stays inside the map**: zooming out stops when the map fills the screen. If a map is smaller than your resolution, it is enlarged automatically, so you never see past its edges. Interiors keep their black surroundings, as in the original game.
- **Alt-tab** keeps the mission running in the background.
- **Ready on first start**: resolution and interface size are chosen from your screen.
- **In-game options page**, in English, French, German or Spanish depending on your game.

### Fixes

- **Explosion crash**: an explosion at the edge of the screen could close the game when the view was zoomed.
- **44 kHz sound output** instead of 22 kHz. The original sounds do not change, but higher quality music files can be used.

### Optional changes to the game

Off by default, see [how to turn them on](#optional-changes).

- **Life bars** always shown.
- **Death handled as in normal difficulty** in the two harder ones: characters can be healed and the mission goes on.
- **Medical kit in water**, while swimming and diving.
- **Fix for a crash when trading items** in multiplayer.

## Controls

| Action | Control |
|---|---|
| Smooth zoom | mouse wheel |
| Zoom by steps | \+ and - |
| Move the camera | hold the middle button and drag |

Tip for multiplayer: the game's own **Ctrl+S** and **Ctrl+L** save and load without leaving the session.

## More pictures

Crops of the two whole-map screenshots above, enlarged to the same size:

![Village](images/village.jpg)
![Anti-aircraft gun](images/gun.jpg)
![Seaplane](images/plane.jpg)

### Characters

The original game draws its 3D characters at low resolution, then pastes them on the map. The mod renders the same models and textures at screen resolution.

![Characters](images/characters.jpg)

### Interiors

![Interior](images/interior.jpg)

### Options page

![Graphics options page](images/graphics_options.jpg)

## Settings

Everything about graphics is in **Options > Graphics options** in the game. Settings are saved in `comm2enhanced.ini`, which you can also edit.

| Setting | Values |
|---|---|
| `resolution` | `640x480`, `800x600`, `1024x768`, `1280x720`, `1920x1080`, `2560x1440`, `3840x2160` |
| `render_3d` | sharpness of 3D models: `0` original, `1` x1.25, `2` x1.5, `3` x2, `4` max |
| `interface_scale`, `cursor_scale` | percent, for example `300`; `9900` is the largest that fits |
| `filter_textures`, `filter_3d`, `filter_2d` | `0` off, `1` linear, `2` sharp bilinear, `3` FSR 1 |

The options page was checked with a French copy of the game. The other languages were only simulated.

### 3D rendering levels

The same scene in 4K, zoomed in, with only `render_3d` changing. Lower levels keep the pixelated look of the original game, `max` renders at screen resolution. Level `3` (x2) is not shown.

**No filter** (default)

![3D rendering levels, no filter](images/render_3d.png)

**Sharp bilinear** (`filter_textures=2`, `filter_3d=2`)

![3D rendering levels, sharp bilinear](images/render_3d_sharp_bilinear.jpg)

### Optional changes

These change the base game, so they are off by default. Set them to `1` in `comm2enhanced.ini`, then restart the game.

| Setting | Effect |
|---|---|
| `show_health_bars` | the portraits and life bars strip is shown by default |
| `death_as_normal` | in the two harder difficulties, a character's death is handled as in normal: they can be healed and the mission goes on |
| `medkit_in_water` | the medical kit works while swimming and diving |
| `trade_crash_fix` | fixes a crash when trading items in multiplayer |

In multiplayer, all players should use the same values.

## Problems

Open an [issue](https://github.com/Ataraxsys/comm2enhanced/issues) with `comm2enhanced.log` and, after a crash, `comm2enhanced_crash.txt`. Both are next to `comm2.exe`.

Multiplayer can still go out of sync, as in the original game.

## Build

You need a 32-bit MinGW-w64 compiler (`i686-w64-mingw32-gcc`).

```sh
./build.sh
```

The two DLLs are written to `build/`.

| File | Role |
|---|---|
| `src/dinput.c` | loader: checks the exe, then starts the mod and passes DirectInput calls to the system |
| `src/comm2enhanced.c` | the mod: OpenGL rendering, display, interface, zoom, options |
| `src/page_options.h` | makes the options page from your own copy's menu pictures and fonts |
| `src/patches.h` | the optional changes |

Many names in the code are in French; the comments are in English.

## Tools for modders

Small Python 3 scripts in [`tools/`](tools), for the files of your own copy of the game.

| Script | Use |
|---|---|
| `pck.py` | lists and extracts the files of `DATA.PCK` |
| `grl.py` | converts `.GRL` pictures (menus, interface) to PNG, and puts edited pictures back in a new `.GRL` |
| `fnc.py` | exports `.FNC` fonts to PNG |

```sh
python3 tools/pck.py extract DATA.PCK extracted "DATA/MENUS/*.GRL"
python3 tools/grl.py unpack extracted/DATA/MENUS/OPTIONS.GRL options
python3 tools/grl.py pack extracted/DATA/MENUS/OPTIONS.GRL options OPTIONS_NEW.GRL
```

`grl.py` and `fnc.py` need `numpy` and `Pillow`. The original files are never modified. **Do not share extracted files**: they belong to the owners of the game.

## Legal

This is a fan project, not affiliated with or endorsed by the owners of Commandos. It contains no game file: you need your own copy of the game. The screenshots show the game, which belongs to its owners.

The code is under the [MIT licence](LICENSE). The FSR 1 filter is adapted from AMD's MIT-licensed code.
