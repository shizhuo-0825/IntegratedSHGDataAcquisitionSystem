#pragma once
#include <string>
#include <winhttp.h>
#pragma comment(lib, "winhttp.lib")

// 工作线程完成后给 UI 发的消息
#define WM_ATSM_TEMP_READY  (WM_USER + 200)  // wParam: 1=ok 0=fail
#define WM_ATSM_OP_DONE     (WM_USER + 201)  // wParam: 1=ok 0=fail, lParam: AtsmOp
#define WM_ATSM_RAMP_PROGRESS (WM_USER + 202)  // wParam: 0~100
#define WM_ATSM_RAMP_DONE     (WM_USER + 203)  // wParam: 1=完成, 0=取消/失败

enum AtsmOp {
    ATSM_OP_ENABLE = 1,
    ATSM_OP_DISABLE = 2,
    ATSM_OP_SET_TARGET = 3,
};

enum AtsmRampType {
    ATSM_RAMP_BY_TEMP = 0,   // 用 byTempInterval (K)
    ATSM_RAMP_BY_TIME = 1,   // 用 byTimeInterval (s)
};

class CCryoATSM
{
public:
    CCryoATSM();
    ~CCryoATSM();

    void SetEndpoint(LPCWSTR ip, INTERNET_PORT port = 47101);
    void SetNotifyWnd(HWND hWnd) { m_hWnd = hWnd; }

    // ---- 三个对外异步接口 ----
    void ReadTemperatureAsync();                       // → WM_ATSM_TEMP_READY
    void EnableAutoControlAsync(double initialTargetK);// → WM_ATSM_OP_DONE
    void SetTargetTemperatureAsync(double tempK);      // → WM_ATSM_OP_DONE
    void DisableAutoControlAsync();                    // → WM_ATSM_OP_DONE（可选）

    // UI 线程取值（线程安全）
    double  GetTemperature();
    BOOL    IsTemperatureOK();
    CString GetLastErrorMsg();
    void RampToAsync(double finalTargetK,
        double speedKPerMin,
        AtsmRampType type,
        double byTempInterval,
        double byTimeInterval);

    // 中途取消（不会自动 disable 控制器，只停 ramp）
    void CancelRamp();

    // 进度查询，0~100；没在跑时返回 -1
    int  GetRampProgress();
    bool IsRamping();
private:
    HINTERNET m_hSession = nullptr;
    CString   m_ip = L"192.168.0.102";
    INTERNET_PORT m_port = 47101;
    HWND      m_hWnd = nullptr;

    CCriticalSection m_cs;
    double  m_temp = 0.0;
    BOOL    m_tempOK = FALSE;
    CString m_err;

    bool SendRequest(LPCWSTR verb, LPCWSTR path,
        const std::string& body,
        std::string& response, CString& errOut);

    void SetError(const CString& e);

    struct Job { CCryoATSM* self; int op; double param; };
    static UINT __cdecl ThreadProc(LPVOID p);
    // ramp 状态
    CCriticalSection m_rampCs;
    volatile LONG    m_rampRunning = 0;   // 0/1，原子读写用 InterlockedXxx
    volatile LONG    m_rampCancel = 0;   // 取消标志
    int              m_rampProgress = -1; // 0~100，-1 表示未在跑
    CWinThread* m_pRampThread = nullptr;

    struct RampJob {
        CCryoATSM* self;
        double       finalK;
        double       speed;
        AtsmRampType type;
        double       byTemp;
        double       byTime;
    };
    static UINT __cdecl RampThreadProc(LPVOID p);

    // 工具：在 ramp 线程里同步发请求（不通过 AfxBeginThread）
    bool SyncReadTemperature(double& outTemp, bool& outOK, CString& err);
    bool SyncEnableController(double initialTargetK, CString& err);
    bool SyncSetTarget(double tempK, CString& err);
};