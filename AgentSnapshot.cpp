// AgentSnapshot.cpp -- builds the read-only status snapshot served by AgentServer.
//
// Runs on the UI thread (called from OnTimer). Rules for this file:
//   * read cached member variables only -- NO hardware / serial / SDK calls here;
//   * never show a message box;
//   * never throw out of BuildAgentSnapshot().
// Uses the normal precompiled header (unlike AgentServer.cpp).

#include "pch.h"
#include "beamStabilizerDlg.h"
#include "json.hpp"

using json = nlohmann::json;

namespace {

    std::string U8(const CString& s) { return std::string(CW2A(s, CP_UTF8)); }
    std::string U8(const std::wstring& s) { return std::string(CW2A(s.c_str(), CP_UTF8)); }

    const char* MeasTypeName(int t)
    {
        switch (t) {
        case 0: return "RA SHG";
        case 1: return "P SHG";
        case 2: return "SHG Imaging";
        case 3: return "DRR";
        case 4: return "White Light Imaging";
        default: return "unknown";
        }
    }

    const char* PumpModeName(int t)   // measure_info.pump_type, radio buttons on the MeasureInfo page
    {
        switch (t) {
        case 0: return "power";          // "Pump: Power Dep."
        case 1: return "polarization";   // "Pump: Pol. Dep."
        case 2: return "static";         // "Pump: Static"
        case 3: return "none";           // "Pump: None"
        default: return "unknown";
        }
    }

    const char* AxisName(int a)
    {
        static const char* names[] = { "temperature", "magnetic", "time_resolve", "pshg_iteration",
                                       "pshg_type", "pshg_angle", "pump" };
        return (a >= 0 && a < 7) ? names[a] : "unknown";
    }

    const char* StabilizerStateName(int s)   // see comment on m_warning_beam_stabilizer_state
    {
        switch (s) {
        case 0: return "idle";
        case 1: return "unstable";
        case 2: return "stable";
        case 3: return "ready";
        default: return "unknown";
        }
    }

    const char* MagnetStatusName(int s)
    {
        switch (s) {
        case 0: return "uninitialized";
        case 1: return "initialized_down";
        case 2: return "initialized_up";
        default: return "unknown";
        }
    }

    std::string LocalTimeIso()
    {
        SYSTEMTIME st; GetLocalTime(&st);
        char buf[32];
        sprintf_s(buf, "%04d-%02d-%02dT%02d:%02d:%02d", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
        return buf;
    }

    std::string JsonText(const json& j)
    {
        // 'replace' turns invalid UTF-8 (e.g. odd characters in a sample name) into U+FFFD instead of throwing.
        return j.dump(-1, ' ', false, json::error_handler_t::replace);
    }

} // namespace

std::map<std::string, std::string> CbeamStabilizerDlg::BuildAgentSnapshot()
{
    std::map<std::string, std::string> out;
    try {
        const MeasureInfo& mi = m_measureInfo;
        const bool* hw = mi.hardwareConnection;   // 0 Andor, 1 probe shutter, 2 RA motor, 3 polarizers,
        const bool* sw = mi.softwareConnection;   // 4 stabilizer motors, 6 pump shutter, 7 pump motor,
        // 8 delay stage, 9 Montana, 10 lock-in, 12 magnet

// ---------------- meta ----------------
        out["meta"] = JsonText({
            { "app", "IntegratedSHGDataAcquisitionSystem" },
            { "api", 1 },
            { "local_time", LocalTimeIso() },
            { "note", "Values are cached by the application; positions are the last commanded or polled values." }
            });

        // ---------------- batch / scheduler ----------------
        {
            json axes = json::array();
            for (int pos = 0; pos < AX_COUNT; ++pos) {
                int axis = -1;
                for (int a = 0; a < AX_COUNT; ++a) if (m_coding_index[a] == pos) { axis = a; break; }
                int idx = m_number_coding[pos].load();
                axes.push_back({
                    { "level", pos + 1 },                 // 1 = outermost
                    { "axis", AxisName(axis) },
                    { "enabled", idx >= 0 },
                    { "index", idx >= 0 ? json(idx) : json(nullptr) },
                    { "count", idx >= 0 ? json(m_max_number_coding[pos]) : json(nullptr) }
                    });
            }
            out["batch"] = JsonText({
                { "running", m_thread_integratedMeasurement_running.load() },
                { "in_batch", m_inBatchMeas },
                { "loop_enabled", m_loop_enabled },
                { "started", U8(m_expDate + m_expTime) },
                { "scan_order", axes },                    // outer -> inner, with current counters
                { "andor_in_acquisition", m_andor_inAcquisition.load() },
                { "andor_paused", m_andor_acquisition_pause != FALSE }
                });
        }

        // ---------------- measurement info (what will be written to database.csv) ----------------
        out["measure_info"] = JsonText({
            { "meas_type", mi.meas_type },
            { "meas_type_name", MeasTypeName(mi.meas_type) },
            { "pump_type", mi.pump_type },
            { "pump_type_name", PumpModeName(mi.pump_type) },
            { "material", U8(mi.material_name) },
            { "spot_index", U8(mi.spot_index) },
            { "user", U8(mi.user_name) },
            { "probe_power_mW", mi.power },
            { "temperature_K", mi.temperature },
            { "wavelength_nm", mi.wavelength },
            { "pump_wavelength_nm", mi.pump_wavelength },
            { "pump_power_mW", mi.pump_pow },
            { "pump_pol_deg", mi.pump_pol },
            { "input_polarization", U8(mi.input_polarization) },
            { "output_polarization", U8(mi.output_polarization) },
            { "time_resolve", mi.time_resolve },
            { "temperature_dependence", mi.temp_dep },
            { "magnetic_dependence", mi.magnetic_dep },
            { "loop", mi.loop },
            { "wait_between_steps", mi.enable_wait },
            { "wait_seconds", mi.wait_seconds },
            { "manual_save_path", mi.manually_select_save_path },
            { "save_folder", U8(mi.manual_folder_path) }
            });

        // ---------------- devices ----------------
        {
            json dev;

            dev["andor"] = {
                { "connected", hw[0] },
                { "config_saved", sw[0] },
                { "in_acquisition", m_andor_inAcquisition.load() },
                { "paused", m_andor_acquisition_pause != FALSE },
                { "sensor_temperature_C", m_andor_temperature_valid ? json(m_andor_temperature_c) : json(nullptr) },
                { "follow_stabilizer", m_andor_follow_stabilizer != FALSE },
                { "auto_shutter", m_andor_enable_shutter != FALSE },
                { "auto_motor", m_andor_enable_motor != FALSE }
            };

            dev["probe_shutter"] = { { "connected", hw[1] }, { "open", m_shutter_isOpen != FALSE } };
            dev["pump_shutter"] = { { "connected", hw[6] }, { "open", m_pump_shutter_isOpen } };
            dev["ra_motor"] = { { "connected", hw[2] }, { "enabled", sw[3] } };

            {
                const PSHGParams& p = m_pSHGParams;
                int pol = p.pol_ana_index[0], ana = p.pol_ana_index[1];
                dev["polarizers"] = {
                    { "connected", hw[3] },
                    { "dc_connected", m_dcConnected },
                    { "tdc_connected", m_tdcConnected },
                    { "home_set", sw[4] },
                    { "homed", sw[5] },
                    { "polarizer_deg_commanded", p.currPositions[pol] / p.realToStep[pol] },
                    { "analyzer_deg_commanded",  p.currPositions[ana] / p.realToStep[ana] },
                    { "rotation_dir", { p.rotation_dir[0], p.rotation_dir[1] } }
                };
            }

            {
                // One motor, two meanings. In power mode it turns the waveplate in front of a polarizer
                // (angle measured from absPosition[0]); in polarization mode the angle is measured
                // from absPosition[1]. Both readings are given; "active" says which one this batch uses.
                const pumpParams& pp = m_pumpParams;
                int type = mi.pump_type;
                double powAngle = (pp.currPosition - pp.absPosition[0]) / pp.real_to_step;
                double polAngle = (pp.currPosition - pp.absPosition[1]) / pp.real_to_step;
                double powNow = m_pagePumpPower.angleToPow(powAngle, pp.meas_powers[0], pp.meas_powers[1], pp.meas_angles[1]);
                dev["pump_motor"] = {
                    { "connected", hw[7] },
                    { "position_counts", pp.currPosition },
                    { "active", PumpModeName(type) },
                    { "power_mode", {
                        { "angle_deg", powAngle },
                        { "power_mW_estimated", powNow },
                        { "reference_zero_counts", pp.absPosition[0] } } },
                    { "polarization_mode", {
                        { "angle_deg", polAngle },
                        { "reference_zero_counts", pp.absPosition[1] } } },
                    { "power_calibration", {
                        { "max_power_mW", pp.meas_powers[0] },
                        { "min_power_mW", pp.meas_powers[1] },
                        { "angle_at_max_deg", pp.meas_angles[0] },
                        { "angle_at_min_deg", pp.meas_angles[1] } } },
                        // What the next database.csv row will contain for the pump columns:
                        // the motor-derived value for the scanned quantity, the typed value otherwise.
                        { "recorded_pump_power_mW", type == 0 ? powNow : (double)mi.pump_pow },
                        { "recorded_pump_pol_deg", type == 1 ? polAngle : (double)mi.pump_pol }
                };
            }

            dev["delay_stage"] = {
                { "connected", hw[8] },
                { "position_mm", m_delayStage.positions[0] },
                { "relative_mm", m_delayStage.positions[1] },
                { "home_mm", m_delayStage.positions[2] }
            };

            {
                // 114514 is the value OnAtsmTempReady writes when the read failed.
                bool tOk = hw[9] && m_montanaParams.current_temperature != 114514.0f;
                dev["montana"] = {
                    { "connected", hw[9] },
                    { "temperature_ok", tOk },
                    { "temperature_K", tOk ? json(m_montanaParams.current_temperature) : json(nullptr) },
                    { "target_K", m_montanaParams.target_temperature },
                    { "ramping", m_montana_atsm.IsRamping() },
                    { "ramp_progress", m_montana_atsm.GetRampProgress() }
                };
            }

            dev["lockin"] = {
                { "connected", hw[10] },
                { "x", m_lockinParams.values[0] },
                { "y", m_lockinParams.values[1] },
                { "sens", m_lockinParams.sens },
                { "time_const", m_lockinParams.time_const }
            };

            dev["magnet"] = {
                { "connected", hw[12] },
                { "current_field_mT", m_magnetParams.currentField },
                { "target_field_mT", m_magnetParams.targetField },
                { "status", MagnetStatusName(m_magnetParams.fieldStatus) }
            };

            {
                int st = m_warning_beam_stabilizer_state.load();
                dev["stabilizer"] = {
                    { "motors_connected", hw[4] },
                    { "started", sw[1] },
                    { "perf_running", m_perf_running.load() },
                    { "angle_camera_running", m_ang_running.load() },
                    { "position_camera_running", m_pos_running.load() },
                    { "state", st },
                    { "state_name", StabilizerStateName(st) },
                    { "is_encountering_warning", m_warning_beam_stabilizer_state.load() != 3 },
                    { "is_encountering_failure", m_stopStabilizerForIncorrectFrame.load() }
                };
            }

            out["devices"] = JsonText(dev);
        }

        // ---------------- scan parameters ----------------
        {
            json par;
            const AndorParams& a = m_andorParams;
            par["andor"] = {
                { "exposure_s", a.exposure_time }, { "em_gain", a.EMGain }, { "binning", a.binning },
                { "preamp_gain", a.pre_amplifier_gain }, { "shift_speed", a.shift_speed },
                { "readout_rate", a.read_out_rate }, { "preview", a.enable_preview },
                { "roi_enabled", a.enable_roi }, { "roi", { a.roi[0], a.roi[1], a.roi[2], a.roi[3] } }
            };
            const PSHGParams& p = m_pSHGParams;
            par["pshg"] = {
                { "angle_binning", p.SHG_angleBinning }, { "average_iteration", p.average_iteration },
                { "measurement_mode", p.measurement_mode }, { "full_round", p.enable_full_round }
            };
            par["temperature_scan"] = {
                { "end_K", m_montanaParams.temperature_dep[0] }, { "step_K", m_montanaParams.temperature_dep[1] }
            };
            par["magnetic_scan"] = {
                { "start_mT", m_magnetParams.fields[0] }, { "end_mT", m_magnetParams.fields[1] },
                { "binning", m_magnetParams.fieldBinning }
            };
            par["delay_scan"] = {
                { "start_mm", m_delayStage.positions[4] }, { "end_mm", m_delayStage.positions[5] },
                { "step_mm", m_delayStage.positions[6] }
            };
            {
                const pumpParams& pp = m_pumpParams;
                int type = m_measureInfo.pump_type;
                // Same point counts as initialize_coding(): power uses binning+1 points;
                // polarization uses binning points for a full round (0 and 360 are the same), else binning+1.
                int powPoints = pp.binning[0] + 1;
                int polPoints = pp.binning[1] + (pp.enable_full_round ? 0 : 1);
                par["pump_scan"] = {
                    { "mode", PumpModeName(type) },              // which of the two scans a batch would run
                    { "power", {
                        { "used_in_batch", type == 0 },
                        { "start_mW", pp.starts[0] }, { "end_mW", pp.ends[0] },
                        { "binning", pp.binning[0] }, { "points", powPoints } } },
                    { "polarization", {
                        { "used_in_batch", type == 1 },
                        { "start_deg", pp.starts[1] }, { "end_deg", pp.ends[1] },
                        { "binning", pp.binning[1] }, { "points", polPoints },
                        { "full_round", pp.enable_full_round } } }
                };
            }
            out["params"] = JsonText(par);
        }
    }
    catch (const std::exception& e) {
        // Never let a snapshot bug take down the UI thread; report it instead.
        out.clear();
        out["error"] = JsonText({ { "snapshot_error", e.what() } });
    }
    return out;
}