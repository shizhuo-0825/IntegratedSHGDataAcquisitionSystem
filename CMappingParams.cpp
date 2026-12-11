// CMappingParams.cpp : implementation file
//

#include "pch.h"
#include "beamStabilizer.h"
#include "afxdialogex.h"
#include "CMappingParams.h"
#include "MappingParams.h"
#include <string>
#include <Shlwapi.h>
#pragma comment(lib, "Shlwapi.lib")
// CMappingParams dialog

IMPLEMENT_DYNAMIC(CMappingParams, CDialogEx)

CMappingParams::CMappingParams(CWnd* pParent /*=nullptr*/)
	: CDialogEx(IDD_CMAPPINGPARAMS, pParent)
	, m_travel_range_x_radio(TRUE)
	, m_step_length_x_radio(TRUE)
	, m_step_number_x_radio(FALSE)
	, m_follow_y_axis_enable(FALSE)
	, m_travel_range_x_edit(0)
	, m_step_length_x_edit(0)
	, m_step_number_x_edit(0)
	, m_travel_range_y_radio(TRUE)
	, m_step_length_y_radio(TRUE)
	, m_step_number_y_radio(FALSE)
	, m_follow_x_axis_enable(FALSE)
	, m_travel_range_y_edit(0)
	, m_step_length_y_edit(0)
	, m_step_number_y_edit(0)
	, m_enable_acq(FALSE)
	, m_enable_mov(FALSE)
	, m_backward_length_x(0)
	, m_backward_length_y(0)
	, m_mapping_index(_T(""))
{

}

CMappingParams::~CMappingParams()
{
}

void CMappingParams::DoDataExchange(CDataExchange* pDX)
{
	CDialogEx::DoDataExchange(pDX);
	DDX_Radio(pDX, IDC_RADIO1, m_travel_range_x_radio);
	DDX_Radio(pDX, IDC_RADIO2, m_step_length_x_radio);
	DDX_Radio(pDX, IDC_RADIO3, m_step_number_x_radio);
	DDX_Check(pDX, IDC_CHECK1, m_follow_y_axis_enable);
	DDX_Text(pDX, IDC_EDIT1, m_travel_range_x_edit);
	DDX_Text(pDX, IDC_EDIT22, m_step_length_x_edit);
	DDX_Text(pDX, IDC_EDIT50, m_step_number_x_edit);
	DDX_Radio(pDX, IDC_RADIO4, m_travel_range_y_radio);
	DDX_Radio(pDX, IDC_RADIO5, m_step_length_y_radio);
	DDX_Radio(pDX, IDC_RADIO6, m_step_number_y_radio);
	DDX_Check(pDX, IDC_CHECK2, m_follow_x_axis_enable);
	DDX_Text(pDX, IDC_EDIT12, m_travel_range_y_edit);
	DDX_Text(pDX, IDC_EDIT51, m_step_length_y_edit);
	DDX_Text(pDX, IDC_EDIT52, m_step_number_y_edit);
	DDX_Check(pDX, IDC_CHECK3, m_enable_acq);
	DDX_Check(pDX, IDC_CHECK4, m_enable_mov);
	DDX_Text(pDX, IDC_EDIT53, m_backward_length_x);
	DDX_Text(pDX, IDC_EDIT54, m_backward_length_y);
	DDX_Text(pDX, IDC_EDIT55, m_mapping_index);
}


BEGIN_MESSAGE_MAP(CMappingParams, CDialogEx)
	ON_BN_CLICKED(IDC_BUTTON1, &CMappingParams::OnBnClickedButton1)
END_MESSAGE_MAP()


// CMappingParams message handlers
static CString GetExeDir()
{
	TCHAR path[MAX_PATH] = { 0 };
	GetModuleFileName(nullptr, path, MAX_PATH);

	PathRemoveFileSpec(path);
	return CString(path);
}

static CString GetConfigFilePath()
{
	CString exeDir = GetExeDir();

	CString configDir = exeDir + _T("\\config");

	// 如果目录不存在则创建
	if (!PathFileExists(configDir))
	{
		CreateDirectory(configDir, NULL);
	}

	return configDir + _T("\\mappingConfigs.txt");
}

static CString GetPageConfigFilePath()
{
	CString exeDir = GetExeDir();

	CString configDir = exeDir + _T("\\config");

	// 如果目录不存在则创建
	if (!PathFileExists(configDir))
	{
		CreateDirectory(configDir, NULL);
	}

	return configDir + _T("\\mappingPageConfigs.txt");
}

bool CMappingParams::SaveMappingParams(const MappingParams& params)
{


	CString filePath = GetConfigFilePath();

	CStdioFile file;
	if (!file.Open(filePath,
		CFile::modeCreate |
		CFile::modeWrite |
		CFile::typeText))
	{
		return false;
	}

	CString line;

	line.Format(_T("%d\n"), params.xlength);
	file.WriteString(line);

	line.Format(_T("%d\n"), params.xstep);
	file.WriteString(line);

	line.Format(_T("%d\n"), params.xbackward_length);
	file.WriteString(line);

	line.Format(_T("%d\n"), params.ylength);
	file.WriteString(line);

	line.Format(_T("%d\n"), params.ystep);
	file.WriteString(line);

	line.Format(_T("%d\n"), params.ybackward_length);
	file.WriteString(line);

	line.Format(_T("%d\n"), params.enable_acq);
	file.WriteString(line);

	line.Format(_T("%d\n"), params.enable_mov);
	file.WriteString(line);

	file.Close();

	filePath = GetPageConfigFilePath();

	if (!file.Open(filePath,
		CFile::modeCreate |
		CFile::modeWrite |
		CFile::typeText))
	{
		return false;
	}
	UpdateData(TRUE);
	line.Format(_T("%d\n"), m_travel_range_x_edit);
	file.WriteString(line);
	line.Format(_T("%d\n"), m_step_length_x_edit);
	file.WriteString(line);
	line.Format(_T("%d\n"), m_step_number_x_edit);
	file.WriteString(line);
	line.Format(_T("%d\n"), m_backward_length_x);
	file.WriteString(line);
	line.Format(_T("%d\n"), m_travel_range_y_edit);
	file.WriteString(line);
	line.Format(_T("%d\n"), m_step_length_y_edit);
	file.WriteString(line);
	line.Format(_T("%d\n"), m_step_number_y_edit);
	file.WriteString(line);
	line.Format(_T("%d\n"), m_backward_length_y);
	file.WriteString(line);
	file.WriteString(m_mapping_index);

	file.Close();
	return true;
}
void CMappingParams::LoadMappingPageParams() {
	CString filePath = GetPageConfigFilePath();

	CStdioFile file;
	if (!file.Open(filePath,
		CFile::modeRead |
		CFile::typeText))
	{
		return;
	}

	CString line;
	file.ReadString(line);
	m_travel_range_x_edit = _ttoi(line);

	file.ReadString(line);
	m_step_length_x_edit = _ttoi(line);

	file.ReadString(line);
	m_step_number_x_edit = _ttoi(line);

	file.ReadString(line);
	m_backward_length_x = _ttoi(line);

	file.ReadString(line);
	m_travel_range_y_edit = _ttoi(line);

	file.ReadString(line);
	m_step_length_y_edit = _ttoi(line);

	file.ReadString(line);
	m_step_number_y_edit = _ttoi(line);

	file.ReadString(line);
	m_backward_length_y = _ttoi(line);

	file.ReadString(m_mapping_index);
	file.Close();
	UpdateData(FALSE);
	OnBnClickedButton1();
	return;
}


void CMappingParams::OnBnClickedButton1()
{
	// TODO: Add your control notification handler code here
	UpdateData(true);
	m_pMappingParams->enable_acq = m_enable_acq;
	m_pMappingParams->enable_mov = m_enable_mov;
	m_pMappingParams->xbackward_length = m_backward_length_x;
	m_pMappingParams->ybackward_length = m_backward_length_y;
	m_pMappingParams->mapping_index = std::wstring(m_mapping_index.GetString());
	// x axis
	if (!m_travel_range_x_radio) {
		m_pMappingParams->xlength = m_step_number_x_edit * m_step_length_x_edit;
		m_pMappingParams->xstep = m_step_length_x_edit;
	}
	else if (!m_step_length_x_radio) {
		m_pMappingParams->xlength = m_travel_range_x_edit;
		if (m_step_number_x_edit > 0) {
			m_pMappingParams->xstep = m_travel_range_x_edit / m_step_number_x_edit;
		}
		else {
			m_pMappingParams->xstep = 1;
		}
	}
	else {
		m_pMappingParams->xlength = m_travel_range_x_edit;
		m_pMappingParams->xstep = m_step_length_x_edit;
	}
	// y axis
	if (!m_travel_range_y_radio) {
		m_pMappingParams->ylength = m_step_number_y_edit * m_step_length_y_edit;
		m_pMappingParams->ystep = m_step_length_y_edit;
	}
	else if (!m_step_length_y_radio) {
		m_pMappingParams->ylength = m_travel_range_y_edit;
		if (m_step_number_y_edit > 0) {
			m_pMappingParams->ystep = m_travel_range_y_edit / m_step_number_y_edit;
		}
		else {
			m_pMappingParams->ystep = 1;
		}
	}
	else {
		m_pMappingParams->ylength = m_travel_range_y_edit;
		m_pMappingParams->ystep = m_step_length_y_edit;
	}

	if (m_follow_x_axis_enable) {
		m_pMappingParams->ylength = m_pMappingParams->xlength;
		m_pMappingParams->ystep = m_pMappingParams->xstep;
		m_pMappingParams->ybackward_length = m_backward_length_x;
	}
	if (m_follow_y_axis_enable) {
		m_pMappingParams->xlength = m_pMappingParams->ylength;
		m_pMappingParams->xstep = m_pMappingParams->ystep;
		m_pMappingParams->xbackward_length = m_backward_length_y;
	}
	SaveMappingParams(*m_pMappingParams);
	return;
	
}
