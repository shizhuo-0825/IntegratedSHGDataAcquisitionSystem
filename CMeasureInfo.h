#pragma once
#include "afxdialogex.h"

struct MeasureInfo;
// CMeasureInfo dialog

class CMeasureInfo : public CDialogEx
{
	DECLARE_DYNAMIC(CMeasureInfo)

public:
	CMeasureInfo(CWnd* pParent = nullptr);   // standard constructor
	virtual ~CMeasureInfo();

// Dialog Data
#ifdef AFX_DESIGN_TIME
	enum { IDD = IDD_CMEASUREINFO };
#endif

protected:
	virtual void DoDataExchange(CDataExchange* pDX);    // DDX/DDV support
	void OnOK();
	void OnCancel();
	DECLARE_MESSAGE_MAP()
public:
	CString m_material_name;
	CString m_user_name;
	float m_power;
	CString m_spot_index;
	float m_temperature;
	afx_msg void OnBnClickedButton81();
	MeasureInfo* m_pMeasureInfo;
	CComboBox m_output_polarization;
	CComboBox m_input_polarization;

	void loadConfigs();
	double m_wavelength;
	BOOL m_manually_save_data;
	afx_msg void OnBnClickedButton95();
	int m_meas_type;
	BOOL m_time_resolved;
	BOOL m_temperature_dependence;
	int m_pump_type;
	BOOL m_magnetic_dependence;
	double m_pump_wavelength;
	CListCtrl m_status_List;
	CImageList m_status_image_List;

	void ListControlMode();
	float m_pump_pol;
	float m_pump_power;
	void updatePump();
	BOOL m_loop;
	double m_wait;
	BOOL m_enable_wait;
};
