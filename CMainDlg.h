#pragma once
#include "afxdialogex.h"
#include "CANCDlg.h"


// CMainDlg dialog

class CMainDlg : public CDialogEx
{
	DECLARE_DYNAMIC(CMainDlg)

public:
	CMainDlg(CWnd* pParent = nullptr);   // standard constructor
	virtual ~CMainDlg();

// Dialog Data
#ifdef AFX_DESIGN_TIME
	enum { IDD = IDD_CMainDlg };
#endif

protected:
	virtual void DoDataExchange(CDataExchange* pDX);    // DDX/DDV support

	DECLARE_MESSAGE_MAP()
public:
	virtual BOOL OnInitDialog();      // initialize the dialog
	afx_msg void OnBnClickedButtonbs();
	afx_msg void OnBnClickedOpenandorBtn();
	afx_msg void OnTimer(UINT_PTR nIDEvent);
	afx_msg void OnDestroy();                           // destroy the window

private:
	UINT_PTR m_nTempTimerID;                           // Timer ID
	std::atomic <float> m_nCurrentTemp;                                // temperature cache
	unsigned int m_nTempStatus;                        // current temperature cache

public:
	// Temperature Socket
	int GetCurrentTemp() const { return m_nCurrentTemp; }
	unsigned int GetTempStatus() const { return m_nTempStatus; }
	afx_msg void OnBnClickedAndorcoolingBtn();
	afx_msg void OnBnClickedAndorcoolingBtn2();
	// Target cooling temperature for Andor EMCCD
	int m_andor_temp_edit;
	afx_msg void OnBnClickedOpenandorBtn2();
	afx_msg void OnBnClickedOpenandorBtn3();
	CComboBox m_comboCom;
	bool   m_bConnected;
	HANDLE m_hCom;

private:
	void ScanComPorts();              // 
	bool OpenSelectedCom();            // 
	void CloseCom();                   // 
public:
	afx_msg void OnBnClickedButton1();
	CANC300COM m_anc;
};
