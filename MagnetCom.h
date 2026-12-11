#pragma once

#include <afx.h>
#include <windows.h>
#include <string>

class MagnetCom
{
public:
    MagnetCom();
    ~MagnetCom();

    // 连接 / 断开
    // portName 形如 L"\\\\.\\COM4"，与你项目里 delay stage / lockin 的写法一致
    bool Connect(const CString& portName);
    void Disconnect();
    bool IsConnected() const { return m_hSerial != INVALID_HANDLE_VALUE; }

    // 三条设备指令的封装
    bool Ping();                    // 发送 $OK?!，成功返回 true
    bool Reset();                   // 发送 $RST!
    bool GoToSetpoint(int yyyy);    // 发送 $G01YYYYT1000!，yyyy ∈ [0, 9999]

    // 底层：发一条自定义指令并等回读校验
    // cmd 是完整指令（含 $ ... !），例如 "$OK?!"
    // 返回 true 表示收到了以 cmd 开头、以 "done" 结尾的回复
    bool SendCommandAndVerify(const std::string& cmd,
        std::string* pResponse = nullptr,
        DWORD readTimeoutMs = 500);

    // 只发不校验（如果偶尔需要）
    bool SendRaw(const std::string& cmd);

private:
    // 内部读回复：读到出现 "done" 或超时为止
    bool ReadUntilDone(std::string& out, DWORD timeoutMs);

    // 清一下输入输出缓冲，避免上一次残留干扰
    void PurgeBuffers();

    HANDLE          m_hSerial;
    CRITICAL_SECTION m_cs;   // 保护多线程调用
};