#pragma once
#include "afxdialogex.h"
struct AndorParams;

// CAndorParams dialog

class CAndorParams : public CDialogEx
{
	DECLARE_DYNAMIC(CAndorParams)

public:
	CAndorParams(CWnd* pParent = nullptr);   // standard constructor
	virtual ~CAndorParams();

// Dialog Data
#ifdef AFX_DESIGN_TIME
	enum { IDD = IDD_ANDOR_PARAMS };
#endif

protected:
	virtual void DoDataExchange(CDataExchange* pDX);    // DDX/DDV support

	DECLARE_MESSAGE_MAP()
public:
	double m_exposure_time;
	int m_emgain;
	CComboBox m_binning;
	//CComboBox m_roi;
	CComboBox m_preamplifier_gain;
	CComboBox m_shift_speed;
	CComboBox m_readout_rate;
	AndorParams* m_pAndorParams;
	void InitializeAndorConfigs();
	void SaveAndorConfigsToFile();
	BOOL m_enable_preview;
	int m_set_roi = 1;
	BOOL m_enable_roi;
	void OnOK();
	void OnCancel();
	void OnChangeEdit();
};
