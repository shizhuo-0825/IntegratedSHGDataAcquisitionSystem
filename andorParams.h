#pragma once
#include <string>
// data for mapping system
struct AndorParams
{
	double exposure_time;
	int EMGain;
	int binning;
	int pre_amplifier_gain;
	int shift_speed;
	int read_out_rate;
	bool enable_preview;
	bool enable_roi;
	int roi[4];
	int roi_mode;
	int enable_change; // 0: Idle, 1: change, 2: noticed
};