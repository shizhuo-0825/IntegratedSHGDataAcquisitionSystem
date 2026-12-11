// CLINMotorParams.cpp : implementation file
//

#include "pch.h"
#include "beamStabilizer.h"
#include "afxdialogex.h"
#include "CLINMotorParams.h"
#include "LINMotorParams.h"

// CLINMotorParams dialog

IMPLEMENT_DYNAMIC(CLINMotorParams, CDialogEx)

CLINMotorParams::CLINMotorParams(CWnd* pParent /*=nullptr*/)
	: CDialogEx(IDD_CLINPARAMS, pParent)
	, m_running_current(70)
	, m_step_size(2)
	, m_velocity(2500)
	, m_acceleration(5)
	, m_step_length(1)
{

}

CLINMotorParams::~CLINMotorParams()
{
}

void CLINMotorParams::DoDataExchange(CDataExchange* pDX)
{
	CDialogEx::DoDataExchange(pDX);
	DDX_Text(pDX, IDC_EDIT1, m_running_current);
	DDX_Text(pDX, IDC_EDIT22, m_step_size);
	DDX_Text(pDX, IDC_EDIT50, m_velocity);
	DDX_Text(pDX, IDC_EDIT56, m_acceleration);
	DDX_Text(pDX, IDC_EDIT58, m_step_length);
}


BEGIN_MESSAGE_MAP(CLINMotorParams, CDialogEx)
	ON_BN_CLICKED(IDC_BUTTON1, &CLINMotorParams::OnBnClickedSaveLINParams)
	ON_BN_CLICKED(IDOK, &CLINMotorParams::OnBnClickedOk)
END_MESSAGE_MAP()

static CString GetExeDir()
{
	TCHAR path[MAX_PATH] = { 0 };
	GetModuleFileName(nullptr, path, MAX_PATH);

	PathRemoveFileSpec(path);
	return CString(path);
}
// CLINMotorParams message handlers

void CLINMotorParams::OnBnClickedSaveLINParams()
{
	// TODO: Add your control notification handler code here
	UpdateData(TRUE);
	m_pLINMotorParams->velocity = m_velocity;
	m_pLINMotorParams->acceleration = m_acceleration;
	m_pLINMotorParams->running_current = m_running_current;
	m_pLINMotorParams->step_size = m_step_size;
	m_pLINMotorParams->step_length = m_step_length;
	CString folder = GetExeDir();
	CString filePath = folder + _T("\\linmotor_config.txt");

	CStdioFile file;

	if (file.Open(filePath,
		CFile::modeCreate | CFile::modeWrite | CFile::typeText))
	{
		CString content;
		content.Format(_T("velocity=%d\nacceleration=%d\nrunning_current=%d\nstep_size=%d\nstep_length=%d"),
			m_velocity,
			m_acceleration,
			m_running_current,
			m_step_size,
			m_step_length);
		file.WriteString(content);
		file.Close();
	}
}

void CLINMotorParams::InitializeLinMotorParams() {
	
	m_velocity = m_pLINMotorParams->velocity;
	m_acceleration = m_pLINMotorParams->acceleration;
	m_running_current = m_pLINMotorParams->running_current;
	m_step_size = m_pLINMotorParams->step_size;
	m_step_length = m_pLINMotorParams->step_length;
	UpdateData(FALSE);
}

void CLINMotorParams::OnBnClickedOk()
{
	// TODO: Add your control notification handler code here
	OnBnClickedSaveLINParams();
	CDialogEx::OnOK();
}

