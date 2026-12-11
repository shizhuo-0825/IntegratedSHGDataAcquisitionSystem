#pragma once
#include "afxdialogex.h"

struct MontanaParams;
// CMontana dialog

class CMontana : public CDialogEx
{
	DECLARE_DYNAMIC(CMontana)

public:
	CMontana(CWnd* pParent = nullptr);   // standard constructor
	virtual ~CMontana();

// Dialog Data
#ifdef AFX_DESIGN_TIME
	enum { IDD = IDD_CMONTANA };
#endif

protected:
	virtual void DoDataExchange(CDataExchange* pDX);    // DDX/DDV support

	DECLARE_MESSAGE_MAP()
public:
	MontanaParams* m_pMontanaParams;
	float m_target_temperature = 4;
	float m_temp_speed = 10;
	float m_by_temp_interval = 1;
	float m_by_time_interval = 5;
	int m_temp_type = 0;
	//CProgressCtrl m_temp_progress;
	void updateTemp();
	void saveConfigs();
	void loadConfigs();
	void updateProg();
	//float m_dep_start_temp;
	float m_dep_end_temp;
	float m_dep_temp_interval;
	//afx_msg void OnEnChangeEdit3();
	CProgressCtrl m_temp_Progress;
	void OnOK();
	void OnCancel();
};
