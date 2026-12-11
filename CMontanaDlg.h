#pragma once
#include "afxdialogex.h"


// CMontanaDlg dialog

class CMontanaDlg : public CDialogEx
{
	DECLARE_DYNAMIC(CMontanaDlg)

public:
	CMontanaDlg(CWnd* pParent = nullptr);   // standard constructor
	virtual ~CMontanaDlg();

// Dialog Data
#ifdef AFX_DESIGN_TIME
	enum { IDD = IDD_CMontanaDlg };
#endif

protected:
	virtual void DoDataExchange(CDataExchange* pDX);    // DDX/DDV support

	DECLARE_MESSAGE_MAP()
};
