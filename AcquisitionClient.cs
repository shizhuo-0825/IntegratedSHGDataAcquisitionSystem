// AcquisitionClient.cs -- client for the acquisition software's local AgentServer.
// Drop into the Database Manager (e.g. DXApplication2.Common/Agent/) and register the
// methods as agent tools (suggested tool definitions at the bottom of this file).

using System;
using System.Collections.Generic;
using System.IO;
using System.Linq;
using System.Net.Http;
using System.Net.Http.Headers;
using System.Text;
using System.Threading;
using System.Threading.Tasks;

public sealed class AcquisitionClient : IDisposable
{
    public static readonly string[] Sections = { "meta", "batch", "measure_info", "devices", "params", "last_measurement" };
    public static readonly string[] Axes =
        { "temperature", "magnetic", "time_resolve", "pshg_iteration", "pshg_type", "pshg_angle", "pump" };

    private readonly HttpClient _http;
    private readonly string _tokenPath;

    /// <param name="tokenPath">Full path of agent_token.txt next to the acquisition .exe.</param>
    public AcquisitionClient(string tokenPath, int port = 8765)
    {
        _tokenPath = tokenPath;
        _http = new HttpClient
        {
            BaseAddress = new Uri($"http://127.0.0.1:{port}/"),
            Timeout = Timeout.InfiniteTimeSpan          // each call sets its own timeout below
        };
    }

    // ------------------------------------------------------------------ reads

    /// <summary>Server JSON as-is (always a JSON object, also on errors).</summary>
    public Task<string> GetStatusJsonAsync(string section = null, CancellationToken ct = default)
    {
        if (section != null && Array.IndexOf(Sections, section) < 0)
            return Task.FromResult(Error("unknown_section", "Valid sections: " + string.Join(", ", Sections)));
        string path = section == null ? "api/v1/status" : "api/v1/status/" + section;
        return SendAsync(HttpMethod.Get, path, null, TimeSpan.FromSeconds(3), ct);
    }

    // ------------------------------------------------------------------ writes
    // The server waits up to 5 s for the UI thread to start a command and 30 s for it to
    // finish, so writes get a longer client timeout than reads.

    /// <param name="paramsJson">e.g. {"andor":{"exposure_s":2},"pshg":{"angle_binning":36}}</param>
    public Task<string> SetParamsAsync(string paramsJson, CancellationToken ct = default)
        => SendAsync(HttpMethod.Post, "api/v1/params", paramsJson, TimeSpan.FromSeconds(40), ct);

    /// <param name="outerToInner">All 7 axis names, outermost first.</param>
    public Task<string> SetScanOrderAsync(IEnumerable<string> outerToInner, CancellationToken ct = default)
    {
        string body = "{\"order\":[" + string.Join(",", outerToInner.Select(a => "\"" + a.Replace("\"", "") + "\"")) + "]}";
        return SendAsync(HttpMethod.Post, "api/v1/scan_order", body, TimeSpan.FromSeconds(40), ct);
    }

    /// <summary>
    /// Starts the batch with the current parameters. The human gate is the
    /// "Allow agent control" checkbox in the acquisition software.
    /// </summary>
    public Task<string> StartBatchAsync(CancellationToken ct = default)
        => SendAsync(HttpMethod.Post, "api/v1/batch/start", "{}", TimeSpan.FromSeconds(40), ct);

    /// <summary>
    /// One point with the current parameters, like the "Single Measurement" button.
    /// Andor: returns when the exposure has started; poll last_measurement until seq > seq_before.
    /// DRR: the reply already contains the lock-in values.
    /// </summary>
    public Task<string> SingleMeasurementAsync(CancellationToken ct = default)
        => SendAsync(HttpMethod.Post, "api/v1/single_measurement", "{}", TimeSpan.FromSeconds(40), ct);

    /// <summary>
    /// Moves one device, like filling its page and pressing its Move/Go/Set button.
    /// Returns when the movement has started; poll the devices section to see when it is done.
    /// </summary>
    /// <param name="moveJson">
    /// {"device":"polarizers","polarizer_deg":30,"analyzer_deg":120}
    /// {"device":"pump","power_mW":5}   or   {"device":"pump","pol_deg":45}
    /// {"device":"temperature","target_K":10,"mode":"ramp_by_temp","rate":2}   (mode, rate optional)
    /// {"device":"magnet","field_mT":0.3}
    /// {"device":"delay","position_mm":1.5}
    /// </param>
    public Task<string> MoveAsync(string moveJson, CancellationToken ct = default)
        => SendAsync(HttpMethod.Post, "api/v1/move", moveJson, TimeSpan.FromSeconds(40), ct);

    /// <summary>Always allowed; does not depend on the acquisition UI thread.</summary>
    public Task<string> StopBatchAsync(CancellationToken ct = default)
        => SendAsync(HttpMethod.Post, "api/v1/batch/stop", "{}", TimeSpan.FromSeconds(3), ct);

    // ------------------------------------------------------------------ transport

    private async Task<string> SendAsync(HttpMethod method, string path, string body, TimeSpan timeout, CancellationToken ct)
    {
        // The token changes every time the acquisition software starts, so read it on every call.
        string token;
        try { token = File.ReadAllText(_tokenPath).Trim(); }
        catch (Exception) { return Error("acquisition_not_running", "Token file not found; the acquisition software is probably not running."); }

        using (var cts = CancellationTokenSource.CreateLinkedTokenSource(ct))
        using (var req = new HttpRequestMessage(method, path))
        {
            cts.CancelAfter(timeout);
            req.Headers.Authorization = new AuthenticationHeaderValue("Bearer", token);
            if (body != null) req.Content = new StringContent(body, Encoding.UTF8, "application/json");
            try
            {
                using (var res = await _http.SendAsync(req, cts.Token).ConfigureAwait(false))
                    return await res.Content.ReadAsStringAsync().ConfigureAwait(false);
            }
            catch (HttpRequestException)
            {
                return Error("unreachable", "Acquisition software did not answer on 127.0.0.1.");
            }
            catch (OperationCanceledException) when (!ct.IsCancellationRequested)
            {
                // For a write this means the result is unknown: read the status before retrying.
                return Error("timeout", "No answer within " + (int)timeout.TotalSeconds + " s; read the status before retrying.");
            }
        }
    }

    private static string Error(string code, string message) =>
        "{\"ok\":false,\"error\":\"" + code + "\",\"message\":\"" + message.Replace("\"", "'") + "\"}";

    public void Dispose() => _http.Dispose();
}

/*
=============================== Suggested agent tools ===============================

get_acquisition_status
  Read-only view of the SHG acquisition software on this PC.
  section (optional): meta | batch | measure_info | devices | params | last_measurement.
  Prefer one section.
  How to read it:
  - "stale": true means the application has not refreshed for > 3 s (its UI may be frozen);
    treat every value as outdated.
  - For a device with "connected": false, its numbers (positions, temperatures, field, lock-in
    values) are the last known values from an earlier session or the config file, NOT live
    readings. Only trust them as live when "connected" is true.
  - magnet "status" is "unknown" until the magnet has been connected in this session; that is
    expected, not a fault.
  - Polarizer angles are the last commanded values, not a read-back. Magnetic fields are in mT.
  - Pump: ONE motor serves both pump power and pump polarization. devices.pump_motor.active
    (= measure_info.pump_type_name: power | polarization | static | none) says which meaning
    applies now. power_mode and polarization_mode give the same motor position read both ways;
    only the active one describes the real setup. power_mW_estimated comes from the power
    calibration (Pmin + (Pmax - Pmin) * |sin^3(angle - angle_at_min)|) and is only as good as
    that calibration. recorded_pump_power_mW / recorded_pump_pol_deg are what the next
    database.csv row will contain. params.pump_scan.power / .polarization: only the one with
    used_in_batch = true is scanned; "points" is the number of pump steps in a batch.

set_acquisition_params
  Changes measurement parameters exactly like typing them in and pressing the page's Save button.
  Only send the fields to change. Refused while a batch runs. All-or-nothing: if any field is
  invalid, nothing changes and "details" lists every problem.
  body sections and fields:
    measure_info: material, spot_index, user (text, no \ / : * ? " < > |), probe_power_mW,
                  temperature_K, wavelength_nm, pump_wavelength_nm, pump_power_mW, pump_pol_deg,
                  meas_type (0 RA SHG, 1 P SHG, 2 SHG Imaging, 3 DRR, 4 White Light), pump_type (0-3),
                  time_resolve, temperature_dependence, magnetic_dependence, loop,
                  wait_between_steps (bool), wait_seconds, input_polarization / output_polarization (P|S|R|L)
    andor:            exposure_s, em_gain         (refused while the camera acquires or previews)
    pshg:             angle_binning, average_iteration
    temperature_scan: end_K, step_K
    magnetic_scan:    start_mT, end_mT, binning
    delay_scan:       start_mm, end_mm, step_mm   (relative to the delay-stage home)
    pump_power_scan:  start_mW, end_mW, binning

set_scan_order
  order: all 7 axes, outermost first: temperature, magnetic, time_resolve, pshg_iteration,
  pshg_type, pshg_angle, pump. pshg_type must be outside pshg_angle.

start_batch
  Starts the batch with the current parameters.
  Before calling: read status and check the needed devices are connected and the parameters are
  what the user asked for.

single_measurement
  Takes one point with the current parameters (same as the "Single Measurement" button), for quick
  checks before a batch. Refused during a batch or while the camera is acquiring.
  - Andor types: the reply says started and gives seq_before and expected_seconds. Wait about
    expected_seconds, then poll get_acquisition_status(section="last_measurement") every ~1 s until
    seq > seq_before. If paused_by_stabilizer is true the exposure waits for the beam stabilizer.
  - DRR: the reply already contains lockin_x / lockin_y.
  Reading last_measurement (Andor): ok=false means the image could not be read or saved.
  saturated_pixels > 0 means part of the image is at or above saturation_threshold (too bright:
  lower exposure or EM gain). max close to min with a low mean usually means no signal (shutter,
  beam path, focus). Values are raw counts of the whole saved frame (ROI if ROI is enabled).

move_device
  Moves one instrument; refused during a batch. One device per call. Returns "accepted" as soon as
  the movement starts; then poll get_acquisition_status(section="devices") until it is done.
  body (JSON):
    polarizers:  {"device":"polarizers","polarizer_deg":a,"analyzer_deg":b}   either or both.
                 Angles mean the same as the boxes on the PSHG page. Done when
                 devices.polarizers.moving is false.
    pump:        {"device":"pump","power_mW":p}  or  {"device":"pump","pol_deg":a}  (exactly one).
                 The pump has ONE motor: power moves are refused in polarization mode and the other
                 way round; change measure_info.pump_type with set_acquisition_params first.
                 power_mW is converted with the power calibration; outside the calibrated range the
                 motor goes to the nearest end (reply has a warning). Done when
                 devices.pump_motor.moving is false.
    temperature: {"device":"temperature","target_K":t,"mode":"ramp_by_temp|ramp_by_time|direct",
                 "rate":r}   mode and rate optional (default: what the Montana page shows).
                 Refused while a ramp runs. Done when devices.montana.ramping is false and
                 temperature_K is close to target_K; temperatures settle slowly, poll every few seconds.
    magnet:      {"device":"magnet","field_mT":f}. Done when current_field_mT equals target_field_mT.
                 While the magnet moves the acquisition UI is busy, so status may become stale briefly.
    delay:       {"device":"delay","position_mm":x} relative to the delay-stage home.
                 Done when devices.delay_stage.relative_mm reaches x.
  Errors: not_connected, moving, ramping, wrong_pump_mode (409); invalid_params (400, lists every problem).

stop_batch
  Stops the running batch after the current step. Always allowed.

Errors common to all writes:
  control_disabled (403): "Allow agent control" is unchecked in the acquisition software; ask the
                          user to check it. Do not retry on your own.
  ui_timeout with executed:false (504): nothing happened; safe to retry once.
  ui_timeout_after_start / timeout: result unknown; read the status before retrying.
======================================================================================
*/
