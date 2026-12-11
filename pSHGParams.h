#pragma once
#include <string>
// data for mapping system
struct PSHGParams
{
	int pol_ana_index[2] = { 1, 0 }; // index of polarizer and analyzer: 0->DC, 1->ST
	int absPositions[2];			 // Reference Zero ,  {DC, STP}
	int currPositions[2];			 // Relative Position {DC, STP}
	int tempPositions[2];            // Temperary Position {DC, STP}
	double realToStep[2] = { 1000000 / (360 + 160.9305) ,  1000000 / (360 + 160.9305) }; // 1000000 / (360 + 160.9305) 
	int rotation_dir[2];			 // {DC, STP}, +1, -1
	bool enable_calibrate;
	bool enable_background_calibrate;
	int enable_full_round;
	int SHG_angleBinning;
	int average_iteration;
	int measurement_mode;
	int SHG_ROI[4]; // x1, x2, y1, y2
	int background_ROI[4];
	
	double wavelength;

	int hotspotSize;
};