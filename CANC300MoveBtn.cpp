#include "pch.h"
#include "CANC300MoveBtn.h"

IMPLEMENT_DYNAMIC(CANC300MoveBtn, CButton)
BEGIN_MESSAGE_MAP(CANC300MoveBtn, CButton)
    ON_WM_LBUTTONDOWN()
    ON_WM_LBUTTONUP()
END_MESSAGE_MAP()

void CANC300MoveBtn::OnLButtonDown(UINT nFlags, CPoint point)
{
    CButton::OnLButtonDown(nFlags, point);

    // not connected
    if (!m_isANCConnected) {
        AfxMessageBox(L"Please Connect to device first");
        return;
    }

    // jog
    AfxGetMainWnd()->PostMessageW(
        WM_ANC_BTN_JOG,
        (WPARAM)m_axis,
        (LPARAM)m_ANCdirection
    );
}

void CANC300MoveBtn::OnLButtonUp(UINT nFlags, CPoint point)
{
    CButton::OnLButtonUp(nFlags, point);

    if (!m_isANCConnected) {
        AfxMessageBox(L"Please Connect to device first");
        return;
    }

    AfxGetMainWnd()->PostMessageW(
        WM_ANC_BTN_STOP,
        (WPARAM)m_axis,
        (LPARAM)m_ANCdirection
    );
}

void CANC300MoveBtn::SetANCParameters(BOOL isConnected, int channel, int direction)
{
    m_isANCConnected = isConnected;
    m_axis = channel;
    m_ANCdirection = direction;
}