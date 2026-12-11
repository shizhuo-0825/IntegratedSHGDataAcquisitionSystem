// CMontana.cpp : implementation file
//

#include "pch.h"
#include "beamStabilizer.h"
#include "afxdialogex.h"
#include "CMontana.h"
#include "MontanaParams.h"
#include <fstream>
#include <iostream>

// CMontana dialog

IMPLEMENT_DYNAMIC(CMontana, CDialogEx)

CMontana::CMontana(CWnd* pParent /*=nullptr*/)
	: CDialogEx(IDD_CMONTANA, pParent)
	, m_target_temperature(4)
	, m_temp_speed(10)
	, m_by_temp_interval(1)
	, m_by_time_interval(5)
	, m_temp_type(0)
	//, m_dep_start_temp(0)
	, m_dep_end_temp(0)
	, m_dep_temp_interval(0)
{

}

CMontana::~CMontana()
{
}

void CMontana::DoDataExchange(CDataExchange* pDX)
{
	CDialogEx::DoDataExchange(pDX);
	DDX_Text(pDX, IDC_EDIT2, m_target_temperature);
	DDX_Text(pDX, IDC_EDIT3, m_temp_speed);
	DDX_Text(pDX, IDC_EDIT4, m_by_temp_interval);
	DDX_Text(pDX, IDC_EDIT5, m_by_time_interval);
	DDX_Radio(pDX, IDC_RADIO1, m_temp_type);
	//DDX_Control(pDX, IDC_PROGRESS1, m_temp_progress);
	//DDX_Text(pDX, IDC_EDIT1, m_dep_start_temp);
	DDX_Text(pDX, IDC_EDIT6, m_dep_end_temp);
	DDX_Text(pDX, IDC_EDIT7, m_dep_temp_interval);
	DDX_Control(pDX, IDC_PROGRESS1, m_temp_Progress);
}


BEGIN_MESSAGE_MAP(CMontana, CDialogEx)
	ON_EN_CHANGE(IDC_EDIT2, &CMontana::saveConfigs)
	ON_EN_CHANGE(IDC_EDIT3, &CMontana::saveConfigs)
	ON_EN_CHANGE(IDC_EDIT4, &CMontana::saveConfigs)
	ON_EN_CHANGE(IDC_EDIT5, &CMontana::saveConfigs)
	ON_EN_CHANGE(IDC_EDIT6, &CMontana::saveConfigs)
	ON_EN_CHANGE(IDC_EDIT7, &CMontana::saveConfigs)
END_MESSAGE_MAP()


// CMontana message handlers
void CMontana::updateTemp() {
	CString str;
	str.Format(L"Temperature: %.5fK",m_pMontanaParams->current_temperature);
	SetDlgItemText(IDC_STATIC_TEMP, str);
}
static CString GetExeDir()
{
	TCHAR path[MAX_PATH] = { 0 };
	GetModuleFileName(nullptr, path, MAX_PATH);

	PathRemoveFileSpec(path);
	return CString(path);
}

void CMontana::loadConfigs() {
	CString folder = GetExeDir();
	CString filePath = folder + _T("\\MontanaParams.txt");

	CStdioFile file;
	if (!file.Open(filePath, CFile::modeRead | CFile::typeText))
	{
		AfxMessageBox(L"No Montana config file found.");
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

		if (key == _T("targetTemperature"))
		{
			m_target_temperature = _tstof(value);
		}
		else if (key == _T("temperatureSpeed"))
		{
			m_temp_speed = _tstof(value);
		}
		else if (key == _T("tempType"))
		{
			m_temp_type = _ttoi(value);
		}
		else if (key == _T("byTempInterval"))
		{
			m_by_temp_interval = _tstof(value);
		}
		else if (key == _T("byTimeInterval"))
		{
			m_by_time_interval = _tstof(value);
		}
		else if (key == _T("tempDepEnd"))
		{
			m_dep_end_temp = _tstof(value);
		}
		else if (key == _T("tempDepInterval"))
		{
			m_dep_temp_interval = _tstof(value);
		}
	}

	file.Close();
	m_pMontanaParams->by_temp_interval = m_by_temp_interval;
	m_pMontanaParams->by_time_interval = m_by_time_interval;
	m_pMontanaParams->target_temperature = m_target_temperature;
	m_pMontanaParams->temp_speed = m_temp_speed;
	m_pMontanaParams->temp_type = m_temp_type;
	m_pMontanaParams->temperature_dep[0] = m_dep_end_temp;
	m_pMontanaParams->temperature_dep[1] = m_dep_temp_interval;
	UpdateData(FALSE);
}

void CMontana::saveConfigs() {
	UpdateData(TRUE);
	m_pMontanaParams->by_temp_interval = m_by_temp_interval;
	m_pMontanaParams->by_time_interval = m_by_time_interval;
	m_pMontanaParams->target_temperature = m_target_temperature;
	m_pMontanaParams->temp_speed = m_temp_speed;
	m_pMontanaParams->temp_type = m_temp_type;
	m_pMontanaParams->temperature_dep[0] = m_dep_end_temp;
	m_pMontanaParams->temperature_dep[1] = m_dep_temp_interval;


	CString folder = GetExeDir();
	CString filePath = folder + _T("\\MontanaParams.txt");

	CStdioFile file;

	if (file.Open(filePath,
		CFile::modeCreate | CFile::modeWrite | CFile::typeText))
	{
		CString content;
		content.Format(_T("targetTemperature=%f\ntemperatureSpeed=%f\ntempType=%d\nbyTempInterval=%f\nbyTimeInterval=%f\ntempDepEnd=%f\ntempDepInterval=%f")
			,m_target_temperature
			,m_temp_speed
			,m_temp_type
			,m_by_temp_interval
			,m_by_time_interval
			, m_dep_end_temp
		    , m_dep_temp_interval);
		file.WriteString(content);
		file.Close();
	}

}

void CMontana::updateProg() {
	m_temp_Progress.SetPos(m_pMontanaParams->progress);
	UpdateData(FALSE);
}

void CMontana::OnOK() {
	return;
}
void CMontana::OnCancel() {
	return;
}