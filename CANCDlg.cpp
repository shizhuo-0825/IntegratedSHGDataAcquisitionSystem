// CANCDlg.cpp : implementation file
//

#include "pch.h"
#include "beamStabilizer.h"
#include "afxdialogex.h"
#include "CANCDlg.h"


// CANCDlg dialog

IMPLEMENT_DYNAMIC(CANCDlg, CDialogEx)

CANCDlg::CANCDlg(CANC300COM& anc, CWnd* pParent /*=nullptr*/)
	: CDialogEx(IDD_CANCDlg, pParent)
	, m_anc_volt_edit1(0)
	, m_anc_volt_edit2(0)
	, m_anc_volt_edit3(0)
	, m_anc_volt_edit4(0)
	, m_anc_volt_edit5(0)
	, m_anc_freq_edit1(0)
	, m_anc_freq_edit2(0)
	, m_anc_freq_edit3(0)
	, m_anc_freq_edit4(0)
	, m_anc_freq_edit5(0)
	, m_anc(anc)
{
}

CANCDlg::~CANCDlg()
{
}

void CANCDlg::DoDataExchange(CDataExchange* pDX)
{
	CDialogEx::DoDataExchange(pDX);
	DDX_Text(pDX, IDC_ANC_VOLTAGE_EDIT1, m_anc_volt_edit1);
	DDX_Text(pDX, IDC_ANC_VOLTAGE_EDIT2, m_anc_volt_edit2);
	DDX_Text(pDX, IDC_ANC_VOLTAGE_EDIT3, m_anc_volt_edit3);
	DDX_Text(pDX, IDC_ANC_VOLTAGE_EDIT4, m_anc_volt_edit4);
	DDX_Text(pDX, IDC_ANC_VOLTAGE_EDIT5, m_anc_volt_edit5);
	DDX_Text(pDX, IDC_ANC_FREQUENCY_EDIT1, m_anc_freq_edit1);
	DDX_Text(pDX, IDC_ANC_FREQUENCY_EDIT2, m_anc_freq_edit2);
	DDX_Text(pDX, IDC_ANC_FREQUENCY_EDIT3, m_anc_freq_edit3);
	DDX_Text(pDX, IDC_ANC_FREQUENCY_EDIT4, m_anc_freq_edit4);
	DDX_Text(pDX, IDC_ANC_FREQUENCY_EDIT5, m_anc_freq_edit5);
}


BEGIN_MESSAGE_MAP(CANCDlg, CDialogEx)
	ON_BN_CLICKED(IDOK, &CANCDlg::OnBnClickedOk)
	ON_BN_CLICKED(IDC_BUTTON11, &CANCDlg::OnBnClickedButton11)
	ON_BN_CLICKED(IDC_BUTTON10, &CANCDlg::OnBnClickedButton10)
END_MESSAGE_MAP()


// CANCDlg message handlers

void CANCDlg::OnBnClickedOk()
{
	// TODO: Add your control notification handler code here
	CDialogEx::OnOK();
}

void CANCDlg::OnBnClickedButton11()
{
	// TODO: Add your control notification handler code here
}

void CANCDlg::OnBnClickedButton10()
{
	// TODO: Add your control notification handler code here
	if (!m_anc.IsOpen())
	{
		AfxMessageBox(_T("ANC300 COM not opened"));
		return;
	}

	float cap = m_anc.GetCapacitance(1);  // measure the first axis
	if (cap >= 0)
	{
		CString str;
		str.Format(_T("Capacitance: %.2f pF"), cap);
		SetDlgItemText(IDC_ANC_CAPACITY_STATIC1, str);
	}
	else
	{
		AfxMessageBox(_T("Failed to measuring"));
	}
}
