#pragma once
#include "afxdialogex.h"
#include "pSHGParams.h"
#include "CPolarizationSelection.h"
//#include "polarizationSelection.h"
struct PSHGParams;

// CPSHGParams dialog

class CPSHGParams : public CDialogEx
{
	DECLARE_DYNAMIC(CPSHGParams)

public:
	CPSHGParams(CWnd* pParent = nullptr);   // standard constructor
	virtual ~CPSHGParams();

// Dialog Data
#ifdef AFX_DESIGN_TIME
	enum { IDD = IDD_CPSHG };
#endif

protected:
	virtual void DoDataExchange(CDataExchange* pDX);    // DDX/DDV support
	
	DECLARE_MESSAGE_MAP()
public:
	PSHGParams* m_pPSHGParams;
	double m_pol_position_deg;
	double m_ana_position_deg;
	int m_pol_enable_ccwise;
	int m_ana_enable_ccwise;
	int m_angle_binning;
	int m_iteration;
	int m_hot_spot_size;
	afx_msg void OnBnClickedButton1();
	void saveConfigs();
	void loadConfigs();
	void updatePosition();
	BOOL m_calibrate;
	BOOL m_enable_process_calibrate;
	double m_wavelength;
	int m_measurement_mode;
	int m_calibrate_roi;
	void OnOK();
	void OnCancel();
	afx_msg void OnBnClickedButton2();
	CPolarizationSelection* m_pagePolarSelect;
	int m_measurement_state;
	void updateStatus(int status);
};
