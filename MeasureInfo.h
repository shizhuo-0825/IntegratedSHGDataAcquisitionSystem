#pragma once
#include <string>
// data for mapping system
struct MeasureInfo
{
	std::wstring material_name;
	float power;              // mW; probe power
	float temperature;		  // K
	float wavelength;         // nm
	float pump_wavelength;    // nm
	float magnetic_field = 0; // mT
	float time_delay = 0;     // ps
	float pump_pol = 0;       // deg
	float pump_pow = 0;       // mW
	std::wstring input_polarization;
	std::wstring output_polarization;
	std::wstring spot_index;
	std::wstring user_name;
	std::wstring manual_folder_path;
	bool manually_select_save_path;
	int meas_type;
	int pump_type;
	bool time_resolve;
	bool temp_dep;
	bool magnetic_dep;
	bool loop;
	bool enable_wait;
	double wait_seconds;
	bool hardwareConnection[13];// 0: Andor, 1: Probe Shutter, 2: RA Motor; 3: P Polarizers;
							    // 4: Stabilizer Motors, 5: Attocube, 6: Pump shutter, 7: Pump motor,
								// 8: Delay Stage, 9: Montana, 10: Lock in, 11: Keitheley, 12: Magnet
	bool softwareConnection[6];// 0: Andor Saved Config; 1: Stabilizer Started; 2: Shutter Enabled; 3: RA Motor enabled;
							   // 4: P Polarizers Set Home; 5. P Polarizers Homed
};