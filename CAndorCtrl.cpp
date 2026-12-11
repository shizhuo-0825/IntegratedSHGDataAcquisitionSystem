// CAndorCtrl.cpp : implementation file
//

#include "pch.h"
#include "beamStabilizer.h"
#include "afxdialogex.h"
#include "CAndorCtrl.h"
#include "ATMCD32D.H"

// CAndorCtrl dialog

IMPLEMENT_DYNAMIC(CAndorCtrl, CDialogEx)

CAndorCtrl::CAndorCtrl(CWnd* pParent /*=nullptr*/)
	: CDialogEx(IDD_CAndorCtrl, pParent)
{

}

CAndorCtrl::~CAndorCtrl()
{
}

void CAndorCtrl::DoDataExchange(CDataExchange* pDX)
{
	CDialogEx::DoDataExchange(pDX);
}


BEGIN_MESSAGE_MAP(CAndorCtrl, CDialogEx)
END_MESSAGE_MAP()

// get exe dir
static CString GetExeDir()
{
    TCHAR path[MAX_PATH] = { 0 };
    GetModuleFileName(nullptr, path, MAX_PATH);

    PathRemoveFileSpec(path);
    return CString(path);
}

// CAndorCtrl message handlers
BOOL CAndorCtrl::OnInitDialog()
{
    CDialogEx::OnInitDialog();



    return TRUE;  //
}
