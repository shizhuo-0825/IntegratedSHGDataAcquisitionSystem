// AgentCommands.cpp -- executes agent write commands on the UI thread (phase 2).
//
// Every command does what a person would do: write the values into the page's controls,
// then call the same save / start function as the button. All checks that would pop a
// message box are done first, so normal refusals come back to the agent as JSON.
//
// Uses the normal precompiled header. Needs json.hpp next to it.

#include "pch.h"
#include "resource.h"          // IDC_CHECK_AGENT_CONTROL
#include "beamStabilizerDlg.h"
#include "json.hpp"

#include <cmath>
#include <cstring>
#include <vector>

using json = nlohmann::json;

namespace {

    // ===================== LIMITS: check these against your setup =====================
    // The agent cannot change these; requests outside them are refused.
    struct Range { double lo, hi; };
    const Range kProbePower_mW = { 0.0, 1000.0 };
    const Range kPumpPower_mW = { 0.0, 1000.0 };
    const Range kWavelength_nm = { 200.0, 2000.0 };
    const Range kAngle_deg = { -360.0, 360.0 };
    const Range kWait_s = { 0.0, 86400.0 };
    const Range kExposure_s = { 0.001, 3600.0 };
    const Range kEMGain = { 0.0, 300.0 };
    const Range kTemperature_K = { 1.5, 350.0 };     // scan end temperature (Montana)
    const Range kTempStep_K = { 0.01, 100.0 };
    const Range kField_mT = { -0.6, 0.6 };      // magnet scan start / end
    const Range kDelayPos_mm = { -150.0, 150.0 };  // delay scan start / end, relative to home
    const Range kDelayStep_mm = { 0.0001, 50.0 };
    const Range kBinning = { 1.0, 3600.0 };    // any "number of points" field
    const Range kIteration = { 1.0, 1000.0 };
    const size_t kMaxTextLen = 64;
    // ==================================================================================

    std::string U8(const CString& s) { return std::string(CW2A(s, CP_UTF8)); }
    CString W(const std::string& s) { return CString(CA2W(s.c_str(), CP_UTF8)); }

    json Err(const std::string& code, const std::string& message)
    {
        return json{ { "ok", false }, { "error", code }, { "message", message } };
    }

    CString AgentExeDir()
    {
        wchar_t path[MAX_PATH] = {};
        GetModuleFileNameW(nullptr, path, MAX_PATH);
        CString p(path);
        return p.Left(p.ReverseFind(L'\\'));
    }

    void AppendAgentLog(const std::string& name, const std::string& body, int status, const std::string& result)
    {
        CStdioFile f;
        if (!f.Open(AgentExeDir() + L"\\agent_log.txt",
            CFile::modeCreate | CFile::modeNoTruncate | CFile::modeWrite | CFile::typeBinary)) return;
        f.SeekToEnd();
        SYSTEMTIME st; GetLocalTime(&st);
        char ts[32];
        sprintf_s(ts, "%04d-%02d-%02d %02d:%02d:%02d", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
        std::string oneLine = body;                       // keep one request per log line
        for (char& ch : oneLine) if (ch == '\r' || ch == '\n' || ch == '\t') ch = ' ';
        std::string line = std::string(ts) + "\t" + name + "\t" + std::to_string(status) + "\t" + oneLine + "\t" + result + "\r\n";
        f.Write(line.data(), (UINT)line.size());
        f.Close();
    }

    // ---------------- validation helpers ----------------
    // Each section is validated completely before anything is applied, so a request is
    // applied either fully or not at all.

    struct Checker
    {
        std::vector<std::string> errors;

        // Rejects fields this command does not know (catches typos like "exposure").
        void OnlyKnown(const json& sec, const std::string& secName, std::initializer_list<const char*> known)
        {
            for (auto it = sec.begin(); it != sec.end(); ++it) {
                bool ok = false;
                for (const char* k : known) if (it.key() == k) { ok = true; break; }
                if (!ok) errors.push_back(secName + "." + it.key() + ": unknown field");
            }
        }

        bool Num(const json& sec, const char* key, const std::string& secName, Range r, double& out)
        {
            auto it = sec.find(key);
            if (it == sec.end()) return false;
            if (!it->is_number() || !std::isfinite(it->get<double>())) {
                errors.push_back(secName + "." + key + ": must be a number"); return false;
            }
            double v = it->get<double>();
            if (v < r.lo || v > r.hi) {
                char buf[128];
                sprintf_s(buf, "%s.%s: %g is outside [%g, %g]", secName.c_str(), key, v, r.lo, r.hi);
                errors.push_back(buf); return false;
            }
            out = v; return true;
        }

        bool Int(const json& sec, const char* key, const std::string& secName, Range r, int& out)
        {
            double v;
            if (!Num(sec, key, secName, r, v)) return false;
            if (v != std::floor(v)) { errors.push_back(secName + "." + key + ": must be an integer"); return false; }
            out = (int)v; return true;
        }

        bool Bool(const json& sec, const char* key, const std::string& secName, BOOL& out)
        {
            auto it = sec.find(key);
            if (it == sec.end()) return false;
            if (!it->is_boolean()) { errors.push_back(secName + "." + key + ": must be true or false"); return false; }
            out = it->get<bool>() ? TRUE : FALSE; return true;
        }

        // Text that ends up in file and folder names: no path or reserved characters.
        bool Text(const json& sec, const char* key, const std::string& secName, CString& out)
        {
            auto it = sec.find(key);
            if (it == sec.end()) return false;
            if (!it->is_string()) { errors.push_back(secName + "." + key + ": must be a string"); return false; }
            std::string s = it->get<std::string>();
            if (s.empty() || s.size() > kMaxTextLen) { errors.push_back(secName + "." + key + ": 1 to 64 characters"); return false; }
            for (unsigned char c : s) {
                if (c < 0x20 || std::strchr("\\/:*?\"<>|", c)) {
                    errors.push_back(secName + "." + key + ": must not contain control characters or \\ / : * ? \" < > |");
                    return false;
                }
            }
            out = W(s); return true;
        }

        bool OneOf(const json& sec, const char* key, const std::string& secName,
            std::initializer_list<const char*> values, CString& out)
        {
            auto it = sec.find(key);
            if (it == sec.end()) return false;
            if (it->is_string()) for (const char* v : values) if (it->get<std::string>() == v) { out = W(v); return true; }
            std::string list;
            for (const char* v : values) list += (list.empty() ? "" : ", ") + std::string(v);
            errors.push_back(secName + "." + key + ": must be one of " + list);
            return false;
        }
    };

    int AxisFromName(const std::string& n)
    {
        static const char* names[] = { "temperature", "magnetic", "time_resolve", "pshg_iteration",
                                       "pshg_type", "pshg_angle", "pump" };
        for (int a = 0; a < AX_COUNT; ++a) if (n == names[a]) return a;
        return -1;
    }

} // namespace

// Friend of CbeamStabilizerDlg (declared in the header), so it can reach the pages and members
// without putting json.hpp into beamStabilizerDlg.h.
struct AgentCommandImpl
{
    CbeamStabilizerDlg& d;

    bool ControlAllowed() const
    {
        return d.IsDlgButtonChecked(IDC_CHECK_AGENT_CONTROL) == BST_CHECKED;
    }

    int Run(const std::string& name, const json& body, json& out)
    {
        if (!ControlAllowed()) {
            out = Err("control_disabled", "\"Allow agent control\" is not checked in the acquisition software");
            return 403;
        }
        if (name == "set_params")     return SetParams(body, out);
        if (name == "set_scan_order") return SetScanOrder(body, out);
        if (name == "start_batch")    return StartBatch(body, out);
        out = Err("unknown_command", name);
        return 404;
    }

    // ------------------------------------------------------------------ set_params
    // Body: { "<section>": { "<field>": value, ... }, ... }  (only the fields you want to change)
    int SetParams(const json& body, json& out)
    {
        if (d.m_thread_integratedMeasurement_running.load()) {
            out = Err("batch_running", "Parameters cannot be changed while a batch is running");
            return 409;
        }
        if (!body.is_object() || body.empty()) {
            out = Err("bad_request", "Body must be an object of sections, e.g. {\"andor\":{\"exposure_s\":2}}");
            return 400;
        }

        Checker c;
        for (auto it = body.begin(); it != body.end(); ++it) {
            static const char* sections[] = { "measure_info", "andor", "pshg", "temperature_scan",
                                              "magnetic_scan", "delay_scan", "pump_power_scan" };
            bool known = false;
            for (const char* s : sections) if (it.key() == s) known = true;
            if (!known) c.errors.push_back(it.key() + ": unknown section");
            else if (!it->is_object()) c.errors.push_back(it.key() + ": must be an object");
        }
        if (!c.errors.empty()) { out = Err("bad_request", "Invalid sections"); out["details"] = c.errors; return 400; }

        const json empty = json::object();
        auto sec = [&](const char* k) -> const json& { auto it = body.find(k); return it == body.end() ? empty : *it; };

        // ---- validate everything first ----
        const json& mi = sec("measure_info");
        c.OnlyKnown(mi, "measure_info", { "material", "spot_index", "user", "probe_power_mW", "temperature_K",
            "wavelength_nm", "pump_wavelength_nm", "pump_power_mW", "pump_pol_deg", "meas_type", "pump_type",
            "time_resolve", "temperature_dependence", "magnetic_dependence", "loop", "wait_between_steps",
            "wait_seconds", "input_polarization", "output_polarization" });
        CString material, spot, user, inPol, outPol;
        double power = 0, temp = 0, wl = 0, pumpWl = 0, pumpPow = 0, pumpPol = 0, wait = 0;
        int measType = 0, pumpType = 0;
        BOOL timeRes = 0, tempDep = 0, magDep = 0, loop = 0, enWait = 0;
        bool hMat = c.Text(mi, "material", "measure_info", material);
        bool hSpot = c.Text(mi, "spot_index", "measure_info", spot);
        bool hUser = c.Text(mi, "user", "measure_info", user);
        bool hPow = c.Num(mi, "probe_power_mW", "measure_info", kProbePower_mW, power);
        bool hTemp = c.Num(mi, "temperature_K", "measure_info", Range{ 0.0, 400.0 }, temp);
        bool hWl = c.Num(mi, "wavelength_nm", "measure_info", kWavelength_nm, wl);
        bool hPWl = c.Num(mi, "pump_wavelength_nm", "measure_info", kWavelength_nm, pumpWl);
        bool hPPow = c.Num(mi, "pump_power_mW", "measure_info", kPumpPower_mW, pumpPow);
        bool hPPol = c.Num(mi, "pump_pol_deg", "measure_info", kAngle_deg, pumpPol);
        bool hType = c.Int(mi, "meas_type", "measure_info", Range{ 0, 4 }, measType);
        bool hPType = c.Int(mi, "pump_type", "measure_info", Range{ 0, 3 }, pumpType);
        bool hTR = c.Bool(mi, "time_resolve", "measure_info", timeRes);
        bool hTD = c.Bool(mi, "temperature_dependence", "measure_info", tempDep);
        bool hMD = c.Bool(mi, "magnetic_dependence", "measure_info", magDep);
        bool hLoop = c.Bool(mi, "loop", "measure_info", loop);
        bool hEW = c.Bool(mi, "wait_between_steps", "measure_info", enWait);
        bool hWait = c.Num(mi, "wait_seconds", "measure_info", kWait_s, wait);
        bool hIn = c.OneOf(mi, "input_polarization", "measure_info", { "P", "S", "R", "L" }, inPol);
        bool hOut = c.OneOf(mi, "output_polarization", "measure_info", { "P", "S", "R", "L" }, outPol);

        const json& an = sec("andor");
        c.OnlyKnown(an, "andor", { "exposure_s", "em_gain" });
        double expo = 0; int gain = 0;
        bool hExpo = c.Num(an, "exposure_s", "andor", kExposure_s, expo);
        bool hGain = c.Int(an, "em_gain", "andor", kEMGain, gain);

        const json& ps = sec("pshg");
        c.OnlyKnown(ps, "pshg", { "angle_binning", "average_iteration" });
        int angBin = 0, iter = 0;
        bool hAngBin = c.Int(ps, "angle_binning", "pshg", kBinning, angBin);
        bool hIter = c.Int(ps, "average_iteration", "pshg", kIteration, iter);

        const json& ts = sec("temperature_scan");
        c.OnlyKnown(ts, "temperature_scan", { "end_K", "step_K" });
        double tEnd = 0, tStep = 0;
        bool hTEnd = c.Num(ts, "end_K", "temperature_scan", kTemperature_K, tEnd);
        bool hTStep = c.Num(ts, "step_K", "temperature_scan", kTempStep_K, tStep);

        const json& ms = sec("magnetic_scan");
        c.OnlyKnown(ms, "magnetic_scan", { "start_mT", "end_mT", "binning" });
        double fStart = 0, fEnd = 0; int fBin = 0;
        bool hFStart = c.Num(ms, "start_mT", "magnetic_scan", kField_mT, fStart);
        bool hFEnd = c.Num(ms, "end_mT", "magnetic_scan", kField_mT, fEnd);
        bool hFBin = c.Int(ms, "binning", "magnetic_scan", kBinning, fBin);

        const json& ds = sec("delay_scan");
        c.OnlyKnown(ds, "delay_scan", { "start_mm", "end_mm", "step_mm" });
        double dStart = 0, dEnd = 0, dStep = 0;
        bool hDStart = c.Num(ds, "start_mm", "delay_scan", kDelayPos_mm, dStart);
        bool hDEnd = c.Num(ds, "end_mm", "delay_scan", kDelayPos_mm, dEnd);
        bool hDStep = c.Num(ds, "step_mm", "delay_scan", kDelayStep_mm, dStep);

        const json& pp = sec("pump_power_scan");
        c.OnlyKnown(pp, "pump_power_scan", { "start_mW", "end_mW", "binning" });
        double pStart = 0, pEnd = 0; int pBin = 0;
        bool hPStart = c.Num(pp, "start_mW", "pump_power_scan", kPumpPower_mW, pStart);
        bool hPEnd = c.Num(pp, "end_mW", "pump_power_scan", kPumpPower_mW, pEnd);
        bool hPBin = c.Int(pp, "binning", "pump_power_scan", kBinning, pBin);

        if ((hExpo || hGain) && (d.m_andor_inAcquisition.load() || d.m_andorParams.enable_preview))
            c.errors.push_back("andor: camera is acquiring or in preview; stop it before changing exposure or gain");

        if (!c.errors.empty()) {
            out = Err("invalid_params", "Nothing was changed");
            out["details"] = c.errors;
            return 400;
        }

        // ---- apply, page by page, like a person typing and pressing the page's save button ----
        // Note: each touched page is rewritten from its member variables, so text that someone
        // typed on that page but did not save is replaced by the last saved value.
        json applied = json::object();

        if (!mi.empty()) {
            CMeasureInfo& p = d.m_pageMeasureInfo;
            if (hMat) p.m_material_name = material;
            if (hSpot) p.m_spot_index = spot;
            if (hUser) p.m_user_name = user;
            if (hPow) p.m_power = (float)power;
            if (hTemp) p.m_temperature = (float)temp;
            if (hWl) p.m_wavelength = wl;
            if (hPWl) p.m_pump_wavelength = pumpWl;
            if (hPPow) p.m_pump_power = (float)pumpPow;
            if (hPPol) p.m_pump_pol = (float)pumpPol;
            if (hType) p.m_meas_type = measType;
            if (hPType) p.m_pump_type = pumpType;
            if (hTR) p.m_time_resolved = timeRes;
            if (hTD) p.m_temperature_dependence = tempDep;
            if (hMD) p.m_magnetic_dependence = magDep;
            if (hLoop) p.m_loop = loop;
            if (hEW) p.m_enable_wait = enWait;
            if (hWait) p.m_wait = wait;
            p.UpdateData(FALSE);
            if (hIn) p.m_input_polarization.SetCurSel(p.m_input_polarization.FindStringExact(-1, inPol));
            if (hOut) p.m_output_polarization.SetCurSel(p.m_output_polarization.FindStringExact(-1, outPol));
            p.OnBnClickedButton81();                 // the page's Save button
            applied["measure_info"] = mi;
        }
        if (!an.empty()) {
            CAndorParams& p = d.m_pageAndorParams;
            if (hExpo) p.m_exposure_time = expo;
            if (hGain) p.m_emgain = gain;
            p.UpdateData(FALSE);
            d.SaveAndorConfigs();                    // saves the page and pushes the values to the camera
            applied["andor"] = an;
        }
        if (!ps.empty()) {
            CPSHGParams& p = d.m_pagePSHGParams;
            if (hAngBin) p.m_angle_binning = angBin;
            if (hIter) p.m_iteration = iter;
            p.UpdateData(FALSE);
            p.saveConfigs();
            applied["pshg"] = ps;
        }
        if (!ts.empty()) {
            CMontana& p = d.m_pageMontana;
            if (hTEnd) p.m_dep_end_temp = (float)tEnd;
            if (hTStep) p.m_dep_temp_interval = (float)tStep;
            p.UpdateData(FALSE);
            p.saveConfigs();
            applied["temperature_scan"] = ts;
        }
        if (!ms.empty()) {
            CMagnet& p = d.m_pageMagnet;
            if (hFStart) p.m_startField = fStart;
            if (hFEnd) p.m_endField = fEnd;
            if (hFBin) p.m_Fieldbinning = fBin;
            p.UpdateData(FALSE);
            p.saveConfigs();
            applied["magnetic_scan"] = ms;
        }
        if (!ds.empty()) {
            CDelayStageParams& p = d.m_pageDelayStage;
            // The page shows mm when m_enable_mm_unit == 0, otherwise ps (1 ps = 0.15 mm).
            double k = (p.m_enable_mm_unit == 0) ? 1.0 : 1.0 / 0.15;
            if (hDStart) p.m_start_position = (float)(dStart * k);
            if (hDEnd) p.m_end_position = (float)(dEnd * k);
            if (hDStep) p.m_interval_position = (float)(dStep * k);
            p.UpdateData(FALSE);
            p.saveConfigs(true);
            applied["delay_scan"] = ds;
        }
        if (!pp.empty()) {
            CPumpPower& p = d.m_pagePumpPower;
            if (hPStart) p.m_power_start = (float)pStart;
            if (hPEnd) p.m_power_end = (float)pEnd;
            if (hPBin) p.m_power_binning = pBin;
            p.UpdateData(FALSE);
            p.saveConfigs();
            applied["pump_power_scan"] = pp;
        }

        out = json{ { "ok", true }, { "applied", applied } };
        return 200;
    }

    // ------------------------------------------------------------------ set_scan_order
    // Body: { "order": ["magnetic", "temperature", ...] }   outer -> inner, all 7 axes
    int SetScanOrder(const json& body, json& out)
    {
        auto it = body.find("order");
        if (it == body.end() || !it->is_array() || it->size() != AX_COUNT) {
            out = Err("bad_request", "\"order\" must list all 7 axes, outer to inner: temperature, magnetic, "
                "time_resolve, pshg_iteration, pshg_type, pshg_angle, pump");
            return 400;
        }
        std::array<int, AX_COUNT> order;
        for (int p = 0; p < AX_COUNT; ++p) {
            const json& v = (*it)[p];
            int a = v.is_string() ? AxisFromName(v.get<std::string>()) : -1;
            if (a < 0) { out = Err("bad_request", "Unknown axis at position " + std::to_string(p + 1)); return 400; }
            order[p] = a;
        }
        CString err;
        if (!d.ApplyScanOrder(order, err)) { out = Err("invalid_scan_order", U8(err)); return 409; }
        d.FillOrderList();
        out = json{ { "ok", true }, { "order", *it } };
        return 200;
    }

    // ------------------------------------------------------------------ start_batch
    // Body: {} . Runs the same checks as the Start button, then presses it.
    int StartBatch(const json&, json& out)
    {
        if (d.m_thread_integratedMeasurement_running.load()) {
            out = Err("already_running", "A batch is already running"); return 409;
        }
        if (!d.CheckState(1)) {
            out = Err("devices_not_ready", "Devices required for this measurement type are not all connected; see /api/v1/status/devices");
            return 409;
        }
        if (d.m_andorParams.enable_preview) {
            out = Err("preview_enabled", "Andor preview is on; it must be off to start a batch"); return 409;
        }
        if (d.m_andor_follow_stabilizer && !d.m_perf_running.load()) {
            out = Err("stabilizer_not_running", "follow_stabilizer is on but the beam stabilizer is not running"); return 409;
        }
        {
            std::array<int, AX_COUNT> order;
            for (int i = 0; i < AX_COUNT; ++i) order[i] = (int)d.m_orderList.GetItemData(i);
            CString err;
            if (!d.ApplyScanOrder(order, err)) { out = Err("invalid_scan_order", U8(err)); return 409; }
        }

        d.OnBnClickedButton7();                      // the Start button

        if (!d.m_thread_integratedMeasurement_running.load()) {
            out = Err("start_failed", "The batch did not start; check the acquisition software window");
            return 500;
        }
        out = json{ { "ok", true }, { "started", true }, { "started_at", U8(d.m_expDate + d.m_expTime) } };
        return 200;
    }
};

LRESULT CbeamStabilizerDlg::OnAgentCommand(WPARAM, LPARAM lParam)
{
    std::shared_ptr<AgentCommand> cmd = AgentServer::TakeCommand(reinterpret_cast<void*>(lParam));
    if (!cmd) return 0;
    if (!AgentServer::BeginCommand(*cmd)) return 0;   // the server gave up waiting: do NOT execute

    int status = 500;
    json result;
    try {
        json body = cmd->body.empty() ? json::object() : json::parse(cmd->body);
        if (!body.is_object()) { status = 400; result = Err("bad_request", "Body must be a JSON object"); }
        else {
            AgentCommandImpl impl{ *this };
            status = impl.Run(cmd->name, body, result);
        }
    }
    catch (const json::parse_error&) { status = 400; result = Err("bad_json", "Body is not valid JSON"); }
    catch (const std::exception& e) { status = 500; result = Err("internal_error", e.what()); }

    std::string text = result.dump(-1, ' ', false, json::error_handler_t::replace);
    AppendAgentLog(cmd->name, cmd->body, status, text);
    m_agentServer.UpdateSnapshot(BuildAgentSnapshot());   // the next GET already shows the change
    AgentServer::FinishCommand(*cmd, status, text);
    return 0;
}