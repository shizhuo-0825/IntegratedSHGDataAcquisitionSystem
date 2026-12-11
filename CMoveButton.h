#pragma once
#include <afxwin.h>

#define WM_BTN_JOG (WM_USER + 114)
#define WM_BTN_STOP (WM_USER + 514)

class CMoveButton :
    public CButton
{
    DECLARE_DYNAMIC(CMoveButton)

public:
    CMoveButton();
    virtual ~CMoveButton();

protected:
    DECLARE_MESSAGE_MAP()

    afx_msg void OnLButtonDown(UINT nFlags, CPoint point);
    afx_msg void OnLButtonUp(UINT nFlags, CPoint point);

public:
    void SetParameters(const CString& serial, BOOL isConnected, int channel, int direction);

public:
    CString m_serial; // serial number
    BOOL m_isConnected; // connection
    int m_channel = 1;  // channel index
    int m_direction = 1; // +1 forward, -1 reverse
};

