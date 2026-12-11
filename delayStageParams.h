#pragma once
struct delayStageParams {
	int comport;
	//bool enable_mm_unit;
	float positions[7]; // mm, 0: abs, 1: relative, 2: home_position, 3:target,  4: start, 5: end, 6: interval

};