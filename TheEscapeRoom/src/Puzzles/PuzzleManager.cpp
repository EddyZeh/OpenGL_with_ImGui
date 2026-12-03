#include "PuzzleManager.h"

PuzzleManager::PuzzleManager() {
	// Storage room indicator board, top to bottom. Lit lights per row = cabinet code 3-1-4-2.
	rows[0] = { "RED",    glm::vec3(1.00f, 0.15f, 0.10f), 3 };
	rows[1] = { "GREEN",  glm::vec3(0.15f, 1.00f, 0.25f), 1 };
	rows[2] = { "BLUE",   glm::vec3(0.20f, 0.45f, 1.00f), 4 };
	rows[3] = { "YELLOW", glm::vec3(1.00f, 0.85f, 0.10f), 2 };

	cabinetDigits.clear();
	for (const auto& row : rows)
		cabinetDigits += static_cast<char>('0' + row.count);

	// Generator switches, left to right on the control panel
	switchInfo[0] = { "IGNITION", "red", glm::vec3(1.00f, 0.15f, 0.10f) };
	switchInfo[1] = { "FUEL PUMP", "green", glm::vec3(0.15f, 1.00f, 0.25f) };
	switchInfo[2] = { "COOLANT", "blue", glm::vec3(0.20f, 0.45f, 1.00f) };

	// start-up procedure: fuel pump, coolant, ignition (green, blue, red)
	order = { 1, 2, 0 };

	// exit override: first half on the security terminal, second half on the generator display
	exitDigits = "4729";
}

CodeResult PuzzleManager::submitCode(KeypadTarget target, const std::string& code, GameState& state) const {
	if (target == KeypadTarget::Exit && !isExitKeypadPowered(state))
		return CodeResult::NoPower;

	bool& unlocked = (target == KeypadTarget::Cabinet) ? state.storageCabinetUnlocked : state.exitDoorUnlocked;
	const std::string& expected = (target == KeypadTarget::Cabinet) ? cabinetDigits : exitDigits;

	if (unlocked)
		return CodeResult::AlreadyUnlocked;

	if ((int)code.size() < CODE_LENGTH)
		return CodeResult::Incomplete;

	if (code == expected) {
		unlocked = true;
		return CodeResult::Accepted;
	}

	state.wrongCodes++;
	return CodeResult::Rejected;
}

SwitchResult PuzzleManager::pressSwitch(int index, GameState& state) const {
	if (index < 0 || index >= SWITCH_COUNT || !canUseSwitches(state))
		return SwitchResult::Ignored;
	if (state.switchOn[index])
		return SwitchResult::Ignored;		// already thrown in this attempt

	state.switchOn[index] = true;

	if (order[state.switchesInSequence] != index) {
		// wrong: the breaker trips and every switch springs back (see update())
		state.switchesInSequence = 0;
		state.switchResetTimer = SWITCH_RESET_TIME;
		state.wrongSequences++;
		return SwitchResult::Wrong;
	}

	state.switchesInSequence++;
	if (state.switchesInSequence == SWITCH_COUNT) {
		state.generatorActivated = true;
		state.exitPowerEnabled = true;
		return SwitchResult::Completed;
	}
	return SwitchResult::Progress;
}

void PuzzleManager::update(float dt, GameState& state) const {
	if (state.switchResetTimer <= 0.0f)
		return;

	state.switchResetTimer -= dt;
	if (state.switchResetTimer <= 0.0f) {
		state.switchResetTimer = 0.0f;
		state.switchOn = { false, false, false };
		state.switchesInSequence = 0;
	}
}
