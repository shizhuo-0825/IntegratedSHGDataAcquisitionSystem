// CMagnet.cpp : implementation file
//

#include "pch.h"
#include "beamStabilizer.h"
#include "afxdialogex.h"
#include "CMagnet.h"
#include <cmath>
#include "MagnetParams.h"
#include "AppMessage.h"

// CMagnet dialog

IMPLEMENT_DYNAMIC(CMagnet, CDialogEx)

CMagnet::CMagnet(CWnd* pParent /*=nullptr*/)
	: CDialogEx(IDD_CMAGNET, pParent)
	, m_target_field(2)
	, m_startField(2)
	, m_endField(9)
	, m_Fieldbinning(10)
{

}

CMagnet::~CMagnet()
{
}

void CMagnet::DoDataExchange(CDataExchange* pDX)
{
	CDialogEx::DoDataExchange(pDX);
	DDX_Text(pDX, IDC_EDIT1, m_target_field);
	DDX_Text(pDX, IDC_EDIT14, m_startField);
	DDX_Text(pDX, IDC_EDIT15, m_endField);
	DDX_Text(pDX, IDC_EDIT16, m_Fieldbinning);
}


BEGIN_MESSAGE_MAP(CMagnet, CDialogEx)
	ON_BN_CLICKED(IDC_CONNECT2, &CMagnet::OnBnClickedConnect2)
	ON_BN_CLICKED(IDC_Go, &CMagnet::OnBnClickedGo)
	ON_BN_CLICKED(IDC_Go2, &CMagnet::OnBnClickedGo2)
	ON_BN_CLICKED(IDC_Go3, &CMagnet::OnBnClickedGo3)
	ON_BN_CLICKED(IDC_Go4, &CMagnet::OnBnClickedGo4)
	ON_EN_CHANGE(IDC_EDIT1, &CMagnet::saveConfigs)
	ON_EN_CHANGE(IDC_EDIT14, &CMagnet::saveConfigs)
	ON_EN_CHANGE(IDC_EDIT15, &CMagnet::saveConfigs)
	ON_EN_CHANGE(IDC_EDIT16, &CMagnet::saveConfigs)
END_MESSAGE_MAP()


// CMagnet message handlers
int CMagnet::calculatePWM(double field, bool up) {
	int add = 0;
	if (up) {
		add = 5;
	}
	double result = 0;
	int index;
	for (index = 0; index < 4; index++) {
		result += std::pow(field, 4 - index) * m_pMagnetParams->simuparams[index + add];
	}
	result += m_pMagnetParams->simuparams[4 + add];
	return  static_cast<int>(result);
}


void CMagnet::OnBnClickedConnect2()
{
	// TODO: Add your control notification handler code here
	if (m_connected) {
		GetParent()->PostMessageW(WM_MAGNET_MSG, 1, 1);
	}
	else {
		GetParent()->PostMessageW(WM_MAGNET_MSG, 1, 0);
	}
	
}

void CMagnet::OnBnClickedGo()
{
	// TODO: Add your control notification handler code here
	saveConfigs();
	GetParent()->PostMessageW(WM_MAGNET_MSG, 1, 2);
}



void CMagnet::OnBnClickedGo2()
{
	// TODO: Add your control notification handler code here
	saveConfigs();
	GetParent()->PostMessageW(WM_MAGNET_MSG, 1, 4);
}
void CMagnet::OnBnClickedGo3()
{
	// TODO: Add your control notification handler code here
	saveConfigs();
	GetParent()->PostMessageW(WM_MAGNET_MSG, 1, 3);
}

void CMagnet::OnBnClickedGo4()
{
	// TODO: Add your control notification handler code here
	saveConfigs();
	GetParent()->PostMessageW(WM_MAGNET_MSG, 1, 5);
}
void CMagnet::MainDlgUpdate(int state) {
	CString str;
	if ((state >= 2) && (state <= 5)) {
		str.Format(L"Current Field (mT): %f", m_pMagnetParams->currentField);
		SetDlgItemText(IDC_STATIC_CURRENT, str);
	}
	switch (state) {
	case 0:
		SetDlgItemText(IDC_CONNECT2, L"Disconnect");
		break;
	case 1:
		SetDlgItemText(IDC_CONNECT2, L"Connect");
		break;

	default:
		break;
	}
	
	return;
}
static CString GetExeDir()
{
	TCHAR path[MAX_PATH] = { 0 };
	GetModuleFileName(nullptr, path, MAX_PATH);

	PathRemoveFileSpec(path);
	return CString(path);
}

void CMagnet::initialize() {
	CString folder = GetExeDir();
	CString filePath = folder + _T("\\magnet_config.txt");

	CStdioFile file;
	if (!file.Open(filePath, CFile::modeRead | CFile::typeText))
	{
		AfxMessageBox(L"No magnet Params config file found.");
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

		if (key == _T("currentField"))
		{
			m_pMagnetParams->currentField = _tstof(value);
		}
		else if (key == _T("targetField"))
		{
			m_pMagnetParams->targetField = _tstof(value);
			m_target_field = _tstof(value);
		}
		else if (key == _T("fields0"))
		{
			m_pMagnetParams->fields[0] = _tstof(value);
			m_startField = _tstof(value);
		}
		else if (key == _T("fields1"))
		{
			m_pMagnetParams->fields[1] = _tstof(value);
			m_endField = _tstof(value);
		}
		else if (key == _T("Fieldbinning"))
		{
			m_pMagnetParams->fields[2] = _ttoi(value);
			m_Fieldbinning = _tstof(value);
		}
	}

	file.Close();
	UpdateData(FALSE);
	return;
}

void CMagnet::saveConfigs() {
	UpdateData(TRUE);
	m_pMagnetParams->fields[0] = m_startField;
	m_pMagnetParams->fields[1] = m_endField;
	m_pMagnetParams->fieldBinning = m_Fieldbinning;
	m_pMagnetParams->targetField = m_target_field;

	CString folder = GetExeDir();
	CString filePath = folder + _T("\\magnet_config.txt");

	CStdioFile file;

	if (file.Open(filePath,
		CFile::modeCreate | CFile::modeWrite | CFile::typeText))
	{
		CString content;

		content.Format(L"currentField=%f"
			L"\ntargetField=%f"
			L"\nfields0=%f"
			L"\nfields1=%f"
			L"\nFieldbinning=%d"
			, m_pMagnetParams->currentField
			, m_pMagnetParams->targetField
			, m_pMagnetParams->fields[0]
			, m_pMagnetParams->fields[1]
			, m_pMagnetParams->fieldBinning
		);
		file.WriteString(content);
		file.Close();
	}
	return;
}

void CMagnet::OnOK() {
	return;
}

void CMagnet::OnCancel() {
	return;
}