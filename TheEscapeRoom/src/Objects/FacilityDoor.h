#ifndef ESCAPE_FACILITYDOOR_H
#define ESCAPE_FACILITYDOOR_H

#include <functional>
#include <string>

#include "../Interaction/Interactable.h"
#include "Door.h"

/*
	A hinged room door the player opens with E: the security door, the storage / generator /
	exit-room doors and the final exit.

	The door does not decide whether it is locked: `isUnlocked` asks the game state (through the
	PuzzleManager rules). Unlocking only allows the door to be opened; E then swings it open,
	and the Door keeps the collider in step with the visual.
*/
class FacilityDoor : public Interactable {
public:
	using Condition = std::function<bool(const GameContext&)>;

	FacilityDoor(Door& door, std::string name, Condition isUnlocked,
		std::string lockedMessage, std::string openMessage = std::string());

	bool canTarget(const GameContext& ctx) const override;
	std::string prompt(const GameContext& ctx) const override;
	void interact(GameContext& ctx) override;
	Collision::AABB bounds(const GameContext& ctx) const override;
	void update(float dt, GameContext& ctx) override;

	Door& door() { return panel; }
	const Door& door() const { return panel; }

	// optional lamp beside the door: red while locked, green once unlocked
	void setStatusLamp(int propIndex) { statusLamp = propIndex; }

private:
	Door& panel;
	int statusLamp = -1;
	std::string name;
	Condition isUnlocked;
	std::string lockedMessage;
	std::string openMessage;
};

#endif // !ESCAPE_FACILITYDOOR_H
