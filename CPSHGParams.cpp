// CPSHGParams.cpp : implementation file
//

#include "pch.h"
#include "beamStabilizer.h"
#include "afxdialogex.h"
#include "CPSHGParams.h"
#include "pSHGParams.h"
#include "CPolarizationSelection.h"


// CPSHGParams dialog

IMPLEMENT_DYNAMIC(CPSHGParams, CDialogEx)

CPSHGParams::CPSHGParams(CWnd* pParent /*=nullptr*/)
	: CDialogEx(IDD_CPSHG, pParent)
	, m_pol_position_deg(0)
	, m_ana_position_deg(0)
	, m_pol_enable_ccwise(FALSE)
	, m_ana_enable_ccwise(FALSE)
	, m_angle_binning(0)
	, m_iteration(0)
	, m_measurement_mode(3)
	, m_measurement_state(0)
{

}

CPSHGParams::~CPSHGParams()
{
}

void CPSHGParams::DoDataExchange(CDataExchange* pDX)
{
	CDialogEx::DoDataExchange(pDX);
	DDX_Text(pDX, IDC_EDIT22, m_pol_position_deg);
	DDX_Text(pDX, IDC_EDIT1, m_ana_position_deg);
	DDX_Radio(pDX, IDC_RADIO1, m_pol_enable_ccwise);
	DDX_Radio(pDX, IDC_RADIO3, m_ana_enable_ccwise);
	DDX_Text(pDX, IDC_EDIT50, m_angle_binning);
	DDX_Text(pDX, IDC_EDIT56, m_iteration);
	DDX_Radio(pDX, IDC_RADIO5, m_measurement_mode);
	DDX_Radio(pDX, IDC_RADIO9, m_measurement_state);
}


BEGIN_MESSAGE_MAP(CPSHGParams, CDialogEx)
	ON_BN_CLICKED(IDC_BUTTON1, &CPSHGParams::OnBnClickedButton1)
	ON_BN_CLICKED(IDC_BUTTON2, &CPSHGParams::OnBnClickedButton2)
	ON_EN_CHANGE(IDC_EDIT22, &CPSHGParams::saveConfigs)
	ON_EN_CHANGE(IDC_EDIT1, &CPSHGParams::saveConfigs)
	ON_EN_CHANGE(IDC_EDIT50, &CPSHGParams::saveConfigs)
	ON_EN_CHANGE(IDC_EDIT56, &CPSHGParams::saveConfigs)
	ON_BN_CLICKED(IDC_RADIO1, &CPSHGParams::saveConfigs)
	ON_BN_CLICKED(IDC_RADIO2, &CPSHGParams::saveConfigs)
	ON_BN_CLICKED(IDC_RADIO3, &CPSHGParams::saveConfigs)
	ON_BN_CLICKED(IDC_RADIO4, &CPSHGParams::saveConfigs)
	ON_BN_CLICKED(IDC_RADIO5, &CPSHGParams::saveConfigs)
	ON_BN_CLICKED(IDC_RADIO6, &CPSHGParams::saveConfigs)
	ON_BN_CLICKED(IDC_RADIO7, &CPSHGParams::saveConfigs)
	ON_BN_CLICKED(IDC_RADIO8, &CPSHGParams::saveConfigs)
	ON_BN_CLICKED(IDC_RADIO9, &CPSHGParams::saveConfigs)
	ON_BN_CLICKED(IDC_RADIO10, &CPSHGParams::saveConfigs)
END_MESSAGE_MAP()


static CString GetExeDir()
{
	TCHAR path[MAX_PATH] = { 0 };
	GetModuleFileName(nullptr, path, MAX_PATH);

	PathRemoveFileSpec(path);
	return CString(path);
}


// CPSHGParams message handlers
void CPSHGParams::saveConfigs()
{
	UpdateData(TRUE);
	int pol_index = m_pPSHGParams->pol_ana_index[0];
	int ana_index = m_pPSHGParams->pol_ana_index[1];
	m_pPSHGParams->rotation_dir[pol_index] = 1 - 2 * m_pol_enable_ccwise;
	m_pPSHGParams->rotation_dir[ana_index] = 1 - 2 * m_ana_enable_ccwise;
	m_pPSHGParams->SHG_angleBinning = m_angle_binning;
	m_pPSHGParams->average_iteration = m_iteration;

	
	m_pPSHGParams->tempPositions[pol_index] = m_pol_position_deg * m_pPSHGParams->realToStep[pol_index];
	m_pPSHGParams->tempPositions[ana_index] = m_ana_position_deg * m_pPSHGParams->realToStep[ana_index];
	m_pPSHGParams->measurement_mode = m_measurement_mode;
	m_pPSHGParams->enable_full_round = m_measurement_state;
	CString folder = GetExeDir();
	CString filePath = folder + _T("\\pSHGParams_config.txt");

	CStdioFile file;

	if (file.Open(filePath,
		CFile::modeCreate | CFile::modeWrite | CFile::typeText))
	{
		CString content;
		content.Format(_T("absPosition0=%d\nabsPosition1=%d\ncurrPosition0=%d\ncurrPosition1=%d\nrotation_direction0=%d\nrotation_direction1=%d\nangle_binning=%d\niteration=%d\nbackground_roi0=%d\nbackground_roi1=%d\nbackground_roi2=%d\nbackground_roi3=%d"),
			m_pPSHGParams->absPositions[0],
			m_pPSHGParams->absPositions[1],
			m_pPSHGParams->currPositions[0],
			m_pPSHGParams->currPositions[1],
			m_pPSHGParams->rotation_dir[0],
			m_pPSHGParams->rotation_dir[1], 
			m_pPSHGParams->SHG_angleBinning, 
			m_pPSHGParams->average_iteration, 
			m_pPSHGParams->background_ROI[0],
			m_pPSHGParams->background_ROI[1],
			m_pPSHGParams->background_ROI[2],
			m_pPSHGParams->background_ROI[3]
		);
		file.WriteString(content);
		file.Close();
	}
	return;
}

void CPSHGParams::updatePosition() {
	int pol_index = m_pPSHGParams->pol_ana_index[0];
	int ana_index = m_pPSHGParams->pol_ana_index[1];
	m_pol_position_deg = (double)m_pPSHGParams->currPositions[pol_index] / m_pPSHGParams->realToStep[pol_index];
	m_ana_position_deg = (double)m_pPSHGParams->currPositions[ana_index] / m_pPSHGParams->realToStep[ana_index];
	UpdateData(FALSE);
	return;
}

void CPSHGParams::loadConfigs()
{
	CString folder = GetExeDir();
	CString filePath = folder + _T("\\pSHGParams_config.txt");

	CStdioFile file;
	if (!file.Open(filePath, CFile::modeRead | CFile::typeText))
	{
		AfxMessageBox(L"No pSHGParams config file found.");
		return;
	}

	CString line;
	while (file.ReadString(line))
	{
		line.Trim();
		if (line.IsEmpty())
			continue;

		int pos = line.Find(_T('='));
		if (pos == -1)
			continue;

		CString key = line.Left(pos);
		CString value = line.Mid(pos + 1);

		if (key == _T("absPosition0"))
		{
			m_pPSHGParams->absPositions[0] = _ttoi(value);
		}
		else if (key == _T("absPosition1"))
		{
			m_pPSHGParams->absPositions[1] = _ttoi(value);
		}
		else if (key == _T("currPosition0"))
		{
			m_pPSHGParams->currPositions[0] = _ttoi(value);
		}
		else if (key == _T("currPosition1"))
		{
			m_pPSHGParams->currPositions[1] = _ttoi(value);
		}
		else if (key == _T("rotation_direction0"))
		{
			m_pPSHGParams->rotation_dir[0] = _ttoi(value);
		}
		else if (key == _T("rotation_direction1"))
		{
			m_pPSHGParams->rotation_dir[1] = _ttoi(value);
		}
		else if (key == _T("angle_binning"))
		{
			m_pPSHGParams->SHG_angleBinning = _ttoi(value);
		}
		else if (key == _T("iteration"))
		{
			m_pPSHGParams->average_iteration = _ttoi(value);
		}
		else if (key == _T("roi0"))
		{
			m_pPSHGParams->SHG_ROI[0] = _ttoi(value);
		}
		else if (key == _T("roi1"))
		{
			m_pPSHGParams->SHG_ROI[1] = _ttoi(value);
		}
		else if (key == _T("roi2"))
		{
			m_pPSHGParams->SHG_ROI[2] = _ttoi(value);
		}
		else if (key == _T("roi3"))
		{
			m_pPSHGParams->SHG_ROI[3] = _ttoi(value);
		}
		else if (key == _T("background_roi0"))
		{
			m_pPSHGParams->background_ROI[0] = _ttoi(value);
		}
		else if (key == _T("background_roi1"))
		{
			m_pPSHGParams->background_ROI[1] = _ttoi(value);
		}
		else if (key == _T("background_roi2"))
		{
			m_pPSHGParams->background_ROI[2] = _ttoi(value);
		}
		else if (key == _T("background_roi3"))
		{
			m_pPSHGParams->background_ROI[3] = _ttoi(value);
		}
	}

	file.Close();
	int pol_index = m_pPSHGParams->pol_ana_index[0];
	int ana_index = m_pPSHGParams->pol_ana_index[1];

	// rotation_dir: ±1 → BOOL
	m_pol_enable_ccwise = (m_pPSHGParams->rotation_dir[pol_index] == -1) ? 1 : 0;
	m_ana_enable_ccwise = (m_pPSHGParams->rotation_dir[ana_index] == -1) ? 1 : 0;

	// 
	m_angle_binning = m_pPSHGParams->SHG_angleBinning;
	m_iteration = m_pPSHGParams->average_iteration;
	m_pol_position_deg = (double)m_pPSHGParams->currPositions[pol_index] / m_pPSHGParams->realToStep[pol_index];
	m_ana_position_deg = (double)m_pPSHGParams->currPositions[ana_index] / m_pPSHGParams->realToStep[ana_index];
	UpdateData(FALSE);
	return;
}


void CPSHGParams::OnBnClickedButton1()
{
	// TODO: Add your control notification handler code here
	saveConfigs();
	return;
}

void CPSHGParams::OnOK() {
	return;
}
void CPSHGParams::OnCancel() {
	return;
}
void CPSHGParams::OnBnClickedButton2()
{
	// TODO: Add your control notification handler code here
	UpdateData(TRUE);
	bool co_pol = false;
	bool cross_pol = true;
	if (m_measurement_mode == 0) co_pol = true;
	if (m_measurement_mode == 1) cross_pol = true;
	if (co_pol) {
		m_pagePolarSelect = new CPolarizationSelection();
		m_pagePolarSelect->Create(IDD_SETPANGLES);
		m_pagePolarSelect->ShowWindow(SW_SHOW);
		m_pagePolarSelect->Initialize(true);
	}
	else if (cross_pol) {
		m_pagePolarSelect = new CPolarizationSelection();
		m_pagePolarSelect->Create(IDD_SETPANGLES);
		m_pagePolarSelect->ShowWindow(SW_SHOW);
		m_pagePolarSelect->Initialize(false);
	}
	else {
		m_pagePolarSelect = new CPolarizationSelection();
		m_pagePolarSelect->Create(IDD_SETPANGLES);
		m_pagePolarSelect->ShowWindow(SW_SHOW);
		m_pagePolarSelect->Initialize(true);
	}
	
}
void CPSHGParams::updateStatus(int status) {
	if (status == 0) {
		SetDlgItemText(IDC_STATIC_STATUS, L"status: IDLE");
	}
	else {
		SetDlgItemText(IDC_STATIC_STATUS, L"status: MOVING");
	}
}