# OpenGL Graphics Engine + The Escape Room

A 3D graphics engine written from scratch in **C++ and OpenGL 3.3**, with **Dear ImGui** built in, and **The Escape Room**, a first-person puzzle game built on top of it.

| Main menu | In game: the security room |
|---|---|
| ![The Escape Room main menu, with the security room slowly panning behind it](docs/screenshots/main-menu.png) | ![The start of a round in the security room, with the objective, timer, inventory and hint messages on screen](docs/screenshots/security-room.png) |

> You wake up in the security room of a sealed underground facility. The power is out.
> Explore four connected rooms, piece together the clues, restore the power and find the way out.

---

## What's inside

| Project | Description |
|---|---|
| [`src/`](src) | **Graphics Engine**: the renderer, plus a sandbox scene for trying out its features |
| [`TheEscapeRoom/`](TheEscapeRoom) | **The Escape Room**: a first-person puzzle game built on the engine ([full README](TheEscapeRoom/README.md)) |
| [`the_escape_room_recommended_design.md`](the_escape_room_recommended_design.md) | The game design document: level layout, puzzles and scope |

Both projects are in one Visual Studio solution, `Graphics Engine.sln`. The game compiles the engine's source files directly, so a fix to the engine applies to both.

---

## The Escape Room

The level is four rooms in one continuous facility (**Security**, **Storage**, **Generator** and **Exit**), joined by a hallway. Each room has its own puzzle, and the final exit code is put together from clues found across the whole level.

```
 +----------------------+----------------------+
 |  2  STORAGE          |  3  GENERATOR        |
 |  indicator board,    |  control panel,      |
 |  cabinet keypad      |  lever switches      |
 +--------[D]-----------+---------[D]----------+
 |                   HALLWAY                   |
 +--------[D]-----------+---------[D]----------+
 |  1  SECURITY         |  4  EXIT             |
 |  terminal, log       |  exit keypad  [EXIT] ==> corridor
 |  (start)             |                      |
 +----------------------+----------------------+
```

**Gameplay**
- **Three puzzle types:** entering codes, using a key and setting switches in the right order
- **A puzzle chain that spans the level:** security terminal → indicator board → cabinet keypad → generator key → control-panel switches → power restored → exit keypad
- **Restoring the power changes the level:** red emergency lighting gives way to lights that stutter on, glowing screens and beacons, and an exit keypad that comes back to life
- Solved puzzles stay solved, you can backtrack freely, and a wrong switch order trips the breaker
- **A timed "lockdown" mode** with a 5 to 25 minute countdown and a game-over screen
- **UI screens in ImGui:** main menu with settings, HUD, keypads, notes, pause, victory and game over

**Under the hood**
- **First-person controller** with AABB collision, resolved in 5 cm sub-steps so fast movement can't pass through walls
- **Ray-cast interaction** from the centre of the screen, with a maximum range; walls and closed doors block the ray
- **Hinged doors** whose visuals and collision share one hinge angle, so an open door never leaves an invisible wall behind
- **Eight point lights, four of them with shadow maps.** Each light is limited to its own room, so light never bleeds through walls, and shadow passes only draw the objects in that room.
- **A custom model loader for 4K glTF assets.** It bakes node transforms, uploads each texture once per model and scales textures down to 1024², so each one uses about 4 MB of video memory instead of about 85 MB.
- **Placeholder fallback:** every object is a primitive placeholder first. If an imported model is missing or fails to load, the placeholder is shown instead.
- **Debug views:** F1 opens a debug panel and F2 shows every collider, interaction volume and trigger

The full walkthrough, level map, code layout and implementation notes are in the [Escape Room README](TheEscapeRoom/README.md).

---

## Engine features

**Rendering**
- Blinn-Phong lighting with directional, point and spot lights
- Real-time shadows: shadow maps for directional and spot lights, cubemap shadows for point lights (geometry shader)
- Normal mapping
- Skyboxes (galaxy, nature and ocean cubemaps)
- An infinite grid floor and visible spotlight cones
- Off-screen framebuffers and a post-processing stage (invert, grayscale, sharpen, edge detection, Sobel, emboss)

**Assets and systems**
- Model loading with **Assimp** (glTF, OBJ and more)
- A resource manager and file-path system that loads assets relative to the executable
- Keyboard, mouse and **gamepad** input
- A **Dear ImGui** front end for debugging tools and in-game UI
- AABB and ray-intersection helpers for collision

---

## Getting started

### Requirements
- Windows with **Visual Studio 2022** or later (x64)
- **GLFW** and **Assimp**, installed with [vcpkg](https://vcpkg.io/) (the default) or in a folder of your choice
- Dear ImGui, GLAD, GLM and stb_image are included in the repository

### Build
1. Clone the repository. The furniture models and their 4K textures make the download about 135 MB larger.
   ```bash
   git clone https://github.com/EddyZeh/OpenGL_with_ImGui.git
   ```
2. Install the dependencies:
   ```bash
   vcpkg install glfw3 assimp
   vcpkg integrate install
   ```
   If you don't use vcpkg, set `USE_VCPKG=false` in `TheEscapeRoom/Dependencies.props` and point `DEPS_DIR` at a folder with `include\`, `lib\` and `bin\` subfolders.
3. Open `Graphics Engine.sln` in Visual Studio.
4. Choose a startup project (**TheEscapeRoom** or **Graphics Engine**), select **x64**, then build and run.

A post-build step copies the shaders, fonts, textures and models next to the executable.

---

## Controls

### The Escape Room

| Action | Key |
|---|---|
| Move / sprint | W A S D or arrow keys / Shift |
| Look | Mouse |
| Interact | E |
| Torch on / off | F |
| Keypad | Click, or type 0 to 9, Enter, Backspace |
| Pause / close a window | Esc |
| Debug panel / collision view | F1 / F2 |
| Gamepad | Left stick to move, right stick to look, A to interact, Start to pause |

### Engine sandbox

| Action | Key |
|---|---|
| Move | W A S D |
| Move up / down | Space / Left Shift |
| Look | Mouse |
| Toggle Blinn-Phong | B |
| Toggle shadows | Y |
| Toggle directional light / spotlights | K / L |
| Toggle skybox / grid / light beam | M / G / V |
| Post-processing effect | 0 (none), 1 to 6 (invert, grayscale, sharpen, edge, Sobel, emboss) |
| Quit | Esc |

---

## Project structure

```
├── Graphics Engine.sln
├── the_escape_room_recommended_design.md   Game design document
├── src/                                    Graphics Engine
│   ├── graphics/       Camera, Shader, Mesh, Model, lights, shadows, cubemap, post-processing
│   ├── io/             Keyboard, Mouse, Joystick
│   ├── memory/         Resource manager and file-system paths
│   ├── physics/        AABB and ray-intersection helpers
│   ├── shaders/        GLSL shaders
│   ├── assets/         Models, textures and cubemaps
│   └── main.cpp        Engine sandbox scene
├── TheEscapeRoom/                          The game
│   ├── src/Game/       Game loop, game state, the level
│   ├── src/Player/     First-person controller
│   ├── src/Interaction/ Ray-cast interaction system
│   ├── src/Puzzles/    Codes, clues and unlock rules
│   ├── src/Objects/    Doors, cabinet, key, generator, keypads, terminals, notes
│   ├── src/Rendering/  Primitives, model loader, world renderer
│   ├── src/UI/         ImGui screens
│   └── shaders/        Room lighting and post-processing
└── visual debugs/                          RenderDoc frame capture
```

---

## Built with

- [OpenGL 3.3 Core](https://www.opengl.org/) with [GLAD](https://github.com/Dav1dde/glad)
- [GLFW](https://www.glfw.org/) for windowing and input
- [GLM](https://github.com/g-truc/glm) for maths
- [Assimp](https://github.com/assimp/assimp) for model loading
- [Dear ImGui](https://github.com/ocornut/imgui) for the UI
- [stb_image](https://github.com/nothings/stb) for texture loading
- [RenderDoc](https://renderdoc.org/) for GPU debugging
- 3D models from [Poly Haven](https://polyhaven.com/) (CC0)

---

## Roadmap

- Replace more of the placeholder geometry with 3D models
- Use the normal and roughness maps of imported models, not only the base colour
- More rendering features and improvements

---

## Author

**Eddy Zeh**, [GitHub](https://github.com/EddyZeh)

Feedback and suggestions are welcome. Feel free to open an issue.
