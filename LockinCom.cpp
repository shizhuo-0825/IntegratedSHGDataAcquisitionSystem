#include "pch.h"
#include "LockinCom.h"
LockinCom::LockinCom()
{
    m_hCom = INVALID_HANDLE_VALUE;
}

LockinCom::~LockinCom()
{
    Disconnect();
}

bool LockinCom::Connect(const wchar_t* portName)
{
    m_hCom = CreateFileW(
        portName,
        GENERIC_READ | GENERIC_WRITE,
        0,
        NULL,
        OPEN_EXISTING,
        0,
        NULL);

    if (m_hCom == INVALID_HANDLE_VALUE)
    {
        return false;
    }

    DCB dcb = { 0 };
    dcb.DCBlength = sizeof(DCB);

    if (!GetCommState(m_hCom, &dcb))
    {
        Disconnect();
        return false;
    }

    dcb.BaudRate = 921600;
    dcb.ByteSize = 8;
    dcb.Parity = NOPARITY;
    dcb.StopBits = ONESTOPBIT;

    if (!SetCommState(m_hCom, &dcb))
    {
        Disconnect();
        return false;
    }

    COMMTIMEOUTS timeouts = { 0 };

    timeouts.ReadIntervalTimeout = 50;
    timeouts.ReadTotalTimeoutConstant = 50;
    timeouts.ReadTotalTimeoutMultiplier = 10;

    timeouts.WriteTotalTimeoutConstant = 50;
    timeouts.WriteTotalTimeoutMultiplier = 10;

    SetCommTimeouts(m_hCom, &timeouts);

    PurgeComm(
        m_hCom,
        PURGE_RXCLEAR | PURGE_TXCLEAR);

    return true;
}

void LockinCom::Disconnect()
{
    if (m_hCom != INVALID_HANDLE_VALUE)
    {
        CloseHandle(m_hCom);
        m_hCom = INVALID_HANDLE_VALUE;
    }
}

bool LockinCom::IsConnected() const
{
    return (m_hCom != INVALID_HANDLE_VALUE);
}

bool LockinCom::SendCommand(const std::string& cmd)
{
    if (!IsConnected())
        return false;
    PurgeComm(
        m_hCom,
        PURGE_RXCLEAR | PURGE_TXCLEAR);
    std::string fullCmd = cmd + "\r\n";

    DWORD written = 0;

    return WriteFile(
        m_hCom,
        fullCmd.c_str(),
        (DWORD)fullCmd.size(),
        &written,
        NULL);
}

bool LockinCom::Query(
    const std::string& cmd,
    std::string& response)
{
    if (!SendCommand(cmd))
        return false;
    PurgeComm(
        m_hCom,
        PURGE_RXCLEAR | PURGE_TXCLEAR);
    char buffer[256] = { 0 };

    DWORD bytesRead = 0;

    if (!ReadFile(
        m_hCom,
        buffer,
        sizeof(buffer) - 1,
        &bytesRead,
        NULL))
    {
        return false;
    }

    buffer[bytesRead] = '\0';

    response = buffer;

    return true;
}
double  LockinCom::GetValueX()
{

    PurgeComm(
        m_hCom,
        PURGE_RXCLEAR | PURGE_TXCLEAR);
    std::string resp;

    if (!Query("OUTP? 1", resp))
    {
        return 0.0;
    }

    //// 查找 TP
    //size_t pos = resp.find("TP");

    //if (pos == std::string::npos)
    //{
    //    return 0.0;
    //}

    //// 提取后面的数字
    //std::string valueStr = resp.substr(pos + 2);

    // 转 double
    return atof(resp.c_str());
}
double  LockinCom::GetValueY()
{

    PurgeComm(
        m_hCom,
        PURGE_RXCLEAR | PURGE_TXCLEAR);
    std::string resp;

    if (!Query("OUTP? 2", resp))
    {
        return 0.0;
    }

    //// 查找 TP
    //size_t pos = resp.find("TP");

    //if (pos == std::string::npos)
    //{
    //    return 0.0;
    //}

    //// 提取后面的数字
    //std::string valueStr = resp.substr(pos + 2);

    // 转 double
    return atof(resp.c_str());
}