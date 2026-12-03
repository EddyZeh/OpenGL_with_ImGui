#ifndef ESCAPE_GENERATOR_H
#define ESCAPE_GENERATOR_H

#include <glm/glm.hpp>

#include <vector>

#include "../Interaction/Interactable.h"
#include "Door.h"

/*
	Generator room (room 3) puzzle objects.

	GeneratorPanel - the locked cover over the generator controls. The storage key opens it
	                 (item puzzle), after which the three switches behind it can be reached.
	GeneratorSwitch - one of three lever switches. PuzzleManager checks the order; a wrong
	                 order trips the breaker and all levers spring back (sequence puzzle).
	                 The levers animate from the game state, so they can never disagree with it.
*/
class GeneratorPanel : public Interactable {
public:
	GeneratorPanel(const Collision::AABB& box, Door& cover);

	bool canTarget(const GameContext& ctx) const override;
	std::string prompt(const GameContext& ctx) const override;
	void interact(GameContext& ctx) override;
	Collision::AABB bounds(const GameContext& ctx) const override;
	void update(float dt, GameContext& ctx) override;

	const Door& cover() const { return coverDoor; }

private:
	Collision::AABB box;
	Door& coverDoor;
};

class GeneratorSwitch : public Interactable {
public:
	// pivot: where the lever arm is hinged; parts are modelled in pivot space (arm pointing up)
	GeneratorSwitch(const std::string& group, int index, const glm::vec3& pivot, const Door& cover);

	void addPart(int propIndex, const glm::mat4& local);
	void setIndicator(int propIndex) { indicatorProp = propIndex; }

	bool canTarget(const GameContext& ctx) const override;
	std::string prompt(const GameContext& ctx) const override;
	void interact(GameContext& ctx) override;
	Collision::AABB bounds(const GameContext& ctx) const override;
	void update(float dt, GameContext& ctx) override;

private:
	struct Part {
		int prop;
		glm::mat4 local;
	};

	int index;
	glm::vec3 pivot;
	const Door& cover;
	std::vector<Part> parts;
	int indicatorProp = -1;
	float angle = 0.0f;		// current lever angle (degrees), animates towards the state
	float blink = 0.0f;
};

#endif // !ESCAPE_GENERATOR_H
