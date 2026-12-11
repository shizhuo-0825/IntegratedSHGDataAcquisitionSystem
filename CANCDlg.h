#pragma once
#include "afxdialogex.h"
#include "CANC300COM.h"

// CANCDlg dialog

class CANCDlg : public CDialogEx
{
	DECLARE_DYNAMIC(CANCDlg)

public:
	CANCDlg(CWnd* pParent = nullptr);   // standard constructor
	virtual ~CANCDlg();

// Dialog Data
#ifdef AFX_DESIGN_TIME
	enum { IDD = IDD_CANCDlg };
#endif

protected:
	virtual void DoDataExchange(CDataExchange* pDX);    // DDX/DDV support

	DECLARE_MESSAGE_MAP()
public:
	afx_msg void OnBnClickedOk();
	double m_anc_volt_edit1;
	double m_anc_volt_edit2;
	double m_anc_volt_edit3;
	double m_anc_volt_edit4;
	double m_anc_volt_edit5;
	double m_anc_freq_edit1;
	double m_anc_freq_edit2;
	double m_anc_freq_edit3;
	double m_anc_freq_edit4;
	double m_anc_freq_edit5;
	afx_msg void OnBnClickedButton11();
	afx_msg void OnBnClickedButton10();

public:
	CANCDlg(CANC300COM& anc, CWnd* pParent = nullptr);

private:
	CANC300COM& m_anc;
};
