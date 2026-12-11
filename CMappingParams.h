#pragma once
#include "afxdialogex.h"

struct MappingParams;
// CMappingParams dialog

class CMappingParams : public CDialogEx
{
	DECLARE_DYNAMIC(CMappingParams)

public:
	CMappingParams(CWnd* pParent = nullptr);   // standard constructor
	virtual ~CMappingParams();

// Dialog Data
#ifdef AFX_DESIGN_TIME
	enum { IDD = IDD_CMAPPINGPARAMS };
#endif

protected:
	virtual void DoDataExchange(CDataExchange* pDX);    // DDX/DDV support

	DECLARE_MESSAGE_MAP()
public:
	BOOL m_travel_range_x_radio;
	BOOL m_step_length_x_radio;
	BOOL m_step_number_x_radio;
	BOOL m_follow_y_axis_enable;
	int m_travel_range_x_edit;
	int m_step_length_x_edit;
	int m_step_number_x_edit;
	BOOL m_travel_range_y_radio;
	BOOL m_step_length_y_radio;
	BOOL m_step_number_y_radio;
	BOOL m_follow_x_axis_enable;
	int m_travel_range_y_edit;
	int m_step_length_y_edit;
	int m_step_number_y_edit;
	MappingParams* m_pMappingParams;
	afx_msg void OnBnClickedButton1();
	BOOL m_enable_acq;
	BOOL m_enable_mov;


	bool SaveMappingParams(const MappingParams& params);
	void LoadMappingPageParams();
	int m_backward_length_x;
	int m_backward_length_y;
	CString m_mapping_index;
};
