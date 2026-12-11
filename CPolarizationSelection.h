#pragma once
#include "afxdialogex.h"


// CPolarizationSelection dialog

class CPolarizationSelection : public CDialogEx
{
	DECLARE_DYNAMIC(CPolarizationSelection)

public:
	CPolarizationSelection(CWnd* pParent = nullptr);   // standard constructor
	virtual ~CPolarizationSelection();

// Dialog Data
#ifdef AFX_DESIGN_TIME
	enum { IDD = IDD_SETPANGLES };
#endif

	void Initialize(bool enable_co);

protected:
	virtual void DoDataExchange(CDataExchange* pDX);    // DDX/DDV support

	DECLARE_MESSAGE_MAP()
public:
	CListBox m_candi_list;
	afx_msg void OnBnClickedButton1();
	CListBox m_select_list;
	afx_msg void OnBnClickedButton2();
	afx_msg void OnBnClickedButton3();
	afx_msg void OnBnClickedButton4();
	bool m_state = false;
	afx_msg void OnBnClickedButton5();
	afx_msg void OnBnClickedOk();
};
