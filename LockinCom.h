#pragma once
#include <windows.h>
#include <string>
class LockinCom
{
public:
    LockinCom();
    ~LockinCom();
    bool Connect(const wchar_t* portName);
    void Disconnect();

    bool SendCommand(const std::string& cmd);
    bool Query(const std::string& cmd, std::string& response);

    bool IsConnected() const;

    double GetValueY();
    double GetValueX();
    bool AutoPhase();
private:
    HANDLE m_hCom;
};

