#pragma once
#include <string>
// data for mapping system
struct MappingParams
{
	int xlength;
	int xstep;
	int xbackward_length;
	int ylength;
	int ystep;
	int ybackward_length;
	std::wstring mapping_index;
	bool enable_acq;
	bool enable_mov;
};