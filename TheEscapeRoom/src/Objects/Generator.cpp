#include "Generator.h"

#include <glm/gtc/matrix_transform.hpp>

#include <cmath>

#include "../Game/GameContext.h"
#include "../Game/Level.h"

// =========================================================================== GeneratorPanel

GeneratorPanel::GeneratorPanel(const Collision::AABB& box, Door& cover)
	: Interactable(cover.group()), box(box), coverDoor(cover) {}

bool GeneratorPanel::canTarget(const GameContext& ctx) const {
	// once the cover is open, the switches behind it are the things to aim at
	return !ctx.state.generatorAccessUnlocked;
}

std::string GeneratorPanel::prompt(const GameContext& ctx) const {
	if (ctx.puzzles.canUnlockGeneratorPanel(ctx.state))
		return "Press E to unlock the control panel with the key";
	return "Press E to inspect the control panel";
}

void GeneratorPanel::interact(GameContext& ctx) {
	if (ctx.puzzles.canUnlockGeneratorPanel(ctx.state)) {
		ctx.state.generatorAccessUnlocked = true;
		ctx.ui.message("The key turns. The control panel cover swings open.");
		return;
	}
	ctx.ui.message("The generator controls are behind a locked cover. It needs a key.");
}

Collision::AABB GeneratorPanel::bounds(const GameContext& ctx) const {
	(void)ctx;
	return box;
}

void GeneratorPanel::update(float dt, GameContext& ctx) {
	(void)dt;
	if (ctx.state.generatorAccessUnlocked && coverDoor.isLocked()) {
		coverDoor.unlock();
		coverDoor.open();
	}
}

// =========================================================================== GeneratorSwitch

namespace {
	const float OFF_ANGLE = 30.0f;		// lever tilted up, towards the room
	const float ON_ANGLE = 150.0f;		// lever thrown down
}

GeneratorSwitch::GeneratorSwitch(const std::string& group, int index, const glm::vec3& pivot, const Door& cover)
	: Interactable(group), index(index), pivot(pivot), cover(cover), angle(OFF_ANGLE) {}

void GeneratorSwitch::addPart(int propIndex, const glm::mat4& local) {
	parts.push_back({ propIndex, local });
}

bool GeneratorSwitch::canTarget(const GameContext& ctx) const {
	return ctx.state.generatorAccessUnlocked && cover.openFraction() > 0.6f;
}

std::string GeneratorSwitch::prompt(const GameContext& ctx) const {
	const SwitchInfo& info = ctx.puzzles.switches()[index];
	std::string name = info.name;
	if (ctx.state.generatorActivated)
		return name + ": ON";
	if (ctx.state.switchResetTimer > 0.0f)
		return "The breaker is resetting...";
	if (ctx.state.switchOn[index])
		return name + ": ON";
	return "Press E to throw the " + name + " switch";
}

void GeneratorSwitch::interact(GameContext& ctx) {
	SwitchResult r = ctx.puzzles.pressSwitch(index, ctx.state);
	const std::string name = ctx.puzzles.switches()[index].name;

	switch (r) {
	case SwitchResult::Progress:
		ctx.ui.message("*clunk* " + name + " engaged.");
		break;
	case SwitchResult::Wrong:
		ctx.ui.message("The generator coughs and dies. The breaker trips and every switch springs back.");
		ctx.ui.flash(glm::vec3(1.0f, 0.25f, 0.0f), 0.25f);
		break;
	case SwitchResult::Completed:
		ctx.ui.message("The generator roars to life. POWER RESTORED.");
		ctx.ui.message("Somewhere down the corridor, a keypad beeps.");
		ctx.ui.flash(glm::vec3(1.0f, 0.95f, 0.8f), 0.45f);
		break;
	case SwitchResult::Ignored:
		break;
	}
}

Collision::AABB GeneratorSwitch::bounds(const GameContext& ctx) const {
	(void)ctx;
	return Collision::AABB::fromCenterSize(pivot + glm::vec3(0.0f, 0.08f, 0.08f), glm::vec3(0.16f, 0.36f, 0.24f));
}

void GeneratorSwitch::update(float dt, GameContext& ctx) {
	const GameState& s = ctx.state;
	bool on = s.generatorActivated || s.switchOn[index];

	// animate towards the state; springing back after a wrong order is slower and visible
	float target = on ? ON_ANGLE : OFF_ANGLE;
	float speed = on ? 600.0f : 260.0f;
	float diff = target - angle;
	float step = speed * dt;
	angle = (std::abs(diff) <= step) ? target : angle + (diff > 0.0f ? step : -step);

	glm::mat4 base = glm::translate(glm::mat4(1.0f), pivot);
	base = glm::rotate(base, glm::radians(angle), glm::vec3(1.0f, 0.0f, 0.0f));
	for (const auto& p : parts)
		ctx.level.props[p.prop].transform = base * p.local;
	ctx.level.setAnchor(group(), base);

	// indicator lamp: dim = off, bright = on, red blink = breaker tripped
	if (indicatorProp >= 0) {
		const glm::vec3 colour = ctx.puzzles.switches()[index].colour;
		Surface& lamp = ctx.level.props[indicatorProp].surface;
		if (s.switchResetTimer > 0.0f) {
			blink += dt;
			lamp = Surface::glow(glm::vec3(1.0f, 0.1f, 0.05f), std::fmod(blink, 0.3f) < 0.15f ? 1.6f : 0.2f);
		}
		else {
			blink = 0.0f;
			lamp = Surface::glow(colour, on ? 1.8f : 0.25f);
		}
	}
}
