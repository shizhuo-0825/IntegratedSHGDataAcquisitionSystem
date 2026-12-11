#include "pch.h"          // 你项目用的是 pch.h
#include "MagnetCom.h"
#include <sstream>
#include <iomanip>

MagnetCom::MagnetCom()
    : m_hSerial(INVALID_HANDLE_VALUE)
{
    InitializeCriticalSection(&m_cs);
}

MagnetCom::~MagnetCom()
{
    Disconnect();
    DeleteCriticalSection(&m_cs);
}

bool MagnetCom::Connect(const CString& portName)
{
    EnterCriticalSection(&m_cs);

    if (m_hSerial != INVALID_HANDLE_VALUE) {
        LeaveCriticalSection(&m_cs);
        return true;  // 已经连接
    }

    m_hSerial = CreateFile(
        portName,
        GENERIC_READ | GENERIC_WRITE,
        0,
        NULL,
        OPEN_EXISTING,
        0,
        NULL
    );

    if (m_hSerial == INVALID_HANDLE_VALUE) {
        LeaveCriticalSection(&m_cs);
        return false;
    }

    // 串口参数
    DCB dcb = { 0 };
    dcb.DCBlength = sizeof(DCB);
    if (!GetCommState(m_hSerial, &dcb)) {
        CloseHandle(m_hSerial);
        m_hSerial = INVALID_HANDLE_VALUE;
        LeaveCriticalSection(&m_cs);
        return false;
    }

    dcb.BaudRate = CBR_115200;
    dcb.ByteSize = 8;
    dcb.StopBits = ONESTOPBIT;
    dcb.Parity = NOPARITY;
    dcb.fBinary = TRUE;
    dcb.fParity = FALSE;
    dcb.fOutxCtsFlow = FALSE;
    dcb.fOutxDsrFlow = FALSE;
    dcb.fDtrControl = DTR_CONTROL_DISABLE;
    dcb.fRtsControl = RTS_CONTROL_DISABLE;
    dcb.fOutX = FALSE;
    dcb.fInX = FALSE;

    if (!SetCommState(m_hSerial, &dcb)) {
        CloseHandle(m_hSerial);
        m_hSerial = INVALID_HANDLE_VALUE;
        LeaveCriticalSection(&m_cs);
        return false;
    }

    // 超时：给一个宽松默认，ReadUntilDone 里会自己控制总超时
    COMMTIMEOUTS timeouts = { 0 };
    timeouts.ReadIntervalTimeout = 20;
    timeouts.ReadTotalTimeoutConstant = 50;
    timeouts.ReadTotalTimeoutMultiplier = 5;
    timeouts.WriteTotalTimeoutConstant = 50;
    timeouts.WriteTotalTimeoutMultiplier = 10;
    SetCommTimeouts(m_hSerial, &timeouts);

    PurgeBuffers();

    LeaveCriticalSection(&m_cs);
    return true;
}

void MagnetCom::Disconnect()
{
    EnterCriticalSection(&m_cs);
    if (m_hSerial != INVALID_HANDLE_VALUE) {
        CloseHandle(m_hSerial);
        m_hSerial = INVALID_HANDLE_VALUE;
    }
    LeaveCriticalSection(&m_cs);
}

void MagnetCom::PurgeBuffers()
{
    if (m_hSerial != INVALID_HANDLE_VALUE) {
        PurgeComm(m_hSerial,
            PURGE_RXABORT | PURGE_RXCLEAR |
            PURGE_TXABORT | PURGE_TXCLEAR);
    }
}

bool MagnetCom::SendRaw(const std::string& cmd)
{
    EnterCriticalSection(&m_cs);
    if (m_hSerial == INVALID_HANDLE_VALUE) {
        LeaveCriticalSection(&m_cs);
        return false;
    }

    DWORD written = 0;
    BOOL ok = WriteFile(
        m_hSerial,
        cmd.data(),
        (DWORD)cmd.size(),
        &written,
        NULL
    );

    LeaveCriticalSection(&m_cs);
    return ok && (written == cmd.size());
}

bool MagnetCom::ReadUntilDone(std::string& out, DWORD timeoutMs)
{
    // 在调用方已经持锁的前提下调用
    out.clear();

    DWORD start = GetTickCount();
    char buf[256];
    DWORD bytesRead = 0;

    while ((GetTickCount() - start) < timeoutMs)
    {
        if (!ReadFile(m_hSerial, buf, sizeof(buf), &bytesRead, NULL)) {
            return false;
        }
        if (bytesRead > 0) {
            out.append(buf, bytesRead);

            // 只要看到 "done" 就认为一条回复结束
            if (out.find("done") != std::string::npos) {
                return true;
            }
        }
        else {
            // 没数据，小睡一下避免忙等
            Sleep(5);
        }
    }
    return false;  // 超时
}

bool MagnetCom::SendCommandAndVerify(const std::string& cmd,
    std::string* pResponse,
    DWORD readTimeoutMs)
{
    EnterCriticalSection(&m_cs);
    if (m_hSerial == INVALID_HANDLE_VALUE) {
        LeaveCriticalSection(&m_cs);
        return false;
    }

    // 发之前把 RX 里可能残留的旧字节丢掉
    PurgeBuffers();

    DWORD written = 0;
    BOOL wOk = WriteFile(
        m_hSerial,
        cmd.data(),
        (DWORD)cmd.size(),
        &written,
        NULL
    );
    if (!wOk || written != cmd.size()) {
        LeaveCriticalSection(&m_cs);
        return false;
    }

    std::string reply;
    bool gotDone = ReadUntilDone(reply, readTimeoutMs);

    LeaveCriticalSection(&m_cs);

    if (pResponse) *pResponse = reply;
    if (!gotDone) return false;

    // 期望的完整回复是 cmd + "done"
    // 但设备可能夹带 \r\n 之类，宽松点：只要回复里包含 cmd 且以 done 结尾即认为 OK
    if (reply.find(cmd) == std::string::npos) return false;

    // 去掉尾部空白后校验以 done 结尾
    std::string trimmed = reply;
    while (!trimmed.empty() &&
        (trimmed.back() == '\r' || trimmed.back() == '\n' ||
            trimmed.back() == ' ' || trimmed.back() == '\t')) {
        trimmed.pop_back();
    }
    if (trimmed.size() < 4) return false;
    return trimmed.compare(trimmed.size() - 4, 4, "done") == 0;
}

bool MagnetCom::Ping()
{
    return SendCommandAndVerify("$OK?!");
}

bool MagnetCom::Reset()
{
    // 复位设备可能耗时长一点，给足超时
    return SendCommandAndVerify("$RST!", nullptr, 2000);
}

bool MagnetCom::GoToSetpoint(int yyyy)
{
    if (yyyy < 0)    yyyy = 0;
    if (yyyy > 9999) yyyy = 9999;

    std::ostringstream oss;
    oss << "$G01"
        << std::setw(4) << std::setfill('0') << yyyy
        << "T1000!";
    // ramp/settle 可能要一会儿，给 2 秒
    return SendCommandAndVerify(oss.str(), nullptr, 2000);
}

