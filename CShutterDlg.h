#pragma once
#include "afxdialogex.h"


// CShutterDlg dialog

class CShutterDlg : public CDialogEx
{
	DECLARE_DYNAMIC(CShutterDlg)

public:
	CShutterDlg(CWnd* pParent = nullptr);   // standard constructor
	virtual ~CShutterDlg();

// Dialog Data
#ifdef AFX_DESIGN_TIME
	enum { IDD = IDD_CShutterDlg };
#endif

protected:
	virtual void DoDataExchange(CDataExchange* pDX);    // DDX/DDV support

	DECLARE_MESSAGE_MAP()
};
