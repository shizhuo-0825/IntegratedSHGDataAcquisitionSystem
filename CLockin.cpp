// CLockin.cpp : implementation file
//

#include "pch.h"
#include "beamStabilizer.h"
#include "afxdialogex.h"
#include "CLockin.h"
#include "lockinParams.h"

// CLockin dialog

IMPLEMENT_DYNAMIC(CLockin, CDialogEx)

CLockin::CLockin(CWnd* pParent /*=nullptr*/)
	: CDialogEx(IDD_CLOCKIN, pParent)
	, m_comport(8)
{

}

CLockin::~CLockin()
{
}

void CLockin::DoDataExchange(CDataExchange* pDX)
{
	CDialogEx::DoDataExchange(pDX);
	DDX_Control(pDX, IDC_COMBO1, m_time_const_combo);
	DDX_Control(pDX, IDC_COMBO2, m_sens_combo);
	DDX_Text(pDX, IDC_EDIT1, m_comport);
}


BEGIN_MESSAGE_MAP(CLockin, CDialogEx)
	ON_CBN_SELCHANGE(IDC_COMBO1, &CLockin::saveConfigs)
	ON_CBN_SELCHANGE(IDC_COMBO2, &CLockin::saveConfigs)
	ON_EN_CHANGE(IDC_EDIT1, &CLockin::saveConfigs)
END_MESSAGE_MAP()
static CString GetExeDir()
{
	TCHAR path[MAX_PATH] = { 0 };
	GetModuleFileName(nullptr, path, MAX_PATH);

	PathRemoveFileSpec(path);
	return CString(path);
}
void CLockin::initialize() {
	m_sens_combo.InsertString(0, L"1uV / pA"); // 10
	m_sens_combo.InsertString(1, L"2uV / pA");
	m_sens_combo.InsertString(2, L"5uV / pA");
	m_sens_combo.InsertString(3, L"10uV / pA");
	m_sens_combo.InsertString(4, L"20uV / pA");
	m_sens_combo.InsertString(5, L"50uV / pA");
	m_sens_combo.InsertString(6, L"100uV / pA");
	m_sens_combo.InsertString(7, L"200uV / pA");
	m_sens_combo.InsertString(8, L"500uV / pA");
	m_sens_combo.InsertString(9, L"1mV / pA");
	m_sens_combo.InsertString(10, L"2mV / pA");
	m_sens_combo.InsertString(11, L"5mV / pA");
	m_sens_combo.InsertString(12, L"10mV / pA");
	m_sens_combo.InsertString(13, L"20mV / pA");
	m_sens_combo.InsertString(14, L"50mV / pA");

	m_time_const_combo.InsertString(0, L"10 ms"); // 7
	m_time_const_combo.InsertString(1, L"30 ms");
	m_time_const_combo.InsertString(2, L"100 ms");
	m_time_const_combo.InsertString(3, L"300 ms");
	m_time_const_combo.InsertString(4, L"1 s");
	m_time_const_combo.InsertString(5, L"3 s");
	loadConfigs();
}
// CLockin message handlers
void CLockin::loadConfigs() {
	CString filePath = GetExeDir() + _T("\\lockinParams.txt");
	CStdioFile file;
	CFileException ex;
	if (!file.Open(filePath, CFile::modeRead | CFile::typeText, &ex))
		return;

	CString line;

	// 逐行读取
	if (!file.ReadString(line)) return;
	m_pLockinParams->sens = (float)_ttoi(line);
	if (!file.ReadString(line)) return;
	m_pLockinParams->time_const = (float)_tstof(line);
	if (!file.ReadString(line)) return;
	m_pLockinParams->comport = (float)_tstof(line);
	file.Close();
	m_sens_combo.SetCurSel(m_pLockinParams->sens - 10);
	m_time_const_combo.SetCurSel(m_pLockinParams->time_const - 7);
	m_comport = m_pLockinParams->comport;
	UpdateData(FALSE);
}

void CLockin::saveConfigs() {
	UpdateData(TRUE);
	m_pLockinParams->sens = m_sens_combo.GetCurSel() + 10;
	m_pLockinParams->time_const = m_time_const_combo.GetCurSel() + 7;
	m_pLockinParams->comport = m_comport;
	CString filePath = GetExeDir() + _T("\\lockinParams.txt");

	CStdioFile file;
	CFileException ex;

	if (file.Open(filePath, CFile::modeCreate | CFile::modeWrite | CFile::typeText, &ex))
	{
		// 按行写入每个变量
		CString str;
		str.Format(L"%d\n", m_pLockinParams->sens);
		file.WriteString(str);
		str.Format(L"%d\n", m_pLockinParams->time_const);
		file.WriteString(str);
		str.Format(L"%d\n", m_pLockinParams->comport);
		file.WriteString(str);
		file.Close();
	}
	else
	{
		TCHAR szErr[1024];
		ex.GetErrorMessage(szErr, 1024);
		AfxMessageBox(_T("Failed to save lockinParams.txt: ") + CString(szErr));
	}
}
void CLockin::updateValue() {
	CString str;
	str.Format(L"X: %.2g mV; Y: %.2g mV", m_pLockinParams->values[0] * 1000.0, m_pLockinParams->values[1] * 1000.0);
	SetDlgItemText(IDC_STATIC_VALUE, str);
}

void CLockin::OnOK() {
	return;
}

void CLockin::OnCancel() {
	return;
}