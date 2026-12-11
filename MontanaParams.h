#pragma once
#include <string>
// data for mapping system
struct MontanaParams
{
	// ATSM Temperature
	float target_temperature; //
	float by_temp_interval;
	float by_time_interval;
	int temp_type;
	float current_temperature;
	float temp_speed;
	float temperature_dep[2]; // end temperature, temperature interval
	int progress;
};