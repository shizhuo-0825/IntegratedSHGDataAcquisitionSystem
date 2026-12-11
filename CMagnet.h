#pragma once
#include "afxdialogex.h"



struct MagnetParams;

// CMagnet dialog

class CMagnet : public CDialogEx
{
	DECLARE_DYNAMIC(CMagnet)

public:
	CMagnet(CWnd* pParent = nullptr);   // standard constructor
	virtual ~CMagnet();

// Dialog Data
#ifdef AFX_DESIGN_TIME
	enum { IDD = IDD_CMAGNET };
#endif

protected:
	virtual void DoDataExchange(CDataExchange* pDX);    // DDX/DDV support

	DECLARE_MESSAGE_MAP()
public:
	// Initialize: To max;
	// Move to (up and down auto);
	int calculatePWM(double field, bool up);
	MagnetParams* m_pMagnetParams;
	afx_msg void OnBnClickedConnect2();
	void MainDlgUpdate(int state);
	bool m_connected;
	afx_msg void OnBnClickedGo();
	afx_msg void OnBnClickedGo2();
	double m_target_field;
	double m_startField;
	double m_endField;
	int m_Fieldbinning;
	afx_msg void OnBnClickedGo3();
	afx_msg void OnBnClickedGo4();

	void saveConfigs();
	void initialize();

	void OnOK();
	void OnCancel();
};
