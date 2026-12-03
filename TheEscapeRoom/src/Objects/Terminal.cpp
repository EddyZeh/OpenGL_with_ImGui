#include "Terminal.h"

#include "../Game/GameContext.h"

Terminal::Terminal(const std::string& group, const Collision::AABB& box, PromptFn prompt, ActionFn action,
	Condition available)
	: Interactable(group), box(box.withMinThickness(0.12f)), promptFn(std::move(prompt)),
	action(std::move(action)), available(std::move(available)) {}

bool Terminal::canTarget(const GameContext& ctx) const {
	return available ? available(ctx) : true;
}

std::string Terminal::prompt(const GameContext& ctx) const {
	return promptFn ? promptFn(ctx) : std::string("Press E to interact");
}

void Terminal::interact(GameContext& ctx) {
	if (action)
		action(ctx);
}

Collision::AABB Terminal::bounds(const GameContext& ctx) const {
	(void)ctx;
	return box;
}
