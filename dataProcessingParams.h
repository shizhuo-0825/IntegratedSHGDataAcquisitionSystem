#pragma once

// data for mapping system
struct DataParams
{
	bool enable_calibration;
	float weak_peak_ratio;
	float noise_remove_threshold;
	float bandwidth;
	float angle_interval;
	int hot_spot_size;
	bool horizontal_flip;
	bool vertical_flip; // Now we cannot vertically flip the image. This function now allows us to save multiple data at same place.
	bool enable_subpixel;
	float noise_level;
	double hotspot_threshold;
};

