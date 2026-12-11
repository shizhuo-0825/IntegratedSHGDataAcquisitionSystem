// CDataProcessingParams.cpp : implementation file
//

#include "pch.h"
#include "beamStabilizer.h"
#include "afxdialogex.h"
#include "CDataProcessingParams.h"
#include "dataProcessingParams.h"
#include <Shlwapi.h>
#pragma comment(lib, "Shlwapi.lib")
#include <fstream>

#include <string>
#include <atlconv.h> // CW2A/CW2T
// CDataProcessingParams dialog

IMPLEMENT_DYNAMIC(CDataProcessingParams, CDialogEx)

CDataProcessingParams::CDataProcessingParams(CWnd* pParent /*=nullptr*/)
	: CDialogEx(IDD_CDATAPROCESSING, pParent)
	, m_enable_calibration(FALSE)
	, m_enable_horizontal_flip(FALSE)
	, m_enable_vertical_flip(FALSE)
	, m_enable_subpixel(FALSE)
	, m_weak_peak_ratio(0)
	, bandwidth(0)
	, m_noise_remove_threshold(0)
	, noise_level(0)
	, m_angle_interval(0)
	, m_hot_spot_size(0)
	, m_hotspot_threshold(0)
{

}

CDataProcessingParams::~CDataProcessingParams()
{
}

void CDataProcessingParams::DoDataExchange(CDataExchange* pDX)
{
	CDialogEx::DoDataExchange(pDX);
	DDX_Check(pDX, IDC_CHECK16, m_enable_calibration);
	DDX_Check(pDX, IDC_CHECK17, m_enable_horizontal_flip);
	DDX_Check(pDX, IDC_CHECK18, m_enable_vertical_flip);
	DDX_Check(pDX, IDC_CHECK23, m_enable_subpixel);
	DDX_Text(pDX, IDC_EDIT40, m_weak_peak_ratio);
	DDX_Text(pDX, IDC_EDIT42, bandwidth);
	DDX_Text(pDX, IDC_EDIT41, m_noise_remove_threshold);
	DDX_Text(pDX, IDC_EDIT49, noise_level);
	DDX_Text(pDX, IDC_EDIT43, m_angle_interval);
	DDX_Text(pDX, IDC_EDIT39, m_hot_spot_size);
	DDX_Text(pDX, IDC_EDIT60, m_hotspot_threshold);
}


BEGIN_MESSAGE_MAP(CDataProcessingParams, CDialogEx)
	ON_BN_CLICKED(IDC_BUTTON78, &CDataProcessingParams::OnBnClickedButton78)
END_MESSAGE_MAP()


// CDataProcessingParams message handlers
static CString GetExeDir()
{
	TCHAR path[MAX_PATH] = { 0 };
	GetModuleFileName(nullptr, path, MAX_PATH);

	PathRemoveFileSpec(path);
	return CString(path);
}
BOOL CDataProcessingParams::savePlotConfigs()
{
	CString exeDir = GetExeDir();
	CString plotfilePath = exeDir + _T("\\config\\plot_config.txt");
	UpdateData(true);
	CW2A pathA(plotfilePath);
	std::ofstream file(pathA);  // CString -> const char*
	if (!file.is_open())
		return false;

	file << "m_enable_processing_calibration," << m_pDataParams->enable_calibration << "\n";
	file << "m_weak_peak_ratio," << m_pDataParams->weak_peak_ratio << "\n";
	file << "m_noise_remove_threshold_edit," << m_pDataParams->noise_remove_threshold << "\n";
	file << "m_bandwidth_edit," << m_pDataParams->bandwidth << "\n";
	file << "m_angle_interval_edit," << m_pDataParams->angle_interval << "\n";
	file << "m_hot_spot_size," << m_pDataParams->hot_spot_size << "\n";
	file << "m_horizontal_flip," << m_pDataParams->horizontal_flip << "\n";
	file << "m_vertical_flip," << m_pDataParams->vertical_flip << "\n";
	file << "m_measurement_noise_level," << m_pDataParams->noise_level << "\n";
	file << "m_hotspot_threshold," << m_pDataParams->hotspot_threshold << "\n";
	file.close();
	return true;
}

void CDataProcessingParams::loadPlotConfigs() {
	CString exeDir = GetExeDir();
	CString plotfilePath = exeDir + _T("\\config\\plot_config.txt");
	CW2A pathA(plotfilePath);
	std::ifstream file(pathA);  // CString -> const char*
	if (!file.is_open())
		return;

	std::string line;
	while (std::getline(file, line))
	{
		size_t commaPos = line.find(',');
		if (commaPos == std::string::npos) continue;

		std::string key = line.substr(0, commaPos);
		std::string value = line.substr(commaPos + 1);

		if (key == "m_enable_processing_calibration") m_pDataParams->enable_calibration = std::stoi(value);
		else if (key == "m_weak_peak_ratio") m_pDataParams->weak_peak_ratio = std::stof(value);
		else if (key == "m_noise_remove_threshold_edit") m_pDataParams->noise_remove_threshold = std::stof(value);
		else if (key == "m_bandwidth_edit") m_pDataParams->bandwidth = std::stof(value);
		else if (key == "m_angle_interval_edit") m_pDataParams->angle_interval = std::stof(value);
		else if (key == "m_hot_spot_size") m_pDataParams->hot_spot_size = std::stoi(value);
		else if (key == "m_horizontal_flip") m_pDataParams->horizontal_flip = std::stoi(value);
		else if (key == "m_vertical_flip") m_pDataParams->vertical_flip = std::stoi(value);
		else if (key == "m_measurement_noise_level") m_pDataParams->noise_level = std::stof(value);
		else if (key == "m_hotspot_threshold") m_pDataParams->hotspot_threshold = std::stof(value);
	}

	file.close();
	m_angle_interval = m_pDataParams->angle_interval;
	m_enable_calibration = m_pDataParams->enable_calibration;
	m_enable_horizontal_flip = m_pDataParams->horizontal_flip;
	m_enable_vertical_flip = m_pDataParams->vertical_flip;
	m_enable_subpixel = m_pDataParams->enable_subpixel;
	m_weak_peak_ratio = m_pDataParams->weak_peak_ratio;
	bandwidth = m_pDataParams->bandwidth;
	m_noise_remove_threshold = m_pDataParams->noise_remove_threshold;
	noise_level = m_pDataParams->noise_level;
	m_hot_spot_size = m_pDataParams->hot_spot_size;
	m_hotspot_threshold = m_pDataParams->hotspot_threshold;
	UpdateData(FALSE);
	return;
}

void CDataProcessingParams::OnBnClickedButton78()
{
	// TODO: Add your control notification handler code here
	UpdateData(true);
	m_pDataParams->angle_interval = m_angle_interval;
	m_pDataParams->enable_calibration = m_enable_calibration;
	m_pDataParams->horizontal_flip = m_enable_horizontal_flip;
	m_pDataParams->vertical_flip = m_enable_vertical_flip;
	m_pDataParams->enable_subpixel = m_enable_subpixel;
	m_pDataParams->weak_peak_ratio = m_weak_peak_ratio;
	m_pDataParams->bandwidth = bandwidth;
	m_pDataParams->noise_remove_threshold = m_noise_remove_threshold;
	m_pDataParams->noise_level = noise_level;
	m_pDataParams->hot_spot_size = m_hot_spot_size;
	m_pDataParams->hotspot_threshold = m_hotspot_threshold;
	savePlotConfigs();
}
void CDataProcessingParams::OnOK()
{
	return;
}

void CDataProcessingParams::OnCancel() {
	return;
}