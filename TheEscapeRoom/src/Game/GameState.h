#ifndef ESCAPE_GAMESTATE_H
#define ESCAPE_GAMESTATE_H

#include <array>
#include <string>

/*
	Everything the game needs to remember about the player's progress through the facility.
	The rules that change these flags live in PuzzleManager and the interactable objects;
	rendering only ever reads them. Solved puzzles stay solved (backtracking is allowed).
*/

// which UI screen currently owns the input
enum class GameScreen {
	MainMenu,
	Playing,
	Keypad,			// entering a code (cabinet or exit)
	Reading,		// a note / terminal is open
	Paused,
	Victory,
	GameOver
};

struct GameState {
	// ---- Room 1: Security -------------------------------------------------------------
	bool hasReadNote = false;				// read the security log on the desk
	bool securityDoorUnlocked = false;		// door release used on the security terminal
	bool knowsCodePart1 = false;			// saw the first half of the exit override

	// ---- Room 2: Storage --------------------------------------------------------------
	bool hasInspectedBoard = false;			// looked at the indicator board
	bool storageCabinetUnlocked = false;	// correct cabinet code entered
	bool hasStorageKey = false;				// key collected from the cabinet

	// ---- Room 3: Generator ------------------------------------------------------------
	bool hasReadStartupProcedure = false;	// read the switch-order clue
	bool generatorAccessUnlocked = false;	// key used on the control panel cover
	std::array<bool, 3> switchOn = { false, false, false };
	int switchesInSequence = 0;				// how many correct switches in a row
	float switchResetTimer = 0.0f;			// > 0 while a wrong sequence is being reset
	bool generatorActivated = false;		// correct order -> generator running
	bool knowsCodePart2 = false;			// read the second half on the generator display

	// ---- Room 4: Exit -----------------------------------------------------------------
	bool exitPowerEnabled = false;			// keypad by the exit has power
	bool exitDoorUnlocked = false;			// correct exit code entered

	// ---- outcome ----------------------------------------------------------------------
	bool gameCompleted = false;				// walked out through the exit
	bool gameOver = false;					// ran out of time (timed mode only)

	// ---- stats / timer ----------------------------------------------------------------
	float elapsed = 0.0f;					// seconds of play (paused time excluded)
	bool timed = false;
	float timeLimit = 12.0f * 60.0f;
	int wrongCodes = 0;
	int wrongSequences = 0;

	float timeRemaining() const {
		float t = timeLimit - elapsed;
		return t > 0.0f ? t : 0.0f;
	}
};

#endif // !ESCAPE_GAMESTATE_H
