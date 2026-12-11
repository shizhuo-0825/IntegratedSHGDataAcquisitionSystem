#pragma once

// params for beam stabilizer
struct BeamStabilizerParams
{
	// camera params
	int camera_series[4];// ang1, pos1; ang2, pos2
	float camera_contrasts[4];
	int camera_exposures[4];
	float max_position_range[4];
	float min_stabilization_range[4];
	
	// data processing params
	int internal_iteration[2];
	float directive_time[4];
	float integration_time[2];
	bool enable_perf_mode[2];
	
	// controller params
	int axis_series[8];// ang1xy, pos1xy; ang2xy, pos2xy;
	int axis_frequencies[8];
	int axis_voltages[8];
	float centers[8];
	float stp_to_px[16];// ang1x(+-)y(+-), pos1x(+-)y(+-); ang2x(+-)y(+-), pos2x(+-)y(+-);
	float angle_by_def[8];// ang1x: (cam1, cam2); ang1y: (cam1, cam2); pos1x: (cam1, cam2); pos1y: (cam1, cam2);...

	//page params
	int page_selected;
};

