#pragma once
#include <windows.h>
#include <string>

class DelayStageCom
{
public:
	DelayStageCom();
	~DelayStageCom();
    bool Connect(const wchar_t* portName);
    void Disconnect();

    bool SendCommand(const std::string& cmd);
    bool Query(const std::string& cmd, std::string& response);

    bool IsConnected() const;

    double GetPosition();
    bool IsMoving();
private:
    HANDLE m_hCom;
};

