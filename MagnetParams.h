#pragma once
struct MagnetParams {
	bool direction; // true: up; false: down;
	int restartDir; // restart direction;
	int bounds[2] = { 1670, 2130 };
	double simuparams[10] = { 276.91, 193.35, 13.833, 92.071, 1728.6, 104.06, 55.404, 3.5706, 97.74, 1803.6 }; // front 5: Down; latter 5: up
	double currentField;
	double targetField;
	double fields[2]; // start fields, end fields
	int fieldBinning;
	int fieldStatus; // 0: UnInitialized; 1: Initialized (down); 2: Initialized (up)
};