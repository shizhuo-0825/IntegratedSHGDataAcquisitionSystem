#include "pch.h"
#include "CANC300COM.h"
#include <cstring>
#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include <string>

CANC300COM::CANC300COM()
    : m_hCom(INVALID_HANDLE_VALUE)
{
}

CANC300COM::~CANC300COM()
{
    Close();
}

// =========================
// Open Port
// =========================
bool CANC300COM::Open(int com)
{
    if (m_hCom != INVALID_HANDLE_VALUE)
    {
        return true;
    }

    if (IsOpen())
        return true;
    wchar_t portName[32];
    swprintf_s(portName, L"\\\\.\\COM%d", com);
    //AfxMessageBox(L"Start Open Program2");
    m_hCom = CreateFile(
        portName,
        GENERIC_READ | GENERIC_WRITE,
        0, //FILE_SHARE_READ | FILE_SHARE_WRITE,
        NULL,
        OPEN_EXISTING,
        0,
        NULL);
    DWORD err = GetLastError();
    //AfxMessageBox(L"Start Open Program3");
    if (m_hCom == INVALID_HANDLE_VALUE)
    {
        
        CString msg;
        msg.Format(L"Failed to open COM%d, error: %d", com, err);
        AfxMessageBox(msg);
        return false;
    }
    //AfxMessageBox(L"Start Open Program4");
    // Set Port
    DCB dcb = { 0 };
    dcb.DCBlength = sizeof(DCB);

    if (!GetCommState(m_hCom, &dcb))
        return false;

    dcb.BaudRate = CBR_115200;
    dcb.ByteSize = 8;
    dcb.Parity = NOPARITY;
    dcb.StopBits = ONESTOPBIT;
    dcb.fOutxCtsFlow = FALSE;
    dcb.fRtsControl = RTS_CONTROL_DISABLE;
    dcb.fOutX = FALSE;
    dcb.fInX = FALSE;



    if (!SetCommState(m_hCom, &dcb))
    {
        AfxMessageBox(L"Failed Open Program4");
        return false;
    }
        

    // time out
    COMMTIMEOUTS timeouts = { 0 };
    timeouts.ReadIntervalTimeout = MAXDWORD;
    timeouts.ReadTotalTimeoutMultiplier = 0;
    timeouts.ReadTotalTimeoutConstant = 0;
    timeouts.WriteTotalTimeoutConstant = 50;

    SetCommTimeouts(m_hCom, &timeouts);

    //AfxMessageBox(L"Ready to send cmd");
    char cmd[32] = { 0 };
    sprintf_s(cmd, sizeof(cmd), "ver\n");

    DWORD bytesWritten = 0;
    BOOL writeResult = WriteFile(m_hCom, cmd, (DWORD)strlen(cmd), &bytesWritten, NULL);
    if (!writeResult || bytesWritten != strlen(cmd)) {
        AfxMessageBox(L"Failed to send command");
        return false;
    }

    std::string all;
    DWORD bytesRead = 0;
    char buf[128];

    DWORD start = GetTickCount();
    while (GetTickCount() - start < 500) // ×î¶àµÈ 500ms
    {
        BOOL ok = ReadFile(m_hCom, buf, sizeof(buf) - 1, &bytesRead, NULL);
        if (!ok) {
            AfxMessageBox(L"Failed to read response");
            return false;
        }
        if (bytesRead > 0) {
            all.append(buf, buf + bytesRead);

            if (all.find('OK') != std::string::npos) break;
        }
        else {
        }
    }

    CString response(all.c_str());
    AfxMessageBox(response);



    return true;
}

// =========================
// close port
// =========================
void CANC300COM::Close()
{
    if (m_hCom != INVALID_HANDLE_VALUE)
    {
        CloseHandle(m_hCom);
        m_hCom = INVALID_HANDLE_VALUE;
    }
}

// =========================
// state
// =========================
bool CANC300COM::IsOpen() const
{
    return m_hCom != INVALID_HANDLE_VALUE;
}

// =========================
// primiary send message
// =========================
bool CANC300COM::WriteRaw(const char* buf, DWORD len)
{
    if (!IsOpen())
        return false;

    DWORD written = 0;
    return WriteFile(m_hCom, buf, len, &written, NULL);
}

// =========================
// send string command
// =========================
bool CANC300COM::SendCmd(const char* cmd)
{
    if (!cmd)
        return false;
    DWORD bytesWritten = 0;
    
    return WriteFile(m_hCom, cmd, strlen(cmd), &bytesWritten, NULL);
}

// =========================
// Set Parameters
// =========================
void CANC300COM::SetFrequency(int ch, int freq)
{
    if (!IsOpen()) return;

    char cmd[64];
    sprintf_s(cmd, "setf %d %d\n", ch, freq);
    SendCmd(cmd);
}

void CANC300COM::SetVoltage(int ch, int volt)
{
    if (!IsOpen()) return;

    char cmd[64];
    sprintf_s(cmd, "setv %d %d\n", ch, volt);
    SendCmd(cmd);
}

void CANC300COM::SetMode(int ch, int mode)
{
    if (!IsOpen()) return;
    const char* modeStr = nullptr;

    switch (mode)
    {
    case 0: // Ground
        modeStr = "gnd";
        break;
    case 1: // Step
        modeStr = "stp";
        break;
    default:
        return; // neglect illegal code
    }
    char cmd[64];
    sprintf_s(cmd, "setm %d %s\n", ch, modeStr);
    SendCmd(cmd);
}

int CANC300COM::GetMode(int ch)
{
    if (!IsOpen()) return 0;
    const char* modeStr = nullptr;

    char cmd[64];
    sprintf_s(cmd, "getm %d\r\n", ch);
    SendCmd(cmd);
    return 1;
}

double CANC300COM::GetVoltage(int ch)
{
    if (!IsOpen())
        return -1.0f;

    char cmd[32];
    sprintf_s(cmd, "getv %d\n", ch);

    // send message
    if (!SendCmd(cmd))
        return -1.0f;

    char buf[128] = { 0 };
    DWORD bytesRead = 0;
    ReadFile(m_hCom, buf, sizeof(buf) - 1, &bytesRead, NULL);

    if (bytesRead == 0)
        return -1.0f;

    // find number after "="
    char* p = strchr(buf, '=');
    if (!p)
        return -1.0f;

    return (double)atof(p + 1);
}

double CANC300COM::GetFrequency(int ch)
{
    if (!IsOpen())
        return -1.0f;

    char cmd[32];
    sprintf_s(cmd, "getf %d\n", ch);

    if (!SendCmd(cmd))
        return -1.0f;

    char buf[128] = { 0 };
    DWORD bytesRead = 0;
    ReadFile(m_hCom, buf, sizeof(buf) - 1, &bytesRead, NULL);

    if (bytesRead == 0)
        return -1.0f;

    char* p = strchr(buf, '=');
    if (!p)
        return -1.0f;

    return (double)atof(p + 1);
}

double CANC300COM::GetCapacitance(int ch)
{
    if (!IsOpen())
        return -1.0f;

    char cmd[32];
    //AfxMessageBox(L"Ready to send cmd");
    sprintf_s(cmd, "setm %d stp\n", ch);
    SendCmd(cmd);
    
    //sprintf_s(cmd, "capw %d\r\n", ch);
    //SendCmd(cmd);

    //sprintf_s(cmd, "getc %d\r\n", ch);
    //SendCmd(cmd);

    char buf[128] = { 0 };
    DWORD bytesRead = 0;
    
    //ReadFile(m_hCom, buf, sizeof(buf) - 1, &bytesRead, NULL);
    //AfxMessageBox(L"Read data accomplished");/*
    //if (bytesRead == 0)
    //    return -1.0f;

    //char* p = strchr(buf, '=');
    //if (!p)
    //    return -1.0f;*/

    //return (double)atof(p + 1);
    return 0;
}

// =========================
// Single Step Moving
// =========================
void CANC300COM::StepUp(int ch, int steps)
{
    if (!IsOpen()) return;

    char cmd[64];
    sprintf_s(cmd, "stepu %d %d\r\n", ch, steps);
    SendCmd(cmd);
}

void CANC300COM::StepDown(int ch, int steps)
{
    if (!IsOpen()) return;

    char cmd[64];
    sprintf_s(cmd, "stepd %d %d\r\n", ch, steps);
    SendCmd(cmd);
}

// =========================
// Jog
// =========================
void CANC300COM::JogPos(int ch, int freq)
{
    if (!IsOpen()) return;

    char cmd[64];

    // large movement
    sprintf_s(cmd, "stepu %d 100000000\r\n", ch);
    SendCmd(cmd);
}

void CANC300COM::JogNeg(int ch, int freq)
{
    if (!IsOpen()) return;

    char cmd[64];

    sprintf_s(cmd, "stepd %d 100000000\r\n", ch);
    SendCmd(cmd);
}

// =========================
// Stop
// =========================
void CANC300COM::Stop(int ch)
{
    if (!IsOpen()) return;

    char cmd[32];
    sprintf_s(cmd, "stop %d\r\n", ch);
    SendCmd(cmd);
}
