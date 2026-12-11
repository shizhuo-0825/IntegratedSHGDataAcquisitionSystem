#pragma once
#include "afxdialogex.h"


struct LINMotorParams;

// CLINMotorParams dialog

class CLINMotorParams : public CDialogEx
{
	DECLARE_DYNAMIC(CLINMotorParams)

public:
	CLINMotorParams(CWnd* pParent = nullptr);   // standard constructor
	virtual ~CLINMotorParams();

// Dialog Data
#ifdef AFX_DESIGN_TIME
	enum { IDD = IDD_CLINPARAMS };
#endif

protected:
	virtual void DoDataExchange(CDataExchange* pDX);    // DDX/DDV support

	DECLARE_MESSAGE_MAP()
public:
	afx_msg void OnBnClickedSaveLINParams();
	int m_running_current;
	int m_step_size;
	int m_velocity;
	int m_acceleration;
	int m_step_length;
	LINMotorParams* m_pLINMotorParams;
	afx_msg void OnBnClickedOk();
	void InitializeLinMotorParams();
};
