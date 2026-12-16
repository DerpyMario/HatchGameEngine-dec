# Hatch Game Engine

![Hatch](https://cdn.tohoku.ac/hatchbg2.jpg)

Multiplatform engine powering projects and making ideas into reality.

[Discord Server](https://discord.gg/ZSw23t2sSd)

I don't actively push to this, but this is here for portfolio reasons. Feel free to look around; however, this may not build without the correct libraries.

This is a fork of [Hatch](https://github.com/HatchGameEngine/HatchGameEngine)
that keeps up with it: upstream's engine is merged in as it moves, and what is
added here -- the editor, the console and browser targets, the SEGA exports --
is carried on top of it. See [Keeping up with upstream](#keeping-up-with-upstream).

## Hatch Studio (built-in editor)

The engine ships with a graphical editor, so making and running a game no longer
means a command line, a text editor and a restart. Start the executable with no
arguments and it opens by itself; otherwise press **F12** (or **`**) at any time
to bring it up over the running game, and **Escape** to dismiss it. It is drawn
by the engine's own renderer and needs no extra libraries or asset files.

| Tab | What it does |
| --- | --- |
| **Project** | Lists every game folder and `.hatch` file next to the engine, plus recently opened ones. Open one with a click, or scaffold a new project (`Resources` tree and a starter `GameConfig.xml`) and open it straight away. |
| **Scenes** | Browses the project's scene list by category, shows the resolved path of the selected scene, and loads it. Also lists scene files found under `Resources/Scenes`, and creates new ones. |
| **Hierarchy** | What is in the loaded scene -- its layers and its live entities -- next to an inspector for whichever one is selected. See below. |
| **Editor** | The scene editor. See below. |
| **Collision** | The tile collision editor. See below. |
| **3D** | The project's models, their materials, and its shaders. See below. |
| **Resources** | Browses the project's `Resources` tree with each file's kind and size, loads scenes from it, and tracks whether the open scene has unsaved changes. |
| **Play** | Pause, step frame by frame, fast forward, restart the scene, recompile scripts, or restart the engine. Toggles hitboxes, object regions, tile collision and the performance overlay, and shows live object, tileset, view and layer information, a breakdown of where the frame went, and per-layer visibility switches. |
| **Settings** | Fullscreen, V-Sync, window size, master/music/sound volume, log level, preferred renderer and the developer hotkeys — written back to `config.ini` with **Save Settings**. |
| **Console** | The engine log inside the window, coloured by severity, filterable, and following new messages as they arrive. |
| **Help** | Engine and renderer information, and the current developer key bindings. |

Along the top is a menu bar in the shape of the one
[HatchStudio](https://github.com/HatchGameEngine/HatchStudio) uses:

- **File** — New Project (`Ctrl+Alt+N`), New Scene (`Ctrl+N`), Open Project
  (`Ctrl+Alt+O`), Open Data File (`Ctrl+O`), a Recent Projects submenu, Close
  Project (`Ctrl+Alt+W`), Save Settings (`Ctrl+S`), Exit.
- **Project** — Run (`Ctrl+R`), Restart Scene (`F6`), Recompile Scripts & Reload
  Scene (`F5`), Restart Engine (`F1`), a Set Run Start Scene radio group
  (run from the game's start scene, or from whichever scene is loaded), Open
  Scene File, Rescan Project.
- **View** — jump to any tab, and toggle pausing, the performance overlay and
  fullscreen.
- **Help** — the Help tab and Close Editor (`F12`).

Open Project, Open Data File, Open Scene File and the scripts folder Browse
button all open a file browser drawn by the engine, so a project anywhere on
disk can be opened without a command line. Text fields take `Ctrl+C`, `Ctrl+X`
and `Ctrl+V`.

## Making a scene

**New Scene**, under the Scenes tab or in the File menu, writes a scene into the
project and opens it, so a level can be started without Tiled and without
copying another one. Give it a name, a size in tiles, a tile size and how many
layers it wants, and it lands in `Resources/Scenes/<name>/<name>.tmx`, which is
where the engine looks for a scene's tile collision alongside it.

The scene that is loaded lends the new one its tilesets, since a new level is
nearly always another level for the same game -- and it is the only way to know
a tileset's tile size and count without going and reading the image. The
reference written out is relative, so no image is copied. With no scene loaded
the map is still written, just without tilesets, and the layers are there to be
painted once one is added.

What comes out is an ordinary Tiled map: `Resources/Scenes/MyScene/MyScene.tmx`
opens in Tiled and reads back into the engine unchanged.

## Hierarchy and inspector

The **Hierarchy** tab is one list of what the loaded scene contains and one
panel of properties for whatever in it is selected.

The idea is Unity's, and it is worth saying which part. Unity's hierarchy is a
tree of GameObjects; a Hatch scene is not shaped like that, so this one is
grouped the way the scene actually is -- tile layers, then entities. The part
worth taking is not the tree. It is that there is a single selection: clicking a
row here selects the same thing clicking an entity in the scene editor selects,
and the inspector is looking at whichever it was, so the three panels never
disagree about what you are working on.

- **Layers** lists the scene's tile layers, hidden ones marked as such.
- **Entities** lists everything alive in the scene with its object name and
  position. A busy scene stops at four hundred rows and says how many it left
  out.
- **Filter** narrows both lists by name, case-insensitively, and the entity
  heading counts what survived the filter against the total.

Selecting an entity gives the inspector its transform, its motion, its alpha and
priority, and its active, pauseable and interactable flags. Selecting a layer
gives it the layer's size -- in tiles, in pixels, and the row stride the tile
array is really allocated at, which is the next power of two and not the width
-- along with visibility, draw group, opacity, blending and the scroll offsets.

Edits go into the running object as they are typed, not when the field is left,
so the scene view moves with the number. Half-typed text is not treated as a
value: `-`, `1.` and an empty field are all on the way somewhere, and the field
keeps them while the value waits.

A selection is a pointer into a list the scene owns and frees, so reloading or
switching scenes would leave it dangling. It is checked against the live scene
once a frame and dropped if what it pointed at is gone.

## Scene editor

The **Editor** tab edits the scene that is loaded, in place. The game keeps
rendering behind it and the editor draws its grid, selection and markers over
the top, so every change shows the moment it is made. The game is held still
while the editor is open.

- **Paint** and **Erase** lay down the selected tile with an adjustable brush,
  optionally flipped, and optionally forcing either collision plane.
- **Pick** takes a tile and its flip flags from the scene into the brush.
- **Select** drags out a rectangle, which **Capture** turns into a reusable
  stamp; **Stamp** lays stamps back down, skipping their empty tiles.
- **Entity** picks an entity out of the scene and drags it around, with a
  Snap To Tile Grid for tidying up.
- **Layers** lists every layer with its size and offsets, chooses which one the
  brush works on, and toggles each one's visibility.
- Everything is undoable. A whole brush stroke undoes in one step.

**Save Scene** writes the tile layers back to the scene file. Only the `<data>`
element of each layer is rewritten, so tilesets, object groups, custom
properties and anything else in the file survive untouched; loading a scene,
saving it and loading it again gives back a byte-identical file. Tiled `.tmx`
scenes can be written back today. Scenes inside a packed `.hatch` file cannot be
saved, and the Save button says so.

Anything that would discard unsaved scene edits -- opening another project,
closing one, loading a different scene -- asks first, offering to save, discard
or cancel.

## Tile collision editor

The **Collision** tab is the editor
[HatchTileCollisionEditor](https://github.com/HatchGameEngine/HatchStudio) is,
inside the engine and working on the collision the running game is using.

A collision file gives each tile sixteen column heights, a ceiling flag and an
angle; everything the engine actually collides against -- which sides are solid,
the angle of each side, the three flipped copies of the tile -- is worked out
from those when the file loads. The editor edits the heights and asks the engine
to work the rest out again through the same routine the loader uses, so a tile
drawn here behaves exactly like the same tile loaded from a file.

- The tile is drawn magnified with its own graphic underneath it, so collision
  can be laid against the art it is meant to match. Clicking a square gives that
  column its surface; clicking the same square again takes the column away.
- **Fill**, **Clear** and **Half** do a whole tile at once.
- **Ceiling tile** turns the tile over, so its columns hang down from the top.
- **Angle** is the tile's ground angle, shown in degrees as well as in the
  0--255 the file stores.
- Hatch scenes have two collision planes, A and B. The **Plane** dropdown
  chooses which one is being drawn on and **Copy To Plane B** copies across.
- The tile picker marks every tile that already has collision, so a tileset can
  be worked through without guessing.

**Save Tile Collision** writes the scene's collision file back out in the same
`TCOL` format the engine reads, covering the first tileset the way the loader
expects. Loading a collision file, saving it and loading it again gives back a
byte-identical file. As with scenes, collision inside a packed `.hatch` file
cannot be written back, and the button says so.

## 3D

The engine has had 3D in it all along -- models in its own `.hmdl`, `.md3` and
RSDK formats plus whatever Open Asset Import reads when it is built in,
materials, lighting, fog, and a renderer for all of it -- but the only way to
reach any of it was from a script, so a game had to be written before anything
could be looked at. The **3D** tab puts it in front of you.

- **Models** lists every model in the project, loads one, and says what is in
  it: meshes and their vertex counts, materials, animations, armatures, and
  whether it animates by vertices or by bones.
- **Materials** lists the loaded model's materials and edits one: its diffuse,
  specular, ambient and emissive colours, its shininess and opacity, and the
  textures it names.
- **Shaders** finds every shader in the project and builds it. **Rebuild** picks
  up an edit without restarting, and a shader that stops compiling leaves the
  working one in use rather than dropping it.
- **3D Scene** is a 3D scene being put together: a preview you drag to turn the
  camera around and wheel to move closer, the models placed in it with their
  position, rotation and scale, and the camera and lighting it is lit by.

### 3D scenes

Tile scenes have Tiled and a format that came with it. A 3D scene had neither --
the engine could draw models, light them and fog them, but only because a script
said so at runtime, so there was nothing to save and nothing to open.

**Create 3D Scene** writes one to `Resources/Scenes/<name>.scene3d`, **Add The
Selected Model** puts the model picked in the Models panel into it, and **Save
3D Scene** writes it back. It is XML, like the rest of a Hatch project's
configuration, and holds what the engine needs to put the scene back:

```xml
<scene3d version="1">
 <camera fov="55" near="2" far="9000" yaw="1.25" pitch="0.33" distance="512"
         targetX="10" targetY="20" targetZ="30"/>
 <lighting>
  <ambient r="0.25" g="0.5" b="0.75"/>
  <diffuse r="0.1" g="0.2" b="0.3"/>
  <specular r="0.9" g="0.8" b="0.7"/>
 </lighting>
 <fog equation="1" start="5" end="500" density="0.5" smoothness="0.25"
      r="0.2" g="0.4" b="0.6"/>
 <model source="Models/alpha.hmdl" x="1" y="2" z="3"
        rotationX="0.1" rotationY="0.2" rotationZ="0.3"
        scaleX="1.5" scaleY="2" scaleZ="2.5"/>
</scene3d>
```

Models are named by path and stay where they are, the way a tile scene names its
tilesets. Opening a scene, saving it and opening it again gives back a
byte-identical file. A model that will not load keeps its place in the scene and
is marked, rather than being dropped on the way through.

The preview draws through the engine's own 3D scene -- the same one a game
draws through -- so what shows is what the renderer does with the models, not a
second opinion about them.

### Shaders

A shader is a `.vert` and a `.frag` that share a name, anywhere under
`Resources`. It talks to the engine through the same names the engine's own
shaders use, so it only has to declare the parts it wants:

```glsl
attribute vec3 i_position;   uniform mat4 u_projectionMatrix;
attribute vec2 i_uv;         uniform mat4 u_modelViewMatrix;
attribute vec4 i_color;      uniform vec4 u_color;
                             uniform sampler2D u_texture;
                             uniform sampler2D u_paletteTexture;
                             uniform vec4 u_fogColor;
                             uniform float u_fogLinearStart, u_fogLinearEnd;
                             uniform float u_fogDensity;
```

From a script, through the engine's `Shader` class:

```js
var shader = new Shader();
shader.AddStage(SHADERSTAGE_VERTEX, "Shaders/tint.vert");
shader.AddStage(SHADERSTAGE_FRAGMENT, "Shaders/tint.frag");
shader.Compile();

Draw.SetShader(shader);
// ... draw ...
Draw.SetShader(null);
```

A shader can also be set on a layer (`Scene.SetLayerShader`), on a view
(`View.SetShader`), or over the whole window (`Window.SetPostProcessingShader`).
A shader that does not build throws, with whatever the driver said about it.
The editor's **3D > Shaders** panel builds the pairs it finds the same way and
shows which built and which did not; **Rebuild** builds one again after an edit,
and keeps the one already built when the new one does not compile. Only the
OpenGL renderer builds shaders from source.

The game is paused while the editor is open, so anything you inspect holds
still; turn that off under **View** or **Play** if you would rather watch it
run. The `[studio]` section of `config.ini` holds the editor's own preferences:

```ini
[studio]
openOnStart=true         ; open the editor as soon as the engine starts
pauseWhenOpen=true       ; hold the game still while the editor is on screen
runFromStartScene=true   ; what Project > Run loads
recent0=../SomeGame      ; recently opened projects

[keys]
studio=F12               ; key that opens and closes the editor
```

## Command line

The engine takes the same options as
[upstream Hatch](https://github.com/HatchGameEngine/HatchGameEngine), so
shortcuts and scripts written for either one work here:

```
HatchGameEngine [options] [scene file]

  --project-dir <path>    Run the game in <path>, which holds its
                          Resources and Scripts folders.
  --resource-file <path>  Read resources from a packed .hatch file.
  --scripts-dir <path>    Read scripts from <path> instead of Scripts.
  --scene <path>          Load this scene at startup, relative to
                          the Resources folder. A game has to allow
                          this in its GameConfig, except when the
                          scene is being exported or opened in the
                          editor.
  --studio                Open the editor on startup.
  --export-megadrive <p>  Convert the loaded scene into a Mega Drive
                          project under <p> and exit. Needs --scene.
                          --export-genesis is the same machine.
  --export-32x <p>        The same, for the SEGA 32X.
  --export-megacd <p>     The same, for the SEGA Mega CD.
  --export-gamegear <p>   The same, for the SEGA Game Gear.
  --export-saturn <p>     The same, for the SEGA Saturn.
  --export-dreamcast <p>  The same, for the SEGA Dreamcast.
  --export-saturn-3d <p> <scene3d>
                          Convert a 3D scene for the Saturn's VDP1.
  --export-dreamcast-3d <p> <scene3d>
                          Convert a 3D scene for the Dreamcast.
  --32x-runtime <p>       Where meta/32x/runtime is, when it is not
                          beside the engine or the working directory.
  --saturn-runtime <p>    The same, for meta/saturn/runtime.
  --dreamcast-runtime <p> The same, for meta/dreamcast/runtime.
  --export-3ds <file>     Pack the whole game into a .3dsx for the
                          Nintendo 3DS and exit. Needs --3ds-runtime.
  --3ds-runtime <file>    The engine built for the 3DS, as a .3dsx.
  --3ds-icon <file>       A PNG to use as the game's 3DS icon.
  --export-switch <file>  Pack the whole game into an .nro for the
                          Nintendo Switch or the Switch 2, whichever
                          the runtime is for, and exit.
  --switch-runtime <file> The engine built for the Switch or the
                          Switch 2, as an .nro.
  --switch-icon <file>    A PNG to use as the game's Switch icon.
  --export-ps4 <folder>   Write the game as a PlayStation 4 package
                          project, for PkgTool.Core, and exit.
  --ps4-runtime <folder>  The folder the engine's PS4 build makes.
  --ps4-icon <file>       A PNG to use as the game's PS4 icon.
  --ps4-title-id <id>     The package's title ID, like HTCH00001.
                          Made from the game's identifier if not given.
  --export-ps5 <folder>   Write the game as a folder for the PS5's
                          homebrew launcher, and exit.
  --ps5-runtime <path>    The folder the engine's PS5 build makes.
  --ps5-icon <file>       A PNG to use as the game's PS5 icon.
  --convert-model <from> <to>
                          Load a model and save it as a Hatch model.
  --help                  Show this text.
```

Started with no game at all -- no `Resources` folder and no data file -- the
engine opens the editor rather than stopping, so a project can be opened or
made from there.

A single argument that is not an option is still treated as a `.hatch` file or
as a scene file inside a `Resources` folder, the way the engine has always been
started from a file manager.

## Documentation
The documentation is available at https://hatchgameengine.github.io/docs/. If you would like to contribute to it, check out the [docs](docs/) folder.

## Builds

The **Build application** workflow under Actions is started by hand and builds
one self-contained application for every target:

| Artifact | What it is |
| --- | --- |
| `HatchGameEngine-windows-x64` | A single `.exe` |
| `HatchGameEngine-windows-arm64` | A single `.exe` |
| `HatchGameEngine-macos-universal` | A `.app` holding one binary with both Apple silicon and Intel in it |
| `HatchGameEngine-linux-x86_64` | A single executable |
| `HatchGameEngine-linux-aarch64` | A single executable |
| `HatchGameEngine-switch` | A `.nro` for the Nintendo Switch homebrew launcher |
| `HatchGameEngine-switch2` | A `.nro` for the Nintendo Switch 2's homebrew launcher, under kaiHEN (experimental) |
| `HatchGameEngine-ps4` | The engine for the PlayStation 4: the folder a game's package is made from -- `eboot.bin`, the modules every package carries, and an icon |
| `HatchGameEngine-ps5` | The engine for the PlayStation 5: `eboot.elf` and an icon, for the homebrew launcher |
| `HatchGameEngine-3ds` | The engine for the Nintendo 3DS: a `.3dsx` for the Homebrew Launcher, and the `.elf` a `.cia` is made from |
| `HatchGameEngine-xbox` | A `default.xbe` for the original Xbox |
| `HatchGameEngine-xbox-series` | A signed `.msix` UWP package, its `.cer` certificate, and `Dependencies` for an Xbox Series X\|S (or Xbox One) in Developer Mode |
| `HatchGameEngine-web` | A page -- `index.html`, `index.js`, `index.wasm` -- to drop on any static host |
| `HatchGameEngine-megadrive-sample-rom` | A Mega Drive ROM built from the sample scene, proving the exporter still works |
| `HatchGameEngine-32x-sample-rom` | A 32X ROM built from the same scene |
| `HatchGameEngine-megacd-sample-iso` | A Mega CD disc image built from the same scene |
| `HatchGameEngine-gamegear-sample-rom` | A Game Gear cartridge built from the same scene |
| `HatchGameEngine-saturn-sample-discs` | Two Saturn discs: the same scene as a VDP2 bitmap, and a 3D scene as VDP1 polygons |
| `HatchGameEngine-dreamcast-sample-binaries` | Two Dreamcast binaries: the same scene as PowerVR textures, and a 3D scene as PowerVR polygons |
| `HatchGameEngine-3ds-sample` | The 3DS sample game exported whole: a `.3dsx` and a `.cia` |
| `HatchGameEngine-switch-sample` | The same game exported for the Switch and for the Switch 2: two `.nro`s |
| `HatchGameEngine-playstation-sample` | The same game exported for the PS4, as a `.pkg`, and for the PS5, as a homebrew folder |
| `HatchGameEngine-xbox-series-sample` | The same game exported for Xbox Series X\|S, packed and signed as a `.msix` |

Each desktop job links SDL2, GLEW and the C++ runtime into the executable, so
what comes out asks nothing of the machine it lands on beyond what the operating
system already has. On Linux and macOS the job builds SDL2 from source first; on
Windows the engine's own CMake files fetch and build both, and the job asks for
the static C runtime, so no Visual C++ redistributable is needed either.
The Unix artifacts arrive as tarballs because a zip -- which is what GitHub
wraps artifacts in -- does not carry the executable bit.

The Switch, Switch 2, 3DS, PS4, PS5, Xbox and WebAssembly jobs are the
exceptions. None of them builds GLEW, and only the 3DS builds SDL2: the Switch
and the Switch 2 get it from devkitPro, the PS4 from the OpenOrbis toolchain,
the PS5 from ps5-payload-sdk's packages, the Xbox from nxdk, and the browser
from Emscripten's ports, while devkitPro has no SDL2 for the 3DS, so that job
builds SDL2's own 3DS port first. What they produce is a title, homebrew
applications and a web page rather than a desktop application. See below.

The six SEGA jobs are not builds of the engine at all -- it does not run on any
of that hardware. They check the export the other way round: that a scene still
converts into a project which builds into a ROM or a disc. The Mega Drive, Game
Gear and Saturn jobs go further and read their own output back, rebuilding the
picture from the palette, patterns and nametable and comparing it against the
tileset and map it came from. The Saturn job does the same for geometry: it
rebuilds every exported vertex from the scene file and the model it came from,
which is what catches a transform read with its rows and columns the wrong way
round. The Dreamcast job does both of those over again in that machine's own
formats -- sixteen-bit textures and little-endian floats.

The 3DS export job is the other kind of export: the 3DS runs the engine, so it
takes the whole sample game, scripts and all, and packs it into the engine the
Nintendo 3DS job built. It then reads the `.3dsx` back without the engine's
code, unpacks the game from it and compares it with the project file by file,
and makes the same game into a `.cia`. The Switch and PlayStation export jobs
do the same with the Switch, Switch 2, PS4 and PS5 builds, checking what comes
out with `tools/verify-console-export.py`; the PlayStation job also makes the
PS4 export into a package with OpenOrbis's PkgTool.Core and has it check every
digest and signature in it.

## Building
### Microsoft Windows
Included in `/VisualC` is a Visual Studio 2019 solution. You'll need the
x86 version of the [Microsoft Visual C++ Redistributable for Visual
Studio 2015, 2017 and 2019](https://support.microsoft.com/en-us/topic/the-latest-supported-visual-c-downloads-2647da03-1eea-4433-9aff-95f26a218cc0)
installed to compile in Visual Studio.

`CMakeLists.txt` works too, and fetches and builds SDL2 and GLEW itself.

### GNU/Linux
Use the provided `CMakeLists.txt` file.

### Apple macOS
Use the provided `Makefile`, or `CMakeLists.txt`.

### Nintendo Switch
With [devkitPro](https://devkitpro.org/)'s devkitA64 installed:

```sh
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE="$DEVKITPRO/cmake/Switch.cmake"
cmake --build build --parallel
```

Each platform's own build settings live in `cmake/Platforms`, one file named
after the system CMake is building for.

`build/HatchGameEngine.nro` is the engine on its own, for the Homebrew Menu.
Copied to the SD card with a `Data.hatch` or a `Resources` folder in the same
folder, it runs that game.

#### Exporting a game

To make a game into an `.nro` of its own, export it from the engine running on
a computer, pointing it at the Switch build -- or the Switch 2 build, below,
which takes the same option and makes the same kind of file:

```sh
HatchGameEngine --project-dir MyGame \
                --export-switch MyGame.nro \
                --switch-runtime HatchGameEngine.nro \
                --switch-icon icon.png
```

The editor does the same from the **Scenes** tab, under **Export For Nintendo
Switch / Switch 2**. As for the 3DS, the whole game goes across, scripts and
all:

- The `Resources` folder, with the scripts compiled into it, is packed into a
  compressed `Data.hatch`, and that goes in the `.nro`'s RomFS -- laid out
  exactly as devkitPro's `build_romfs` lays one out. The engine mounts the
  RomFS when it starts and looks for the game there first.
- The game's name, developer and version from `GameConfig.xml` go in the NACP,
  which is what the Homebrew Menu shows. The icon is the engine's unless
  `--switch-icon` gives a PNG or a JPEG, which is made into the 256x256 JPEG
  the menu wants.
- The program itself is the runtime's, byte for byte, so the export says which
  machine it is for: libounce marks what it builds for the Switch 2.

`tools/verify-console-export.py switch` reads an exported `.nro` back without
any of the engine's code and checks it against the project.

Without a console, an exported game can be tried in
[Lichii](https://github.com/zortos293/Lichii), a Switch and Switch 2 emulator
that runs homebrew `.nro` files with no keys or firmware. The sample game runs
there: its scene, script and sound load from the `.nro`'s RomFS and it draws.
Lichii does not yet give Switch 2 homebrew its GPU, so a Switch 2 build stops
there with "Could not create the window: Could not initialize EGL". Lichii's own
README warns that other sites offer fake downloads under its name; get it only
from its GitHub releases. With no sound device, set `output_engine` to `null`
in the `[Audio]` section of its configuration, or it stops while starting.

### Nintendo Switch 2 (experimental)

There is no official way to run homebrew on a Switch 2, and this build is as
experimental as what it runs on. It is made with
[ounce-devkit](https://github.com/ouncebrew/ounce-devkit), which adds the
Switch 2 to devkitPro: [libounce](https://github.com/ouncebrew/libounce), a
libnx-compatible library for the Switch 2, and
[OunceVK](https://github.com/ouncebrew/ouncevk), Mesa's Vulkan and OpenGL for
its GPU. The compiler and devkitPro's Switch portlibs, SDL2 among them, are
used as they are. What it makes runs in the Homebrew Menu under
[kaiHEN](https://github.com/ouncebrew/kaihen), a homebrew enabler for the
Switch 2.

> **Read kaiHEN's own warnings before using it.** It gives homebrew full
> access to the system, including the NAND, so a malicious program can brick
> the console for good; and fake kaiHEN downloads are going around, so get it
> only from its own repository.

ounce-devkit's packages come from its own pacman repository; its `install.sh`
adds the repository and its signing key to devkitPro's pacman. The devkit is
built with the devkitA64 devkitPro serves now, so update that too. Then:

```sh
sh install.sh            # from a clone of ounce-devkit
sudo dkp-pacman -Sy devkitA64

cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE="$DEVKITPRO/libounce/cmake/Switch2.cmake"
cmake --build build --parallel
```

libounce's toolchain file keeps CMake's name for the system as
`NintendoSwitch`, so the build goes through `cmake/Platforms/NintendoSwitch.cmake`
like the Switch's, with `__SWITCH2__` defined. It renders with OpenGL ES, which
OunceVK provides on top of Vulkan. `build/HatchGameEngine.nro` goes in
`/switch/` on the SD card, as on a Switch, and `--export-switch` makes a game
into one in the same way.

| | |
| --- | --- |
| Status | Built and exported in CI. In the Lichii emulator it starts and loads the game, but gets no GPU there (see above). It has not been run on a Switch 2 here. |
| Licences | ounce-devkit is MIT; libounce is libnx's ISC licence; OunceVK is Mesa's licences; kaiHEN is GPL-2.0. |

### Nintendo 3DS

The 3DS runs the engine itself, built with [devkitPro](https://devkitpro.org/)'s
devkitARM and libctru, and SDL2's own 3DS port. devkitPro packages SDL 1.2 for
the 3DS but not SDL2, so SDL2 is built first, with the same toolchain, and
installed beside devkitPro's own libraries. The `devkitpro/devkitarm` Docker
image has everything else.

```sh
# SDL2, once.
curl -LO https://github.com/libsdl-org/SDL/releases/download/release-2.32.10/SDL2-2.32.10.tar.gz
tar xzf SDL2-2.32.10.tar.gz
cmake -S SDL2-2.32.10 -B sdl2-build \
  -DCMAKE_TOOLCHAIN_FILE="$DEVKITPRO/cmake/3DS.cmake" \
  -DCMAKE_BUILD_TYPE=Release -DSDL_TESTS=OFF
cmake --build sdl2-build --parallel
cmake --install sdl2-build

# The engine.
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE="$DEVKITPRO/cmake/3DS.cmake" \
  -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
```

`build/HatchGameEngine.3dsx` is the engine on its own, for the Homebrew
Launcher. Copied to the SD card with a `Data.hatch` or a `Resources` folder in
the same folder, it runs that game. `MakeFile.3ds` builds the same thing with
devkitPro's Makefile rules instead -- `make -f MakeFile.3ds`, which is what
`MAKE_3DS.bat` runs -- into `builds/3ds/`.

#### Exporting a game

To make a game into a `.3dsx` of its own, export it from the engine running on
a computer, pointing it at the 3DS build:

```sh
HatchGameEngine --project-dir MyGame \
                --export-3ds MyGame.3dsx \
                --3ds-runtime HatchGameEngine.3dsx \
                --3ds-icon icon.png
```

The editor does the same from the **Scenes** tab, under **Export For Nintendo
3DS**. Unlike the SEGA exports, nothing is converted: the 3DS gets the whole
game, scripts and all.

- The scripts are compiled, as they are whenever the engine opens a project,
  and the `Resources` folder -- bytecode included -- is packed into a
  compressed `Data.hatch`, the same archive a game is shipped in anywhere else.
  A game already packed into a `.hatch` (`--resource-file`) goes in as it is.
- That goes in the `.3dsx`'s RomFS, which is where the engine looks first when
  it starts on a 3DS.
- The game's name, description and developer from `GameConfig.xml` go in the
  SMDH, which is what the Homebrew Launcher and the HOME Menu show. The icon is
  the engine's unless `--3ds-icon` gives a PNG, which is scaled to 48x48 and
  24x24.

`tools/verify-3ds-export.py` reads an exported `.3dsx` back without any of the
engine's code and checks it against the project.

`meta/3ds/sample` is a small game to try it with: a scene, a script that moves
the camera with the D-pad and plays a sound on A, and text drawn with the
built-in font.

#### A .cia for the HOME Menu

A `.3dsx` runs from the Homebrew Launcher. A `.cia` is installed -- with FBI,
say -- and then sits on the HOME Menu like any other title.
`tools/make-3ds-cia.py` makes one out of an exported `.3dsx`:

```sh
python3 tools/make-3ds-cia.py MyGame.3dsx HatchGameEngine.elf MyGame.cia \
  --makerom path/to/makerom --bannertool path/to/bannertool
```

It needs the `.elf` the runtime `.3dsx` was built from -- `build/HatchGameEngine-Release.elf`,
or `HatchGameEngine.elf` in the CI artifact -- and two tools that are not
part of devkitPro: [makerom](https://github.com/3DSGuy/Project_CTR) and
[bannertool](https://github.com/diasurgical/bannertool). The title's
permissions are in `meta/3ds/cia.rsf`, and the banner the HOME Menu shows on the
top screen is `meta/3ds/banner.png` with `meta/3ds/banner.wav`; `--banner` and
`--sound` replace them. The title's unique ID is worked out from its name, in
the range homebrew uses, unless `--unique-id` gives one.

#### What is different on a 3DS

| | |
| --- | --- |
| Rendering | SDL2 can only draw in software on the 3DS, and its renderer has no shapes, so the engine's own software renderer draws every view and SDL only puts the result on the screen. There is no OpenGL, and so no shaders. |
| Screens | The game is on the top screen, 400x240. A game made for a different size is scaled to fit it, keeping its shape; give it `<width>400</width>` and `<height>240</height>` in `GameConfig.xml` to fill it exactly. The bottom screen is not drawn on, but touching it is passed to the game as touch input. |
| Controls | The 3DS is a game controller as far as the engine is concerned: the default input actions work on the D-pad, the Circle Pad, A, B, X, Y, L, R, Start and Select. |
| Sound | Needs the DSP firmware at `sdmc:/3ds/dspfirm.cdc`, as all 3DS homebrew does; DSP1 makes it from the console's own. Without it the game runs silently. |
| Speed | The New 3DS's faster clock and L2 cache are turned on; an original 3DS ignores that. |
| Memory | The engine reserves 22 MB for its memory pools at start, and logs how big the heap is, which is the number to watch on an original 3DS. |
| Game data | A `Data.hatch` in the `.3dsx`'s RomFS, if it has one; otherwise a `Data.hatch` or a `Resources` folder beside the `.3dsx`. |
| Saves, settings and the log | `sdmc:/3ds/<game identifier>/`. Each line of the log is also sent to the debugger -- Luma3DS's, or an emulator's log -- and written out as it happens, so a game that stops leaves its last words behind. |
| Fatal errors | Shown on the system's own error screen. |
| 3D models | No Open Asset Import Library. The engine's own model formats are unaffected. |
| Networking | `WebSocketClient` is there but never connects: the 3DS's socket service has to be given a megabyte of memory before it will start, and the engine does not give it one. |
| Threads | The 3DS runs a game's threads one at a time on one core: a thread runs until it waits or sleeps. |

The engine's 3DS code is reached with `#if N3DS`, its build settings are in
`cmake/Platforms/Nintendo3DS.cmake`, and the little of libctru it calls
directly is in `source/Engine/Platforms/3DS/System.cpp`.

### PlayStation 4

The PS4 runs the engine as homebrew, built with the
[OpenOrbis PS4 toolchain](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain),
which is open source and has no part of Sony's SDK in it. Its releases carry
the C and C++ libraries, stubs for the system libraries, a port of SDL2, and
the tools that make the program into `eboot.bin` and build packages; the
compiler and linker are LLVM's own, clang 18 and lld. It needs OpenOrbis
v0.5.2 or later, which is where C++ exceptions arrived. OpenOrbis has no CMake
support of its own, so `cmake/Toolchains/PS4.cmake` does what its sample
Makefiles do.

```sh
# The toolchain, once: the release built for LLVM 18.
curl -LO https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain/releases/download/v0.5.4/toolchain-llvm-18.tar.gz
mkdir openorbis && tar xzf toolchain-llvm-18.tar.gz -C openorbis
export OO_PS4_TOOLCHAIN="$PWD/openorbis/OpenOrbis/PS4Toolchain"

# The engine. clang-18, lld-18 and llvm-18 on Ubuntu.
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE=cmake/Toolchains/PS4.cmake
cmake --build build --parallel
```

`build/HatchGameEngine-PS4` is the runtime: `eboot.bin`, the stand-ins
OpenOrbis provides for the modules every package carries, and the engine's
icon. A PS4 installs packages rather than running programs from a folder, so a
game is exported into a package project, and that is made into a `.pkg`:

```sh
HatchGameEngine --project-dir MyGame \
                --export-ps4 MyGame-PS4 \
                --ps4-runtime HatchGameEngine-PS4 \
                --ps4-icon icon.png

cd MyGame-PS4
"$OO_PS4_TOOLCHAIN/bin/linux/PkgTool.Core" pkg_build pkg.gp4 .
```

The editor does the export from the **Scenes** tab, under **Export For
PlayStation 4**.

- The game is packed into `Data.hatch` beside `eboot.bin`, which is where the
  engine looks for it: `/app0/`, the package's own files.
- `sce_sys/param.sfo` gets the game's name and version, and the package its
  IDs. The title ID is `HTCH` and five digits made from the game's identifier,
  so it stays the same from one export to the next, unless `--ps4-title-id`
  gives one; two packages with the same one replace each other.
- `pkg.gp4` lists the package's files, as OpenOrbis's `create-gp4` would.
  PkgTool.Core is a .NET program that wants OpenSSL 1.1 -- Ubuntu 20.04 has it,
  and that is what CI runs it on. It makes a fake-signed package, which only a
  PS4 running a homebrew enabler that accepts those will install.

`tools/verify-console-export.py ps4` checks an export against the project
without any of the engine's code.

| | |
| --- | --- |
| Status | Built, exported and packaged in CI; the package passes PkgTool.Core's own checks. It has not been run on a PS4 here. |
| Rendering | There is no OpenGL, so, as on the 3DS, the engine's software renderer draws every view and SDL2 puts the result on the screen. The window fills it. |
| Controls | The DualShock 4 is a game controller to the engine: Cross, Circle, Square and Triangle are A, B, X and Y, Options is Start, the touchpad's click is Back, and the sticks, D-pad, L1, R1, L2, R2, L3 and R3 are where they look. |
| Game data | `/app0/Data.hatch`, inside the package. |
| Saves, settings and the log | `/data/hatch/<game identifier>/`, since a package's own files cannot be written to. |
| 3D models | No Open Asset Import Library. The engine's own model formats are unaffected. |

### PlayStation 5

The PS5 runs the engine as a homebrew payload, built with
[ps5-payload-sdk](https://github.com/ps5-payload-dev/sdk), which is open source
and has no part of Sony's SDK in it, and its port of SDL2. Releases of its
[package repository](https://github.com/ps5-payload-dev/pacbrew-repo) carry the
SDK and its libraries prebuilt; the compiler and linker are LLVM's own,
clang 18 and lld.

```sh
# The SDK, once.
curl -LO https://github.com/ps5-payload-dev/pacbrew-repo/releases/download/v0.41.1/ps5-payload-dev.tar.gz
mkdir ps5 && tar xzf ps5-payload-dev.tar.gz -C ps5
export PS5_PAYLOAD_SDK="$PWD/ps5/opt/ps5-payload-sdk"

# The engine. clang-18, lld-18 and llvm-18 on Ubuntu.
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TOOLCHAIN_FILE="$PS5_PAYLOAD_SDK/toolchain/prospero.cmake"
cmake --build build --parallel
```

`build/HatchGameEngine-PS5` is the runtime: `eboot.elf` and the engine's icon.
Games run from [ps5-payload-websrv](https://github.com/ps5-payload-dev/websrv),
the PS5's homebrew launcher, which looks for them in `/data/homebrew` and in a
`homebrew` folder on a USB drive. `--export-ps5` makes a game into a folder to
put there:

```sh
HatchGameEngine --project-dir MyGame \
                --export-ps5 MyGame \
                --ps5-runtime HatchGameEngine-PS5 \
                --ps5-icon icon.png
```

The folder holds `eboot.elf`, the game as `Data.hatch`, the icon the launcher
shows, and a `homebrew.js` that gives the launcher the game's name and starts
`eboot.elf` in the game's folder, which is where the engine looks for the game.
The editor does the same from the **Scenes** tab, under **Export For
PlayStation 5**, and `tools/verify-console-export.py ps5` checks the result.

| | |
| --- | --- |
| Status | Built and exported in CI. It has not been run on a PS5 here. |
| What it needs | A PS5 that runs homebrew payloads, with ps5-payload-elfldr and ps5-payload-websrv running. |
| Rendering | The engine's software renderer draws every view and SDL2 puts the result on the screen. SDL2's PS5 port can reach the GPU through Mesa, but only where Mesa has been installed on the console as well, so the engine does not count on it. |
| Controls | The DualSense is a game controller to the engine, with SDL2's own mapping for it. |
| Game data, saves, settings and the log | The game's own folder. |
| 3D models | No Open Asset Import Library. The engine's own model formats are unaffected. |
| Licence | Most of ps5-payload-sdk is GPLv3 or later, including the start-up code and libraries that are linked into `eboot.elf`. Check what that means for a game you give to others. |

### Xbox

The original Xbox is built with [nxdk](https://github.com/XboxDev/nxdk), an
open-source toolchain that was written from scratch and shares nothing with
Microsoft's SDK. Nothing from that SDK is needed, used, or supported here.

```sh
git clone --recursive https://github.com/XboxDev/nxdk.git
export NXDK_DIR="$PWD/nxdk"
export PATH="$NXDK_DIR/bin:$PATH"

# nxdk's own libraries: the C++ runtime, SDL2, libpng and zlib.
make -C "$NXDK_DIR" NXDK_ONLY=1 --jobs $(nproc)

cmake -S . -B build \
  -DCMAKE_TOOLCHAIN_FILE="$NXDK_DIR/share/toolchain-nxdk.cmake" \
  -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
```

`build/default.xbe` is the result, named the way a disc or a dashboard expects
to find it. Building it needs clang, lld, llvm, make, bison, flex and cmake on
the machine doing the building.

What the console gets is shaped by what nxdk provides, so some of the engine
does not come along:

| | |
| --- | --- |
| Rendering | The SDL2 backend over the software rasteriser. There is no OpenGL on the Xbox, and the GL renderer is left out of the build entirely. |
| 3D models | No Open Asset Import Library, so the formats it reads are unavailable. The engine's own model formats are unaffected. |
| Script errors | Stop the title, with the error on screen and in the log. The engine reports script errors by throwing, and nxdk has no exception runtime, so `source/Engine/Includes/XboxCompat.h` turns a throw into a message and a stop: an error the engine recovers from elsewhere ends the game here. |
| Polygon triangulation | `Geometry.Triangulate` returns nothing and logs a warning. The library behind it reports bad input by throwing. |
| Paths | nxdk's C++ library declares `std::filesystem` without building it, and the engine's paths go through it, so what the engine uses is supplied in `source/Engine/Platforms/Xbox/Filesystem.cpp`. |
| Networking | `WebSocketClient` is present but never connects. nxdk reaches the network through lwIP, which a title has to bring up itself, and which is not the socket layer the client was written against. |
| Fonts | No FreeType. |
| Saves | Written beside the title, on the drive it was launched from (`D:`). |

The engine's Xbox code is reached with `#if XBOX`, and its build settings are in
`cmake/Platforms/Xbox.cmake`. nxdk defines `_WIN32` as well, since the console
is given a subset of the Windows API, so anywhere the two differ the Xbox has to
be asked about first.

### Xbox Series X|S

Retail Xbox Series X|S and Xbox One consoles in Developer Mode run UWP apps
built with Visual Studio and the public Windows SDK. (Native Xbox builds need
the GDK with Xbox Extensions, which Microsoft only gives to licensed partners
under NDA.)

Build SDL2 for UWP first, then configure the engine with
`CMAKE_SYSTEM_NAME=WindowsStore`:

```powershell
cmake -S SDL2 -B sdl2-build -G "Visual Studio 17 2022" -A x64 `
  -DCMAKE_SYSTEM_NAME=WindowsStore -DCMAKE_SYSTEM_VERSION=10.0 `
  -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_TEST=OFF `
  -DCMAKE_INSTALL_PREFIX="$PWD/sdl2-uwp"
cmake --build sdl2-build --config Release --parallel --target install

cmake -S . -B build -G "Visual Studio 17 2022" -A x64 `
  -DCMAKE_SYSTEM_NAME=WindowsStore -DCMAKE_SYSTEM_VERSION=10.0 `
  -DCMAKE_BUILD_TYPE=Release `
  -DCMAKE_PREFIX_PATH="$PWD/sdl2-uwp"
cmake --build build --config Release --parallel -- /p:GenerateAppxPackageOnBuild=true
```

The engine draws with its software renderer through SDL2's Direct3D 11 backend,
writes saves to the app's local data folder, and reports itself as an Xbox when
running on a console. Its build settings are in `cmake/Platforms/WindowsStore.cmake`
and its C++/CX entry point is in `source/Engine/Platforms/UWP/Entry.cpp`.

To export a game for Xbox Series X|S, unzip the engine's `.msix` package into a
runtime folder and run `--export-xbox-series` (or use the Xbox Series X|S button
in the editor):

```sh
./HatchGameEngine --project-dir path/to/game --export-xbox-series out/xbox \
  --xbox-series-runtime path/to/unzipped-msix --xbox-series-icon icon.png
```

Then pack and sign the exported folder with `makeappx pack` and `signtool sign`
from the Windows SDK, and upload the `.msix` (and `Microsoft.VCLibs.x64.14.00.appx`
from `Dependencies` if needed) through the Xbox Device Portal.

### WebAssembly

The browser is built with [Emscripten](https://emscripten.org/), and renders
through WebGL 2 -- which is OpenGL ES 3.0, a profile the GL renderer already had
a path for.

```sh
git clone --depth 1 https://github.com/emscripten-core/emsdk.git
./emsdk/emsdk install latest
./emsdk/emsdk activate latest
. ./emsdk/emsdk_env.sh

emcmake cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
```

That writes `build/HatchGameEngine-Release.html` along with the `.js` that loads
it and the `.wasm` itself. All three have to be served together, over HTTP --
opening the file from disk will not work, because a browser will not fetch the
wasm from a `file://` page. Anything that serves static files will do:

```sh
python3 -m http.server --directory build
```

SDL2, libpng and zlib come from Emscripten's ports, so there is nothing to
install for them; the first build downloads and caches them.

To bake a game into the page rather than shipping an empty engine, point
`HATCH_WEB_PRELOAD` at the folder to include. Its contents are mounted at the
root of the page's filesystem, which is where the engine looks:

```sh
emcmake cmake -S . -B build -DHATCH_WEB_PRELOAD=/path/to/MyGame
```

The page itself is `meta/web/shell.html`, and it is a normal HTML file --
editing it changes the page the build produces.

What is different in a browser:

| | |
| --- | --- |
| The frame loop | Driven by the browser through `requestAnimationFrame` rather than by the engine. A page that spun in its own loop would never hand control back, and nothing it drew would reach the screen. |
| Saved games and settings | `save://` and `config://` are kept under `/save`, which the page mounts from IndexedDB, so they survive a reload. Everything else the engine writes goes to a filesystem that lives as long as the tab. |
| Script errors | Reported as on desktop: the build turns on Emscripten's C++ exceptions, which the script VM reports errors with. |
| `Thread.RunEvent` | Does nothing, and says so. Threads in a browser need SharedArrayBuffer, which needs the host to send `Cross-Origin-Opener-Policy` and `Cross-Origin-Embedder-Policy` headers -- more than a static host can be assumed to do. |
| 3D models | No Open Asset Import Library. The engine's own model formats are unaffected. |
| Fonts | No FreeType. |
| Networking | No `WebSocketClient`. |
| Shaders | Built as GLSL ES 1.00, the version WebGL compiles that the engine's generated shaders are written in. |

The engine's browser code is reached with `#if EMSCRIPTEN`, and its build
settings are in `cmake/Platforms/Emscripten.cmake`.

### SEGA Mega Drive / Genesis

Genesis is the Mega Drive under its North American name -- the same machine down
to the VDP -- so there is one export for both, and `--export-genesis` is an alias
for `--export-megadrive`.

The engine does not run on a Mega Drive, and cannot be made to. Its memory pools
ask for 22 MiB where the machine has 64 KB of work RAM -- some three hundred and
fifty times over on that alone -- and its software rasteriser wants a framebuffer
where the VDP offers a grid of tiles and nothing to draw into. Nor could the
scripting come across: Hatch games are bytecode for a VM that would have to be
rewritten for a 68000 and then would not fit.

What does cross over is the art, and that is the part that is tedious to redo by
hand. The engine converts a scene into the three things the VDP reads directly
and writes an [SGDK](https://github.com/Stephane-D/SGDK) project around them:

```sh
HatchGameEngine --project-dir path/to/MyGame \
                --scene Scenes/Level1.tmx \
                --export-megadrive path/to/output
```

The editor has the same thing under **Scenes → Export For Mega Drive**. There is
a sample scene in `meta/megadrive/sample` to try it on.

What comes out:

| File | What it holds |
| --- | --- |
| `res/palette.bin` | up to four palettes of fifteen colours, as 9-bit VDP colour words |
| `res/tiles.bin` | the unique 8x8 patterns, four bits per pixel, 32 bytes each |
| `res/map.bin` | the nametable: tile index, palette, and a flip bit per axis |
| `res/resources.res` | the script that turns those into arrays SGDK can reach |
| `src/main.c` | a program that shows the scene and scrolls it with the pad |
| `Makefile` | points at SGDK's own |

Build it with SGDK, and `out/rom.bin` runs on hardware or in any emulator:

```sh
cd path/to/output
export GDK=/path/to/SGDK
make
```

Three properties of the hardware shape the conversion, and are worth knowing
before wondering why the output looks the way it does:

**Colour is nine bits** -- three per channel, 512 possible. Everything is
rounded into that before it is counted, so two source colours that differ only
below that become one.

**A nametable entry names one palette for the whole tile.** Palettes cannot be
handed out by how common a colour is across the layer, because a tile whose
colours are split across two of them cannot be drawn at all. They are fitted
tile by tile instead, opening new palettes while the hardware has any left. Art
drawn within the machine's limits comes through untouched; art that was not gets
its overflowing colours matched to the nearest that fit, and the export says how
many.

**A tile carries a flip bit per axis**, so a mirrored tile costs nothing beyond
the entry naming it. Every pattern is checked against those already emitted in
all four orientations before more VRAM is spent on it. In the sample scene that
turns 4096 cells into 11 tiles.

The plane is at most 64x64 cells, or 128x32 -- the VDP will not take more. A
layer larger than that is exported as much as fits, from the top left, and the
export says so.

Only the first visible tile layer is converted. The second plane and the sprite
engine are where the rest would go, and that is a game rather than a conversion.

### SEGA 32X

The 32X is the one machine in this family that does not want tiles. It adds two
SH-2s and a VDP of its own with 256 KB held as two framebuffers, and in
packed-pixel mode it reads one byte per pixel straight out of one. So the export
draws the scene rather than taking it apart, which is both closer to what the
engine does and keeps far more of the art: fifteen bits of colour against the
Mega Drive's nine, and 255 of them on screen at once against 61.

```sh
HatchGameEngine --project-dir path/to/MyGame \
                --scene Scenes/Level1.tmx \
                --export-32x path/to/output
```

What comes out:

| File | What it holds |
| --- | --- |
| `res/palette.bin` | 256 colour words, fifteen bits each, five per channel |
| `res/image.bin` | the scene as a picture, one byte a pixel |
| `sh_src/m_main.c` | the SH-2 program that shows it and scrolls it |
| `sh_src/cart_header.inc` | the cartridge header, carrying the scene's name |
| `md_src/`, `sh_src/mars*` | the startup every 32X program needs |

The startup comes from the 32X skeleton in
[Marsdev](https://github.com/andwn/marsdev), under the MIT licence, and is kept
in `meta/32x/runtime` so an export is a complete project rather than a pile of
data needing a skeleton found for it. The exporter copies it in. When the engine
is run from somewhere that has no `meta/` beside it, `--32x-runtime` says where
it is.

Building needs an SH-2 compiler and an m68k one. Marsdev supplies both:

```sh
cd path/to/output
export MARSDEV=/path/to/mars
make
```

A distribution's own cross compilers work too, if they are named:

```sh
make SHBIN= MDBIN= SHPREFIX=sh-elf- MDPREFIX=m68k-linux-gnu-
```

`out/rom.32x` is the result. It needs an emulator that does 32X -- PicoDrive,
Ares and Kega Fusion do; Genesis Plus GX does not.

Nothing packages a bare-metal SH-2 compiler, and a distribution's SH toolchain is
usually configured for a little-endian SH-4 and will refuse `-m2`. The CI job
builds one and caches it; `.github/workflows/cmake-multi-platform.yml` has the
recipe.

### SEGA Mega CD

The Mega CD adds a second 68000, half a megabyte of RAM and a disc drive to a
Mega Drive. It adds no graphics hardware at all, so the art is converted exactly
as the cartridge export converts it -- the same code, in `SegaVDPConverter` --
and what the disc changes is only that the art no longer has to be inside the
program to reach the VDP.

```sh
HatchGameEngine --project-dir path/to/MyGame \
                --scene Scenes/Level1.tmx \
                --export-megacd path/to/output
```

That writes a [Megadev](https://github.com/drojaazu/megadev) project: an initial
program, a sub program, the art as one file for the disc, and a cue sheet.

```sh
cd path/to/output
make MEGADEV_PATH=/path/to/megadev
```

`hatch.iso` is the result. Megadev builds it with an m68k cross compiler and
mkisofs, both of which most distributions package.

The disc image is checked as far as it can be here: it carries the
`SEGADISCSYSTEM` signature the BIOS looks for, its header and region codes are
in place, the art is in the ISO filesystem, and those bytes are identical to the
ones the pixel-verified cartridge export produces. What is **not** checked is
that it boots -- that needs the console's BIOS, which is Sega's firmware and not
something this repository will go and find.

### SEGA Game Gear

The Game Gear is a Master System that fits in a pocket, and its VDP is the
Master System's -- which is not the Mega Drive's, and agrees with it about
almost nothing:

| | Mega Drive | Game Gear |
| --- | --- | --- |
| A tile | four bits a pixel, packed two to a byte | four bitplanes, four bytes a row |
| Colour | nine bits, three a channel | twelve bits, four a channel |
| Palettes | four of sixteen | two of sixteen |
| Tiles in VRAM | 2048 | 448 |
| On screen at once | 61 colours | 30 |

Same 32 bytes to a tile, entirely different arrangement. So this export does not
share the Mega Drive's converter -- only `SegaSceneArt`, where the pixels come
from. Sharing further would mean a converter full of flags that is wrong for
both machines.

```sh
HatchGameEngine --project-dir path/to/MyGame \
                --scene Scenes/Level1.tmx \
                --export-gamegear path/to/output
```

That writes the palettes, patterns and map as C arrays in `res/data.c` -- SDCC
has no way to include a binary, and the map is larger than the Game Gear's work
RAM, so it has to be `const` and live in ROM -- plus a Z80 program that puts the
visible window of it on screen and scrolls with the pad.

```sh
cd path/to/output
export DEVKITSMS=/path/to/devkitSMS
make
```

Needs SDCC and [devkitSMS](https://github.com/sverx/devkitSMS). `out/rom.gg` is
the result, and Genesis Plus GX runs it, so the emulator the Mega Drive export
already wanted covers this one too.

One warning worth passing on: devkitSMS ships its library, its startup code and
its `ihx2sms` converter prebuilt, and those binaries do not necessarily match the
SDCC in front of them. With the shipped `ihx2sms` the cartridge came out with
tile data where its reset vector belongs and ran as a black screen -- the linker
output was correct and the conversion was not. The generated `Makefile` takes
`SMSLIB_LIB`, `CRT0` and `IHX2SMS` so all three can be pointed at ones built
from the sources beside them, which is what the CI job does.

The tightest limit here is VRAM: 16 KB, with the nametable at the top, leaving
448 tiles below it. Colour is the other one. A scene drawn for a Mega Drive will
spend some of both.

### SEGA Saturn

The Saturn has two video chips and this export uses both, because they do
different jobs and neither can do the other's.

VDP2 draws backgrounds -- tilemaps, or a flat bitmap. A tile scene becomes the
bitmap: eight bits a pixel, the colours in the Saturn's colour RAM.

```sh
HatchGameEngine --project-dir path/to/MyGame \
                --scene Scenes/Level1.tmx \
                --export-saturn path/to/output
```

VDP1 draws sprites and polygons into a framebuffer VDP2 then composites, and a
3D scene becomes a table of vertices and faces the SH-2 turns into VDP1 polygon
commands every frame. That is not an approximation of how the Saturn did 3D --
it is how the Saturn did 3D.

```sh
HatchGameEngine --project-dir path/to/MyGame \
                --export-saturn-3d path/to/output Scenes/MyScene.scene3d
```

The 3D tab has the same thing as a button, next to the scene it is looking at.

Either way:

```sh
cd path/to/output
make
```

Needs an SH-2 cross compiler and `genisoimage`. `cd/scene.iso` is the result and
it boots in Mednafen, Yabause or Kronos.

**Nothing here needs SEGA's libraries.** [SaturnSDK](https://github.com/SaturnSDK)
packages a `sh-elf-gcc` that builds this, and so does any other one -- the
generated `Makefile` takes `SH_PREFIX` for a toolchain that is not on the PATH.
SGL would have given the 3D side a matrix stack and a scene graph for free, but
it cannot be redistributed, and an export nobody can build is not an export. So
the runtime writes the VDP registers directly and is about four hundred lines.

A few things about the machine that the code has to get right, and that cost
time to find out:

| | What it is |
| --- | --- |
| Byte order | Big endian. `elf32-littlesh` assembles and links and will not run. |
| Colour | Fifteen bits, five a channel, **red in the low bits** -- BGR555, not RGB555 |
| Index 0 | Transparent on a VDP2 background. What shows through is the back screen, which powers on pointing at whatever VRAM holds, so the runtime gives it a word of its own and sets it to black. |
| Priority | A background whose priority is zero is not drawn. Zero is what the register powers on as. |
| Polygons | VDP1 draws quads. A triangle is a quad with its last two corners in the same place. |
| Polygon colour | Bit 15 of the colour has to be set or the pixel is treated as transparent. |
| Screen Y | Runs downwards, which flips the sign of the winding test. A closed model looks solid with the test the wrong way round -- you are seeing the inside of the far side -- so counting the faces a cube keeps is what settles it. |

The 3D side is fixed point throughout: 16.16, because the SH-2 has no floating
point unit. There is no depth buffer either, so faces are sorted back to front
and drawn in that order. Faces are flat shaded, in the model's vertex colours
averaged over the face or its material's diffuse colour. VDP1 can do gouraud,
but only from a table in its own VRAM, and that is a thing to add rather than a
thing to fake.

The disc is an ISO with the header in its system area, where a Saturn looks for
it. The header carries no security code: that is a signed blob only SEGA can
produce, so emulators boot these discs and a retail console will not.

Game logic does not come across, here or anywhere else -- it is bytecode for a
VM that does not exist on an SH-2. The art does, and now so does the geometry.

### SEGA Dreamcast

This is the one SEGA target where the machine is not the constraint.

Everything above it needed the art cut down to fit -- sixteen colours, three
bits a channel, tiles deduplicated against a VRAM measured in kilobytes. The
Dreamcast has eight megabytes of video memory and a PowerVR2 that draws
textured, perspective-correct polygons, so a scene layer goes over whole, in
sixteen-bit colour, with nothing thrown away.

```sh
HatchGameEngine --project-dir path/to/MyGame \
                --scene Scenes/Level1.tmx \
                --export-dreamcast path/to/output

HatchGameEngine --project-dir path/to/MyGame \
                --export-dreamcast-3d path/to/output Scenes/MyScene.scene3d
```

Both are buttons too: the Scenes tab for a tile scene, the 3D tab for a 3D one.

```sh
cd path/to/output
source /opt/toolchains/dc/kos/environ.sh
make
```

`hatch.elf` is what comes out, and an emulator boots it directly. `make dist`
also writes `1ST_READ.BIN`, which is what goes on a disc.

**This one uses a library.** The Saturn and 32X exports write hardware registers
directly because on those machines there is nothing else to use.
[KallistiOS](https://github.com/KallistiOS/KallistiOS) is the Dreamcast's
homebrew operating system -- drivers, a C library, a filesystem -- and
reimplementing it to avoid the dependency would make a worse export, not a purer
one. What the runtime carries is only the part above it: scene to polygons.

Put next to the Saturn export, the same scene shows what twenty months of
hardware bought:

| | Saturn | Dreamcast |
| --- | --- | --- |
| Tile scene | 8-bit indices into a 256-colour CRAM | RGB565 textures, no palette at all |
| Maths | 16.16 fixed point; the SH-2 has no FPU | floats; the SH-4 has one |
| Depth | no depth buffer, so every face sorted back to front each frame | tile-based deferred, resolved per pixel in hardware -- no sort at all |
| Polygons | quads, with a triangle as a quad with two corners in the same place | triangle strips |
| Byte order | big endian | little endian |

That last row is worth saying out loud, because every other SEGA machine this
engine exports to is big endian and the Dreamcast is not. The exported data is
written little endian for this target alone.

A few things the code has to get right:

| | What it is |
| --- | --- |
| Texture size | a power of two, at most 1024 a side, so a layer is cut into squares of 256 |
| Texture edges | a square hanging off the edge of the layer is still a whole texture; the part past the edge is written black rather than left uninitialised |
| Z | the PVR wants 1/w, not a distance, and larger means nearer |
| Face colour | alpha in the top byte, and an opaque face that says it is transparent is not drawn |
| Backfaces | dropped in software -- the PVR culls on the winding its tile accelerator sees, and the winding here is the engine's |

Faces are flat shaded, in the model's vertex colours averaged over the face or
its material's diffuse colour. The PVR does gouraud and textures as a matter of
course, so on this machine that is a thing to add rather than a limit.

Game logic does not come across, here or anywhere else -- it is bytecode for a
VM that does not exist on an SH-4.

## Keeping up with upstream

Upstream Hatch is merged in with `git merge`, so its history is this fork's
history too and the next merge only has to deal with what changed since the last
one. The things that make that easier, and that are worth keeping in mind when
adding to the fork:

- Headers are written by hand next to their sources, as upstream does. What the
  fork adds lives in files of its own wherever it can -- `source/Engine/UI`,
  `source/Engine/Exporters`, `cmake/Platforms/Xbox.cmake` and so on -- so a merge
  rarely has to touch it.
- Where the fork has to change one of upstream's files, the change is kept
  small and says why next to it.
- `tools/verify-sega-export.py` and `tools/verify-model-roundtrip.py` read the
  exporters' output back without using any of the engine's code, so an exporter
  that a merge broke shows up as a failing check rather than a ROM that comes out
  wrong.

## Dependencies
Required:
- SDL2 (https://www.libsdl.org/)
- Visual C++ (for Windows building)
- Visual Studio 2022 and the public Windows SDK (for Xbox Series X|S UWP building; SDL2 built for UWP first, and the SDK's `makeappx` and `signtool` to pack and sign an exported game)
- Android Studio (for Android building)
- Xcode 12 (for iOS building)
- [devkitPro](https://devkitpro.org/) (for Nintendo Switch and Nintendo 3DS homebrew building) (experimental)
- [ounce-devkit](https://github.com/ouncebrew/ounce-devkit) (for Nintendo Switch 2 homebrew building, on top of devkitPro's devkitA64 -- it adds libounce and OunceVK to devkitPro) (experimental)
- [ps5-payload-sdk](https://github.com/ps5-payload-dev/sdk) (for PlayStation 5 homebrew payload building; the prebuilt SDK and its SDL2 port come from its [pacbrew repository](https://github.com/ps5-payload-dev/pacbrew-repo) releases)
- [OpenOrbis PS4 Toolchain](https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain) (for PlayStation 4 homebrew building -- v0.5.2 or later, with LLVM's clang and lld; its PkgTool.Core also builds a PS4 export into a `.pkg`, and wants OpenSSL 1.1)
- [makerom](https://github.com/3DSGuy/Project_CTR) and [bannertool](https://github.com/diasurgical/bannertool) (to make a 3DS export into a `.cia`)
- [nxdk](https://github.com/XboxDev/nxdk) (for original Xbox building)
- [Emscripten](https://emscripten.org/) (for WebAssembly building)
- [SGDK](https://github.com/Stephane-D/SGDK) (to build the Mega Drive export into a ROM)
- [Marsdev](https://github.com/andwn/marsdev) (to build the Genesis\32X export into a ROM)
- [Megadev](https://github.com/drojaazu/megadev) (to build the Mega CD export into a disc image)
- SDCC and [devkitSMS](https://github.com/sverx/devkitSMS) (to build the Game Gear export into a cartridge)
- An `sh-elf` cross compiler and `genisoimage` (to build the Saturn export into a disc)
- [KallistiOS](https://github.com/KallistiOS/KallistiOS) (to build the Dreamcast export)

Optional:
- [Open Asset Import Library (`assimp`)](https://github.com/assimp/assimp)
- FFmpeg (for video playback, currently broken)
- CURL (for simple HTTP network, currently broken)
- libpng
- libjpeg
- libogg
- libfreetype
