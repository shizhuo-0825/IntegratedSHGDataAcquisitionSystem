// AcquisitionClient.cs -- read-only client for the acquisition software's local AgentServer.
// Drop into the Database Manager (e.g. DXApplication2.Common/Agent/) and register
// GetStatusJsonAsync as an agent tool (see the tool definition at the bottom).

using System;
using System.IO;
using System.Net.Http;
using System.Net.Http.Headers;
using System.Threading;
using System.Threading.Tasks;

public sealed class AcquisitionClient : IDisposable
{
    public static readonly string[] Sections = { "meta", "batch", "measure_info", "devices", "params" };

    private readonly HttpClient _http;
    private readonly string _tokenPath;

    /// <param name="tokenPath">Full path of agent_token.txt next to the acquisition .exe.</param>
    public AcquisitionClient(string tokenPath, int port = 8765)
    {
        _tokenPath = tokenPath;
        _http = new HttpClient
        {
            BaseAddress = new Uri($"http://127.0.0.1:{port}/"),
            Timeout = TimeSpan.FromSeconds(3)
        };
    }

    /// <summary>
    /// Returns the server's JSON as-is (always a JSON object, also on errors),
    /// so the agent can read "ok", "stale", "snapshot_age_ms" and "data" itself.
    /// </summary>
    public async Task<string> GetStatusJsonAsync(string section = null, CancellationToken ct = default)
    {
        if (section != null && Array.IndexOf(Sections, section) < 0)
            return Error("unknown_section", "Valid sections: " + string.Join(", ", Sections));

        // The token changes every time the acquisition software starts, so read it on every call.
        string token;
        try { token = File.ReadAllText(_tokenPath).Trim(); }
        catch (Exception) { return Error("acquisition_not_running", "Token file not found; the acquisition software is probably not running."); }

        string path = section == null ? "api/v1/status" : "api/v1/status/" + section;
        using (var req = new HttpRequestMessage(HttpMethod.Get, path))
        {
            req.Headers.Authorization = new AuthenticationHeaderValue("Bearer", token);
            try
            {
                using (var res = await _http.SendAsync(req, ct).ConfigureAwait(false))
                    return await res.Content.ReadAsStringAsync().ConfigureAwait(false);
            }
            catch (HttpRequestException)
            {
                return Error("unreachable", "Acquisition software did not answer on 127.0.0.1.");
            }
            catch (TaskCanceledException) when (!ct.IsCancellationRequested)
            {
                return Error("timeout", "Acquisition software did not answer within 3 s.");
            }
        }
    }

    private static string Error(string code, string message) =>
        "{\"ok\":false,\"error\":\"" + code + "\",\"message\":\"" + message.Replace("\"", "'") + "\"}";

    public void Dispose() => _http.Dispose();
}

/*
Suggested tool definition for the agent (adapt to the format used in AgentTools.cs):

name: get_acquisition_status
description:
  Read-only view of the SHG acquisition software running on this PC: batch progress and scan order,
  measurement info, device connection and state (Andor, shutters, polarizers, pump, delay stage,
  Montana cryostat, lock-in, magnet, beam stabilizer) and scan parameters.
  Values are cached by the application. If "stale" is true the application has not refreshed the
  snapshot for more than 3 s (its UI may be frozen), so treat the values as outdated.
  Polarizer angles are the last commanded values, not a read-back.
parameters:
  section (optional, string, one of: meta, batch, measure_info, devices, params).
  Omit to get everything; prefer a single section to keep the answer short.
*/
