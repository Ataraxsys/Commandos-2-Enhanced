<h1 align="center">comm2enhanced</h1>

<p align="center"><b>Commandos 2: Men of Courage in up to 4K, with characters re-rendered from their 3D models.</b><br>
Unofficial mod. The original art is kept, and every filter is off by default.</p>

<p align="center"><a href="https://github.com/Ataraxsys/comm2enhanced/releases/latest"><b>⬇ Download</b></a> · <a href="#install">Install</a> · <a href="#settings">Settings</a> · <a href="#build">Build</a></p>

![Savo Island, whole map in 4K](images/savo_4k.jpg)

## Comfortable to play in 4K

A higher resolution alone would leave you with a tiny interface and tiny soldiers. The mod is also made to be comfortable on a 4K screen:

- **Readable interface**: panels, portraits, tooltips and cursor are enlarged, up to x4.5 in 4K, with separate sizes for the interface and the cursor.
- **Same field of view as the original game** when a mission starts, so soldiers are not tiny. Zoom out when you want the whole map.
- **The camera stays inside the map**: zooming out stops when the map fills the screen. If a map is smaller than your resolution, it is enlarged automatically, so you never see past its edges. Interiors keep their black surroundings, as in the original game.
- **Fluid controls**: the mouse and camera follow your screen's refresh rate, and the wheel zooms smoothly.
- **Ready on first start**: resolution and interface size are chosen from your screen.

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

Crops of those same two screenshots, enlarged to the same size:

![Village](images/village.jpg)
![Anti-aircraft gun](images/gun.jpg)
![Seaplane](images/plane.jpg)

### Characters

The original game draws its 3D characters at low resolution, then pastes them on the map. The mod renders the same models and textures at screen resolution.

![Characters](images/characters.jpg)

### Interiors

![Interior](images/interior.jpg)

## Features

- **Resolutions** from 640x480 to 3840x2160, including 16:9, with the original field of view.
- **3D models at full resolution**: characters, portraits, interiors, water and hover outlines.
- **Interface and cursor scaling**, each with its own size, so 4K stays readable.
- **Smooth display**: mouse and camera follow your screen's refresh rate. The game itself still runs at its original 25 frames per second.
- **Smooth wheel zoom**, and middle-click drag to move the camera.
- **Cutscenes** played in missions use the full resolution, with their original framing.
- **Alt-tab** no longer closes the game's screen.
- **Optional filters**: linear, sharp bilinear or FSR 1, set separately for textures, 3D and 2D.
- **In-game options page**, in English, French, German or Spanish depending on your game.
- **Optional gameplay changes and fixes**, [all off by default](#optional-changes).

![Graphics options page](images/graphics_options.jpg)

## Install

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

### Tested on

Linux with GE-Proton11-3 and an AMD graphics card (RX 9070 XT). **It has not been tested on Windows yet**: it should need Windows 10 or later and OpenGL 3 or later. Reports are welcome in the [issues](https://github.com/Ataraxsys/comm2enhanced/issues).

The options page was checked with a French copy of the game. The other languages were only simulated.

## Settings

Everything about graphics is in **Options > Graphics options** in the game. Settings are saved in `comm2enhanced.ini`, which you can also edit.

| Setting | Values |
|---|---|
| `resolution` | `640x480`, `800x600`, `1024x768`, `1280x720`, `1920x1080`, `2560x1440`, `3840x2160` |
| `render_3d` | sharpness of 3D models: `0` original, `1` x1.25, `2` x1.5, `3` x2, `4` max |
| `interface_scale`, `cursor_scale` | percent, for example `300`; `9900` is the largest that fits |
| `filter_textures`, `filter_3d`, `filter_2d` | `0` off, `1` linear, `2` sharp bilinear, `3` FSR 1 |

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

## Legal

This is a fan project, not affiliated with or endorsed by the owners of Commandos. It contains no game file: you need your own copy of the game. The screenshots show the game, which belongs to its owners.

The code is under the [MIT licence](LICENSE). The FSR 1 filter is adapted from AMD's MIT-licensed code.
