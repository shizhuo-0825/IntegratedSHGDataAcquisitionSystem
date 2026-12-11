#pragma once
#include "afxdialogex.h"
struct BeamStabilizerParams;

// CBeamStabilizerParams dialog

class CBeamStabilizerParams : public CDialogEx
{
	DECLARE_DYNAMIC(CBeamStabilizerParams)

public:
	CBeamStabilizerParams(CWnd* pParent = nullptr);   // standard constructor
	virtual ~CBeamStabilizerParams();

// Dialog Data
#ifdef AFX_DESIGN_TIME
	enum { IDD = IDD_CBEAMSTABILIZERPARAMS };
#endif

protected:
	virtual void DoDataExchange(CDataExchange* pDX);    // DDX/DDV support

	DECLARE_MESSAGE_MAP()
public:
	CComboBox m_camera_index;
	CComboBox m_axis_x_index;
	CComboBox m_axis_y_index;
	CComboBox m_KIM_serials;
	float m_camera_contrast;
	int m_exposure;
	float m_max_stabilization_range;
	float m_min_stabilization_range;
	int m_internal_iteration;
	float m_directive_time;
	float m_integration_time;
	BOOL m_enable_perf_mode;
	int m_axis_x_frequency;
	int m_axis_x_voltage;
	int m_axis_y_frequency;
	int m_axis_y_voltage;

	BeamStabilizerParams* m_pBeamStabilizerParams;

	void InitializeStabilizerParamsPage();
	void SaveParamsToFile();
	afx_msg void OnBnClickedOk2();
	afx_msg void OnBnClickedOk();
};
