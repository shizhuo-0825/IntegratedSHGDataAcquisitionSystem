// CDelayStageParams.cpp : implementation file
//

#include "pch.h"
#include "beamStabilizer.h"
#include "afxdialogex.h"
#include "CDelayStageParams.h"
#include "delayStageParams.h"

// CDelayStageParams dialog

IMPLEMENT_DYNAMIC(CDelayStageParams, CDialogEx)

CDelayStageParams::CDelayStageParams(CWnd* pParent /*=nullptr*/)
	: CDialogEx(IDD_DELAY, pParent)
	, m_enable_mm_unit(0)
	, m_target_position(0)
	, m_start_position(0)
	, m_end_position(200)
	, m_interval_position(0.1)
{

}

CDelayStageParams::~CDelayStageParams()
{
}

void CDelayStageParams::DoDataExchange(CDataExchange* pDX)
{
	CDialogEx::DoDataExchange(pDX);
	DDX_Radio(pDX, IDC_RADIO1, m_enable_mm_unit);
	DDX_Text(pDX, IDC_EDIT1, m_target_position);
	DDX_Text(pDX, IDC_EDIT6, m_start_position);
	DDX_Text(pDX, IDC_EDIT7, m_end_position);
	DDX_Text(pDX, IDC_EDIT8, m_interval_position);
}


BEGIN_MESSAGE_MAP(CDelayStageParams, CDialogEx)
	ON_BN_CLICKED(IDC_RADIO1, &CDelayStageParams::unitChange)
	ON_BN_CLICKED(IDC_RADIO2, &CDelayStageParams::unitChange)
	ON_BN_CLICKED(IDC_BUTTON1, &CDelayStageParams::OnBnClickedButton1)
	ON_BN_CLICKED(IDC_BUTTON2, &CDelayStageParams::OnBnClickedButton2)
	ON_BN_CLICKED(IDC_BUTTON3, &CDelayStageParams::OnBnClickedButton3)
END_MESSAGE_MAP()

static CString GetExeDir()
{
	TCHAR path[MAX_PATH] = { 0 };
	GetModuleFileName(nullptr, path, MAX_PATH);

	PathRemoveFileSpec(path);
	return CString(path);
}

// CDelayStageParams message handlers
void CDelayStageParams::saveConfigs(bool common = true) {
	UpdateData(TRUE);
	//m_pDelayStageParams->enable_mm_unit = (m_enable_mm_unit == 0);

	m_pDelayStageParams->positions[3] = (m_enable_mm_unit == 0) ? (m_target_position) : (m_target_position * 0.15);
	m_pDelayStageParams->positions[4] = (m_enable_mm_unit == 0) ? (m_start_position) : (m_start_position * 0.15);
	m_pDelayStageParams->positions[5] = (m_enable_mm_unit == 0) ? (m_end_position) : (m_end_position * 0.15);
	m_pDelayStageParams->positions[6] = (m_enable_mm_unit == 0) ? (m_interval_position) : (m_interval_position * 0.15);
	CString filePath = GetExeDir() + _T("\\delayStageParams.txt");

	CStdioFile file;
	CFileException ex;

	if (file.Open(filePath, CFile::modeCreate | CFile::modeWrite | CFile::typeText, &ex))
	{
		// 按行写入每个变量
		//CString folder_path_to_res = m_pDela->manual_folder_path.c_str();
		CString str;
		str.Format(L"%d\n", m_pDelayStageParams->comport);
		file.WriteString(str);
		for (int i = 0; i < 7; i++) {
			str.Format(L"%f\n", m_pDelayStageParams->positions[i]);
			file.WriteString(str);
		}
		file.Close();
	}
	else
	{
		TCHAR szErr[1024];
		ex.GetErrorMessage(szErr, 1024);
		AfxMessageBox(_T("Failed to save delayStageParams.txt: ") + CString(szErr));
	}

}


void CDelayStageParams::unitChange() {
	UpdateData(TRUE);
	m_target_position = (m_enable_mm_unit == 0) ? m_pDelayStageParams->positions[3] : m_pDelayStageParams->positions[3] / 0.15;
	m_start_position = (m_enable_mm_unit == 0) ? m_pDelayStageParams->positions[4] : m_pDelayStageParams->positions[4] / 0.15;
	m_end_position = (m_enable_mm_unit == 0) ? m_pDelayStageParams->positions[5] : m_pDelayStageParams->positions[5] / 0.15;
	m_interval_position = (m_enable_mm_unit == 0) ? m_pDelayStageParams->positions[6] : m_pDelayStageParams->positions[6] / 0.15;
	UpdateData(FALSE);
	//saveConfigs();
}

void CDelayStageParams::loadConfigs() {
	CString filePath = GetExeDir() + _T("\\delayStageParams.txt");

	CStdioFile file;
	CFileException ex;
	if (!file.Open(filePath, CFile::modeRead | CFile::typeText, &ex))
		return;

	CString line;

	// 逐行读取
	if (!file.ReadString(line)) return;
	m_pDelayStageParams->comport = (float)_ttoi(line);
	if (!file.ReadString(line)) return;
	m_pDelayStageParams->positions[0] = (float)_tstof(line);
	if (!file.ReadString(line)) return;
	m_pDelayStageParams->positions[1] = (float)_tstof(line);
	if (!file.ReadString(line)) return;
	m_pDelayStageParams->positions[2] = (float)_tstof(line);
	if (!file.ReadString(line)) return;
	m_pDelayStageParams->positions[3] = (float)_tstof(line);
	if (!file.ReadString(line)) return;
	m_pDelayStageParams->positions[4] = (float)_tstof(line);
	if (!file.ReadString(line)) return;
	m_pDelayStageParams->positions[5] = (float)_tstof(line);
	if (!file.ReadString(line)) return;
	m_pDelayStageParams->positions[6] = (float)_tstof(line);
	m_target_position = (m_enable_mm_unit == 0) ? m_pDelayStageParams->positions[3] : m_pDelayStageParams->positions[3] / 0.15;
	m_start_position = (m_enable_mm_unit == 0) ? m_pDelayStageParams->positions[4] : m_pDelayStageParams->positions[4] / 0.15;
	m_end_position = (m_enable_mm_unit == 0) ? m_pDelayStageParams->positions[5] : m_pDelayStageParams->positions[5] / 0.15;
	m_interval_position = (m_enable_mm_unit == 0) ? m_pDelayStageParams->positions[6] : m_pDelayStageParams->positions[6] / 0.15;
	
	file.Close();

	UpdateData(FALSE);
	return;
}

void CDelayStageParams::OnOK() {
	return;
}
void CDelayStageParams::OnCancel() {
	return;
}
void CDelayStageParams::OnBnClickedButton1()
{
	// TODO: Add your control notification handler code here
	saveConfigs();
}
void CDelayStageParams::UpdatePositions() {
	CString str;
	str.Format(L"Current Position: %.3f", m_pDelayStageParams->positions[0] - m_pDelayStageParams->positions[2]);
	SetDlgItemText(IDC_STATIC_POSITION, str);
	str.Format(L"Current Delay: %.3f", (m_pDelayStageParams->positions[0] - m_pDelayStageParams->positions[2])/0.15);
	SetDlgItemText(IDC_STATIC_DELAY, str);
	return;
}
void CDelayStageParams::OnBnClickedButton2()
{
	// TODO: Add your control notification handler code here
	m_pDelayStageParams->positions[3] = 0;
	m_target_position = 0;
	UpdateData(FALSE);
	saveConfigs();
}

void CDelayStageParams::OnBnClickedButton3()
{
	// TODO: Add your control notification handler code here
	m_pDelayStageParams->positions[2] = 0;
	saveConfigs();
	UpdatePositions();
}
