// CMainDlg.cpp : implementation file
//

#include "pch.h"
#include "beamStabilizer.h"
#include "beamStabilizerDlg.h"
#include "CAndorCtrl.h"
#include "afxdialogex.h"
#include "CMainDlg.h"
#include "CANCDlg.h"
#include "CANC300COM.h"
#include "CMontanaDlg.h"
#include "ATMCD32D.H"


// CMainDlg dialog

IMPLEMENT_DYNAMIC(CMainDlg, CDialogEx)

CMainDlg::CMainDlg(CWnd* pParent /*=nullptr*/)
	: CDialogEx(IDD_CMainDlg, pParent)
    , m_nTempTimerID(0)
    , m_nCurrentTemp(0)
    , m_nTempStatus(0)
    , m_andor_temp_edit(-90)
    , m_bConnected(false)
    , m_hCom(INVALID_HANDLE_VALUE)
{

}

CMainDlg::~CMainDlg()
{
}

void CMainDlg::DoDataExchange(CDataExchange* pDX)
{
    CDialogEx::DoDataExchange(pDX);
    DDX_Text(pDX, IDC_EDIT2, m_andor_temp_edit);
    DDX_Control(pDX, IDC_COMBO1, m_comboCom);
}


BEGIN_MESSAGE_MAP(CMainDlg, CDialogEx)
    ON_WM_TIMER()
    ON_WM_DESTROY()
	ON_BN_CLICKED(IDC_BUTTONBS, &CMainDlg::OnBnClickedButtonbs)
	ON_BN_CLICKED(IDC_OPENANDOR_BTN, &CMainDlg::OnBnClickedOpenandorBtn)
    ON_BN_CLICKED(IDC_ANDORCOOLING_BTN, &CMainDlg::OnBnClickedAndorcoolingBtn)
    ON_BN_CLICKED(IDC_ANDORCOOLING_BTN2, &CMainDlg::OnBnClickedAndorcoolingBtn2)
    ON_BN_CLICKED(IDC_OPENANDOR_BTN2, &CMainDlg::OnBnClickedOpenandorBtn2)
    ON_BN_CLICKED(IDC_OPENANDOR_BTN3, &CMainDlg::OnBnClickedOpenandorBtn3)
    ON_BN_CLICKED(IDC_BUTTON1, &CMainDlg::OnBnClickedButton1)
END_MESSAGE_MAP()

static CString GetExeDir()
{
    TCHAR path[MAX_PATH] = { 0 };
    GetModuleFileName(nullptr, path, MAX_PATH);

    PathRemoveFileSpec(path);
    return CString(path);
}
// CAndorCtrl message handlers
BOOL CMainDlg::OnInitDialog()
{
    //AfxMessageBox(L"Start Initialize");
    CDialogEx::OnInitDialog();
    CString dllDir = GetExeDir() + _T("\\atmcd64d.dll");
    CStringA dllDirA(dllDir);
    // -------------------------
    // Initialize Andor SDK
    char* p = dllDirA.GetBuffer();
    int ret = ::Initialize(p);
    dllDirA.ReleaseBuffer();
    if (ret != DRV_SUCCESS)
    {
        AfxMessageBox(L"Failed to Initialze Andor SDK");
    }
    else
    {
        //SetTimer(1, 1000, NULL);
        m_nTempTimerID = SetTimer(1, 1000, NULL);
        if (m_nTempTimerID == 0)
        {
            AfxMessageBox(L"Failed to start Andor temperature timer");
        }
    }
    
    ScanComPorts();

    // Select the second one
    if (m_comboCom.GetCount() > 0)
        m_comboCom.SetCurSel(0);

    SetDlgItemText(IDC_BUTTON1, L"Connect");
    return TRUE;  //
}

void CMainDlg::OnTimer(UINT_PTR nIDEvent)
{
    if (nIDEvent == m_nTempTimerID)
    {
        float cur_temp;
        // get temperature and status
        m_nTempStatus = GetTemperatureF(&cur_temp);
        m_nCurrentTemp.store(cur_temp);

        // Renew Static Text
        CString text;
        text.Format(L"Temp: %.2f ¡æ", cur_temp);

        switch (m_nTempStatus)
        {
        case DRV_TEMP_STABILIZED:        text += L" (Stable)"; break;
        case DRV_TEMP_NOT_REACHED:       text += L" (Cooling)"; break;
        case DRV_TEMP_DRIFT:             text += L" (Drift)"; break;
        case DRV_TEMP_NOT_STABILIZED:    text += L" (Unstable)"; break;
        default:                         text += L" (Unknown)"; break;
        }

        SetDlgItemText(IDC_STATIC_ANDOR_TEMP, text);
    }

    CDialogEx::OnTimer(nIDEvent);
}

// -------------------------
// OnDestroy
// -------------------------
void CMainDlg::OnDestroy()
{
    SetFanMode((int)2);
    if (m_nTempTimerID != 0)
    {
        KillTimer(m_nTempTimerID);
        m_nTempTimerID = 0;
    }
    CDialogEx::OnDestroy();
}

// CMainDlg message handlers

void CMainDlg::OnBnClickedButtonbs()
{
	// TODO: Add your control notification handler code here
	CbeamStabilizerDlg* pDlg = new CbeamStabilizerDlg(this);
	pDlg->Create(IDD_BEAMSTABILIZER_DIALOG, this);
	pDlg->ShowWindow(SW_SHOW);
}

void CMainDlg::OnBnClickedOpenandorBtn()
{
	// TODO: Add your control notification handler code here
	CAndorCtrl* pDlg = new CAndorCtrl(this);
	pDlg->Create(IDD_CAndorCtrl, this);
	pDlg->ShowWindow(SW_SHOW);
}

void CMainDlg::OnBnClickedAndorcoolingBtn()
{
    // TODO: Add your control notification handler code here
    UpdateData(TRUE);
    int ret = SetTemperature((int)(m_andor_temp_edit - 5));
    if (ret != DRV_SUCCESS)
    {
        AfxMessageBox(L"Failed to set target temperature");
    }
    Sleep(50);
    ret = SetFanMode((int)0);
    if (ret != DRV_SUCCESS)
    {
        AfxMessageBox(L"Failed to set fan mode");
    }
    Sleep(50);
    ret = CoolerON();  // SDK Æô¶¯ÖÆÀä
    if (ret != DRV_SUCCESS)
        AfxMessageBox(L"Failed to start cooling");
    //SetTemperature((int)m_andor_temp_edit);
}

void CMainDlg::OnBnClickedAndorcoolingBtn2()
{
    // TODO: Add your control notification handler code here
    
    int ret = CoolerOFF();  // SDK Í£Ö¹ÖÆÀä
    if (ret != DRV_SUCCESS)
        AfxMessageBox(L"Failed to stop cooling");
}

void CMainDlg::OnBnClickedOpenandorBtn2()
{
    // TODO: Add your control notification handler code here
    CANCDlg* pDlg = new CANCDlg(m_anc, this);
    pDlg->Create(IDD_CANCDlg, this);
    pDlg->ShowWindow(SW_SHOW);

}

void CMainDlg::OnBnClickedOpenandorBtn3()
{
    // TODO: Add your control notification handler code here
    CMontanaDlg* pDlg = new CMontanaDlg(this);
    pDlg->Create(IDD_CMontanaDlg, this);
    pDlg->ShowWindow(SW_SHOW);
}

void CMainDlg::ScanComPorts()
{
    m_comboCom.ResetContent();

    for (int i = 1; i <= 32; ++i)
    {
        CString portName;
        portName.Format(L"COM%d", i);

        CString fullName;
        fullName.Format(L"\\\\.\\COM%d", i);

        HANDLE h = CreateFile(
            fullName,
            GENERIC_READ | GENERIC_WRITE,
            0,
            NULL,
            OPEN_EXISTING,
            0,
            NULL);

        if (h != INVALID_HANDLE_VALUE)
        {
            m_comboCom.AddString(portName);
            CloseHandle(h);
        }
    }
}



bool CMainDlg::OpenSelectedCom()
{
    int sel = m_comboCom.GetCurSel();
    if (sel == CB_ERR)
        return false;

    CString port;
    m_comboCom.GetLBText(sel, port);

    CString fullPort;
    fullPort.Format(L"\\\\.\\%s", port.GetString());

    

    m_hCom = CreateFile(
        fullPort,
        GENERIC_READ | GENERIC_WRITE,
        0,
        NULL,
        OPEN_EXISTING,
        0,
        NULL);

    if (m_hCom == INVALID_HANDLE_VALUE)
        return false;

    // set port params
    DCB dcb = { 0 };
    dcb.DCBlength = sizeof(DCB);
    GetCommState(m_hCom, &dcb);

    dcb.BaudRate = CBR_115200;
    dcb.ByteSize = 8;
    dcb.Parity = NOPARITY;
    dcb.StopBits = ONESTOPBIT;

    SetCommState(m_hCom, &dcb);

    if (m_anc.Open(5))
    {
        AfxMessageBox(L"Connected");
    }

    return true;
}

void CMainDlg::CloseCom()
{
    if (m_hCom != INVALID_HANDLE_VALUE)
    {
        CloseHandle(m_hCom);
        m_hCom = INVALID_HANDLE_VALUE;
    }
}

void CMainDlg::OnBnClickedButton1()
{
    // TODO: Add your control notification handler code here
    if (!m_bConnected)
    {
        // Connect
        if (!OpenSelectedCom())
        {
            AfxMessageBox(L"Failed to open COM port");
            return;
        }

        m_bConnected = true;
        SetDlgItemText(IDC_BUTTON1, L"Disconnect");
    }
    else
    {
        // Disconnect
        CloseCom();

        m_bConnected = false;
        SetDlgItemText(IDC_BUTTON1, L"Connect");
    }
}

