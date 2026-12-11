#pragma once
#include "afxdialogex.h"
struct lockinParams;

// CLockin dialog

class CLockin : public CDialogEx
{
	DECLARE_DYNAMIC(CLockin)

public:
	CLockin(CWnd* pParent = nullptr);   // standard constructor
	virtual ~CLockin();

// Dialog Data
#ifdef AFX_DESIGN_TIME
	enum { IDD = IDD_CLOCKIN };
#endif
	lockinParams* m_pLockinParams;

	void saveConfigs();
	void loadConfigs();
	void initialize();
	void updateValue();
	void OnOK();
	void OnCancel();
protected:
	virtual void DoDataExchange(CDataExchange* pDX);    // DDX/DDV support

	DECLARE_MESSAGE_MAP()
public:
	CComboBox m_time_const_combo;
	CComboBox m_sens_combo;
	int m_comport;
};
