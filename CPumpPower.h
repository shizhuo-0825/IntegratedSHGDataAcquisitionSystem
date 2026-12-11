#pragma once
#include "afxdialogex.h"

struct pumpParams;

// CPumpPower dialog

class CPumpPower : public CDialogEx
{
	DECLARE_DYNAMIC(CPumpPower)

public:
	CPumpPower(CWnd* pParent = nullptr);   // standard constructor
	virtual ~CPumpPower();

// Dialog Data
#ifdef AFX_DESIGN_TIME
	enum { IDD = IDD_CPUMP_POW };
#endif
	



protected:
	virtual void DoDataExchange(CDataExchange* pDX);    // DDX/DDV support
	
	DECLARE_MESSAGE_MAP()
public:
	//afx_msg void OnBnClickedButton1();
	float m_min_power;
	float m_min_angle;
	float m_max_power;
	float m_max_angle;
	float m_target_power;
	int m_power_binning;
	float m_power_start;
	float m_power_end;
	void saveConfigs();
	void loadConfigs();
	void updatePosition(int state);
	pumpParams* m_pPumpParams;
	afx_msg void OnBnClickedButton1();
	afx_msg void OnBnClickedButton2();
	double powToAngle(double power, double maxpow, double minpow, double minangle);
	double angleToPow(double angle, double maxpow, double minpow, double minangle);
};
