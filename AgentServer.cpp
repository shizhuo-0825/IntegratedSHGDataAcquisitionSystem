// AgentServer.cpp -- local HTTP server: snapshot reads, UI-thread commands, direct stop.
//
// IMPORTANT (Visual Studio): this file must be set to
//   C/C++ > Precompiled Headers > "Not Using Precompiled Headers"
// and must not include pch.h or any MFC header. httplib.h needs <winsock2.h>,
// which conflicts with the old <winsock.h> pulled in by MFC's <windows.h>.

#include "httplib.h"      // must come first (brings in winsock2.h / windows.h on Windows)
#include "AgentServer.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <mutex>
#include <random>
#include <sstream>
#include <thread>

namespace {

const int kApiVersion = 1;
const long long kStaleAfterMs = 3000;   // snapshot older than this is reported as stale

std::string RandomToken()
{
    std::random_device rd;                // MSVC: rand_s (crypto); Linux: /dev/urandom
    static const char* hex = "0123456789abcdef";
    std::string tok;
    for (int i = 0; i < 8; ++i) {         // 8 x 32 bit = 256 bit
        unsigned int v = rd();
        for (int k = 0; k < 8; ++k) { tok.push_back(hex[v & 0xF]); v >>= 4; }
    }
    return tok;
}

#ifdef _WIN32
std::wstring Utf8ToWide(const std::string& s)
{
    if (s.empty()) return std::wstring();
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &w[0], n);
    return w;
}
#endif

bool WriteTextFile(const std::string& pathUtf8, const std::string& text)
{
    FILE* f = nullptr;
#ifdef _WIN32
    if (_wfopen_s(&f, Utf8ToWide(pathUtf8).c_str(), L"wb") != 0) f = nullptr;
#else
    f = std::fopen(pathUtf8.c_str(), "wb");
#endif
    if (!f) return false;
    bool ok = std::fwrite(text.data(), 1, text.size(), f) == text.size();
    ok = (std::fclose(f) == 0) && ok;
    return ok;
}

void RemoveFile(const std::string& pathUtf8)
{
#ifdef _WIN32
    _wremove(Utf8ToWide(pathUtf8).c_str());
#else
    std::remove(pathUtf8.c_str());
#endif
}

// Constant-time comparison, so the token cannot be guessed byte by byte from timing.
bool SameToken(const std::string& a, const std::string& b)
{
    if (a.size() != b.size()) return false;
    unsigned char diff = 0;
    for (size_t i = 0; i < a.size(); ++i) diff |= (unsigned char)(a[i] ^ b[i]);
    return diff == 0;
}

void SendJson(httplib::Response& res, int status, const std::string& body)
{
    res.status = status;
    res.set_content(body, "application/json; charset=utf-8");
    res.set_header("Cache-Control", "no-store");
}

void SendError(httplib::Response& res, int status, const std::string& code, const std::string& message)
{
    // code and message are fixed ASCII strings from this file, so no JSON escaping is needed.
    SendJson(res, status, "{\"ok\":false,\"error\":\"" + code + "\",\"message\":\"" + message + "\"}");
}

bool IsLoopback(const std::string& host)
{
    return host == "127.0.0.1" || host == "::1" || host == "localhost";
}

} // namespace

struct AgentServer::Impl
{
    httplib::Server server;
    std::thread thread;
    std::atomic<bool> running{ false };
    int port = 0;
    std::string token;
    std::string tokenFile;

    std::mutex snapMutex;
    std::map<std::string, std::string> sections;   // section name -> JSON text
    unsigned long long seq = 0;                    // increases on every update
    std::chrono::steady_clock::time_point updatedAt;
    std::atomic<unsigned long long> snapSeq{ 0 };   // copy of seq readable without the lock
    std::atomic<unsigned long long> eventSeq{ 0 };  // increases on every PublishEvent()
    std::atomic<unsigned long long> eventSnap{ 0 }; // snapSeq at the time of the last event

    AgentServer::CommandSink sink;
    AgentServer::EmergencyStop emergencyStop;
    int takeTimeoutMs = 5000;      // UI thread must START the command within this time
    int finishTimeoutMs = 30000;   // ... and finish it within this time once started

    // Hands a command to the UI thread and waits for the result. Returns HTTP status.
    int Dispatch(const std::string& name, const std::string& body, std::string& out)
    {
        if (!sink) {
            out = "{\"ok\":false,\"error\":\"control_unavailable\",\"message\":\"The application did not register a command handler\"}";
            return 503;
        }
        auto cmd = std::make_shared<AgentCommand>();
        cmd->name = name;
        cmd->body = body;

        auto* holder = new std::shared_ptr<AgentCommand>(cmd);   // deleted by the UI thread
        if (!sink(holder)) {
            delete holder;
            out = "{\"ok\":false,\"error\":\"ui_unavailable\",\"message\":\"Could not post the command to the application window\"}";
            return 503;
        }

        std::unique_lock<std::mutex> lk(cmd->m);
        auto finished = [&] { return cmd->state.load() == 3; };
        if (!cmd->cv.wait_for(lk, std::chrono::milliseconds(takeTimeoutMs), finished)) {
            int expected = 0;
            if (cmd->state.compare_exchange_strong(expected, 2)) {
                // The UI thread never started it, and now never will.
                out = "{\"ok\":false,\"error\":\"ui_timeout\",\"executed\":false,"
                      "\"message\":\"The application UI did not respond in time; the command was NOT executed\"}";
                return 504;
            }
            // Already started by the UI thread: give it time to finish.
            if (!cmd->cv.wait_for(lk, std::chrono::milliseconds(finishTimeoutMs), finished)) {
                out = "{\"ok\":false,\"error\":\"ui_timeout_after_start\",\"executed\":\"unknown\","
                      "\"message\":\"The command started but did not finish in time; read /api/v1/status before retrying\"}";
                return 504;
            }
        }
        out = cmd->result;
        return cmd->status;
    }

    // Builds {"ok":true,...,"data":{...}} from the current snapshot.
    // If 'only' is non-empty, returns just that section. Returns HTTP status.
    int Render(const std::string& only, std::string& out)
    {
        std::lock_guard<std::mutex> lk(snapMutex);
        if (seq == 0) {
            out = "{\"ok\":false,\"error\":\"no_snapshot\",\"message\":\"No snapshot received from the application yet\"}";
            return 503;
        }
        long long ageMs = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - updatedAt).count();

        std::ostringstream os;
        os << "{\"ok\":true,\"api\":" << kApiVersion
           << ",\"snapshot_seq\":" << seq
           << ",\"snapshot_age_ms\":" << ageMs
           << ",\"stale\":" << (ageMs > kStaleAfterMs ? "true" : "false");

        if (!only.empty()) {
            auto it = sections.find(only);
            if (it == sections.end()) {
                std::ostringstream e;
                e << "{\"ok\":false,\"error\":\"unknown_section\",\"available\":[";
                bool first = true;
                for (const auto& kv : sections) { e << (first ? "" : ",") << "\"" << kv.first << "\""; first = false; }
                e << "]}";
                out = e.str();
                return 404;
            }
            os << ",\"section\":\"" << only << "\",\"data\":" << it->second << "}";
        }
        else {
            os << ",\"data\":{";
            bool first = true;
            for (const auto& kv : sections) {
                os << (first ? "" : ",") << "\"" << kv.first << "\":" << kv.second;
                first = false;
            }
            os << "}}";
        }
        out = os.str();
        return 200;
    }
};

AgentServer::AgentServer() : m_impl(new Impl) {}

AgentServer::~AgentServer() { Stop(); }

bool AgentServer::IsRunning() const { return m_impl->running.load(); }
int  AgentServer::Port() const { return m_impl->port; }

bool AgentServer::Start(const std::string& host, int port, const std::string& tokenFileUtf8, std::string* err)
{
    Impl& d = *m_impl;
    if (d.running.load()) return true;
    if (!IsLoopback(host)) { if (err) *err = "host must be a loopback address"; return false; }

    d.token = RandomToken();

    httplib::Server& s = d.server;
    // 4 workers: one may sit in a long-poll on /api/v1/events for up to 30 s; the others serve normal requests.
    s.new_task_queue = [] { return new httplib::ThreadPool(4); };

    // Exclusive bind: no other process (or a second copy of this program) may listen on the
    // same port and receive the agent's requests. httplib's default sets SO_REUSEADDR and then
    // SO_EXCLUSIVEADDRUSE on Windows; the two are mutually exclusive, so only REUSEADDR sticks.
    s.set_socket_options([](socket_t sock) {
        int one = 1;
#ifdef _WIN32
        setsockopt(sock, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, reinterpret_cast<const char*>(&one), sizeof(one));
#else
        setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, reinterpret_cast<const void*>(&one), sizeof(one));
#endif
    });
    s.set_read_timeout(5, 0);
    s.set_write_timeout(5, 0);
    s.set_payload_max_length(64 * 1024);

    // Every request must carry "Authorization: Bearer <token>".
    s.set_pre_routing_handler([&d](const httplib::Request& req, httplib::Response& res) {
        const std::string prefix = "Bearer ";
        std::string auth = req.get_header_value("Authorization");
        if (auth.compare(0, prefix.size(), prefix) != 0 || !SameToken(auth.substr(prefix.size()), d.token)) {
            SendError(res, 401, "unauthorized", "Missing or wrong token");
            return httplib::Server::HandlerResponse::Handled;
        }
        return httplib::Server::HandlerResponse::Unhandled;
    });

    s.Get("/api/v1/ping", [&d](const httplib::Request&, httplib::Response& res) {
        std::ostringstream os;
        os << "{\"ok\":true,\"server\":\"SHGAcquisition\",\"api\":" << kApiVersion
           << ",\"commands\":" << (d.sink ? "true" : "false") << ",\"sections\":[";
        {
            std::lock_guard<std::mutex> lk(d.snapMutex);
            bool first = true;
            for (const auto& kv : d.sections) { os << (first ? "" : ",") << "\"" << kv.first << "\""; first = false; }
        }
        os << "]}";
        SendJson(res, 200, os.str());
    });

    s.Get("/api/v1/status", [&d](const httplib::Request&, httplib::Response& res) {
        std::string body;
        int status = d.Render("", body);
        SendJson(res, status, body);
    });

    s.Get(R"(/api/v1/status/([A-Za-z0-9_]+))", [&d](const httplib::Request& req, httplib::Response& res) {
        std::string body;
        int status = d.Render(req.matches[1], body);
        SendJson(res, status, body);
    });

    // ---- events: long-poll. GET /api/v1/events?after=<event_seq>&timeout_s=<1..30, default 25> ----
    // Returns as soon as event_seq > after (with the first snapshot taken after that event),
    // or after the timeout with "changed": false. Waits by sleeping, no lock.
    s.Get("/api/v1/events", [&d](const httplib::Request& req, httplib::Response& res) {
        unsigned long long after = 0;
        int timeoutS = 25;
        try {
            if (req.has_param("after")) after = std::stoull(req.get_param_value("after"));
            if (req.has_param("timeout_s")) timeoutS = std::stoi(req.get_param_value("timeout_s"));
        }
        catch (...) { SendError(res, 400, "bad_request", "after and timeout_s must be numbers"); return; }
        if (timeoutS < 1) timeoutS = 1;
        if (timeoutS > 30) timeoutS = 30;

        auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(timeoutS);
        bool changed = false;
        while (d.running.load() && std::chrono::steady_clock::now() < deadline) {
            if (d.eventSeq.load() > after) { changed = true; break; }
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
        if (changed) {   // wait (at most 2 s) for a snapshot taken after the event
            auto until = std::chrono::steady_clock::now() + std::chrono::seconds(2);
            while (d.snapSeq.load() <= d.eventSnap.load() && std::chrono::steady_clock::now() < until)
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }

        std::string b, m, l;
        int st = d.Render("batch", b);
        if (st != 200) { SendJson(res, st, b); return; }
        d.Render("motor_events", m);
        d.Render("last_measurement", l);
        // Render() wraps each section; pull out just "data" by position: {"ok":true,...,"data":X}
        auto dataOf = [](const std::string& r) {
            size_t p = r.find(",\"data\":");
            return p == std::string::npos ? std::string("null") : r.substr(p + 8, r.size() - p - 9);
        };
        std::ostringstream os;
        os << "{\"ok\":true,\"changed\":" << (changed ? "true" : "false")
           << ",\"event_seq\":" << d.eventSeq.load()
           << ",\"data\":{\"batch\":" << dataOf(b)
           << ",\"motor_events\":" << dataOf(m)
           << ",\"last_measurement\":" << dataOf(l) << "}}";
        SendJson(res, 200, os.str());
    });

    // ---- commands: executed on the UI thread ----
    auto command = [&d](const char* name) {
        return [&d, name](const httplib::Request& req, httplib::Response& res) {
            std::string body;
            int status = d.Dispatch(name, req.body, body);
            SendJson(res, status, body);
        };
    };
    s.Post("/api/v1/params", command("set_params"));
    s.Post("/api/v1/scan_order", command("set_scan_order"));
    s.Post("/api/v1/batch/start", command("start_batch"));
    s.Post("/api/v1/single_measurement", command("single_measurement"));
    s.Post("/api/v1/move", command("move"));

    // ---- stop: runs right here, does not depend on the UI thread ----
    s.Post("/api/v1/batch/stop", [&d](const httplib::Request&, httplib::Response& res) {
        if (!d.emergencyStop) {
            SendError(res, 503, "stop_unavailable", "The application did not register a stop handler");
            return;
        }
        d.emergencyStop();
        SendJson(res, 200, "{\"ok\":true,\"stopping\":true,"
                           "\"message\":\"Stop requested; the batch ends after the current step\"}");
    });

    // Anything else that writes is refused explicitly.
    auto refuse = [](const httplib::Request&, httplib::Response& res) {
        SendError(res, 405, "not_allowed", "Unknown write endpoint");
    };
    s.Post(".*", refuse);
    s.Put(".*", refuse);
    s.Patch(".*", refuse);
    s.Delete(".*", refuse);

    s.set_error_handler([](const httplib::Request&, httplib::Response& res) {
        if (res.body.empty()) SendError(res, res.status, "error", "Not found or bad request");
    });

    // Bind first, write the token second: if the port is taken, we must not overwrite the
    // token file of the copy that is already running.
    if (!s.bind_to_port(host, port)) {
        if (err) *err = "cannot bind port (already in use?)";
        return false;
    }
    d.port = port;
    d.running.store(true);
    d.thread = std::thread([&d] {
        d.server.listen_after_bind();     // returns when server.stop() is called
        d.running.store(false);
    });
    s.wait_until_ready();                 // so that stop() below can really close the socket

    d.tokenFile = tokenFileUtf8;
    if (!WriteTextFile(d.tokenFile, d.token)) {
        d.tokenFile.clear();              // nothing of ours to delete
        Stop();
        if (err) *err = "cannot write token file";
        return false;
    }
    return true;
}

void AgentServer::Stop()
{
    Impl& d = *m_impl;
    if (d.thread.joinable()) {
        d.server.stop();
        d.thread.join();
    }
    d.running.store(false);
    if (!d.tokenFile.empty()) {
        RemoveFile(d.tokenFile);
        d.tokenFile.clear();
    }
}

void AgentServer::SetCommandSink(CommandSink sink) { m_impl->sink = std::move(sink); }
void AgentServer::SetEmergencyStop(EmergencyStop stop) { m_impl->emergencyStop = std::move(stop); }
void AgentServer::SetCommandTimeouts(int takeMs, int finishMs)
{
    m_impl->takeTimeoutMs = takeMs;
    m_impl->finishTimeoutMs = finishMs;
}

std::shared_ptr<AgentCommand> AgentServer::TakeCommand(void* lParam)
{
    if (!lParam) return nullptr;
    std::unique_ptr<std::shared_ptr<AgentCommand>> holder(static_cast<std::shared_ptr<AgentCommand>*>(lParam));
    return *holder;
}

bool AgentServer::BeginCommand(AgentCommand& cmd)
{
    int expected = 0;
    return cmd.state.compare_exchange_strong(expected, 1);   // fails if the server abandoned it
}

void AgentServer::FinishCommand(AgentCommand& cmd, int status, const std::string& resultJson)
{
    {
        std::lock_guard<std::mutex> lk(cmd.m);
        cmd.status = status;
        cmd.result = resultJson;
        cmd.state.store(3);
    }
    cmd.cv.notify_all();
}

void AgentServer::UpdateSnapshot(std::map<std::string, std::string> sections)
{
    Impl& d = *m_impl;
    std::lock_guard<std::mutex> lk(d.snapMutex);
    d.sections.swap(sections);
    d.updatedAt = std::chrono::steady_clock::now();
    ++d.seq;
    d.snapSeq.store(d.seq);
}

void AgentServer::PublishEvent()
{
    m_impl->eventSnap.store(m_impl->snapSeq.load());
    m_impl->eventSeq.fetch_add(1);
}
