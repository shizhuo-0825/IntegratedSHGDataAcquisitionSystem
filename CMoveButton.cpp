#include "pch.h"
#include "CMoveButton.h"
#include "Thorlabs.MotionControl.KCube.InertialMotor.h"

IMPLEMENT_DYNAMIC(CMoveButton, CButton)

CMoveButton::CMoveButton()
{
    m_isConnected = FALSE;
    m_channel = 1;
    m_direction = +1;
}

CMoveButton::~CMoveButton()
{
}

BEGIN_MESSAGE_MAP(CMoveButton, CButton)
    ON_WM_LBUTTONDOWN()
    ON_WM_LBUTTONUP()
END_MESSAGE_MAP()

void CMoveButton::OnLButtonDown(UINT nFlags, CPoint point)
{
    CButton::OnLButtonDown(nFlags, point);

    // not connected
    if (!m_isConnected || m_serial.IsEmpty()) {
        AfxMessageBox(L"Please Connect to device first");
        return;
    }

    // jog
        AfxGetMainWnd()->PostMessageW(
            WM_BTN_JOG,
            (WPARAM)m_channel,
            (LPARAM)m_direction
        );
        //KIM_MoveJog(
        //    CT2A(m_serial),
        //    (KIM_Channels)m_channel,
        //    m_direction > 0 ? KIM_TravelDirection::Forward : KIM_TravelDirection::Reverse
        //);
}

void CMoveButton::OnLButtonUp(UINT nFlags, CPoint point)
{
    CButton::OnLButtonUp(nFlags, point);

    if (!m_isConnected || m_serial.IsEmpty()) {
        AfxMessageBox(L"Please Connect to device first");
        return;
    }

    AfxGetMainWnd()->PostMessageW(
            WM_BTN_STOP,
            (WPARAM)m_channel,
            (LPARAM)m_direction
        );
    //KIM_MoveStop(
    //    CT2A(m_serial),
    //    (KIM_Channels)m_channel
    //);
}

void CMoveButton::SetParameters(const CString& serial, BOOL isConnected, int channel, int direction)
{
    m_serial = serial;
    m_isConnected = isConnected;
    m_channel = channel;
    m_direction = direction;
}

