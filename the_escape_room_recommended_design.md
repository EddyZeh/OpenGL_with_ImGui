# The Escape Room — Recommended Game Design

## 1. Project overview

- **Genre:** First-person 3D puzzle / escape-room game
- **Engine:** Existing custom OpenGL engine
- **Target scope:** A small, polished game completable in approximately one week
- **Recommended level:** Four small, connected rooms in one continuous facility

The player wakes up inside an abandoned underground facility. To escape, they explore the rooms, collect clues and a key, restore power, solve a final keypad puzzle, and unlock the exit.

The challenge should come from how simple puzzles connect, not from making every puzzle complicated.

## 2. Recommended level layout

Build all rooms as one continuous level rather than implementing a room-loading system. Connect them with short corridors and doors.

### Room 1 — Security Room

**Purpose:** Introduce exploration and interaction.

Suggested contents:
- Player starting point.
- Desk with a note or security log.
- Computer terminal or monitor showing a partial clue.
- Locked door toward the storage area.

Gameplay:
- The player reads the note.
- The note hints at a code or directs the player toward another clue.
- The player learns the interaction control, such as `E`.

### Room 2 — Storage Room

**Purpose:** Introduce item collection and a simple locked-object puzzle.

Suggested contents:
- Shelves, crates, and a workbench.
- Locked cabinet or toolbox.
- Clue that helps reveal the cabinet code.
- Key inside the cabinet.

Gameplay:
- Find the cabinet clue.
- Enter the code to unlock the cabinet.
- Collect the key.
- Use the key to access the generator controls.

### Room 3 — Generator Room

**Purpose:** Introduce a puzzle that changes the state of the level.

Suggested contents:
- Generator.
- Three switches or levers.
- Wall panel with a clue describing the correct activation order.
- Locked panel or access point requiring the storage-room key.

Gameplay:
- Use the key to access the generator controls.
- Activate the switches in the correct sequence.
- Start the generator and restore power.
- Corridor lights turn on and the exit keypad becomes operational.

Keep the sequence puzzle simple. The clue could specify an order using symbols, colors, or numbered labels.

### Room 4 — Exit Room

**Purpose:** Bring the clues together for the final escape challenge.

Suggested contents:
- Exit door.
- Keypad beside the door.
- Final clue requiring information gathered earlier.
- Clear indication that the door remains locked until power is restored.

Gameplay:
- Return after restoring power.
- Enter the final code.
- Unlock and open the door.
- Display a victory message or end screen.

## 3. Puzzle progression

Use a clear dependency chain:

1. Explore the Security Room and discover the first clue.
2. Use the clue in the Storage Room to unlock the cabinet.
3. Collect the key.
4. Use the key to access the Generator Room controls.
5. Read the switch-order clue and activate the switches correctly.
6. Restore power to the facility.
7. Return to the Exit Room.
8. Use information gathered throughout the level to solve the final keypad.
9. Unlock the exit and complete the game.

Allow backtracking. Solved puzzles should stay solved:
- An unlocked cabinet stays unlocked.
- A collected key remains collected.
- The generator stays on.
- The exit keypad remains powered.
- The exit stays unlocked after the final code is accepted.

### Keep the puzzles manageable

Use a small set of mechanics:
- **Code puzzle:** Find a clue and enter a short numeric code.
- **Item puzzle:** Find a key and use it on a specific lock or panel.
- **Sequence puzzle:** Activate switches in the correct order.
- **Final code puzzle:** Combine information gathered across the level.

Avoid complex riddles, random code generation, large inventories, or elaborate puzzle logic in the first version.

## 4. Game state and progression

A central game-state object can track progress:

```cpp
struct GameState
{
    bool hasStorageKey = false;
    bool storageCabinetUnlocked = false;
    bool generatorAccessUnlocked = false;
    bool generatorActivated = false;
    bool exitPowerEnabled = false;
    bool exitDoorUnlocked = false;
    bool gameCompleted = false;
};
```

Add state only when gameplay requires it. For example, track whether a note was read only if reading it is a required action.

## 5. Core gameplay systems

### 5.1 First-person player controller

Required:
- WASD movement.
- Mouse-controlled camera.
- Basic collision against walls and furniture.
- Maximum interaction distance.
- Jumping only if the level design needs it.

Keep movement reliable and simple.

### 5.2 Collision

Use simple axis-aligned bounding boxes (AABBs) for walls and furniture.

Start with:
- Wall collision.
- Floor and ceiling boundaries.
- Large furniture collision.
- Doorway collision.

When a door opens, update its collision along with its visual state. An open door must not leave an invisible collision box blocking the player.

### 5.3 Object interaction

Cast a ray from the center of the camera to determine what the player is looking at.

When the ray hits an interactable object within range:
- Display a prompt such as `Press E to interact`.
- Allow the player to press `E`.
- Trigger that object's interaction behavior.

A conceptual interface:

```cpp
class Interactable
{
public:
    virtual std::string getInteractionPrompt() const = 0;
    virtual void interact(GameState& gameState) = 0;
    virtual ~Interactable() = default;
};
```

Possible interactable objects:
- Notes and documents.
- Keypads.
- Keys.
- Cabinets.
- Switches.
- Generator controls.
- Doors.

Keep the interaction system generic; implement puzzle-specific behavior in the relevant object or puzzle logic.

### 5.4 Inventory

The first version needs only a very small inventory:
- The player can collect the storage key.
- Represent it with a boolean such as `hasStorageKey`.
- The key can be used automatically when interacting with the appropriate lock.

A full inventory screen is unnecessary unless time remains.

### 5.5 Keypads and puzzle input

A simple keypad UI should:
- Display entered digits.
- Provide number buttons, clear, and enter.
- Compare the entered code with the expected code.
- Give feedback for incorrect and correct codes.

Reuse the UI tools already available in the engine. Do not build a new UI framework just for this.

### 5.6 Doors

A door needs a small state model:
- Locked.
- Unlocked.
- Open.
- Closed.

For the first version, rotate the door around a hinge. Ensure collision matches its open/closed state.

## 6. Visual and audio direction

Aim for a consistent abandoned-facility atmosphere without spending too much time on assets.

### Visual style
- Concrete or metal walls.
- Industrial floor materials.
- Metal doors and cabinets.
- Desks, shelves, crates, monitors, switches, and cables.
- Dim lighting while the facility is unpowered.
- Brighter room and corridor lighting after the generator is activated.

### Lighting
Reuse the engine's existing lighting and shadow systems.

Recommended:
- One main light per room or a small number of shared lights.
- A few non-shadow-casting lights for ambience.
- A visible lighting change when the generator starts.
- Optionally reuse the existing torch/spotlight as a flashlight.

Avoid giving every small light a shadow map. It adds rendering cost and implementation time without necessarily improving gameplay.

### Audio (optional polish)
If time permits, add:
- Quiet ambient facility sound.
- Switch/button sound.
- Cabinet unlock sound.
- Generator startup sound.
- Door opening sound.
- Short victory sound.

Finish the gameplay loop before adding audio.

## 7. UI and player feedback

Keep the UI minimal:
- Small crosshair or interaction reticle.
- Context-sensitive interaction prompt.
- Keypad interface.
- Short messages such as `Power restored`.
- Victory screen with restart or quit option.

Make state changes obvious. When the generator starts, use sound or visual feedback and change the room lighting.

## 8. Suggested code organization

Keep reusable engine functionality separate from game-specific rules. One possible structure:

```text
src/
  Engine/
    Renderer/
    Camera/
    Physics/
    UI/
    Audio/
  Game/
    Game.cpp
    GameState.hpp
    Player/
      PlayerController.cpp
    Interaction/
      Interactable.hpp
      InteractionSystem.cpp
    Objects/
      Door.cpp
      Key.cpp
      Cabinet.cpp
      Switch.cpp
      Note.cpp
    Puzzles/
      KeypadPuzzle.cpp
      GeneratorPuzzle.cpp
    Level/
      EscapeFacility.cpp
```

Adapt this to the structure already used by the engine; these folders are suggestions, not mandatory files.

Keep the game loop responsibilities clear:
- **Update:** Read input, move the player, check interactions, update puzzle state, and update doors.
- **Render:** Draw the world, objects, lighting, and UI.
- **Game state:** Store progression that must persist across rooms.

Avoid putting all puzzle conditions inside the rendering loop. Rendering should display the current state, not decide puzzle rules.

## 9. Asset strategy

Use primitive geometry as placeholders first. The game should be playable before detailed models are introduced.

Potential asset sources:
- [Kenney](https://kenney.nl/assets) — free game assets.
- [Poly Haven](https://polyhaven.com/) — textures, materials, and HDRIs.

Check each asset's license before including it.

Recommended order:
1. Build room geometry with cubes and simple materials.
2. Add placeholder doors, cabinets, switches, and props.
3. Implement and test all interactions.
4. Replace the most visible placeholders with proper models.
5. Add final materials and lighting.

Do not spend the first few days searching for perfect models.

## 10. One-week implementation schedule

| Day | Main goal | Expected result |
|---|---|---|
| 1 | Build four room shells, corridors, doors, and basic collision | Player can walk through the facility |
| 2 | Implement interaction ray casting, prompts, and readable notes | Player can inspect clues and interact |
| 3 | Implement storage cabinet, keypad, and key collection | First puzzle chain works |
| 4 | Implement generator access, switch sequence, and power state | Generator puzzle changes the level |
| 5 | Implement final keypad, exit door, and victory condition | Full game is playable from start to finish |
| 6 | Improve models, materials, lighting, UI, and optional sound | Game feels more complete |
| 7 | Test the level, fix bugs, and package the build | Stable playable release |

**Important:** Aim to have the complete gameplay sequence working by the end of Day 5. Polish graphics only after the full game can be completed.

## 11. Scope boundaries

### Required for the first playable version
- Four connected rooms.
- First-person movement and camera.
- Collision.
- Interaction ray casting and prompts.
- Notes or clues.
- One collectible key.
- One cabinet/code puzzle.
- One generator sequence puzzle.
- One final exit keypad.
- Door states and a victory condition.

### Optional if time remains
- Flashlight.
- Ambient and interaction sounds.
- Detailed models.
- Timer.
- Pause menu.
- Restart screen.
- Extra environmental clues.
- Second ending.

### Avoid in this one-week version
- Procedural room generation.
- Randomized puzzle solutions.
- Multiplayer.
- Complex inventory management.
- Save/load systems.
- Large branching storylines.
- Enemy AI or combat.
- Multiple levels with separate loading systems.

## 12. Testing checklist

- [ ] Player can move through every room.
- [ ] Player cannot walk through walls or solid furniture.
- [ ] Interaction ray detects the object being aimed at.
- [ ] Objects outside interaction range cannot be used.
- [ ] Interaction prompts appear and disappear correctly.
- [ ] Cabinet rejects an incorrect code.
- [ ] Cabinet opens with the correct code.
- [ ] Key can be collected only once.
- [ ] Generator cannot be accessed without the required key.
- [ ] Switch sequence rejects incorrect orders.
- [ ] Correct switch activation restores power.
- [ ] Exit keypad cannot be used before power is restored.
- [ ] Final code unlocks the exit.
- [ ] Door collision matches its visual state.
- [ ] Player can reach the victory state.
- [ ] Restarting resets all puzzle states.

## 13. Final recommendation

Build **four small, directly connected rooms with one or two short corridors**. Keep the level in one scene and allow the player to backtrack. Use three main puzzle mechanics—code entry, key collection, and switch sequencing—and make the final exit puzzle depend on clues gathered throughout the facility.

The most important scope decision is to complete the entire gameplay chain before polishing graphics. Reuse existing OpenGL engine systems wherever possible, and add only the game-specific logic needed for the escape-room experience.
