# The Escape Room

A small first-person puzzle game built on the **Graphics Engine** in this repository
(`../src`). It follows `../the_escape_room_recommended_design.md`: four small connected rooms
in one continuous facility, three puzzle mechanics (code entry, a key, a switch sequence) and a
final keypad that combines clues from across the level.

The level is built from primitives (boxes, spheres, cylinders); the furniture uses imported
models from the engine's `src/assets/models` folder.

---

## Building (Visual Studio 2022+)

1. Open `Graphics Engine.sln` (the project has been added to it) or `TheEscapeRoom/TheEscapeRoom.sln`.
2. Tell the project where **GLFW** and **Assimp** live by editing `TheEscapeRoom/Dependencies.props`
   (vcpkg by default, or set `USE_VCPKG=false` and a `DEPS_DIR` folder with `include\`, `lib\`, `bin\`).
   Dear ImGui (1.91.9), GLAD (GL 3.3 core), GLM and stb_image are bundled in `vendor/`.
3. Set **TheEscapeRoom** as the startup project, pick **x64**, build and run.

The post-build step copies, next to the executable (`bin\x64\<Config>\`):

- the engine's shaders + textures and this project's shaders + fonts;
- the five furniture models the level uses, from `..\src\assets\models` (~135 MB):
  `dining_chair_02_4k.gltf`, `industrial_storage_cart_4k.gltf`, `metal_jerrycan_green_4k.gltf`,
  `oil_tin_4k.gltf`, `wooden_broom_4k.gltf`.

The game compiles the engine's `.cpp` files directly from `../src` (everything except the
engine's `main.cpp`). Nothing in the engine is modified by this project.

---

## How to play

You wake up in the security room of a sealed underground facility. The power is out.

| Action | Keys |
|---|---|
| Move / sprint | WASD or arrows / Shift |
| Look | Mouse |
| Interact | **E** |
| Torch on/off | F |
| Pause / close a window | Esc |
| Keypad | Click, or type 0-9, Enter, Backspace, Delete |
| Debug panel / collision boxes | F1 / F2 |
| Gamepad | Left stick move, right stick look, A interact, Start pause |

### Level

```
 z=-7  +--------------------------+---------------------------+
       | 2 STORAGE                | 3 GENERATOR               |
       |  workbench   [cabinet]   |        [panel+switches]   |
       | carts            clue    |   generator    procedure  |
       |                  board   |                           |
 z= 0  +-------[D]----------------+------------[D]------------+
       |                    HALLWAY                           |
 z=2.5 +----------[D]-------------+------------[D]------------+
       | 1 SECURITY               | 4 EXIT                    |
       | desk+terminal            |                  keypad  [EXIT]==> corridor
       |  chair     lockers       |                           |
       |          cot (spawn)     |                           |
 z=8.5 +--------------------------+---------------------------+
      x=-6                       x=2                        x=10
```

### Puzzle chain

```
1 Security   security log ─────> explains everything below
             terminal ─────────> releases the security door + exit code digits 1-2
2 Storage    indicator board ──> count lit lights per row (red, green, blue, yellow) = cabinet code
             cabinet keypad ───> cabinet opens ──> generator key G-3
3 Generator  key ──────────────> control panel cover opens
             procedure sheet ──> switch order (fuel pump, coolant, ignition)
             switches ─────────> POWER RESTORED: lights come on, exit keypad wakes up
             generator display > exit code digits 3-4
4 Exit       notice ───────────> how the override code is put together
             exit keypad ──────> door unlocks ──> E on the door ──> walk out
```

Solutions are fixed (the design avoids randomised puzzles). Solved puzzles stay solved, the
player can backtrack freely, and a wrong switch order trips the breaker and resets the switches.
Restart (pause menu or end screen) rebuilds the level and resets every puzzle.

Main menu options: **Timed mode** (5-25 minute lockdown countdown, with a game-over screen),
mouse sensitivity, FOV, invert Y, head bob, shadows.

---

## Code layout

```
TheEscapeRoom/
├── src/
│   ├── main.cpp                    window + ImGui front end (engine Scene), main loop
│   ├── Game/
│   │   ├── Game.h/.cpp             game loop, screens, input routing, cursor, power-up, win / lose
│   │   ├── GameState.h             progression flags for all four rooms, timer
│   │   ├── GameContext.h           what objects may read / change; UI requests (windows, toasts, flash)
│   │   └── Level.h/.cpp            the facility: walls, doors, props, colliders, lights, interactables
│   ├── Player/Player.h/.cpp        FPS controller with AABB collision (engine Camera for looking)
│   ├── Interaction/
│   │   ├── Interactable.h          common interface (canTarget / prompt / interact / bounds)
│   │   └── InteractionSystem.*     ray cast from the view centre, max range, occlusion
│   ├── Puzzles/PuzzleManager.*     codes, clue data, switch order, every unlock rule
│   ├── Objects/
│   │   ├── Door.*                  hinged panel: Locked -> Closed -> Opening -> Open, collider follows
│   │   ├── FacilityDoor.*          room doors + exit door (lock condition from the game state)
│   │   ├── Cabinet.*, Key.*        storage cabinet with keypad, the generator key
│   │   ├── ClueBoard.*             storage indicator board
│   │   ├── Generator.*             locked control panel cover, the three lever switches
│   │   ├── Keypad.*                keypad logic + exit keypad panel (dead without power)
│   │   ├── Note.*                  readable notes / notices
│   │   └── Terminal.*              one-off scripted objects (security terminal, generator display)
│   ├── Rendering/
│   │   ├── Prop.h                  placeholder primitive + surface (+ glow before / after power)
│   │   ├── Primitives.*            cube / sphere / cylinder meshes (engine Mesh)
│   │   ├── ModelLoader.*           imported models -> engine Model (see below)
│   │   └── WorldRenderer.*         lights, shadow maps, props, models, post-processing
│   └── UI/GameUI.*                 all ImGui screens: menu, HUD, keypad, reader, pause, victory
├── shaders/                        room.vert/.frag (lighting + per-room light regions), post.frag
├── assets/fonts                    fonts (Roboto, Cousine)
└── vendor/                         imgui core, glad, glm, stb_image
```

Engine pieces reused: `Scene`, `Camera`, `Keyboard`/`Mouse`/`Joystick`, `Shader`, `Texture`, `Mesh`,
`Model`, `PointLight`/`SpotLight` + their shadow maps, `PostProcessor`, `ResourceManager`/`Paths`,
`physics/collision.hpp` and the engine's depth shaders.

---

## Lighting and power

- Eight point lights: one main light per room (four with shadow maps), a desk lamp, two hallway
  lights and the exit corridor. Each light has a **region** (its room); the shader ignores a light
  outside its region, so lights without shadow maps never bleed through walls. Shadow passes only
  draw the props inside the light's room.
- Lights wired to the generator (`LevelLight::powered`) use red emergency / failing values until
  the generator runs, then stutter on over ~1.6 s. Emissive props (light tubes, beacons, screens)
  follow the same switch through `Prop::glowOff` / `glowOn` / `pulseOff`.
- The torch (F) is the engine's spot light with its own shadow map.

---

## Imported models

`Level::placeChair / placeCart / placeJerrycan / placeOilTin / placeBroom` build a primitive
placeholder and its collider, then swap the visual for a model:

```cpp
setAnchor(group, placement(pos, yawDegrees));
...placeholder primitives in anchor space, collider...
replaceWithModel(group, "dining_chair_02_4k.gltf/dining_chair_02_4k.gltf");
```

Set `USE_IMPORTED_MODELS = false` at the top of `Level.cpp` to play with placeholders only. If a
model file is missing or fails to load, its placeholder stays visible.

`Rendering/ModelLoader` loads them into an engine `Model` instead of `Model::loadModel` because the
Poly Haven assets have 4k textures: it bakes node transforms (glTF appears Y-up in metres as
authored), uploads each image **once per model** (the jerrycan's five meshes share one material),
and box-filters textures down to 1024² (~4 MB of video memory each instead of ~85 MB).
Only the diffuse / base colour map is used.

Models are Poly Haven assets (CC0). Check the licence of anything else you add.

---

## Notes

- **Cursor**: the engine's `Scene::init()` disables the cursor. `Game` applies the cursor mode on
  its first update (and before the model preload), so the menu cursor is visible at launch.
- **Collision**: the player is a 0.5 × 1.75 × 0.5 m box resolved per axis in ≤5 cm sub-steps, plus
  a push-out step so a swinging door never traps you. F2 shows every collider (green), interaction
  volume (yellow) and the exit trigger (blue).
- **Interaction**: ray from the screen centre, 2.3 m range, nearest hit wins; walls and closed doors
  block the ray.
- **Doors**: the visual transform and the collider both come from the same hinge angle, so an open
  door never leaves an invisible wall behind.
- Quick key taps are read through ImGui's input queue, because the engine's
  `Keyboard::keyWentDown` misses a press and release that happen within the same frame.
