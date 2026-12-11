#include "pch.h"
#include "CryoATSM.h"
#include <sstream>

static LPCWSTR URL_TEMP =
L"/v1/sampleChamber/temperatureControllers/user1/thermometer/properties/sample";
static LPCWSTR URL_TARGET =
L"/v1/sampleChamber/temperatureControllers/user1/properties/targetTemperature";
static LPCWSTR URL_ENABLE =
L"/v1/sampleChamber/temperatureControllers/user1/methods/enableController(ControlMode:mode,double:temperature)";
static LPCWSTR URL_DISABLE =
L"/v1/sampleChamber/temperatureControllers/user1/methods/disableController()";

// ---------- 工具：把 double 格式化成不带科学记数法的 JSON 数 ----------
static std::string DoubleToJson(double v)
{
    std::ostringstream os;
    os.imbue(std::locale::classic());     // 不要本地化的逗号
    os.precision(10);
    os << v;
    return os.str();
}

// ---------- 极简 JSON 提取：找 "key": <数字 或 true/false> ----------
// 仅适用于结构简单的响应；够用就行
static bool ExtractNumber(const std::string& json, const char* key, double& out)
{
    std::string pat = std::string("\"") + key + "\"";
    size_t p = json.find(pat);
    if (p == std::string::npos) return false;
    p = json.find(':', p);
    if (p == std::string::npos) return false;
    ++p;
    while (p < json.size() && (json[p] == ' ' || json[p] == '\t')) ++p;
    char* end = nullptr;
    out = strtod(json.c_str() + p, &end);
    return end != json.c_str() + p;
}
static bool ExtractBool(const std::string& json, const char* key, bool& out)
{
    std::string pat = std::string("\"") + key + "\"";
    size_t p = json.find(pat);
    if (p == std::string::npos) return false;
    p = json.find(':', p);
    if (p == std::string::npos) return false;
    ++p;
    while (p < json.size() && (json[p] == ' ' || json[p] == '\t')) ++p;
    if (json.compare(p, 4, "true") == 0) { out = true;  return true; }
    if (json.compare(p, 5, "false") == 0) { out = false; return true; }
    return false;
}

// ==================================================================

CCryoATSM::CCryoATSM()
{
    m_hSession = WinHttpOpen(L"MI-ATSM-MFC/1.0",
        WINHTTP_ACCESS_TYPE_NO_PROXY,
        WINHTTP_NO_PROXY_NAME,
        WINHTTP_NO_PROXY_BYPASS, 0);
}

CCryoATSM::~CCryoATSM()
{
    if (m_hSession) WinHttpCloseHandle(m_hSession);
}

void CCryoATSM::SetEndpoint(LPCWSTR ip, INTERNET_PORT port)
{
    m_ip = ip;
    m_port = port;
}

void CCryoATSM::SetError(const CString& e)
{
    CSingleLock lk(&m_cs, TRUE);
    m_err = e;
}

CString CCryoATSM::GetLastErrorMsg()
{
    CSingleLock lk(&m_cs, TRUE); return m_err;
}

double CCryoATSM::GetTemperature()
{
    CSingleLock lk(&m_cs, TRUE); return m_temp;
}

BOOL CCryoATSM::IsTemperatureOK()
{
    CSingleLock lk(&m_cs, TRUE); return m_tempOK;
}

// ---------- 同步发请求 ----------
bool CCryoATSM::SendRequest(LPCWSTR verb, LPCWSTR path,
    const std::string& body,
    std::string& response, CString& errOut)
{
    response.clear();
    HINTERNET hConn = WinHttpConnect(m_hSession, m_ip, m_port, 0);
    if (!hConn) {
        errOut.Format(L"WinHttpConnect failed: %lu", ::GetLastError());
        return false;
    }

    HINTERNET hReq = WinHttpOpenRequest(hConn, verb, path, nullptr,
        WINHTTP_NO_REFERER,
        WINHTTP_DEFAULT_ACCEPT_TYPES, 0);
    bool ok = false;
    if (hReq) {
        LPCWSTR headers = L"Content-Type: application/json\r\n";
        BOOL sent = WinHttpSendRequest(
            hReq, headers, -1L,
            body.empty() ? WINHTTP_NO_REQUEST_DATA : (LPVOID)body.data(),
            (DWORD)body.size(), (DWORD)body.size(), 0);

        if (sent && WinHttpReceiveResponse(hReq, nullptr)) {
            DWORD status = 0, sz = sizeof(status);
            WinHttpQueryHeaders(hReq,
                WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER,
                WINHTTP_HEADER_NAME_BY_INDEX, &status, &sz,
                WINHTTP_NO_HEADER_INDEX);

            // 收响应体
            DWORD avail = 0;
            do {
                avail = 0;
                if (!WinHttpQueryDataAvailable(hReq, &avail)) break;
                if (avail == 0) break;
                std::string buf(avail, '\0');
                DWORD read = 0;
                if (!WinHttpReadData(hReq, &buf[0], avail, &read)) break;
                response.append(buf.data(), read);
            } while (avail > 0);

            if (status >= 200 && status < 300) {
                ok = true;
            }
            else {
                errOut.Format(L"HTTP %lu", status);
            }
        }
        else {
            errOut.Format(L"Send/Receive failed: %lu", ::GetLastError());
        }
        WinHttpCloseHandle(hReq);
    }
    else {
        errOut.Format(L"WinHttpOpenRequest failed: %lu", ::GetLastError());
    }
    WinHttpCloseHandle(hConn);
    return ok;
}

// ---------- 异步入口 ----------
void CCryoATSM::ReadTemperatureAsync()
{
    auto* j = new Job{ this, 0, 0.0 };
    AfxBeginThread(ThreadProc, j);
}
void CCryoATSM::EnableAutoControlAsync(double initialTargetK)
{
    auto* j = new Job{ this, ATSM_OP_ENABLE, initialTargetK };
    AfxBeginThread(ThreadProc, j);
}
void CCryoATSM::DisableAutoControlAsync()
{
    auto* j = new Job{ this, ATSM_OP_DISABLE, 0.0 };
    AfxBeginThread(ThreadProc, j);
}
void CCryoATSM::SetTargetTemperatureAsync(double tempK)
{
    auto* j = new Job{ this, ATSM_OP_SET_TARGET, tempK };
    AfxBeginThread(ThreadProc, j);
}

// ---------- 工作线程统一入口 ----------
UINT CCryoATSM::ThreadProc(LPVOID p)
{
    std::unique_ptr<Job> j((Job*)p);
    CCryoATSM* s = j->self;
    std::string resp;
    CString err;
    bool ok = false;

    if (j->op == 0) {
        // 读温度
        ok = s->SendRequest(L"GET", URL_TEMP, "", resp, err);
        if (ok) {
            double t = 0.0; bool tok = false;
            ExtractNumber(resp, "temperature", t);
            ExtractBool(resp, "temperatureOK", tok);
            {
                CSingleLock lk(&s->m_cs, TRUE);
                s->m_temp = t;
                s->m_tempOK = tok ? TRUE : FALSE;
            }
        }
        else {
            s->SetError(err);
        }
        if (s->m_hWnd)
            ::PostMessage(s->m_hWnd, WM_ATSM_TEMP_READY, ok ? 1 : 0, 0);
        return 0;
    }

    // 三个写操作
    LPCWSTR verb = L"POST";
    LPCWSTR url = nullptr;
    std::string body;

    switch (j->op) {
    case ATSM_OP_ENABLE:
        verb = L"POST"; url = URL_ENABLE;
        body = "{\"mode\":\"PID\",\"temperature\":" + DoubleToJson(j->param) + "}";
        break;
    case ATSM_OP_DISABLE:
        verb = L"POST"; url = URL_DISABLE;
        body.clear();
        break;
    case ATSM_OP_SET_TARGET:
        verb = L"PUT";  url = URL_TARGET;
        body = DoubleToJson(j->param);   // 裸数字
        break;
    }

    ok = s->SendRequest(verb, url, body, resp, err);
    if (!ok) s->SetError(err);

    if (s->m_hWnd)
        ::PostMessage(s->m_hWnd, WM_ATSM_OP_DONE, ok ? 1 : 0, (LPARAM)j->op);
    return 0;
}
// ========= Ramp 实现 =========

void CCryoATSM::RampToAsync(double finalK, double speed,
    AtsmRampType type,
    double byTemp, double byTime)
{
    // 已在跑 → 取消旧的，等它退出
    if (InterlockedCompareExchange(&m_rampRunning, 0, 0) == 1) {
        InterlockedExchange(&m_rampCancel, 1);
        if (m_pRampThread) {
            ::WaitForSingleObject(m_pRampThread->m_hThread, 3000);
            m_pRampThread = nullptr;
        }
    }
    InterlockedExchange(&m_rampCancel, 0);
    InterlockedExchange(&m_rampRunning, 1);

    auto* j = new RampJob{ this, finalK, speed, type, byTemp, byTime };

    // 不让线程随对话框退出而泄漏，且我们要拿 handle 等它
    m_pRampThread = AfxBeginThread(RampThreadProc, j,
        THREAD_PRIORITY_NORMAL, 0,
        CREATE_SUSPENDED);
    m_pRampThread->m_bAutoDelete = FALSE;   // 我们手动管理
    m_pRampThread->ResumeThread();
}

void CCryoATSM::CancelRamp()
{
    InterlockedExchange(&m_rampCancel, 1);
}

int CCryoATSM::GetRampProgress()
{
    CSingleLock lk(&m_rampCs, TRUE);
    return m_rampProgress;
}

bool CCryoATSM::IsRamping()
{
    return InterlockedCompareExchange(&m_rampRunning, 0, 0) == 1;
}

// ---- 同步包装：让 ramp 线程能顺序发请求 ----
bool CCryoATSM::SyncReadTemperature(double& outTemp, bool& outOK, CString& err)
{
    std::string resp;
    bool ok = SendRequest(L"GET", URL_TEMP, "", resp, err);
    if (!ok) return false;
    double t = 0.0; bool tok = false;
    ExtractNumber(resp, "temperature", t);
    ExtractBool(resp, "temperatureOK", tok);
    outTemp = t; outOK = tok;

    // 顺手更新缓存值（让定时器之外也能看到最新读数）
    {
        CSingleLock lk(&m_cs, TRUE);
        m_temp = t; m_tempOK = tok ? TRUE : FALSE;
    }
    return true;
}

bool CCryoATSM::SyncEnableController(double initialTargetK, CString& err)
{
    std::string resp;
    std::string body = "{\"mode\":\"PID\",\"temperature\":"
        + DoubleToJson(initialTargetK) + "}";
    return SendRequest(L"POST", URL_ENABLE, body, resp, err);
}

bool CCryoATSM::SyncSetTarget(double tempK, CString& err)
{
    std::string resp;
    return SendRequest(L"PUT", URL_TARGET, DoubleToJson(tempK), resp, err);
}

// ---- ramp 主循环 ----
UINT CCryoATSM::RampThreadProc(LPVOID p)
{
    std::unique_ptr<RampJob> j((RampJob*)p);
    CCryoATSM* s = j->self;
    CString err;

    auto setProgress = [&](int pct) {
        { CSingleLock lk(&s->m_rampCs, TRUE); s->m_rampProgress = pct; }
        if (s->m_hWnd)
            ::PostMessage(s->m_hWnd, WM_ATSM_RAMP_PROGRESS, (WPARAM)pct, 0);
        };

    auto finish = [&](bool ok) {
        { CSingleLock lk(&s->m_rampCs, TRUE); s->m_rampProgress = ok ? 100 : -1; }
        InterlockedExchange(&s->m_rampRunning, 0);
        if (s->m_hWnd)
            ::PostMessage(s->m_hWnd, WM_ATSM_RAMP_DONE, ok ? 1 : 0, 0);
        };

    // 1. 读起点温度
    double startTemp = 0.0; bool tok = false;
    if (!s->SyncReadTemperature(startTemp, tok, err) || !tok) {
        s->SetError(err.IsEmpty() ? L"Start temperature not OK" : err);
        finish(false); return 0;
    }

    setProgress(0);

    double deltaT = j->finalK - startTemp;         // 带符号，升降都支持
    double absDT = fabs(deltaT);

    // 起点已经等于终点 → 直接完成
    if (absDT < 1e-9 || j->speed <= 0.0) {
        // 起点就是终点：仍然 enable 一下，把目标设上，确保控温回路打开
        s->SyncEnableController(j->finalK, err);
        finish(true); return 0;
    }

    // 2. 切分
    int N = 1;
    double stepDT = deltaT;     // 带符号
    double stepDur = 0.0;       // 秒

    if (j->type == ATSM_RAMP_BY_TEMP) {
        if (j->byTemp <= 0.0) { s->SetError(L"byTempInterval must be > 0"); finish(false); return 0; }
        N = (int)ceil(absDT / j->byTemp);
        if (N < 1) N = 1;
        stepDT = deltaT / N;
        stepDur = 60.0 * fabs(stepDT) / j->speed;       // 每步秒数
    }
    else {
        if (j->byTime <= 0.0) { s->SetError(L"byTimeInterval must be > 0"); finish(false); return 0; }
        // 总时间 = 60·|ΔT|/speed；按 byTime 切成 N 段
        double totalSec = 60.0 * absDT / j->speed;
        N = (int)ceil(totalSec / j->byTime);
        if (N < 1) N = 1;
        stepDT = deltaT / N;
        stepDur = j->byTime;
    }

    // 3. enableController(PID, startTemp) —— 控制器从当前温度开始，避免突跳
    if (!s->SyncEnableController(startTemp, err)) {
        s->SetError(err);
        finish(false); return 0;
    }

    // 4. 逐步推进 target
    for (int i = 1; i <= N; ++i) {
        if (InterlockedCompareExchange(&s->m_rampCancel, 0, 0) == 1) {
            finish(false); return 0;
        }

        double target = (i == N) ? j->finalK : (startTemp + stepDT * i);
        if (!s->SyncSetTarget(target, err)) {
            s->SetError(err);
            finish(false); return 0;
        }

        setProgress((int)((100.0 * i) / N));


        //bool ok = s->SyncSetTarget(target, err);

        // 最后一步不用再等
        if (i == N) break;

        // 可被中断的睡眠：切片成 100ms
        double remain = stepDur;
        while (remain > 0.0) {
            if (InterlockedCompareExchange(&s->m_rampCancel, 0, 0) == 1) {
                finish(false); return 0;
            }
            DWORD slice = 100;
            ::Sleep(slice);
            remain -= slice / 1000.0;
        }
    }

    finish(true);
    return 0;
}