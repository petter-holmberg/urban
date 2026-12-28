# U.R.B.A.N 2.1 for Windows

This is the Windows 11 x64 port of `urban-2.0`. The original directory is
unchanged. The game sources, three data archives and the separately distributed
sound pack are copied here. The archives and sound files are byte-for-byte
identical to the originals.

Version 2.1 was built with AI assistance. It includes the Windows game and
restored level editor, Xbox controller support, 60 Hz frame pacing and batched
rendering, modernized C++ resource ownership, and restored enemy death effects.
The original unvoiced intro, enemy artwork and status display are retained.

## Build in Visual Studio

Install:

- Visual Studio 2022 or Visual Studio 2026 with **Desktop development with C++**,
  the x64 MSVC compiler, and a Windows 10/11 SDK.
- CMake 3.16 or newer, available on `PATH` (the Visual Studio C++ CMake tools
  component also supplies it).
- Internet access for the initial dependency download.

Open an **x64 Native Tools Command Prompt** for that Visual Studio installation:

```bat
cd urban-2.1
powershell -NoProfile -ExecutionPolicy Bypass -File .\setup-dependencies.ps1
msbuild Urban.sln /m /p:Configuration=Release /p:Platform=x64
```

Alternatively, after dependency setup, open `Urban.sln`, select **Release | x64**
or **Debug | x64**, and run the `Urban` project. No administrator privileges,
Autotools, Linux compatibility layer, vcpkg integration or manually configured
include/library paths are needed.

These are native MSBuild C++ projects, not CMake wrappers. All game translation
units use **`/std:c++latest`**, `/permissive-`, and the matching DLL CRT (`/MD` or
`/MDd`). Visual Studio 2022 selects `v143`; Visual Studio 2026 selects `v145`.
The latest installed Windows SDK is selected. CMake is used only to build the
upstream MikMod DLL with the active compiler.

If a parallel build runs out of compiler heap space, retry from the developer
command prompt:

```bat
set _CL_=/MP1
msbuild Urban.sln /m:1 /p:Configuration=Debug /p:Platform=x64
set _CL_=
```

The last command removes the compiler-process limit.

`src\engine\Makefile.am` and its linked static libraries from 2.0 are consolidated
into the `Urban` executable. `Urban.Common.props` lists their sources explicitly.
`Urban.Editor` builds the original level editor, whose 2.0 Makefile only
distributed its sources. It shares the asset, graphics and map code with the
game; the game engine and audio are not part of the editor executable.
`Urban.Tests` uses the game and editor implementations with a separate test
entry point.

The build copies assets, runtime DLLs and license notices to:

```text
bin\x64\Release\
    Urban.exe
    Urban.Editor.exe
    sfml-graphics-2.dll
    sfml-window-2.dll
    sfml-system-2.dll
    libmikmod.dll
    data\
        urban.dat
        levels.dat
        intro.dat
        snd\modules\...
        snd\samples\...
```

Debug outputs go in `bin\x64\Debug`, with the SFML debug DLLs. Generated outputs
and downloaded dependencies are ignored by Git. If changing compiler toolsets,
remove only the generated `dependencies\build-mikmod-Debug` and
`dependencies\build-mikmod-Release` directories before running setup again.

## Why SFML and MikMod are retained

Both upstream libraries support Windows; no substitute is needed:

- [SFML 2.6.2](https://www.sfml-dev.org/download/sfml/2.6.2/) provides official
  Visual C++ 2022 x64 binaries, usable with newer MSVC toolsets. This is the
  SFML 2 API used by the Ubuntu port. SFML 3 is not a drop-in replacement.
- [libmikmod 3.3.17 Windows instructions](https://github.com/sezero/mikmod/blob/libmikmod-3.3.17/libmikmod/win32/README)
  explicitly support Microsoft's compiler. Its
  [upstream CMake project](https://github.com/sezero/mikmod/blob/libmikmod-3.3.17/libmikmod/CMakeLists.txt)
  builds the library for Windows. The original requirement was libmikmod
  **3.1.7 or newer**, not an exact dependency on 3.1.7.

`dependencies.psd1` pins the versions, immutable MikMod commit and SHA-256
archive hashes. Setup verifies both downloads. SFML graphics/window/system are
dynamically linked; MikMod uses the Windows SDK's **WinMM** output driver.
The Unix documentation-generation targets are not needed to build that DLL.

Audio calls and the update thread are serialized; shutdown stops and joins the
thread before freeing samples or closing the device. A missing audio device is
reported on stderr and leaves the game playable without sound, rather than
silently selecting MikMod's no-sound or file-output drivers. Missing or invalid
audio assets are reported as errors. The original stereo `weapon6.wav` is mixed
to mono at load time because MikMod's WAV loader only accepts mono. The file on
disk remains unchanged; both channels contribute to the sound.

## Run and install

### Starting the game

Run `bin\x64\Release\Urban.exe`. The game starts fullscreen at the desktop's native
resolution. Its original 320x240 image is scaled to fit, preserving the 4:3 aspect
ratio with black bars where necessary and keeping the pixel art unfiltered.
For diagnostic output, start it from a terminal.
Use `Urban.exe -i` to skip the intro or `Urban.exe -h` for the options.
Use `Urban.exe -w` for the original fixed-size 1280x960 window with a title bar
and close button. Options can be combined: `Urban.exe -wi` opens windowed mode
and skips the intro. Without `-w`, the game remains fullscreen.
The original controls remain: arrows to move, Ctrl to fire, Space to jump,
Shift keys to change weapons, and Escape to leave a level/menu. Controls can be
changed under **CONFIG > CONTROLS > BIND KEYS**. Alt+F4 closes the game in the intro,
menus and gameplay. Exiting returns to the desktop.

### Xbox controller

Select **CONFIG > CONTROLS > GAMEPAD** to use an Xbox-compatible XInput controller.
The selected mode is marked **ON** in that menu and saved for the next launch.
Choose **KEYBOARD** to return to keyboard-only gameplay. Keyboard controls remain
available as a fallback in Gamepad mode, including custom bindings and keys 1-7
for direct weapon selection. Menus accept either device regardless of the mode.

| Xbox control | Action |
| --- | --- |
| Left stick / D-pad | Move and aim up/down; navigate menus |
| A | Jump; confirm a menu choice |
| X / right trigger | Fire (hold for continuous fire) |
| LB / RB | Previous / next weapon, once per press |
| Menu / Start | Pause; press again to resume; confirm in menus |
| View / Back | Leave the level, like Escape |
| B | Back/cancel in menus; dismiss pause |

Menu directions repeat after 350 ms, then every 120 ms; confirmation, pause and
weapon changes never repeat while held. The stick uses a 9000-unit activation
dead zone and a 7000-unit release threshold (out of 32767); the right trigger
activates above 30 and releases at 20 (out of 255). This prevents drift and
threshold jitter. Gameplay movement retains the original digital speed.

The game uses Windows 11's built-in XInput API (`xinput.lib` from the Windows SDK);
no additional controller library is needed. It keeps the first connected Xbox
slot until disconnected, then searches again, including controllers connected
after startup. Disconnection clears held inputs and leaves the keyboard usable.
After reconnecting, changing screens, or returning focus to the game, release
held controls before pressing again. The game ignores controller input while
its window is unfocused. Name entry and editing keyboard bindings still require
the keyboard; B cancels a binding prompt, and A/B can accept/cancel a save-slot
name without editing it.

Gameplay targets 60 updates/frames per second independently of the monitor's
refresh rate. A Windows high-resolution waitable timer follows steady-clock
deadlines without a polling thread or a process-wide timer-resolution change.
Long stalls, such as debugger pauses, discard overdue frames rather than causing
a burst of accelerated gameplay. Rendering that exceeds the frame budget can
still lower the frame rate.

The indexed framebuffer is converted into a reusable RGBA buffer and uploaded
once per screen blit, rather than once per scanline. Clipped and masked blits
upload the final destination rectangle; palette changes are reflected on the
next upload. Fullscreen and windowed presentation share this path.

To install, copy the Release executable, its four DLLs, license notices and the
complete `data` directory together, for example into `C:\Program Files\Urban`
(that destination requires elevation) or a user-owned directory. `Urban.Tests.exe`
and PDB files are not needed to play. Install the **Microsoft Visual C++ x64
Redistributable at least as new as the toolset used to build the game**. Debug
builds require the developer CRT and are not intended for redistribution.
Retain the supplied license notices and comply with the source-distribution
requirements in `COPYING` and `MikMod-COPYING.LESSER` when distributing binaries.

Installed assets and per-user files do not depend on the current working directory:

| Contents | Windows location |
| --- | --- |
| Installed, read-only assets | `data` beside `Urban.exe`, located using `GetModuleFileNameW` |
| Keyboard bindings | `%LOCALAPPDATA%\Urban\ctrl.dat` |
| Keyboard/Gamepad selection | `%LOCALAPPDATA%\Urban\control-mode.dat` |
| High scores | `%LOCALAPPDATA%\Urban\hs.dat` |
| Saved games | `%LOCALAPPDATA%\Urban\savegame.dat` |
| Edited maps (default) | `%LOCALAPPDATA%\Urban\maps\*.map` |

The per-user directory is resolved with the Windows Known Folder API and created
when needed. Unicode and spaces in installation/profile paths are supported by
wide-character file I/O. Nothing is written into the installation directory.
To migrate existing Ubuntu saves, copy the three files from `~/.urban` into that
per-user folder; their little-endian 32-bit record layouts are retained and
checked at compile time. As in 2.0, `ctrl.dat` stores keyboard bindings, not volume
or graphics settings. Missing user files use the original defaults; malformed
files and failed reads/writes are reported rather than silently discarded.
`control-mode.dat` is a separate 32-bit mode value; it does not change `ctrl.dat`
or any save-game record. Without it, existing installations default to Keyboard.

## Level editor

In Visual Studio, right-click **Urban.Editor** in Solution Explorer and choose
**Set as Startup Project**, then run it. Alternatively, launch
`bin\x64\Release\Urban.Editor.exe`. The editor opens in the original 1280x960
window, independently of the game's fullscreen default.

Without arguments it opens your saved `level11.map` from the user maps folder,
or loads the first bundled level if no saved copy exists. Saving a bundled level
writes a loose `.map` file into that folder; it never changes `levels.dat`.
An existing destination requires confirmation before a bundled copy replaces it.

```bat
Urban.Editor.exe
Urban.Editor.exe my-level.map 80 40
Urban.Editor.exe "%LOCALAPPDATA%\Urban\maps\my-level.map"
Urban.exe -wf "%LOCALAPPDATA%\Urban\maps\my-level.map"
```

With dimensions, the editor creates a blank map (1-1024 tiles per dimension)
and refuses to replace an existing file. Bare new filenames go in the user maps
folder; explicit directory paths are relative to the current working directory.
Open an existing loose map using its path, or a bundled map using an archive
name such as `gamemaps/level12.map`. Spaces and Unicode filenames work in both
the editor and the game's `-f` option. Use `--help` for command-line help.
A blank map needs a player object and suitable terrain before it can be played;
starting from a bundled level is the simplest way to make a playable variation.

| Key | Action |
| --- | --- |
| F1 / F2 / F3 | Choose a tile / background / object |
| Tab | Open or leave the current selector |
| Arrows, Space, Escape in a selector | Navigate, select, cancel |
| Arrows | Move the map cursor and scroll |
| PgUp / PgDn | Change layer |
| Space / Delete | Place / erase the selected item |
| Keypad + / - | Change selection, or change scale in zoom mode |
| F6 | Toggle zoom mode |
| F8, then Escape | Show / dismiss map statistics |
| 1 / 2 / 3, 4 | Toggle individual tile layers, or all tile layers |
| 5 / 6 / 7, 8 | Toggle individual object layers, or all object layers |
| F10 / F11 / F12 | Open / Save As / Save |
| Escape or window close | Exit, with a save/discard/cancel prompt for changes |

The window title shows the full destination path and `*` for unsaved changes.
Failed opens leave the current map intact; failed saves report the error and
retain the edits. Saves write a temporary file before replacing the destination.
The original map format, options and custom tile/background definitions are
preserved. Inactive decoration/effect layers are retained when present.

The original F4/F5 decoration/effect tools, F7 optimizer and F9 new-map dialog
were unfinished and remain unavailable. Create new maps with the dimensions
above instead. This restores the original keyboard-driven editor, not a new
mouse-based editing interface. To distribute it, include `Urban.Editor.exe`
alongside the game's DLLs and `data` folder.

## Validation

The editor's dimensions and selector layout are typed constants. Scaled geometry
is calculated by member functions on demand, preserving the original integer
division and cursor spacing; editor modes use a scoped enum rather than macros.
Project-owned binary files use standard C++ streams and archive/FLC buffers
carry their lengths. MikMod retains a small `FILE*` adapter. Windows Known
Folders, safe map replacement and high-resolution waiting remain native; the
timer handle and Windows headers are confined to its implementation.
Asset names and UI text use checked C++ formatting and strings; frame-to-frame
score/time formatting reuses string capacity. Font and cache APIs accept bounded
views. Map option lookup borrows immutable text without allocating or modifying
it (views expire when options are replaced), preserving first-match/token rules.
TIME still accepts a signed decimal prefix; out-of-range integers are reported.
Directions, movement modes and access-card flags are scoped types with their
original numeric values. Object overrides are compiler-checked, read-only
accessors are const, and weapon animation tables use fixed-size standard arrays.
These types do not change serialized map IDs or the legacy save/config layouts.
Bitmaps, caches, fonts, player resources, audio samples/modules and the running
game now have explicit RAII owners. Engine lists borrow from one entity owner
registry, preserving update order and overlapping animation-to-decoration
transfers. Ring eviction removes stale list references; rejected insertions
release their resources and report capacity errors. Audio shutdown joins the
worker before releasing assets, and process-wide MikMod registration happens
only once, allowing sequential device lifetimes without changing library code.

From any directory, run these executables using their full or relative paths:

```bat
bin\x64\Debug\Urban.Tests.exe --data
bin\x64\Debug\Urban.Tests.exe --input
bin\x64\Debug\Urban.Tests.exe --gamepad-menus
bin\x64\Debug\Urban.Tests.exe --gamepad-gameplay
bin\x64\Debug\Urban.Tests.exe --death-paths
bin\x64\Debug\Urban.Tests.exe --graphics
bin\x64\Debug\Urban.Tests.exe --windowed-graphics
bin\x64\Debug\Urban.Tests.exe --audio
bin\x64\Debug\Urban.Tests.exe --credits
bin\x64\Debug\Urban.Tests.exe --gameplay
bin\x64\Debug\Urban.Tests.exe --timing
bin\x64\Debug\Urban.Tests.exe --editor
```

Repeat with `Release` to check the optimized build. `--data` checks binary
round-tripping and malformed user files without overwriting real saves, decodes
all 1,243 PCX images, checks all 11 FLC entries and loads all 18 maps. It also
checks new/custom map round-tripping, Unicode filenames, malformed maps, failed
save preservation and the editor's clipped/XOR/scaled drawing primitives.
`--graphics` checks native fullscreen dimensions, 4:3 scaling, centering, black
bars and palette rendering, plays all 11 FLC animations, and verifies the native
close event and desktop mode on exit. `--windowed-graphics` checks the original
1280x960 window, decorations and 4x image scale. `--audio` loads/plays all
18 modules and 37 samples through WinMM; it deliberately fails if no audio device
is available. `--gameplay` runs the first level, posts movement/Escape input,
checks orderly shutdown and optionally takes a PNG filename as its next argument.
Graphics and gameplay tests require an interactive desktop.
`--input` checks simulated Xbox snapshots, analog dead zones, edge/repeat
behavior, focus loss, hotplug, keyboard fallback and control-mode persistence
in a temporary directory. It also reports whether XInput detects a physical
controller, without claiming physical button testing. `--gamepad-menus` and
`--gamepad-gameplay` feed simulated snapshots through the real menu/game loops,
including configuration selection, movement, jumping, firing, weapon changes,
pause/resume and returning to the menu. Keep the test window focused.
`--gamepad-menus` also accepts an optional PNG path to capture the controls menu.
`--death-paths` checks the restored dismemberment calls lost during the 2.0
conversion: inspector, doctor, professor and scientist explosions, rapid
inspector/doctor hits and doctor plasma deaths. It also checks that delayed
inspector finishing shots still leave an intact corpse and that fire/ice
replacement bodies are unchanged.

For a reproducible video, run `Urban.Tests.exe --corpse-repro C:\captures\enemy`
(the output directory must exist). This runs the actual game on a temporary flat
map with an idle inspector, fixed random seed and simulated controller fire.
Two real player-fired bullets hit it during collapse. The test records the
game's presented indexed framebuffer as `enemy.rgb` (320x240 RGB24, 60 FPS) and
collision/remains evidence as `enemy.txt`; it verifies debris remains afterward.
It captures no desktop, microphone or audio and leaves user settings untouched.
Keep the game window focused. An optional external FFmpeg installation can
encode the silent recording:

```bat
ffmpeg -f rawvideo -pixel_format rgb24 -video_size 320x240 -framerate 60 -i C:\captures\enemy.rgb -vf scale=1280:960:flags=neighbor -c:v libx264 -pix_fmt yuv420p -movflags +faststart C:\captures\enemy.mp4
```

`--editor` exercises selection, placement, layers, zoom, statistics, cancelling
native dialogs, and F12 save/reload, then plays the edited map. It accepts an
optional screenshot path and uses a temporary map folder, not your saved maps.
`--timing` checks 60 Hz deadline pacing with simulated CPU work and verifies
recovery from a long stall without a catch-up burst.
Both graphics modes also compare batched uploads against expected pixels,
including source offsets/stride, clipping at each edge, transparent pixels,
palette changes, rectangle fills and fully clipped blits.

Verified with Visual Studio 2026 Insiders, MSVC 14.52.37025 (`v145`), Windows SDK
10.0.26100.0 and CMake 4.0.0. Debug and Release builds were exercised, including
relocation to a directory with spaces/non-ASCII characters and read-only assets.
The real game executable was also started through its menu, intro and direct-map
entry points and closed normally. Visual Studio 2022 project selection is
provided but was not run on this machine.

The 2.1 export was also rebuilt in Debug and Release from a clean, separate copy
using only the included dependency setup. Both configurations passed asset,
user-file, map, simulated-controller, enemy-death and editor save/reload/play
checks. Release also passed WinMM audio, first-level gameplay, windowed graphics
and 60 Hz pacing checks. No physical controller was connected. The separate
gamepad menu/gameplay GUI checks remain unverified because their focus-dependent
assertions could not be satisfied on this desktop.

This is build and runtime smoke-test evidence, **not a full playthrough of all
levels or an independent listening assessment**. Existing narrowing-conversion
warnings remain. Windows validation exposed and fixed PCX scanline-padding
overwrites, empty-tile collision indexing, unsafe high-score insertion/text
editing, and thread/bitmap cleanup issues that otherwise prevent reliable use
with MSVC's checked Debug runtime.
