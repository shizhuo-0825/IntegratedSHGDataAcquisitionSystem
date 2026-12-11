#pragma once
#include <afxwin.h>

#define WM_ANC_BTN_JOG (WM_USER + 1919)
#define WM_ANC_BTN_STOP (WM_USER + 9810)

class CANC300MoveBtn :
    public CButton
{
    DECLARE_DYNAMIC(CANC300MoveBtn, CButton)
protected:
    DECLARE_MESSAGE_MAP()

    afx_msg void OnLButtonDown(UINT nFlags, CPoint point);
    afx_msg void OnLButtonUp(UINT nFlags, CPoint point);

public:
    void SetANCParameters(BOOL isConnected, int channel, int direction);

public:
    BOOL m_isANCConnected; // connection
    int m_axis = 1;  // channel index
    int m_ANCdirection = 1; // +1 forward, -1 reverse
};

