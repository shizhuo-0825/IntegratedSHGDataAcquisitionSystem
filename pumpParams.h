#pragma once
struct pumpParams {
	float meas_powers[2]; // max power, min power, mW
	float meas_angles[2]; // max power angle, min power angle, degree
	float real_to_step = 1000000 / (360 + 160.9305);
	int currPosition;   // Relative Position
	int absPosition[2];    // Reference Zero
	int targetPosition[2]; // Target Position, Target Power Position
	int binning[2]; // Power Binning, Angle Binning
	float starts[2];
	float ends[2];
	bool enable_full_round;
};