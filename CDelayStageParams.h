#pragma once
#include "afxdialogex.h"
struct delayStageParams;

// CDelayStageParams dialog

class CDelayStageParams : public CDialogEx
{
	DECLARE_DYNAMIC(CDelayStageParams)

public:
	CDelayStageParams(CWnd* pParent = nullptr);   // standard constructor
	virtual ~CDelayStageParams();

// Dialog Data
#ifdef AFX_DESIGN_TIME
	enum { IDD = IDD_DELAY };
#endif

protected:
	virtual void DoDataExchange(CDataExchange* pDX);    // DDX/DDV support

	DECLARE_MESSAGE_MAP()
public:
	int m_enable_mm_unit;
	float m_target_position;
	float m_start_position;
	float m_end_position;
	float m_interval_position;
	delayStageParams* m_pDelayStageParams;
	afx_msg void unitChange();
	void saveConfigs(bool common);
	void loadConfigs();
	void OnOK();
	void OnCancel();
	afx_msg void OnBnClickedButton1();
	void UpdatePositions();
	afx_msg void OnBnClickedButton2();
	afx_msg void OnBnClickedButton3();
};
