#include "Level.h"

#include <glm/gtc/matrix_transform.hpp>

#include <cstdio>

#include "../Puzzles/PuzzleManager.h"
#include "GameContext.h"

#include "../Objects/Cabinet.h"
#include "../Objects/ClueBoard.h"
#include "../Objects/FacilityDoor.h"
#include "../Objects/Generator.h"
#include "../Objects/Key.h"
#include "../Objects/Keypad.h"
#include "../Objects/Note.h"
#include "../Objects/Terminal.h"

/*
	Facility layout (top view, north = -Z, east = +X, one unit = one metre).
	Walls sit on the centre lines below; doors are 1.2 m wide.

	 z=-7  +--------------------------+---------------------------+
	       | 2 STORAGE                | 3 GENERATOR               |
	       |  workbench   [cabinet]   |        [panel+switches]   |
	       | carts            clue    |   generator               |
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
*/

using Collision::AABB;
using glm::vec3;
using glm::mat4;

namespace {
	// ---- layout ----------------------------------------------------------------------
	const float X_WEST = -6.0f, X_MID = 2.0f, X_EAST = 10.0f;
	const float Z_NORTH = -7.0f, Z_HALL_N = 0.0f, Z_HALL_S = 2.5f, Z_SOUTH = 8.5f;
	const float HALF_T = Level::WALL_THICKNESS * 0.5f;

	// doorway starts (west / north edge) on the wall centre lines
	const float SECURITY_DOOR_X = -1.6f;
	const float STORAGE_DOOR_X = -2.6f;
	const float GENERATOR_DOOR_X = 5.4f;
	const float EXITROOM_DOOR_X = 5.4f;
	const float EXIT_DOOR_Z = 5.0f;

	// exit corridor beyond the east wall
	const float COR_Z0 = 4.85f, COR_Z1 = 6.35f, COR_END = 14.0f, COR_H = 2.6f;

	// ---- palette -------------------------------------------------------------------------
	const vec3 STEEL(0.30f, 0.34f, 0.38f);
	const vec3 DARK_STEEL(0.16f, 0.18f, 0.20f);
	const vec3 CHROME(0.70f, 0.72f, 0.75f);
	const vec3 RUST(0.42f, 0.22f, 0.12f);
	const vec3 PAPER(0.92f, 0.90f, 0.82f);
	const vec3 FABRIC(0.28f, 0.33f, 0.30f);
	const vec3 HAZARD(0.85f, 0.65f, 0.05f);
	const vec3 OLIVE(0.26f, 0.32f, 0.24f);

	const vec3 SECURITY_BLUE(0.25f, 0.55f, 1.0f);
	const vec3 STORAGE_YELLOW(1.0f, 0.75f, 0.15f);
	const vec3 GENERATOR_RED(1.0f, 0.25f, 0.12f);
	const vec3 EXIT_GREEN(0.2f, 1.0f, 0.4f);

	Surface wallSurface() { return Surface::textured(TextureId::Brick, glm::vec2(0.6f), vec3(0.62f, 0.60f, 0.60f)); }
	Surface floorSurface() { return Surface::textured(TextureId::Concrete, glm::vec2(0.5f), vec3(0.36f, 0.37f, 0.40f)); }
	Surface ceilingSurface() { return Surface::colour(vec3(0.20f, 0.20f, 0.21f), 0.05f, 8.0f); }
	Surface woodSurface(float tint = 1.0f) { return Surface::textured(TextureId::Wood, glm::vec2(1.5f), vec3(tint)); }
	Surface metal(vec3 c, float spec = 0.6f) { return Surface::colour(c, spec, 64.0f); }

	// ---- imported models (Poly Haven, CC0) from the engine's src/assets/models ----------
	// Set to false to play with the primitive placeholders only.
	constexpr bool USE_IMPORTED_MODELS = true;
	const char* CHAIR_MODEL = "dining_chair_02_4k.gltf/dining_chair_02_4k.gltf";
	const char* CART_MODEL = "industrial_storage_cart_4k.gltf/industrial_storage_cart_4k.gltf";
	const char* JERRYCAN_MODEL = "metal_jerrycan_green_4k.gltf/metal_jerrycan_green_4k.gltf";
	const char* OIL_TIN_MODEL = "oil_tin_4k.gltf/oil_tin_4k.gltf";
	const char* BROOM_MODEL = "wooden_broom_4k.gltf/wooden_broom_4k.gltf";

	mat4 placement(const vec3& pos, float yawDegrees) {
		return glm::rotate(glm::translate(mat4(1.0f), pos), glm::radians(yawDegrees), vec3(0.0f, 1.0f, 0.0f));
	}

	AABB roomBox(float x0, float z0, float x1, float z1) {
		return AABB(vec3(x0, -0.5f, z0), vec3(x1, Level::WALL_HEIGHT + 0.5f, z1));
	}
}

// =========================================================================== Level basics

void Level::clear() {
	props.clear();
	colliders.clear();
	lights.clear();
	modelSlots.clear();
	interactables.clear();
	doors.clear();
	anchors.clear();
	rooms.clear();
	exitDoor = nullptr;
}

int Level::addProp(const std::string& group, Shape shape, const glm::mat4& transform,
	const Surface& surface, bool castsShadow) {
	Prop p;
	p.group = group;
	p.shape = shape;
	p.transform = transform;
	p.surface = surface;
	p.castsShadow = castsShadow;
	props.push_back(p);
	return (int)props.size() - 1;
}

int Level::addCollider(const AABB& box, const std::string& tag, bool blocksView) {
	Collider c;
	c.box = box;
	c.tag = tag;
	c.blocksView = blocksView;
	colliders.push_back(c);
	return (int)colliders.size() - 1;
}

int Level::addSolidBox(const std::string& group, const vec3& lo, const vec3& hi,
	const Surface& surface, bool blocksView) {
	addCollider(AABB(lo, hi), group, blocksView);
	return addProp(group, Shape::Cube, Xform::span(lo, hi), surface);
}

int Level::addLocalProp(const std::string& group, Shape shape, const glm::mat4& local,
	const Surface& surface, bool castsShadow) {
	return addProp(group, shape, anchor(group) * local, surface, castsShadow);
}

void Level::addLocalCollider(const std::string& group, const vec3& lo, const vec3& hi) {
	addCollider(Collision::transformUnitCube(anchor(group) * Xform::span(lo, hi)), group);
}

Door& Level::addDoor(std::unique_ptr<Door> door) {
	doors.push_back(std::move(door));
	return *doors.back();
}

void Level::setAnchor(const std::string& group, const glm::mat4& a) {
	anchors[group] = a;
}

glm::mat4 Level::anchor(const std::string& group) const {
	auto it = anchors.find(group);
	return it != anchors.end() ? it->second : glm::mat4(1.0f);
}

void Level::replaceWithModel(const std::string& group, const std::string& modelPath,
	const glm::mat4& local, bool noTex) {
	for (auto& slot : modelSlots) {
		if (slot.group == group) {
			slot.path = modelPath;
			slot.local = local;
			slot.noTex = noTex;
			return;
		}
	}
	modelSlots.push_back({ group, modelPath, local, noTex });
}

bool Level::isReplaced(const std::string& group) const {
	for (const auto& slot : modelSlots)
		if (slot.group == group)
			return true;
	return false;
}

void Level::update(float dt) {
	for (auto& door : doors)
		door->update(dt, *this);
}

std::string Level::roomAt(const glm::vec3& p) const {
	for (const auto& r : rooms)
		if (p.x >= r.area.min.x && p.x <= r.area.max.x && p.z >= r.area.min.z && p.z <= r.area.max.z)
			return r.name;
	return std::string();
}

// =========================================================================== build

void Level::build(const PuzzleManager& puzzles) {
	clear();

	rooms.push_back({ "Security Room", roomBox(X_WEST, Z_HALL_S, X_MID, Z_SOUTH) });
	rooms.push_back({ "Storage Room", roomBox(X_WEST, Z_NORTH, X_MID, Z_HALL_N) });
	rooms.push_back({ "Generator Room", roomBox(X_MID, Z_NORTH, X_EAST, Z_HALL_N) });
	rooms.push_back({ "Exit Room", roomBox(X_MID, Z_HALL_S, X_EAST, Z_SOUTH) });
	rooms.push_back({ "Corridor", roomBox(X_WEST, Z_HALL_N, X_EAST, Z_HALL_S) });
	rooms.push_back({ "Exit Corridor", roomBox(X_EAST, COR_Z0, COR_END, COR_Z1) });

	buildShell();
	buildSecurityRoom();
	buildHallway();
	buildStorageRoom(puzzles);
	buildGeneratorRoom(puzzles);
	buildExitRoom(puzzles);

	// the player wakes up by the cot in the security room, facing the desk
	playerSpawn = vec3(-1.2f, 0.0f, 7.5f);
	spawnYaw = 200.0f;

	menuEye = vec3(0.8f, 1.7f, 7.9f);
	menuYaw = 205.0f;

	for (auto& d : doors)
		d->sync(*this);
}

// --------------------------------------------------------------------------- walls

void Level::wallAlongX(float z, float x0, float x1, const Gaps& gaps) {
	const float H = WALL_HEIGHT;
	float start = x0 - HALF_T;
	for (const auto& g : gaps) {
		addSolidBox("room", vec3(start, 0.0f, z - HALF_T), vec3(g.first, H, z + HALF_T), wallSurface(), true);
		addSolidBox("room", vec3(g.first, DOOR_HEIGHT, z - HALF_T), vec3(g.second, H, z + HALF_T), wallSurface(), true);
		doorFrame(vec3(g.first, 0.0f, z), false);
		start = g.second;
	}
	addSolidBox("room", vec3(start, 0.0f, z - HALF_T), vec3(x1 + HALF_T, H, z + HALF_T), wallSurface(), true);
}

void Level::wallAlongZ(float x, float z0, float z1, const Gaps& gaps) {
	const float H = WALL_HEIGHT;
	float start = z0 - HALF_T;
	for (const auto& g : gaps) {
		addSolidBox("room", vec3(x - HALF_T, 0.0f, start), vec3(x + HALF_T, H, g.first), wallSurface(), true);
		addSolidBox("room", vec3(x - HALF_T, DOOR_HEIGHT, g.first), vec3(x + HALF_T, H, g.second), wallSurface(), true);
		doorFrame(vec3(x, 0.0f, g.first), true);
		start = g.second;
	}
	addSolidBox("room", vec3(x - HALF_T, 0.0f, start), vec3(x + HALF_T, H, z1 + HALF_T), wallSurface(), true);
}

void Level::doorFrame(const glm::vec3& a, bool alongZ) {
	// steel trim around a doorway (visual only, the wall colliders already cover it)
	Surface frame = metal(DARK_STEEL, 0.4f);
	const float W = DOOR_WIDTH, H = DOOR_HEIGHT, d = HALF_T + 0.03f;
	if (!alongZ) {
		addProp("room", Shape::Cube, Xform::span(vec3(a.x - 0.1f, 0.0f, a.z - d), vec3(a.x, H + 0.1f, a.z + d)), frame);
		addProp("room", Shape::Cube, Xform::span(vec3(a.x + W, 0.0f, a.z - d), vec3(a.x + W + 0.1f, H + 0.1f, a.z + d)), frame);
		addProp("room", Shape::Cube, Xform::span(vec3(a.x - 0.1f, H, a.z - d), vec3(a.x + W + 0.1f, H + 0.1f, a.z + d)), frame);
	}
	else {
		addProp("room", Shape::Cube, Xform::span(vec3(a.x - d, 0.0f, a.z - 0.1f), vec3(a.x + d, H + 0.1f, a.z)), frame);
		addProp("room", Shape::Cube, Xform::span(vec3(a.x - d, 0.0f, a.z + W), vec3(a.x + d, H + 0.1f, a.z + W + 0.1f)), frame);
		addProp("room", Shape::Cube, Xform::span(vec3(a.x - d, H, a.z - 0.1f), vec3(a.x + d, H + 0.1f, a.z + W + 0.1f)), frame);
	}
}

FacilityDoor& Level::addRoomDoor(const std::string& group, const glm::vec3& a, bool alongZ, float openAngle,
	const std::string& name, std::function<bool(const GameContext&)> unlocked,
	const std::string& lockedMessage, const std::string& openMessage, bool exitStyle) {

	const float W = DOOR_WIDTH, H = DOOR_HEIGHT - 0.01f;
	auto doorPtr = std::unique_ptr<Door>(new Door(group, a, vec3(0.0f, 1.0f, 0.0f), openAngle, 100.0f));
	Door& door = addDoor(std::move(doorPtr));

	Surface slab = metal(exitStyle ? vec3(0.20f, 0.22f, 0.25f) : vec3(0.27f, 0.30f, 0.28f), 0.5f);
	Surface handle = metal(CHROME, 0.9f);
	Surface glass = Surface::colour(vec3(0.03f, 0.04f, 0.05f), 0.9f, 128.0f);

	// parts in hinge space: the panel runs along +X (or +Z) from the hinge, both faces get details
	if (!alongZ) {
		door.setPanel(*this, Xform::span(vec3(0.0f, 0.0f, -0.05f), vec3(W, H, 0.05f)), slab, true, true);
		for (float s : { -1.0f, 1.0f }) {
			door.addPart(*this, Shape::Cube, Xform::span(vec3(W - 0.2f, 0.93f, s > 0 ? 0.05f : -0.11f), vec3(W - 0.08f, 0.98f, s > 0 ? 0.11f : -0.05f)), handle);
			door.addPart(*this, Shape::Cube, Xform::span(vec3(0.35f, 1.55f, s > 0 ? 0.05f : -0.06f), vec3(0.85f, 1.85f, s > 0 ? 0.06f : -0.05f)), glass);
		}
	}
	else {
		door.setPanel(*this, Xform::span(vec3(-0.05f, 0.0f, 0.0f), vec3(0.05f, H, W)), slab, true, true);
		for (float s : { -1.0f, 1.0f }) {
			door.addPart(*this, Shape::Cube, Xform::span(vec3(s > 0 ? 0.05f : -0.11f, 0.93f, W - 0.2f), vec3(s > 0 ? 0.11f : -0.05f, 0.98f, W - 0.08f)), handle);
			door.addPart(*this, Shape::Cube, Xform::span(vec3(s > 0 ? 0.05f : -0.06f, 1.55f, 0.35f), vec3(s > 0 ? 0.06f : -0.05f, 1.85f, 0.85f)), glass);
		}
		if (exitStyle) {
			// hazard stripes on the room (west) face
			for (int i = 0; i < 6; i++)
				door.addPart(*this, Shape::Cube,
					Xform::span(vec3(-0.06f, 0.05f, 0.05f + i * 0.19f), vec3(-0.05f, 0.20f, 0.15f + i * 0.19f)),
					Surface::colour(HAZARD, 0.2f, 16.0f));
		}
	}

	return addInteractable<FacilityDoor>(door, name, std::move(unlocked), lockedMessage, openMessage);
}

void Level::addCeilingLamp(const std::string& group, const glm::vec3& c, bool alongX, LevelLight light,
	float offFixtureGlow) {
	const vec3 housing = alongX ? vec3(1.3f, 0.08f, 0.32f) : vec3(0.32f, 0.08f, 1.3f);
	const vec3 tubeSize = alongX ? vec3(1.2f, 0.03f, 0.18f) : vec3(0.18f, 0.03f, 1.2f);
	addProp(group, Shape::Cube, Xform::box(vec3(c.x, WALL_HEIGHT - 0.04f, c.z), housing), metal(DARK_STEEL, 0.3f), false);
	int tube = addProp(group, Shape::Cube, Xform::box(vec3(c.x, WALL_HEIGHT - 0.09f, c.z), tubeSize),
		Surface::glow(vec3(1.0f, 0.95f, 0.85f), 1.0f), false);
	if (light.powered) {
		props[tube].glowOff = offFixtureGlow;
		props[tube].glowOn = 1.0f;
	}
	setAnchor(group, glm::translate(mat4(1.0f), vec3(c.x, WALL_HEIGHT, c.z)));

	light.position = vec3(c.x, WALL_HEIGHT - 0.3f, c.z);
	light.fixtureProp = tube;
	lights.push_back(light);
}

// --------------------------------------------------------------------------- shell

void Level::buildShell() {
	const float T = WALL_THICKNESS;

	// floor + ceiling slabs under / over the whole facility
	addProp("room", Shape::Cube, Xform::span(vec3(X_WEST - T, -0.1f, Z_NORTH - T), vec3(COR_END + T, 0.0f, Z_SOUTH + T)), floorSurface());
	addProp("room", Shape::Cube, Xform::span(vec3(X_WEST - T, WALL_HEIGHT, Z_NORTH - T), vec3(X_EAST + T, WALL_HEIGHT + 0.1f, Z_SOUTH + T)), ceilingSurface());

	// outer walls (exit doorway in the east wall)
	wallAlongX(Z_NORTH, X_WEST, X_EAST, {});
	wallAlongX(Z_SOUTH, X_WEST, X_EAST, {});
	wallAlongZ(X_WEST, Z_NORTH, Z_SOUTH, {});
	wallAlongZ(X_EAST, Z_NORTH, Z_SOUTH, { { EXIT_DOOR_Z, EXIT_DOOR_Z + DOOR_WIDTH } });

	// inner walls: the hallway runs east-west between the two pairs of rooms
	wallAlongX(Z_HALL_N, X_WEST, X_EAST, { { STORAGE_DOOR_X, STORAGE_DOOR_X + DOOR_WIDTH },
										   { GENERATOR_DOOR_X, GENERATOR_DOOR_X + DOOR_WIDTH } });
	wallAlongX(Z_HALL_S, X_WEST, X_EAST, { { SECURITY_DOOR_X, SECURITY_DOOR_X + DOOR_WIDTH },
										   { EXITROOM_DOOR_X, EXITROOM_DOOR_X + DOOR_WIDTH } });
	wallAlongZ(X_MID, Z_NORTH, Z_HALL_N, {});
	wallAlongZ(X_MID, Z_HALL_S, Z_SOUTH, {});

	// ---- exit corridor beyond the east wall ---------------------------------------------
	const float x0 = X_EAST + HALF_T;
	addProp("corridor", Shape::Cube, Xform::span(vec3(x0, COR_H, COR_Z0 - T), vec3(COR_END + T, COR_H + 0.1f, COR_Z1 + T)), ceilingSurface());
	addSolidBox("corridor", vec3(x0, 0.0f, COR_Z0 - T), vec3(COR_END + T, COR_H, COR_Z0), wallSurface(), true);
	addSolidBox("corridor", vec3(x0, 0.0f, COR_Z1), vec3(COR_END + T, COR_H, COR_Z1 + T), wallSurface(), true);
	addSolidBox("corridor", vec3(COR_END, 0.0f, COR_Z0 - T), vec3(COR_END + T, COR_H, COR_Z1 + T), wallSurface(), true);

	const float midZ = (COR_Z0 + COR_Z1) * 0.5f;
	addProp("corridor", Shape::Cube, Xform::box(vec3(COR_END - 0.03f, 2.15f, midZ), vec3(0.04f, 0.22f, 0.7f)),
		Surface::glow(EXIT_GREEN, 1.4f), false);
	addProp("corridor", Shape::Cube, Xform::span(vec3(x0, 0.0f, midZ - 0.05f), vec3(COR_END - 0.2f, 0.005f, midZ + 0.05f)),
		Surface::glow(EXIT_GREEN, 0.35f), false);

	exitZone = AABB(vec3(12.6f, 0.0f, COR_Z0), vec3(COR_END, COR_H, COR_Z1));
	setAnchor("corridor", mat4(1.0f));
	setAnchor("room", mat4(1.0f));

	LevelLight corridor;
	corridor.ambient = vec3(0.02f, 0.025f, 0.03f);
	corridor.diffuse = vec3(0.70f, 0.90f, 1.0f) * 1.2f;
	corridor.specular = vec3(0.4f);
	corridor.k1 = 0.45f;
	corridor.k2 = 0.80f;
	corridor.position = vec3(12.3f, 2.3f, midZ);
	corridor.region = roomBox(X_EAST, COR_Z0 - T, COR_END + T, COR_Z1 + T);
	lights.push_back(corridor);
}

// --------------------------------------------------------------------------- room 1: security

void Level::buildSecurityRoom() {
	const float wallX = X_WEST + HALF_T;		// inner face of the west wall

	// ---- door to the hallway: sealed until the terminal's door release is used --------------
	FacilityDoor& door = addRoomDoor("door_security", vec3(SECURITY_DOOR_X, 0.0f, Z_HALL_S), false, -95.0f, "security door",
		[](const GameContext& ctx) { return ctx.puzzles.canOpenSecurityDoor(ctx.state); },
		"Sealed. Every door went into lockdown when the power failed. The terminal on the desk controls it.",
		"The security door unlatches.");

	// status lamp beside the door (red = sealed, green = released)
	door.setStatusLamp(addProp("door_security_lamp", Shape::Cube,
		Xform::box(vec3(SECURITY_DOOR_X + DOOR_WIDTH + 0.25f, 1.45f, Z_HALL_S + HALF_T + 0.01f), vec3(0.10f, 0.10f, 0.02f)),
		Surface::glow(vec3(1.0f, 0.1f, 0.05f)), false));

	// ---- security desk against the west wall ------------------------------------------------
	const vec3 lo(wallX, 0.0f, 4.4f), hi(wallX + 0.85f, 0.79f, 6.6f);
	setAnchor("desk", glm::translate(mat4(1.0f), (lo + hi) * 0.5f));
	addProp("desk", Shape::Cube, Xform::span(vec3(lo.x, 0.74f, lo.z), hi), woodSurface());
	for (float x : { lo.x + 0.05f, hi.x - 0.05f })
		for (float z : { lo.z + 0.05f, hi.z - 0.05f })
			addProp("desk", Shape::Cube, Xform::box(vec3(x, 0.37f, z), vec3(0.06f, 0.74f, 0.06f)), woodSurface(0.7f));
	addProp("desk", Shape::Cube, Xform::span(vec3(lo.x + 0.05f, 0.30f, 6.0f), vec3(hi.x - 0.04f, 0.74f, 6.55f)), woodSurface(0.8f));
	addProp("desk", Shape::Cube, Xform::box(vec3(hi.x - 0.035f, 0.55f, 6.27f), vec3(0.02f, 0.025f, 0.14f)), metal(CHROME));
	addCollider(AABB(lo, hi), "desk");

	// ---- security terminal: door release + first half of the exit override ---------------------
	const vec3 mon(lo.x + 0.28f, 0.79f, 5.25f);
	Surface casing = Surface::colour(vec3(0.55f, 0.53f, 0.47f), 0.2f, 16.0f);
	addProp("terminal", Shape::Cube, Xform::span(mon + vec3(-0.22f, 0.0f, -0.25f), mon + vec3(0.18f, 0.42f, 0.25f)), casing);
	int screen = addProp("terminal", Shape::Cube, Xform::box(mon + vec3(0.185f, 0.22f, 0.0f), vec3(0.01f, 0.28f, 0.38f)),
		Surface::glow(vec3(0.2f, 1.0f, 0.45f), 0.8f), false);
	addProp("terminal", Shape::Cube, Xform::box(vec3(hi.x - 0.2f, 0.805f, 5.25f), vec3(0.18f, 0.03f, 0.46f)), casing);
	setAnchor("terminal", glm::translate(mat4(1.0f), mon));
	(void)screen;

	addInteractable<Terminal>("terminal", AABB::fromCenterSize(vec3(lo.x + 0.45f, 1.0f, 5.25f), vec3(0.75f, 0.55f, 0.6f)),
		[](const GameContext& ctx) {
			return std::string(ctx.state.securityDoorUnlocked ? "Press E to read the security terminal" : "Press E to use the security terminal");
		},
		[](GameContext& ctx) {
			bool first = !ctx.state.securityDoorUnlocked;
			ctx.state.securityDoorUnlocked = true;
			ctx.state.knowsCodePart1 = true;

			const std::string p1 = ctx.puzzles.exitCodePart1();
			std::string body =
				"B3 SECURITY TERMINAL  -  EMERGENCY POWER 12%\n"
				"------------------------------------------\n\n"
				"> DOOR RELEASE: SECURITY ......... ENGAGED\n"
				"> STORAGE / GENERATOR / EXIT ROOM .. MANUAL\n"
				"> MAIN EXIT ........................ SEALED (NO POWER)\n\n"
				"> EXIT OVERRIDE, PART 1 OF 2:   " + std::string(1, p1[0]) + "  " + p1[1] + "  _  _\n"
				"> PART 2 OF 2 ............ GENERATOR CONTROL DISPLAY\n\n"
				"> Restore main power to enable the exit keypad.";
			ctx.ui.read("Security terminal", body);
			if (first) {
				ctx.ui.message("*clunk* The security door's lock releases.");
				ctx.ui.flash(vec3(0.1f, 1.0f, 0.3f), 0.15f);
			}
		});

	// second monitor showing camera static
	addProp("desk_clutter", Shape::Cube, Xform::span(vec3(lo.x + 0.08f, 0.79f, 5.85f), vec3(lo.x + 0.40f, 1.12f, 6.3f)), casing);
	int cctv = addProp("desk_clutter", Shape::Cube, Xform::box(vec3(lo.x + 0.405f, 0.97f, 6.075f), vec3(0.01f, 0.22f, 0.34f)),
		Surface::glow(vec3(0.45f, 0.55f, 0.7f), 0.35f), false);
	(void)cctv;
	addProp("desk_clutter", Shape::Cylinder, Xform::box(vec3(hi.x - 0.18f, 0.84f, 6.35f), vec3(0.08f, 0.10f, 0.08f)), Surface::colour(vec3(0.85f, 0.85f, 0.8f), 0.4f, 32.0f));
	setAnchor("desk_clutter", mat4(1.0f));

	// ---- desk lamp (its bulb is a light source) --------------------------------------------------
	const vec3 lampBase(lo.x + 0.2f, 0.79f, 4.6f);
	setAnchor("desk_lamp", glm::translate(mat4(1.0f), lampBase));
	Surface lampMetal = metal(vec3(0.10f, 0.25f, 0.18f), 0.5f);
	addProp("desk_lamp", Shape::Cylinder, Xform::box(lampBase + vec3(0.0f, 0.01f, 0.0f), vec3(0.18f, 0.025f, 0.18f)), lampMetal);
	addProp("desk_lamp", Shape::Cylinder, Xform::box(lampBase + vec3(0.0f, 0.20f, 0.0f), vec3(0.03f, 0.38f, 0.03f)), metal(CHROME));
	addProp("desk_lamp", Shape::Cylinder, Xform::cylinderAlong(lampBase + vec3(0.12f, 0.38f, 0.0f), 0.25f, 0.03f, 'x'), metal(CHROME));
	addProp("desk_lamp", Shape::Cylinder, Xform::box(lampBase + vec3(0.25f, 0.34f, 0.0f), vec3(0.17f, 0.10f, 0.17f)), lampMetal, false);
	int bulb = addProp("desk_lamp", Shape::Sphere, Xform::box(lampBase + vec3(0.25f, 0.28f, 0.0f), vec3(0.07f)),
		Surface::glow(vec3(1.0f, 0.8f, 0.5f), 1.5f), false);

	LevelLight desk;
	desk.position = lampBase + vec3(0.3f, 0.2f, 0.05f);
	desk.diffuse = vec3(1.0f, 0.75f, 0.42f) * 1.3f;
	desk.specular = vec3(0.6f, 0.5f, 0.3f);
	desk.k1 = 0.35f;
	desk.k2 = 0.45f;
	desk.fixtureProp = bulb;
	desk.region = roomBox(X_WEST, Z_HALL_S, X_MID, Z_SOUTH);
	lights.push_back(desk);

	// ---- the security log: the first clue -----------------------------------------------------
	const vec3 notePos(hi.x - 0.25f, 0.792f, 4.75f);
	addProp("note", Shape::Cube, Xform::boxRotY(notePos, vec3(0.21f, 0.004f, 0.28f), 12.0f), Surface::colour(PAPER, 0.05f, 4.0f));
	for (int i = 0; i < 3; i++)
		addProp("note", Shape::Cube, Xform::boxRotY(notePos + vec3(0.0f, 0.003f, -0.07f + i * 0.05f), vec3(0.14f - 0.01f * i, 0.002f, 0.012f), 12.0f),
			Surface::colour(vec3(0.1f), 0.0f, 4.0f), false);
	setAnchor("note", glm::translate(mat4(1.0f), notePos));

	const std::string noteText =
		"SECURITY LOG - LEVEL B3, NIGHT SHIFT\n\n"
		"Main power failed at 02:14. Emergency batteries only, every door on the level sealed.\n\n"
		" - The release for this room's door is on the terminal.\n\n"
		" - I locked the generator key in the STORAGE cabinet. Its combination is on the\n"
		"   indicator board in there: count the lit lights in each row, top to bottom.\n\n"
		" - The key opens the generator control panel. Follow the start-up procedure on\n"
		"   the wall in there or the breaker trips.\n\n"
		" - The exit keypad is dead without power. The override code is split in two:\n"
		"   half on my terminal, half on the generator display.\n\n"
		"If you are reading this, I didn't make it out. You still can.\n\n"
		"                                                          - H.";

	addInteractable<Readable>("note",
		AABB::fromCenterSize(notePos + vec3(0.0f, 0.01f, 0.0f), vec3(0.30f, 0.05f, 0.34f)),
		"read the security log", "Security log", noteText,
		[](GameContext& ctx) { ctx.state.hasReadNote = true; });

	// ---- chair at the desk (imported model) ---------------------------------------------------
	placeChair("chair", vec3(hi.x + 0.55f, 0.0f, 5.2f), -90.0f);

	// ---- filing cabinet in the north-west corner ----------------------------------------------
	setAnchor("filing", mat4(1.0f));
	addSolidBox("filing", vec3(wallX, 0.0f, Z_HALL_S + HALF_T), vec3(wallX + 0.6f, 1.3f, Z_HALL_S + HALF_T + 0.6f), metal(OLIVE, 0.35f));
	for (int i = 0; i < 3; i++)
		addProp("filing", Shape::Cube, Xform::box(vec3(wallX + 0.605f, 0.3f + i * 0.4f, Z_HALL_S + HALF_T + 0.3f), vec3(0.02f, 0.03f, 0.18f)), metal(CHROME));

	// ---- lockers along the east wall ----------------------------------------------------------
	const float lx = X_MID - HALF_T;
	setAnchor("lockers", mat4(1.0f));
	addCollider(AABB(vec3(lx - 0.5f, 0.0f, 3.4f), vec3(lx, 1.9f, 5.4f)), "lockers");
	for (int i = 0; i < 4; i++) {
		float z0 = 3.4f + i * 0.5f;
		addProp("lockers", Shape::Cube, Xform::span(vec3(lx - 0.5f, 0.0f, z0 + 0.01f), vec3(lx, 1.9f, z0 + 0.49f)), metal(vec3(0.22f, 0.30f, 0.36f), 0.45f));
		addProp("lockers", Shape::Cube, Xform::box(vec3(lx - 0.505f, 1.0f, z0 + 0.4f), vec3(0.02f, 0.12f, 0.03f)), metal(CHROME));
		for (int v = 0; v < 3; v++)
			addProp("lockers", Shape::Cube, Xform::box(vec3(lx - 0.505f, 1.55f + v * 0.06f, z0 + 0.25f), vec3(0.01f, 0.02f, 0.25f)), metal(DARK_STEEL, 0.2f), false);
	}

	// ---- cot where the player wakes up -----------------------------------------------------------
	setAnchor("cot", glm::translate(mat4(1.0f), vec3(0.8f, 0.0f, 7.85f)));
	Surface cotFrame = metal(vec3(0.25f, 0.28f, 0.24f), 0.4f);
	addProp("cot", Shape::Cube, Xform::span(vec3(-0.2f, 0.30f, 7.4f), vec3(1.8f, 0.38f, 8.3f)), cotFrame);
	addProp("cot", Shape::Cube, Xform::span(vec3(-0.15f, 0.38f, 7.45f), vec3(1.75f, 0.50f, 8.25f)), Surface::colour(FABRIC, 0.05f, 4.0f));
	addProp("cot", Shape::Cube, Xform::span(vec3(1.3f, 0.50f, 7.55f), vec3(1.7f, 0.58f, 8.15f)), Surface::colour(vec3(0.75f, 0.74f, 0.70f), 0.05f, 4.0f));
	addProp("cot", Shape::Cube, Xform::boxRotY(vec3(0.5f, 0.52f, 7.85f), vec3(0.9f, 0.03f, 0.75f), 6.0f), Surface::colour(vec3(0.30f, 0.22f, 0.15f), 0.05f, 4.0f));
	for (float x : { -0.15f, 1.75f })
		for (float z : { 7.45f, 8.25f })
			addProp("cot", Shape::Cube, Xform::box(vec3(x, 0.15f, z), vec3(0.05f, 0.30f, 0.05f)), cotFrame);
	addCollider(AABB(vec3(-0.2f, 0.0f, 7.4f), vec3(1.8f, 0.58f, 8.3f)), "cot");

	// ---- room sign over the hallway side of the door (blue = security) -----------------------
	addProp("room", Shape::Cube, Xform::box(vec3(SECURITY_DOOR_X + DOOR_WIDTH * 0.5f, 2.5f, Z_HALL_S - HALF_T - 0.02f), vec3(DOOR_WIDTH, 0.12f, 0.03f)),
		Surface::glow(SECURITY_BLUE, 0.6f), false);

	// ---- main light: battery backed, flickering ----------------------------------------------
	LevelLight ceiling;
	ceiling.ambient = vec3(0.06f, 0.06f, 0.07f);
	ceiling.diffuse = vec3(1.0f, 0.93f, 0.80f) * 0.9f;
	ceiling.specular = vec3(0.5f);
	ceiling.k1 = 0.07f;
	ceiling.k2 = 0.03f;
	ceiling.castsShadow = true;
	ceiling.flicker = Flicker::Fluorescent;
	ceiling.region = roomBox(X_WEST, Z_HALL_S, X_MID, Z_SOUTH);
	addCeilingLamp("ceiling_security", vec3(-2.0f, 0.0f, 5.5f), true, ceiling, 1.0f);
}

// --------------------------------------------------------------------------- hallway

void Level::buildHallway() {
	const float zN = Z_HALL_N + HALF_T, zS = Z_HALL_S - HALF_T;

	// pipes along the ceiling (above head height, no collision)
	setAnchor("pipes", mat4(1.0f));
	Surface pipe = metal(vec3(0.28f, 0.30f, 0.30f), 0.6f);
	addProp("pipes", Shape::Cylinder, Xform::cylinderAlong(vec3(2.0f, 2.78f, zS - 0.15f), X_EAST - X_WEST, 0.14f, 'x'), pipe);
	addProp("pipes", Shape::Cylinder, Xform::cylinderAlong(vec3(2.0f, 2.62f, zS - 0.12f), X_EAST - X_WEST, 0.08f, 'x'), metal(vec3(0.45f, 0.18f, 0.10f), 0.5f));
	addProp("pipes", Shape::Cylinder, Xform::cylinderAlong(vec3(2.0f, 2.80f, zN + 0.12f), X_EAST - X_WEST, 0.10f, 'x'), pipe);

	// hazard edge strip on the floor along both walls
	for (float z : { zN + 0.03f, zS - 0.03f })
		addProp("room", Shape::Cube, Xform::box(vec3(2.0f, 0.002f, z), vec3(X_EAST - X_WEST - 0.3f, 0.004f, 0.06f)),
			Surface::colour(HAZARD * 0.7f, 0.1f, 8.0f), false);

	// props: a broom against the wall and a fuel can left by the generator room
	placeBroom("broom_hall", vec3(0.9f, 0.0f, zN + 0.3f), 0.0f);
	placeJerrycan("jerrycan_hall", vec3(9.4f, 0.0f, zS - 0.25f), 75.0f);

	// lights: one red emergency light while the power is out, white strip lights after
	LevelLight west;
	west.ambient = vec3(0.04f, 0.045f, 0.05f);
	west.diffuse = vec3(0.75f, 0.85f, 1.0f) * 0.9f;
	west.specular = vec3(0.4f);
	west.k1 = 0.14f;
	west.k2 = 0.07f;
	west.powered = true;
	west.offAmbient = vec3(0.02f, 0.0f, 0.0f);
	west.offDiffuse = vec3(1.0f, 0.10f, 0.05f) * 0.9f;
	west.offFlicker = Flicker::Pulse;
	west.region = roomBox(X_WEST, Z_HALL_N, X_EAST, Z_HALL_S);
	addCeilingLamp("ceiling_hall_w", vec3(-2.0f, 0.0f, 1.25f), true, west, 0.0f);

	LevelLight east = west;
	east.offDiffuse = vec3(1.0f, 0.10f, 0.05f) * 0.45f;
	east.offAmbient = vec3(0.01f, 0.0f, 0.0f);
	addCeilingLamp("ceiling_hall_e", vec3(6.0f, 0.0f, 1.25f), true, east, 0.0f);

	// red emergency beacons on the hallway walls (pulse until power is restored)
	for (float x : { -4.0f, 2.0f, 8.0f }) {
		int b = addProp("room", Shape::Cube, Xform::box(vec3(x, 2.45f, zN + 0.04f), vec3(0.28f, 0.09f, 0.08f)),
			Surface::glow(vec3(1.0f, 0.08f, 0.04f), 1.0f), false);
		props[b].pulseOff = true;
		props[b].glowOn = 0.08f;
	}
}

// --------------------------------------------------------------------------- room 2: storage

void Level::buildStorageRoom(const PuzzleManager& puzzles) {
	const float wallN = Z_NORTH + HALF_T;		// inner face of the north wall
	const float wallE = X_MID - HALF_T;			// inner face of the east wall
	const float wallW = X_WEST + HALF_T;

	addRoomDoor("door_storage", vec3(STORAGE_DOOR_X, 0.0f, Z_HALL_N), false, 95.0f, "storage room door",
		{}, "", "");
	addProp("room", Shape::Cube, Xform::box(vec3(STORAGE_DOOR_X + DOOR_WIDTH * 0.5f, 2.5f, Z_HALL_N + HALF_T + 0.02f), vec3(DOOR_WIDTH, 0.12f, 0.03f)),
		Surface::glow(STORAGE_YELLOW, 0.6f), false);

	// ---- locked cabinet with a keypad on the north wall: holds the generator key ---------------
	const vec3 lo(0.5f, 0.0f, wallN), hi(1.5f, 1.9f, wallN + 0.6f);
	setAnchor("cabinet", glm::translate(mat4(1.0f), vec3((lo.x + hi.x) * 0.5f, 0.0f, (lo.z + hi.z) * 0.5f)));

	Surface body = metal(STEEL, 0.5f);
	Surface inside = Surface::colour(vec3(0.12f, 0.13f, 0.14f), 0.2f, 16.0f);
	addProp("cabinet", Shape::Cube, Xform::span(vec3(lo.x, 0.0f, lo.z), vec3(hi.x, hi.y, lo.z + 0.04f)), body);
	addProp("cabinet", Shape::Cube, Xform::span(vec3(lo.x, 0.0f, lo.z + 0.04f), vec3(lo.x + 0.04f, hi.y, hi.z - 0.02f)), body);
	addProp("cabinet", Shape::Cube, Xform::span(vec3(hi.x - 0.04f, 0.0f, lo.z + 0.04f), vec3(hi.x, hi.y, hi.z - 0.02f)), body);
	addProp("cabinet", Shape::Cube, Xform::span(vec3(lo.x, hi.y - 0.04f, lo.z + 0.04f), vec3(hi.x, hi.y, hi.z - 0.02f)), body);
	addProp("cabinet", Shape::Cube, Xform::span(vec3(lo.x, 0.0f, lo.z + 0.04f), vec3(hi.x, 0.08f, hi.z - 0.02f)), body);
	addProp("cabinet", Shape::Cube, Xform::span(vec3(lo.x + 0.04f, 0.04f, lo.z + 0.04f), vec3(hi.x - 0.04f, hi.y - 0.04f, lo.z + 0.05f)), inside);
	addProp("cabinet", Shape::Cube, Xform::span(vec3(lo.x + 0.04f, 0.90f, lo.z + 0.05f), vec3(hi.x - 0.04f, 0.93f, hi.z - 0.03f)), inside);
	addCollider(AABB(lo, hi), "cabinet");

	// door: hinge on the west edge, swings out towards the room (+Z)
	auto cabDoorPtr = std::unique_ptr<Door>(new Door("cabinet_door", vec3(lo.x, 0.0f, hi.z + 0.005f),
		vec3(0.0f, 1.0f, 0.0f), -105.0f, 120.0f));
	Door& cabDoor = addDoor(std::move(cabDoorPtr));
	cabDoor.setPanel(*this, Xform::span(vec3(0.0f, 0.01f, -0.015f), vec3(1.0f, 1.89f, 0.015f)), body, true, false);
	cabDoor.addPart(*this, Shape::Cube, Xform::span(vec3(0.90f, 0.80f, 0.015f), vec3(0.93f, 1.05f, 0.05f)), metal(CHROME, 0.9f));
	cabDoor.addPart(*this, Shape::Cube, Xform::span(vec3(0.68f, 1.15f, 0.015f), vec3(0.88f, 1.42f, 0.035f)), metal(DARK_STEEL, 0.3f));
	for (int r = 0; r < 3; r++)
		for (int c = 0; c < 3; c++)
			cabDoor.addPart(*this, Shape::Cube,
				Xform::box(vec3(0.72f + c * 0.06f, 1.20f + r * 0.055f, 0.038f), vec3(0.04f, 0.035f, 0.01f)),
				Surface::colour(vec3(0.6f), 0.4f, 32.0f), false);
	int led = cabDoor.addPart(*this, Shape::Sphere, Xform::box(vec3(0.78f, 1.38f, 0.04f), vec3(0.03f)),
		Surface::glow(vec3(1.0f, 0.1f, 0.05f)), false);
	// yellow storage stencil band across the door
	cabDoor.addPart(*this, Shape::Cube, Xform::span(vec3(0.05f, 1.6f, 0.015f), vec3(0.95f, 1.66f, 0.02f)), Surface::colour(STORAGE_YELLOW * 0.8f, 0.2f, 16.0f), false);

	addInteractable<Cabinet>(AABB(lo, vec3(hi.x, hi.y, hi.z + 0.03f)), cabDoor, led);

	// the generator key on the shelf (pieces in key space, rotated / bobbed by Key::update)
	const vec3 keyPos((lo.x + hi.x) * 0.5f, 1.02f, lo.z + 0.32f);
	Surface brass = metal(vec3(0.85f, 0.62f, 0.18f), 0.9f);
	brass.emissive = vec3(0.12f, 0.08f, 0.01f);	// a little glow so it reads in the dark cabinet
	Key& key = addInteractable<Key>(keyPos, cabDoor);

	const mat4 bowLocal = Xform::cylinderAlong(vec3(-0.09f, 0.0f, 0.0f), 0.02f, 0.10f, 'z');
	const mat4 shaftLocal = Xform::span(vec3(-0.045f, -0.01f, -0.008f), vec3(0.12f, 0.01f, 0.008f));
	const mat4 tooth1 = Xform::span(vec3(0.06f, -0.04f, -0.008f), vec3(0.08f, -0.01f, 0.008f));
	const mat4 tooth2 = Xform::span(vec3(0.095f, -0.032f, -0.008f), vec3(0.12f, -0.01f, 0.008f));
	const mat4 keyAt = glm::translate(mat4(1.0f), keyPos);
	key.addPiece(addProp("key", Shape::Cylinder, keyAt * bowLocal, brass), bowLocal);
	key.addPiece(addProp("key", Shape::Cube, keyAt * shaftLocal, brass), shaftLocal);
	key.addPiece(addProp("key", Shape::Cube, keyAt * tooth1, brass), tooth1);
	key.addPiece(addProp("key", Shape::Cube, keyAt * tooth2, brass), tooth2);
	setAnchor("key", keyAt);

	// ---- indicator board on the east wall: the cabinet code ------------------------------------
	// four rows of lights; lit count per row = one digit. Seen from the room (facing +X), the
	// viewer's left is -Z, so rows read from -Z to +Z.
	const vec3 bLo(wallE - 0.05f, 1.0f, -4.6f), bHi(wallE, 2.1f, -3.0f);
	setAnchor("clueboard", glm::translate(mat4(1.0f), vec3(wallE, 1.0f, -3.8f)));
	addProp("clueboard", Shape::Cube, Xform::span(vec3(wallE - 0.03f, 0.95f, -4.65f), vec3(wallE, 2.15f, -2.95f)), metal(DARK_STEEL, 0.4f));
	addProp("clueboard", Shape::Cube, Xform::span(bLo, bHi), Surface::colour(vec3(0.07f, 0.08f, 0.09f), 0.3f, 32.0f));

	const auto& rows = puzzles.clueRows();
	const float rowY[4] = { 1.90f, 1.66f, 1.42f, 1.18f };
	const float x = bLo.x - 0.02f;
	for (int r = 0; r < 4; r++) {
		addProp("clueboard", Shape::Cube, Xform::box(vec3(bLo.x - 0.005f, rowY[r], -4.4f), vec3(0.01f, 0.13f, 0.18f)),
			Surface::glow(rows[r].colour, 0.55f), false);
		for (int i = 0; i < 5; i++) {
			vec3 p(x, rowY[r], -4.06f + i * 0.22f);
			if (i < rows[r].count)
				addProp("clueboard", Shape::Sphere, Xform::box(p, vec3(0.11f)), Surface::glow(rows[r].colour, 1.5f), false);
			else
				addProp("clueboard", Shape::Sphere, Xform::box(p, vec3(0.09f)), Surface::colour(vec3(0.05f), 0.5f, 64.0f), false);
		}
	}
	addInteractable<ClueBoard>(AABB(vec3(bLo.x - 0.08f, bLo.y, bLo.z), bHi));

	// ---- workbench along the north wall, with oil tins (imported models) ------------------------
	const vec3 wbLo(-3.4f, 0.0f, wallN), wbHi(-0.6f, 0.9f, wallN + 0.75f);
	setAnchor("workbench", mat4(1.0f));
	addProp("workbench", Shape::Cube, Xform::span(vec3(wbLo.x, 0.84f, wbLo.z), wbHi), woodSurface(0.75f));
	addProp("workbench", Shape::Cube, Xform::span(vec3(wbLo.x + 0.05f, 0.18f, wbLo.z + 0.05f), vec3(wbHi.x - 0.05f, 0.22f, wbHi.z - 0.05f)), woodSurface(0.6f));
	for (float bx : { wbLo.x + 0.05f, wbHi.x - 0.05f })
		for (float bz : { wbLo.z + 0.05f, wbHi.z - 0.05f })
			addProp("workbench", Shape::Cube, Xform::box(vec3(bx, 0.42f, bz), vec3(0.07f, 0.84f, 0.07f)), metal(DARK_STEEL, 0.3f));
	// vice + pegboard with tool silhouettes
	addProp("workbench", Shape::Cube, Xform::span(vec3(-1.0f, 0.9f, wbHi.z - 0.25f), vec3(-0.75f, 1.02f, wbHi.z - 0.05f)), metal(vec3(0.15f, 0.25f, 0.45f), 0.5f));
	addProp("workbench", Shape::Cube, Xform::span(vec3(wbLo.x + 0.1f, 1.1f, wallN), vec3(wbHi.x - 0.1f, 2.0f, wallN + 0.02f)), Surface::colour(vec3(0.45f, 0.35f, 0.22f), 0.05f, 8.0f));
	for (int i = 0; i < 6; i++)
		addProp("workbench", Shape::Cube, Xform::box(vec3(wbLo.x + 0.45f + i * 0.35f, 1.55f + 0.08f * (i % 2), wallN + 0.03f), vec3(0.05f, 0.4f - 0.06f * (i % 3), 0.02f)),
			metal(vec3(0.5f, 0.5f, 0.52f), 0.7f), false);
	addCollider(AABB(wbLo, wbHi), "workbench");

	placeOilTin("oil_tin_1", vec3(-3.05f, 0.9f, wallN + 0.35f), 20.0f);
	placeOilTin("oil_tin_2", vec3(-2.7f, 0.9f, wallN + 0.45f), -35.0f);

	// ---- storage carts along the west wall (imported models) ------------------------------------
	placeCart("cart_1", vec3(wallW + 0.6f, 0.0f, -2.5f), 90.0f);
	placeCart("cart_2", vec3(wallW + 0.6f, 0.0f, -4.6f), 90.0f);

	// ---- fuel cans, crates, broom --------------------------------------------------------------
	placeJerrycan("jerrycan_1", vec3(-4.0f, 0.0f, wallN + 0.2f), 8.0f);
	placeJerrycan("jerrycan_2", vec3(-4.45f, 0.0f, wallN + 0.3f), -25.0f);
	placeCrates("crates_storage", vec3(wallW, 0.0f, Z_HALL_N - HALF_T), 1.0f, -1.0f);
	placeBroom("broom_storage", vec3(wallE - 0.3f, 0.0f, -1.3f), -90.0f);

	// ---- main light: failing tube until the generator runs -------------------------------------
	LevelLight light;
	light.ambient = vec3(0.07f, 0.07f, 0.075f);
	light.diffuse = vec3(1.0f, 0.95f, 0.85f) * 0.95f;
	light.specular = vec3(0.5f);
	light.k1 = 0.07f;
	light.k2 = 0.03f;
	light.castsShadow = true;
	light.powered = true;
	light.offAmbient = vec3(0.025f);
	light.offDiffuse = vec3(1.0f, 0.93f, 0.80f) * 0.35f;
	light.offFlicker = Flicker::Failing;
	light.region = roomBox(X_WEST, Z_NORTH, X_MID, Z_HALL_N);
	addCeilingLamp("ceiling_storage", vec3(-2.0f, 0.0f, -3.5f), true, light, 0.4f);
}

// --------------------------------------------------------------------------- room 3: generator

void Level::buildGeneratorRoom(const PuzzleManager& puzzles) {
	const float wallN = Z_NORTH + HALF_T;
	const float wallE = X_EAST - HALF_T;

	addRoomDoor("door_generator", vec3(GENERATOR_DOOR_X, 0.0f, Z_HALL_N), false, 95.0f, "generator room door",
		{}, "", "");
	addProp("room", Shape::Cube, Xform::box(vec3(GENERATOR_DOOR_X + DOOR_WIDTH * 0.5f, 2.5f, Z_HALL_N + HALF_T + 0.02f), vec3(DOOR_WIDTH, 0.12f, 0.03f)),
		Surface::glow(GENERATOR_RED, 0.6f), false);

	// ---- the generator ---------------------------------------------------------------------------
	const vec3 gLo(3.0f, 0.0f, -5.6f), gHi(6.4f, 1.4f, -3.4f);
	setAnchor("generator", glm::translate(mat4(1.0f), vec3((gLo.x + gHi.x) * 0.5f, 0.0f, (gLo.z + gHi.z) * 0.5f)));
	Surface paint = metal(vec3(0.20f, 0.30f, 0.22f), 0.45f);
	addProp("generator", Shape::Cube, Xform::span(gLo, vec3(gHi.x, 0.15f, gHi.z)), metal(DARK_STEEL, 0.3f));					// skid
	addProp("generator", Shape::Cube, Xform::span(vec3(3.2f, 0.15f, -5.4f), vec3(5.4f, 1.3f, -3.6f)), paint);				// engine block
	addProp("generator", Shape::Cylinder, Xform::cylinderAlong(vec3(5.8f, 0.75f, -4.5f), 0.8f, 0.95f, 'x'), metal(vec3(0.55f, 0.15f, 0.10f), 0.5f));	// alternator
	addProp("generator", Shape::Cube, Xform::span(vec3(6.2f, 0.15f, -5.3f), vec3(6.4f, 1.4f, -3.7f)), metal(DARK_STEEL, 0.5f));	// radiator
	for (int i = 0; i < 8; i++)
		addProp("generator", Shape::Cube, Xform::box(vec3(6.41f, 0.35f + i * 0.13f, -4.5f), vec3(0.02f, 0.03f, 1.4f)), metal(CHROME, 0.6f), false);
	addProp("generator", Shape::Cylinder, Xform::cylinderAlong(vec3(4.3f, 1.45f, -4.5f), 1.8f, 0.55f, 'x'), metal(vec3(0.25f, 0.25f, 0.22f), 0.5f));	// fuel tank
	addProp("generator", Shape::Cylinder, Xform::box(vec3(3.6f, 2.15f, -5.0f), vec3(0.18f, 1.7f, 0.18f)), metal(vec3(0.3f, 0.28f, 0.25f), 0.4f));	// exhaust
	addProp("generator", Shape::Cube, Xform::span(vec3(3.2f, 0.4f, -3.61f), vec3(5.4f, 0.5f, -3.59f)), Surface::colour(HAZARD, 0.2f, 16.0f), false);
	// amber beacon on top: dark until the generator runs
	int beacon = addProp("generator", Shape::Cylinder, Xform::box(vec3(5.0f, 1.42f, -5.1f), vec3(0.16f, 0.16f, 0.16f)),
		Surface::glow(vec3(1.0f, 0.6f, 0.1f), 1.6f), false);
	props[beacon].glowOff = 0.05f;
	props[beacon].glowOn = 1.0f;
	addCollider(AABB(gLo, vec3(gHi.x + 0.05f, 1.6f, gHi.z)), "generator");

	// ---- generator display: second half of the exit override once powered ----------------------
	const vec3 disp(4.3f, 1.0f, gHi.z - 0.19f);
	addProp("gen_display", Shape::Cube, Xform::box(disp, vec3(0.6f, 0.4f, 0.04f)), metal(DARK_STEEL, 0.3f));
	int dispScreen = addProp("gen_display", Shape::Cube, Xform::box(disp + vec3(0.0f, 0.0f, 0.025f), vec3(0.5f, 0.3f, 0.01f)),
		Surface::glow(vec3(0.2f, 1.0f, 0.45f), 0.9f), false);
	props[dispScreen].glowOff = 0.0f;
	props[dispScreen].glowOn = 1.0f;
	setAnchor("gen_display", glm::translate(mat4(1.0f), disp));

	addInteractable<Terminal>("gen_display", AABB::fromCenterSize(disp + vec3(0.0f, 0.0f, 0.05f), vec3(0.65f, 0.45f, 0.15f)),
		[](const GameContext& ctx) {
			return std::string(ctx.state.generatorActivated ? "Press E to read the generator display" : "Press E to check the generator display");
		},
		[](GameContext& ctx) {
			if (!ctx.state.generatorActivated) {
				ctx.ui.message("The display is dark. The generator isn't running.");
				return;
			}
			ctx.state.knowsCodePart2 = true;
			const std::string p2 = ctx.puzzles.exitCodePart2();
			std::string body =
				"GENERATOR G-3 ............ ONLINE\n"
				"OUTPUT ................... 100%\n"
				"LEVEL B3 MAIN POWER ...... RESTORED\n"
				"EXIT KEYPAD .............. ONLINE\n\n"
				"> EXIT OVERRIDE, PART 2 OF 2:   _  _  " + std::string(1, p2[0]) + "  " + p2[1] + "\n"
				"> PART 1 OF 2 ............ SECURITY TERMINAL";
			ctx.ui.read("Generator control display", body);
		});

	// ---- control panel on the north wall: locked cover, three switches behind it -----------------
	const vec3 pLo(7.0f, 0.9f, wallN), pHi(8.6f, 2.0f, wallN + 0.3f);
	setAnchor("gen_controls", mat4(1.0f));
	Surface box = metal(vec3(0.24f, 0.26f, 0.28f), 0.45f);
	addProp("gen_controls", Shape::Cube, Xform::span(pLo, vec3(pHi.x, pHi.y, pLo.z + 0.04f)), Surface::colour(vec3(0.10f, 0.11f, 0.12f), 0.2f, 16.0f));
	addProp("gen_controls", Shape::Cube, Xform::span(pLo, vec3(pLo.x + 0.04f, pHi.y, pHi.z)), box);
	addProp("gen_controls", Shape::Cube, Xform::span(vec3(pHi.x - 0.04f, pLo.y, pLo.z), pHi), box);
	addProp("gen_controls", Shape::Cube, Xform::span(vec3(pLo.x, pHi.y - 0.04f, pLo.z), pHi), box);
	addProp("gen_controls", Shape::Cube, Xform::span(pLo, vec3(pHi.x, pLo.y + 0.04f, pHi.z)), box);
	addCollider(AABB(pLo, pHi), "gen_controls");
	// conduit from the panel down to the generator
	addProp("gen_controls", Shape::Cube, Xform::span(vec3(7.75f, 0.0f, wallN), vec3(7.85f, pLo.y, wallN + 0.08f)), metal(DARK_STEEL, 0.4f));
	addProp("gen_controls", Shape::Cube, Xform::span(vec3(6.4f, 0.0f, wallN + 0.02f), vec3(7.85f, 0.06f, wallN + 0.1f)), metal(DARK_STEEL, 0.4f));

	// cover: hinge on the west edge, swings out towards the room
	auto coverPtr = std::unique_ptr<Door>(new Door("gen_panel", vec3(pLo.x, pLo.y, pHi.z + 0.016f),
		vec3(0.0f, 1.0f, 0.0f), -100.0f, 120.0f));
	Door& cover = addDoor(std::move(coverPtr));
	cover.setPanel(*this, Xform::span(vec3(0.0f, 0.0f, -0.015f), vec3(1.6f, 1.1f, 0.015f)), box, false, false);
	cover.addPart(*this, Shape::Cube, Xform::span(vec3(0.05f, 0.85f, 0.015f), vec3(1.55f, 0.95f, 0.02f)), Surface::colour(GENERATOR_RED * 0.8f, 0.2f, 16.0f), false);
	cover.addPart(*this, Shape::Cylinder, Xform::cylinderAlong(vec3(1.45f, 0.55f, 0.025f), 0.02f, 0.07f, 'z'), metal(vec3(0.75f, 0.6f, 0.2f), 0.9f));
	cover.addPart(*this, Shape::Cube, Xform::box(vec3(1.45f, 0.55f, 0.037f), vec3(0.008f, 0.03f, 0.004f)), Surface::colour(vec3(0.02f)), false);
	for (int i = 0; i < 8; i++)
		cover.addPart(*this, Shape::Cube, Xform::span(vec3(0.05f + i * 0.19f, 0.05f, 0.015f), vec3(0.14f + i * 0.19f, 0.15f, 0.02f)),
			Surface::colour(HAZARD, 0.2f, 16.0f), false);
	addInteractable<GeneratorPanel>(AABB(pLo, vec3(pHi.x, pHi.y, pHi.z + 0.06f)), cover);

	// three lever switches; colour lamps above, painted colour plates below
	const auto& sw = puzzles.switches();
	for (int i = 0; i < PuzzleManager::SWITCH_COUNT; i++) {
		const std::string group = "gen_switch_" + std::to_string(i);
		const vec3 pivot(7.4f + i * 0.4f, 1.35f, wallN + 0.1f);
		GeneratorSwitch& s = addInteractable<GeneratorSwitch>(group, i, pivot, cover);

		addProp("gen_controls", Shape::Cube, Xform::span(pivot + vec3(-0.06f, -0.08f, -0.06f), pivot + vec3(0.06f, 0.08f, 0.0f)), metal(DARK_STEEL, 0.4f));
		const mat4 arm = Xform::box(vec3(0.0f, 0.13f, 0.0f), vec3(0.03f, 0.26f, 0.03f));
		const mat4 knob = Xform::box(vec3(0.0f, 0.28f, 0.0f), vec3(0.07f));
		s.addPart(addProp(group, Shape::Cylinder, glm::translate(mat4(1.0f), pivot) * arm, metal(CHROME, 0.8f)), arm);
		s.addPart(addProp(group, Shape::Sphere, glm::translate(mat4(1.0f), pivot) * knob, Surface::colour(sw[i].colour * 0.8f, 0.5f, 32.0f)), knob);
		s.setIndicator(addProp("gen_controls", Shape::Sphere, Xform::box(vec3(pivot.x, 1.78f, wallN + 0.06f), vec3(0.08f)),
			Surface::glow(sw[i].colour, 0.25f), false));
		addProp("gen_controls", Shape::Cube, Xform::box(vec3(pivot.x, 1.08f, wallN + 0.05f), vec3(0.18f, 0.08f, 0.01f)),
			Surface::colour(sw[i].colour * 0.7f, 0.2f, 16.0f), false);
		setAnchor(group, glm::translate(mat4(1.0f), pivot));
	}

	// ---- start-up procedure: the switch order (colour bars, 1-2-3 dots, readable text) ----------
	const vec3 sLo(8.85f, 1.0f, wallN), sHi(9.75f, 2.0f, wallN + 0.02f);
	setAnchor("procedure", glm::translate(mat4(1.0f), (sLo + sHi) * 0.5f));
	addProp("procedure", Shape::Cube, Xform::span(sLo, sHi), Surface::colour(PAPER * 0.85f, 0.05f, 4.0f));
	const auto& order = puzzles.switchOrder();
	for (int step = 0; step < PuzzleManager::SWITCH_COUNT; step++) {
		const float bx = sLo.x + 0.18f + step * 0.27f;
		addProp("procedure", Shape::Cube, Xform::box(vec3(bx, 1.6f, sHi.z + 0.003f), vec3(0.16f, 0.5f, 0.006f)),
			Surface::colour(sw[order[step]].colour * 0.85f, 0.1f, 8.0f), false);
		for (int d = 0; d <= step; d++)
			addProp("procedure", Shape::Sphere, Xform::box(vec3(bx - 0.05f * step + 0.1f * d, 1.2f, sHi.z + 0.004f), vec3(0.05f, 0.05f, 0.01f)),
				Surface::colour(vec3(0.08f), 0.1f, 8.0f), false);
	}

	std::string procedure =
		"GENERATOR G-3  -  COLD START PROCEDURE\n\n"
		"Throw the three switches in this order. Out of order, the breaker trips and the\n"
		"switches spring back.\n\n";
	const char* why[3] = {
		"   (prime it first - nothing may run dry)",
		"   (never start a hot engine without it)",
		"   (last, once everything else is running)" };
	for (int step = 0; step < PuzzleManager::SWITCH_COUNT; step++) {
		const SwitchInfo& info = sw[order[step]];
		char line[160];
		std::snprintf(line, sizeof(line), "  %d.  %s  (%s)\n%s\n\n", step + 1, info.name, info.colourName, why[step]);
		procedure += line;
	}
	procedure += "The control panel cover is locked. Key G-3 is kept in the storage cabinet.";

	addInteractable<Readable>("procedure", AABB(sLo, vec3(sHi.x, sHi.y, sHi.z + 0.08f)),
		"read the start-up procedure", "Generator start-up procedure", procedure,
		[](GameContext& ctx) { ctx.state.hasReadStartupProcedure = true; });

	// ---- props: fuel cans + oil by the generator, pipes up the east wall -------------------------
	placeJerrycan("jerrycan_3", vec3(7.0f, 0.0f, -3.0f), 15.0f);
	placeJerrycan("jerrycan_4", vec3(7.45f, 0.0f, -2.9f), -30.0f);
	placeJerrycan("jerrycan_5", vec3(wallE - 0.25f, 0.0f, -3.0f), 90.0f);
	placeOilTin("oil_tin_3", vec3(3.25f, 0.15f, -3.5f), 40.0f);
	placeCrates("crates_generator", vec3(wallE, 0.0f, Z_HALL_N - HALF_T), -1.0f, -1.0f);

	Surface pipe = metal(vec3(0.28f, 0.30f, 0.30f), 0.6f);
	addProp("pipes", Shape::Cylinder, Xform::box(vec3(wallE - 0.12f, 1.5f, -2.0f), vec3(0.14f, 3.0f, 0.14f)), pipe);
	addProp("pipes", Shape::Cylinder, Xform::cylinderAlong(vec3(wallE - 0.12f, 2.8f, -3.5f), 7.0f, 0.14f, 'z'), pipe);

	// ---- main light: red emergency light, white once the generator runs --------------------------
	LevelLight light;
	light.ambient = vec3(0.07f, 0.07f, 0.075f);
	light.diffuse = vec3(1.0f, 0.95f, 0.85f) * 1.05f;
	light.specular = vec3(0.5f);
	light.k1 = 0.07f;
	light.k2 = 0.03f;
	light.castsShadow = true;
	light.powered = true;
	light.offAmbient = vec3(0.025f, 0.0f, 0.0f);
	light.offDiffuse = vec3(1.0f, 0.12f, 0.05f) * 1.0f;
	light.offFlicker = Flicker::Pulse;
	light.region = roomBox(X_MID, Z_NORTH, X_EAST, Z_HALL_N);
	addCeilingLamp("ceiling_generator", vec3(6.5f, 0.0f, -2.6f), true, light, 0.0f);

	int redBeacon = addProp("room", Shape::Cube, Xform::box(vec3(6.5f, 2.85f, -2.25f), vec3(0.3f, 0.1f, 0.1f)),
		Surface::glow(vec3(1.0f, 0.08f, 0.04f), 1.0f), false);
	props[redBeacon].pulseOff = true;
	props[redBeacon].glowOn = 0.0f;
}

// --------------------------------------------------------------------------- room 4: exit

void Level::buildExitRoom(const PuzzleManager& puzzles) {
	(void)puzzles;
	const float wallE = X_EAST - HALF_T;
	const float wallS = Z_SOUTH - HALF_T;

	addRoomDoor("door_exitroom", vec3(EXITROOM_DOOR_X, 0.0f, Z_HALL_S), false, -95.0f, "exit room door",
		{}, "", "");
	addProp("room", Shape::Cube, Xform::box(vec3(EXITROOM_DOOR_X + DOOR_WIDTH * 0.5f, 2.5f, Z_HALL_S - HALF_T - 0.02f), vec3(DOOR_WIDTH, 0.12f, 0.03f)),
		Surface::glow(EXIT_GREEN, 0.6f), false);

	// ---- the facility exit: hinge on the north edge, swings out into the corridor --------------
	FacilityDoor& exit = addRoomDoor("exit_door", vec3(X_EAST, 0.0f, EXIT_DOOR_Z), true, 95.0f, "exit door",
		[](const GameContext& ctx) { return ctx.puzzles.canOpenExitDoor(ctx.state); },
		"Locked tight. The keypad beside it controls the lock.",
		"The heavy door grinds open. Fresh air...", true);
	exitDoor = &exit.door();

	// EXIT sign + red beacon above the door (room side)
	addProp("room", Shape::Cube, Xform::box(vec3(wallE - 0.03f, 2.55f, EXIT_DOOR_Z + DOOR_WIDTH * 0.5f), vec3(0.05f, 0.15f, 0.45f)),
		Surface::glow(EXIT_GREEN, 1.1f), false);
	int beacon = addProp("room", Shape::Cube, Xform::box(vec3(wallE - 0.05f, 2.38f, EXIT_DOOR_Z + DOOR_WIDTH * 0.5f), vec3(0.10f, 0.10f, 0.32f)),
		Surface::glow(vec3(1.0f, 0.08f, 0.04f), 1.0f), false);
	props[beacon].pulseOff = true;
	props[beacon].glowOn = 0.0f;

	// ---- exit keypad on the east wall, south of the door (dead until power) --------------------
	const vec3 kp(wallE, 1.35f, EXIT_DOOR_Z + DOOR_WIDTH + 0.55f);
	setAnchor("exit_keypad", glm::translate(mat4(1.0f), kp));
	addProp("exit_keypad", Shape::Cube, Xform::box(kp - vec3(0.03f, 0.0f, 0.0f), vec3(0.06f, 0.36f, 0.24f)), metal(DARK_STEEL, 0.4f));
	int screen = addProp("exit_keypad", Shape::Cube, Xform::box(kp + vec3(-0.065f, 0.11f, 0.0f), vec3(0.01f, 0.07f, 0.17f)),
		Surface::glow(vec3(1.0f, 0.1f, 0.05f)), false);
	for (int r = 0; r < 4; r++)
		for (int c = 0; c < 3; c++)
			addProp("exit_keypad", Shape::Cube,
				Xform::box(kp + vec3(-0.065f, 0.03f - r * 0.05f, 0.06f - c * 0.06f), vec3(0.01f, 0.035f, 0.045f)),
				Surface::colour(vec3(0.55f), 0.5f, 32.0f), false);
	addInteractable<ExitKeypadPanel>(AABB::fromCenterSize(kp - vec3(0.05f, 0.0f, 0.0f), vec3(0.12f, 0.42f, 0.30f)), screen);

	// ---- final clue: how the override code is put together -----------------------------------
	const vec3 notice(wallE - 0.01f, 1.5f, 3.9f);
	addProp("exit_notice", Shape::Cube, Xform::box(notice, vec3(0.02f, 0.55f, 0.75f)), Surface::colour(PAPER, 0.05f, 4.0f));
	addProp("exit_notice", Shape::Cube, Xform::box(notice + vec3(-0.012f, 0.2f, 0.0f), vec3(0.004f, 0.06f, 0.6f)), Surface::colour(vec3(0.7f, 0.05f, 0.05f)), false);
	for (int i = 0; i < 4; i++)
		addProp("exit_notice", Shape::Cube, Xform::box(notice + vec3(-0.012f, 0.05f - i * 0.08f, -0.05f * (i % 2)), vec3(0.003f, 0.015f, 0.5f)),
			Surface::colour(vec3(0.15f)), false);
	setAnchor("exit_notice", glm::translate(mat4(1.0f), notice));

	addInteractable<Readable>("exit_notice", AABB::fromCenterSize(notice - vec3(0.04f, 0.0f, 0.0f), vec3(0.1f, 0.6f, 0.8f)),
		"read the notice", "Notice: Exit B3",
		"EXIT B3  -  EMERGENCY OVERRIDE\n\n"
		"During a power failure this exit stays sealed. The keypad only works on main power:\n"
		"restore the generator first.\n\n"
		"For security the 4-digit override code is never kept in one place:\n\n"
		"    digits 1-2 ..... SECURITY terminal\n"
		"    digits 3-4 ..... GENERATOR control display\n\n"
		"Enter them in that order.",
		Readable::Callback());

	// ---- furniture -------------------------------------------------------------------------------
	// bench along the south wall
	setAnchor("bench", mat4(1.0f));
	addProp("bench", Shape::Cube, Xform::span(vec3(4.2f, 0.42f, wallS - 0.45f), vec3(6.8f, 0.48f, wallS)), metal(vec3(0.3f, 0.32f, 0.34f), 0.4f));
	for (float bx : { 4.3f, 6.7f })
		addProp("bench", Shape::Cube, Xform::span(vec3(bx - 0.04f, 0.0f, wallS - 0.42f), vec3(bx + 0.04f, 0.42f, wallS - 0.04f)), metal(DARK_STEEL, 0.3f));
	addCollider(AABB(vec3(4.2f, 0.0f, wallS - 0.45f), vec3(6.8f, 0.48f, wallS)), "bench");

	placeChair("chair_exit", vec3(7.2f, 0.0f, 7.4f), 160.0f);
	placeCart("cart_exit", vec3(3.0f, 0.0f, 4.0f), 0.0f);
	placeBroom("broom_exit", vec3(wallE - 0.3f, 0.0f, 7.8f), -90.0f);
	placeCrates("crates_exit", vec3(X_MID + HALF_T, 0.0f, wallS), 1.0f, -1.0f);

	// ---- main light: dark (just the beacon) until the generator runs ----------------------------
	LevelLight light;
	light.ambient = vec3(0.07f, 0.07f, 0.075f);
	light.diffuse = vec3(0.95f, 0.95f, 1.0f) * 1.0f;
	light.specular = vec3(0.5f);
	light.k1 = 0.07f;
	light.k2 = 0.03f;
	light.castsShadow = true;
	light.powered = true;
	light.offAmbient = vec3(0.02f, 0.0f, 0.0f);
	light.offDiffuse = vec3(1.0f, 0.10f, 0.05f) * 0.75f;
	light.offFlicker = Flicker::Pulse;
	light.region = roomBox(X_MID, Z_HALL_S, X_EAST, Z_SOUTH);
	addCeilingLamp("ceiling_exit", vec3(7.0f, 0.0f, 5.6f), true, light, 0.0f);
}

// --------------------------------------------------------------------------- furniture + models

void Level::placeChair(const std::string& group, const glm::vec3& pos, float yawDegrees) {
	// model faces +Z, backrest at -Z, ~0.43 x 0.98 x 0.58 m
	setAnchor(group, placement(pos, yawDegrees));
	Surface seat = Surface::colour(vec3(0.35f, 0.22f, 0.12f), 0.15f, 16.0f);
	addLocalProp(group, Shape::Cube, Xform::span(vec3(-0.21f, 0.44f, -0.25f), vec3(0.21f, 0.49f, 0.22f)), seat);
	addLocalProp(group, Shape::Cube, Xform::span(vec3(-0.21f, 0.49f, -0.32f), vec3(0.21f, 0.97f, -0.27f)), seat);
	for (float x : { -0.18f, 0.18f })
		for (float z : { -0.27f, 0.19f })
			addLocalProp(group, Shape::Cube, Xform::box(vec3(x, 0.22f, z), vec3(0.04f, 0.44f, 0.04f)), seat);
	addLocalCollider(group, vec3(-0.22f, 0.0f, -0.33f), vec3(0.22f, 0.97f, 0.25f));
	if (USE_IMPORTED_MODELS)
		replaceWithModel(group, CHAIR_MODEL);
}

void Level::placeCart(const std::string& group, const glm::vec3& pos, float yawDegrees) {
	// industrial storage cart, ~1.6 x 1.38 x 1.1 m
	setAnchor(group, placement(pos, yawDegrees));
	Surface frame = metal(vec3(0.25f, 0.27f, 0.30f), 0.5f);
	for (float y : { 0.15f, 0.72f, 1.32f })
		addLocalProp(group, Shape::Cube, Xform::span(vec3(-0.8f, y, -0.55f), vec3(0.8f, y + 0.04f, 0.55f)), frame);
	for (float x : { -0.78f, 0.78f })
		for (float z : { -0.53f, 0.53f })
			addLocalProp(group, Shape::Cube, Xform::box(vec3(x, 0.69f, z), vec3(0.04f, 1.38f, 0.04f)), frame);
	addLocalProp(group, Shape::Cube, Xform::span(vec3(-0.6f, 0.76f, -0.4f), vec3(-0.1f, 1.06f, 0.1f)), Surface::colour(vec3(0.45f, 0.36f, 0.22f), 0.05f, 8.0f));
	addLocalCollider(group, vec3(-0.8f, 0.0f, -0.55f), vec3(0.8f, 1.38f, 0.55f));
	if (USE_IMPORTED_MODELS)
		replaceWithModel(group, CART_MODEL);
}

void Level::placeJerrycan(const std::string& group, const glm::vec3& pos, float yawDegrees) {
	// metal fuel can, ~0.36 x 0.5 x 0.17 m
	setAnchor(group, placement(pos, yawDegrees));
	Surface green = metal(vec3(0.15f, 0.28f, 0.12f), 0.45f);
	addLocalProp(group, Shape::Cube, Xform::span(vec3(-0.17f, 0.0f, -0.085f), vec3(0.17f, 0.44f, 0.085f)), green);
	addLocalProp(group, Shape::Cube, Xform::span(vec3(-0.08f, 0.44f, -0.03f), vec3(0.12f, 0.49f, 0.03f)), green);
	addLocalProp(group, Shape::Cylinder, Xform::box(vec3(-0.15f, 0.47f, 0.0f), vec3(0.05f, 0.06f, 0.05f)), green);
	addLocalCollider(group, vec3(-0.19f, 0.0f, -0.09f), vec3(0.18f, 0.5f, 0.09f));
	if (USE_IMPORTED_MODELS)
		replaceWithModel(group, JERRYCAN_MODEL);
}

void Level::placeOilTin(const std::string& group, const glm::vec3& pos, float yawDegrees) {
	// small oil can, ~0.12 x 0.2 x 0.15 m (no collider: too small to block the player)
	setAnchor(group, placement(pos, yawDegrees));
	addLocalProp(group, Shape::Cube, Xform::span(vec3(-0.065f, 0.0f, -0.075f), vec3(0.045f, 0.2f, 0.075f)),
		metal(vec3(0.55f, 0.12f, 0.08f), 0.5f));
	if (USE_IMPORTED_MODELS)
		replaceWithModel(group, OIL_TIN_MODEL);
}

void Level::placeBroom(const std::string& group, const glm::vec3& pos, float yawDegrees) {
	// broom leaning against a wall: model space has the handle along +Y and the bristle head
	// across X; lean the top towards -Z, then yaw so -Z points at the wall
	// (yaw 0 = north wall, 90 = west wall, -90 = east wall, 180 = south wall).
	mat4 a = placement(pos, yawDegrees);
	a = glm::rotate(a, glm::radians(-12.0f), vec3(1.0f, 0.0f, 0.0f));
	a = glm::translate(a, vec3(0.0f, 0.12f, 0.0f));		// bristles touch the floor
	setAnchor(group, a);
	addLocalProp(group, Shape::Cylinder, Xform::box(vec3(0.0f, 0.65f, 0.0f), vec3(0.028f, 1.37f, 0.028f)), woodSurface(0.9f));
	addLocalProp(group, Shape::Cube, Xform::span(vec3(-0.21f, -0.05f, -0.025f), vec3(0.21f, 0.04f, 0.025f)), woodSurface(0.7f));
	addLocalProp(group, Shape::Cube, Xform::span(vec3(-0.24f, -0.12f, -0.05f), vec3(0.24f, -0.05f, 0.05f)), Surface::colour(vec3(0.55f, 0.42f, 0.2f), 0.05f, 4.0f));
	if (USE_IMPORTED_MODELS)
		replaceWithModel(group, BROOM_MODEL);
}

void Level::placeCrates(const std::string& group, const glm::vec3& corner, float xDir, float zDir) {
	// a small stack of metal crates in a room corner; xDir / zDir (+1 / -1) point into the room
	setAnchor(group, mat4(1.0f));
	Surface crate = Surface::textured(TextureId::Metal, glm::vec2(1.0f));
	crate.worldUV = false;		// one texture per face
	const mat4 c1 = Xform::box(corner + vec3(xDir * 0.45f, 0.4f, zDir * 0.45f), vec3(0.8f));
	const mat4 c2 = Xform::boxRotY(corner + vec3(xDir * 1.35f, 0.3f, zDir * 0.4f), vec3(0.6f), 18.0f);
	const mat4 c3 = Xform::boxRotY(corner + vec3(xDir * 0.45f, 1.05f, zDir * 0.45f), vec3(0.5f), -10.0f);
	addProp(group, Shape::Cube, c1, crate);
	addProp(group, Shape::Cube, c2, crate);
	addProp(group, Shape::Cube, c3, crate);
	addCollider(Collision::transformUnitCube(c1), group);
	addCollider(Collision::transformUnitCube(c2), group);
}
