#pragma once
#include "afxdialogex.h"


// CAndorCtrl dialog

class CAndorCtrl : public CDialogEx
{
	DECLARE_DYNAMIC(CAndorCtrl)

public:
	CAndorCtrl(CWnd* pParent = nullptr);   // standard constructor
	virtual ~CAndorCtrl();

// Dialog Data
#ifdef AFX_DESIGN_TIME
	enum { IDD = IDD_CAndorCtrl };
#endif

protected:
	virtual void DoDataExchange(CDataExchange* pDX);    // DDX/DDV support

	DECLARE_MESSAGE_MAP()

public:
	virtual BOOL OnInitDialog();      // initialize the dialog


};
