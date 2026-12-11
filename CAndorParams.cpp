// CAndorParams.cpp : implementation file
//

#include "pch.h"
#include "beamStabilizer.h"
#include "afxdialogex.h"
#include "CAndorParams.h"
#include "andorParams.h"
#include <fstream>
#include <iostream>
//#include <algorithm>
//using namespace std;

//#include <OleAuto.h>  // SAFEARRAY
//#pragma comment(lib, "Setupapi.lib")
//#pragma comment(lib, "Setupapi.lib")

// CAndorParams dialog

IMPLEMENT_DYNAMIC(CAndorParams, CDialogEx)

CAndorParams::CAndorParams(CWnd* pParent /*=nullptr*/)
	: CDialogEx(IDD_CANDOR_PARAMS, pParent)
	, m_exposure_time(0)
	, m_emgain(0)
{

}

CAndorParams::~CAndorParams()
{
}

void CAndorParams::DoDataExchange(CDataExchange* pDX)
{
	CDialogEx::DoDataExchange(pDX);
	DDX_Text(pDX, IDC_EDIT37, m_exposure_time);
	DDX_Text(pDX, IDC_EDIT36, m_emgain);
	DDX_Control(pDX, IDC_COMBO15, m_binning);
	DDX_Control(pDX, IDC_COMBO16, m_preamplifier_gain);
	DDX_Control(pDX, IDC_COMBO17, m_shift_speed);
	DDX_Control(pDX, IDC_COMBO18, m_readout_rate);
	DDX_Check(pDX, IDC_CHECKPREVIEW, m_enable_preview);
	DDX_Radio(pDX, IDC_RADIO1, m_set_roi);
	DDX_Check(pDX, IDC_CHECK1, m_enable_roi);

}


BEGIN_MESSAGE_MAP(CAndorParams, CDialogEx)
	ON_EN_CHANGE(IDC_EDIT37, &CAndorParams::OnChangeEdit)
	ON_EN_CHANGE(IDC_EDIT36, &CAndorParams::OnChangeEdit)
	ON_BN_CLICKED(IDC_RADIO1, &CAndorParams::OnChangeEdit)
	ON_BN_CLICKED(IDC_CHECK1, &CAndorParams::OnChangeEdit)
	ON_BN_CLICKED(IDC_CHECKPREVIEW, &CAndorParams::OnChangeEdit)
	ON_CBN_SELCHANGE(IDC_COMBO15, &CAndorParams::OnChangeEdit)
	ON_CBN_SELCHANGE(IDC_COMBO16, &CAndorParams::OnChangeEdit)
	ON_CBN_SELCHANGE(IDC_COMBO17, &CAndorParams::OnChangeEdit)
	ON_CBN_SELCHANGE(IDC_COMBO18, &CAndorParams::OnChangeEdit)
END_MESSAGE_MAP()

static CString GetExeDir()
{
	TCHAR path[MAX_PATH] = { 0 };
	GetModuleFileName(nullptr, path, MAX_PATH);

	PathRemoveFileSpec(path);
	return CString(path);
}
// CAndorParams message handlers
void CAndorParams::InitializeAndorConfigs()
{
	m_binning.ModifyStyle(CBS_SORT, 0);
	m_binning.ResetContent();
	m_binning.InsertString(0, _T("1x1"));
	m_binning.InsertString(1, _T("2x2"));
	m_binning.InsertString(2, _T("4x4"));
	m_binning.InsertString(3, _T("8x8"));
	m_binning.InsertString(4, _T("16x16"));
	m_binning.SetCurSel(1);

	m_preamplifier_gain.InsertString(0, _T("Gain 1"));
	m_preamplifier_gain.InsertString(1, _T("Gain 2"));
	m_preamplifier_gain.InsertString(2, _T("Gain 3"));
	m_preamplifier_gain.SetCurSel(2);


	m_shift_speed.InsertString(0, _T("[0.3]"));
	m_shift_speed.InsertString(1, _T("[0.5]"));
	m_shift_speed.InsertString(2, _T("[0.9]"));
	m_shift_speed.InsertString(3, _T("[1.7]"));
	m_shift_speed.InsertString(4, _T("3.3"));
	m_shift_speed.SetCurSel(4);

	m_readout_rate.InsertString(0, _T("17MHz at 16 bit"));
	m_readout_rate.InsertString(1, _T("10MHz at 16 bit"));
	m_readout_rate.InsertString(2, _T("5MHz at 16 bit"));
	m_readout_rate.InsertString(3, _T("1MHz at 16 bit"));

	m_readout_rate.SetCurSel(3);

	CString folder = GetExeDir();
	CString filePath = folder + _T("\\andor_config.txt");

	CStdioFile file;
	if (!file.Open(filePath, CFile::modeRead | CFile::typeText))
	{
		AfxMessageBox(L"No andor config file found.");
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

		if (key == _T("exposure_time"))
		{
			m_exposure_time = _tstof(value);
		}
		else if (key == _T("EM_Gain"))
		{
			m_emgain = _ttoi(value);
		}
		else if (key == _T("binning"))
		{
			int sel = _ttoi(value);
			if (sel >= 0 && sel < m_binning.GetCount())
				m_binning.SetCurSel(sel);
		}
		else if (key == _T("preamp"))
		{
			int sel = _ttoi(value);
			if (sel >= 0 && sel < m_preamplifier_gain.GetCount())
				m_preamplifier_gain.SetCurSel(sel);
		}
		else if (key == _T("shift_speed"))
		{
			int sel = _ttoi(value);
			if (sel >= 0 && sel < m_shift_speed.GetCount())
				m_shift_speed.SetCurSel(sel);
		}
		else if (key == _T("readout_rate"))
		{
			int sel = _ttoi(value);
			if (sel >= 0 && sel < m_readout_rate.GetCount())
				m_readout_rate.SetCurSel(sel);
		}
	}

	file.Close();
	std::ifstream file2("config\\PSHG_roi.txt");
	if (!file2.is_open())
		return;

	int x1, y1, x2, y2;
	char comma;

	if (!(file2 >> x1 >> comma >> y1))
		return;

	if (!(file2 >> x2 >> comma >> y2))
		return;

	file2.close();

	m_pAndorParams->roi[0] = min(x1, x2);
	m_pAndorParams->roi[1] = max(x1, x2);
	m_pAndorParams->roi[2] = min(y1, y2);
	m_pAndorParams->roi[3] = max(y1, y2);

	m_pAndorParams->roi_mode = m_set_roi;
	UpdateData(FALSE);
	return;
}
void CAndorParams::SaveAndorConfigsToFile()
{
	UpdateData(TRUE);
	m_pAndorParams->exposure_time = m_exposure_time;
	m_pAndorParams->EMGain = m_emgain;
	m_pAndorParams->binning = m_binning.GetCurSel();
	m_pAndorParams->pre_amplifier_gain = m_preamplifier_gain.GetCurSel();
	m_pAndorParams->shift_speed = m_shift_speed.GetCurSel();
	m_pAndorParams->read_out_rate = m_readout_rate.GetCurSel();
	m_pAndorParams->enable_preview = m_enable_preview;
	m_pAndorParams->enable_roi = m_enable_roi;
	m_pAndorParams->roi_mode = m_set_roi;
	std::ifstream file2("config\\PSHG_roi.txt");
	if (!file2.is_open())
		return;

	int x1, y1, x2, y2;
	char comma;

	if (!(file2 >> x1 >> comma >> y1))
		return;

	if (!(file2 >> x2 >> comma >> y2))
		return;

	file2.close();

	m_pAndorParams->roi[0] = min(x1, x2);
	m_pAndorParams->roi[1] = max(x1, x2);
	m_pAndorParams->roi[2] = min(y1, y2);
	m_pAndorParams->roi[3] = max(y1, y2);
	CString folder = GetExeDir();
	CString filePath = folder + _T("\\andor_config.txt");

	CStdioFile file;

	if (file.Open(filePath,
		CFile::modeCreate | CFile::modeWrite | CFile::typeText))
	{
		CString content;
		content.Format(_T("exposure_time=%f\nEM_Gain=%d\nbinning=%d\npreamp=%d\nshift_speed=%d\nreadout_rate=%d"),
			m_exposure_time,
			m_emgain,
			m_binning.GetCurSel(),
			m_preamplifier_gain.GetCurSel(),
			m_shift_speed.GetCurSel(),
			m_readout_rate.GetCurSel());
		file.WriteString(content);
		file.Close();
	}

	return;
}
void CAndorParams::OnOK()
{
	return;
}

void CAndorParams::OnCancel() {
	return;
}

void CAndorParams::OnChangeEdit() {
	m_pAndorParams->enable_change = 1;
}