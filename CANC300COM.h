#pragma once
#include <windows.h>

class CANC300COM
{
public:
    CANC300COM();
    ~CANC300COM();

    // ===== basic connection =====
    bool Open(int com);        // com = 5 -> COM5
    void Close();
    bool IsOpen() const;

    // ===== basic communication =====
    bool SendCmd(const char* cmd);

    // ===== Set Parameters =====
    void SetFrequency(int ch, int freq);   // Hz
    void SetVoltage(int ch, int volt);     // V
    void SetMode(int ch, int mode);

    int GetMode(int ch);
    double GetCapacitance(int ch);
    double GetVoltage(int ch);
    double GetFrequency(int ch);

    // ===== Single Movement =====
    void StepUp(int ch, int steps);
    void StepDown(int ch, int steps);

    // ===== Jog =====
    void JogPos(int ch, int freq);
    void JogNeg(int ch, int freq);
    void Stop(int ch);

public:
    HANDLE m_hCom;

private:
    bool WriteRaw(const char* buf, DWORD len);
};
