#include "FacilityDoor.h"

#include "../Game/GameContext.h"
#include "../Game/Level.h"

FacilityDoor::FacilityDoor(Door& door, std::string name, Condition isUnlocked,
	std::string lockedMessage, std::string openMessage)
	: Interactable(door.group()), panel(door), name(std::move(name)), isUnlocked(std::move(isUnlocked)),
	lockedMessage(std::move(lockedMessage)), openMessage(std::move(openMessage)) {}

bool FacilityDoor::canTarget(const GameContext& ctx) const {
	(void)ctx;
	return !panel.isOpeningOrOpen();
}

std::string FacilityDoor::prompt(const GameContext& ctx) const {
	bool unlocked = !isUnlocked || isUnlocked(ctx);
	if (unlocked)
		return "Press E to open the " + name;
	return "Press E to try the " + name;
}

void FacilityDoor::interact(GameContext& ctx) {
	bool unlocked = !isUnlocked || isUnlocked(ctx);
	if (!unlocked) {
		ctx.ui.message(lockedMessage);
		return;
	}

	panel.unlock();
	if (panel.open() && !openMessage.empty())
		ctx.ui.message(openMessage);
}

Collision::AABB FacilityDoor::bounds(const GameContext& ctx) const {
	(void)ctx;
	return panel.panelBounds().expanded(0.02f);
}

void FacilityDoor::update(float dt, GameContext& ctx) {
	(void)dt;
	// the lock follows the game state; opening stays a separate step (E on the door)
	bool unlocked = !isUnlocked || isUnlocked(ctx);
	if (panel.isLocked() && unlocked)
		panel.unlock();

	if (statusLamp >= 0) {
		ctx.level.props[statusLamp].surface = unlocked ? Surface::glow(glm::vec3(0.1f, 1.0f, 0.3f), 1.3f)
			: Surface::glow(glm::vec3(1.0f, 0.1f, 0.05f), 1.1f);
	}
}
