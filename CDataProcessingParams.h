#pragma once
#include "afxdialogex.h"

struct DataParams;
// CDataProcessingParams dialog

class CDataProcessingParams : public CDialogEx
{
	DECLARE_DYNAMIC(CDataProcessingParams)

public:
	CDataProcessingParams(CWnd* pParent = nullptr);   // standard constructor
	virtual ~CDataProcessingParams();

// Dialog Data
#ifdef AFX_DESIGN_TIME
	enum { IDD = IDD_CDATAPROCESSING };
#endif

protected:
	virtual void DoDataExchange(CDataExchange* pDX);    // DDX/DDV support
	void OnOK();
	void OnCancel();
	DECLARE_MESSAGE_MAP()
public:
	BOOL m_enable_calibration;
	BOOL m_enable_horizontal_flip;
	BOOL m_enable_vertical_flip;
	BOOL m_enable_subpixel;
	float m_weak_peak_ratio;
	float bandwidth;
	float m_noise_remove_threshold;
	float noise_level;
	float m_angle_interval;
	int m_hot_spot_size;
	
	DataParams* m_pDataParams;
	afx_msg void OnBnClickedButton78();
	BOOL savePlotConfigs();
	void loadPlotConfigs();
	double m_hotspot_threshold;
};
