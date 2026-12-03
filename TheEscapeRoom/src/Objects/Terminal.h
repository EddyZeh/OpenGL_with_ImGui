#ifndef ESCAPE_TERMINAL_H
#define ESCAPE_TERMINAL_H

#include <functional>
#include <string>

#include "../Interaction/Interactable.h"

/*
	A one-off interactable whose behaviour is given by small functions: the security terminal,
	the generator display, the exit-room notice. Used where a whole class would only hold
	a prompt and a few lines of puzzle logic.
*/
class Terminal : public Interactable {
public:
	using PromptFn = std::function<std::string(const GameContext&)>;
	using ActionFn = std::function<void(GameContext&)>;
	using Condition = std::function<bool(const GameContext&)>;

	Terminal(const std::string& group, const Collision::AABB& box, PromptFn prompt, ActionFn action,
		Condition available = {});

	bool canTarget(const GameContext& ctx) const override;
	std::string prompt(const GameContext& ctx) const override;
	void interact(GameContext& ctx) override;
	Collision::AABB bounds(const GameContext& ctx) const override;

private:
	Collision::AABB box;
	PromptFn promptFn;
	ActionFn action;
	Condition available;
};

#endif // !ESCAPE_TERMINAL_H
