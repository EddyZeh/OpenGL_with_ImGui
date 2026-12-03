#ifndef ESCAPE_LEVEL_H
#define ESCAPE_LEVEL_H

#include <glm/glm.hpp>

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "physics/collision.hpp"	// engine

#include "../Rendering/Prop.h"
#include "../Interaction/Interactable.h"
#include "../Objects/Door.h"

class PuzzleManager;
class FacilityDoor;

/*
	The level: the four connected rooms of the facility and everything in them.

	It is pure data + game objects (no OpenGL calls), built in C++ from primitives.
	The renderer reads `props`, `lights` and `modelSlots`; the player collides against
	`colliders`; the interaction system ray casts against `interactables`.
*/

struct Collider {
	Collision::AABB box;
	std::string tag;
	bool enabled = true;
	bool blocksView = false;	// walls / doors also stop the interaction ray
};

enum class Flicker {
	None,
	Fluorescent,	// occasional dropouts
	Failing,		// a tube on its last legs: frequent dropouts
	Pulse			// slow emergency-light pulse
};

struct LevelLight {
	glm::vec3 position = glm::vec3(0.0f);
	glm::vec3 ambient = glm::vec3(0.0f);
	glm::vec3 diffuse = glm::vec3(1.0f);
	glm::vec3 specular = glm::vec3(1.0f);
	float k0 = 1.0f, k1 = 0.09f, k2 = 0.032f;
	bool castsShadow = false;
	Flicker flicker = Flicker::None;
	int fixtureProp = -1;		// emissive prop dimmed together with the light

	// Lights wired to the generator use the "off" values until power is restored.
	bool powered = false;
	glm::vec3 offAmbient = glm::vec3(0.0f);
	glm::vec3 offDiffuse = glm::vec3(0.0f);
	Flicker offFlicker = Flicker::None;

	// The light only reaches fragments inside this box (its room), so lights without a
	// shadow map do not bleed through walls into the neighbouring rooms.
	Collision::AABB region = Collision::AABB(glm::vec3(-1000.0f), glm::vec3(1000.0f));
};

// A placeholder group that has been swapped for an imported model.
struct ModelSlot {
	std::string group;
	std::string path;			// relative to assets/models
	glm::mat4 local = glm::mat4(1.0f);	// relative to the group's anchor
	bool noTex = false;			// true: use the model's material colours instead of textures
};

// A named area, used for the HUD location label
struct RoomInfo {
	std::string name;
	Collision::AABB area;
};

class Level {
public:
	Level() = default;
	Level(const Level&) = delete;
	Level& operator=(const Level&) = delete;

	// Clears everything and builds the facility for the given puzzle data.
	void build(const PuzzleManager& puzzles);
	void clear();

	// Advance doors / animations
	void update(float dt);

	// Name of the room containing a point ("" in a doorway / outside)
	std::string roomAt(const glm::vec3& p) const;

	// ---- construction helpers -------------------------------------------------------
	int addProp(const std::string& group, Shape shape, const glm::mat4& transform,
		const Surface& surface, bool castsShadow = true);
	int addCollider(const Collision::AABB& box, const std::string& tag, bool blocksView = false);

	// a visible box that is also solid
	int addSolidBox(const std::string& group, const glm::vec3& lo, const glm::vec3& hi,
		const Surface& surface, bool blocksView = false);

	// a prop placed relative to its group's anchor (so a model can replace the group 1:1)
	int addLocalProp(const std::string& group, Shape shape, const glm::mat4& local,
		const Surface& surface, bool castsShadow = true);
	// a solid box given in the group's anchor space; the collider is its world AABB
	void addLocalCollider(const std::string& group, const glm::vec3& lo, const glm::vec3& hi);

	Door& addDoor(std::unique_ptr<Door> door);

	template <class T, class... Args>
	T& addInteractable(Args&&... args) {
		interactables.push_back(std::unique_ptr<Interactable>(new T(std::forward<Args>(args)...)));
		return static_cast<T&>(*interactables.back());
	}

	// ---- placeholder -> model replacement --------------------------------------------
	// Every placeholder group has an anchor (its placement in the level). An imported model is
	// drawn at anchor * local, and the group's primitives are hidden (only if the model loads).
	void setAnchor(const std::string& group, const glm::mat4& anchor);
	glm::mat4 anchor(const std::string& group) const;
	void replaceWithModel(const std::string& group, const std::string& modelPath,
		const glm::mat4& local = glm::mat4(1.0f), bool noTex = false);
	bool isReplaced(const std::string& group) const;

	// ---- data ----------------------------------------------------------------------
	std::vector<Prop> props;
	std::vector<Collider> colliders;
	std::vector<LevelLight> lights;
	std::vector<ModelSlot> modelSlots;
	std::vector<std::unique_ptr<Interactable>> interactables;
	std::vector<std::unique_ptr<Door>> doors;
	std::vector<RoomInfo> rooms;

	glm::vec3 playerSpawn = glm::vec3(0.0f);
	float spawnYaw = -90.0f;		// degrees, -90 looks down -Z (north)

	Collision::AABB exitZone;		// walking in here after the door opens wins the game
	Door* exitDoor = nullptr;

	// main menu camera
	glm::vec3 menuEye = glm::vec3(0.0f, 1.7f, 0.0f);
	float menuYaw = -90.0f;

	static constexpr float WALL_HEIGHT = 3.0f;
	static constexpr float WALL_THICKNESS = 0.3f;
	static constexpr float DOOR_WIDTH = 1.2f;
	static constexpr float DOOR_HEIGHT = 2.2f;

private:
	using Gaps = std::vector<std::pair<float, float>>;

	std::map<std::string, glm::mat4> anchors;

	// walls on a centre line, with doorway gaps (a lintel is added above each gap)
	void wallAlongX(float z, float x0, float x1, const Gaps& gaps);
	void wallAlongZ(float x, float z0, float z1, const Gaps& gaps);
	void doorFrame(const glm::vec3& a, bool alongZ);

	// a hinged room door + its interactable; `a` is the doorway start on the wall centre line
	FacilityDoor& addRoomDoor(const std::string& group, const glm::vec3& a, bool alongZ, float openAngle,
		const std::string& name, std::function<bool(const GameContext&)> unlocked,
		const std::string& lockedMessage, const std::string& openMessage, bool exitStyle = false);

	void addCeilingLamp(const std::string& group, const glm::vec3& centre, bool alongX, LevelLight light,
		float offFixtureGlow);

	// reusable furniture with an imported-model replacement
	void placeChair(const std::string& group, const glm::vec3& pos, float yawDegrees);
	void placeCart(const std::string& group, const glm::vec3& pos, float yawDegrees);
	void placeJerrycan(const std::string& group, const glm::vec3& pos, float yawDegrees);
	void placeOilTin(const std::string& group, const glm::vec3& pos, float yawDegrees);
	void placeBroom(const std::string& group, const glm::vec3& pos, float yawDegrees);
	void placeCrates(const std::string& group, const glm::vec3& corner, float xDir, float zDir);

	void buildShell();
	void buildSecurityRoom();
	void buildHallway();
	void buildStorageRoom(const PuzzleManager& puzzles);
	void buildGeneratorRoom(const PuzzleManager& puzzles);
	void buildExitRoom(const PuzzleManager& puzzles);
};

#endif // !ESCAPE_LEVEL_H
