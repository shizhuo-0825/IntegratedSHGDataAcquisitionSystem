#pragma once
#include "afxdialogex.h"
struct pumpParams;

// CPumpPol dialog

class CPumpPol : public CDialogEx
{
	DECLARE_DYNAMIC(CPumpPol)

public:
	CPumpPol(CWnd* pParent = nullptr);   // standard constructor
	virtual ~CPumpPol();

// Dialog Data
#ifdef AFX_DESIGN_TIME
	enum { IDD = IDD_CPUMP_POL };
#endif

protected:
	virtual void DoDataExchange(CDataExchange* pDX);    // DDX/DDV support

	DECLARE_MESSAGE_MAP()
public:
	//afx_msg void OnBnClickedButton1();
	pumpParams* m_pPumpParams;
	float m_target_pol;
	float m_start_pol;
	float m_end_pol;
	int m_angle_binning;
	BOOL m_enable_full_round;
	void saveConfigs();
	void loadConfigs();
	void updatePosition(int state);
};
