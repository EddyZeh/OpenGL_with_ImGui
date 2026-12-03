#ifndef ESCAPE_PUZZLEMANAGER_H
#define ESCAPE_PUZZLEMANAGER_H

#include <glm/glm.hpp>

#include <array>
#include <string>

#include "../Game/GameState.h"

/*
	Central place for the puzzle rules of the facility. The dependency chain:

	  1 Security room   note + terminal  -> security door released, exit code part 1
	  2 Storage room    indicator board  -> cabinet code -> generator key
	  3 Generator room  key              -> control panel cover opens
	                    procedure sheet  -> switch order -> power restored, exit code part 2
	  4 Exit room       power + part 1 + part 2 -> exit keypad -> exit door

	Solutions are fixed (the design avoids randomised puzzles). Every unlock goes through this
	class so an object can never decide on its own that it should open.
*/

enum class KeypadTarget {
	Cabinet,
	Exit
};

enum class CodeResult {
	Accepted,
	Rejected,
	Incomplete,			// fewer digits than required
	AlreadyUnlocked,
	NoPower				// exit keypad before the generator runs
};

enum class SwitchResult {
	Progress,			// correct so far
	Wrong,				// wrong order: the sequence resets
	Completed,			// all three in the right order: power restored
	Ignored				// not allowed right now (no access, already running, resetting)
};

struct ClueRow {
	const char* colourName;
	glm::vec3 colour;
	int count;			// lit lights in this row = one digit of the cabinet code
};

struct SwitchInfo {
	const char* name;	// what the switch is labelled
	const char* colourName;
	glm::vec3 colour;
};

class PuzzleManager {
public:
	static constexpr int CODE_LENGTH = 4;
	static constexpr int SWITCH_COUNT = 3;
	static constexpr float SWITCH_RESET_TIME = 1.2f;

	PuzzleManager();

	// ---- data the level is built from --------------------------------------------------
	const std::array<ClueRow, CODE_LENGTH>& clueRows() const { return rows; }
	const std::array<SwitchInfo, SWITCH_COUNT>& switches() const { return switchInfo; }
	const std::array<int, SWITCH_COUNT>& switchOrder() const { return order; }

	const std::string& cabinetCode() const { return cabinetDigits; }
	const std::string& exitCode() const { return exitDigits; }
	std::string exitCodePart1() const { return exitDigits.substr(0, 2); }
	std::string exitCodePart2() const { return exitDigits.substr(2, 2); }

	// ---- rules ----------------------------------------------------------------------------
	// Validate a code typed on a keypad and update the game state when it is correct.
	CodeResult submitCode(KeypadTarget target, const std::string& code, GameState& state) const;

	// Flip generator switch `index` (0..2, left to right).
	SwitchResult pressSwitch(int index, GameState& state) const;

	// Timed rule effects (the tripped breaker springing the switches back).
	void update(float dt, GameState& state) const;

	bool canOpenSecurityDoor(const GameState& s) const { return s.securityDoorUnlocked; }
	bool isKeyAvailable(const GameState& s) const { return s.storageCabinetUnlocked && !s.hasStorageKey; }
	bool canUnlockGeneratorPanel(const GameState& s) const { return s.hasStorageKey && !s.generatorAccessUnlocked; }
	bool canUseSwitches(const GameState& s) const {
		return s.generatorAccessUnlocked && !s.generatorActivated && s.switchResetTimer <= 0.0f;
	}
	bool isExitKeypadPowered(const GameState& s) const { return s.exitPowerEnabled; }
	bool canOpenExitDoor(const GameState& s) const { return s.exitDoorUnlocked; }

private:
	std::array<ClueRow, CODE_LENGTH> rows{};
	std::array<SwitchInfo, SWITCH_COUNT> switchInfo{};
	std::array<int, SWITCH_COUNT> order{};		// order[i] = switch index to press i-th
	std::string cabinetDigits;
	std::string exitDigits;
};

#endif // !ESCAPE_PUZZLEMANAGER_H
