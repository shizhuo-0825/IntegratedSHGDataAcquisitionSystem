#pragma once
// AgentServer: local HTTP server for the acquisition software.
//
// This header deliberately includes NO Windows / MFC / socket headers, so it can be
// included from beamStabilizerDlg.h (which uses the MFC precompiled header).
// All cpp-httplib code lives in AgentServer.cpp, which must be compiled
// WITHOUT the precompiled header (see INTEGRATION.md).
//
// Threading model:
//   * The server runs on its own threads. Nobody ever waits for it.
//   * Reads: the UI thread pushes a snapshot (UpdateSnapshot) from a timer; GET handlers
//     only read that snapshot.
//   * Writes: the server wraps the request in an AgentCommand and hands it to the UI thread
//     through the CommandSink (PostMessage in the application). The UI thread executes it
//     exactly like a button handler and calls FinishCommand. If the UI thread has not
//     *started* the command within the take-timeout, the command is abandoned and will
//     never run, so a "timeout" reply always means "not executed".
//   * Stop: runs the EmergencyStop callback directly on the server thread (it must only
//     touch thread-safe things: SetEvent, std::atomic).

#include <atomic>
#include <condition_variable>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>

struct AgentCommand
{
    std::string name;      // "set_params", "set_scan_order", "start_batch"
    std::string body;      // request JSON text, as sent by the client

    // Filled in by the UI thread through AgentServer::FinishCommand().
    int status = 500;
    std::string result;    // response JSON text

    // 0 pending, 1 taken by the UI thread, 2 abandoned by the server, 3 finished
    std::atomic<int> state{ 0 };
    std::mutex m;
    std::condition_variable cv;
};

class AgentServer
{
public:
    // Hands a command to the UI thread. 'holder' is heap-allocated; the receiver must delete it
    // (use AgentServer::TakeCommand). Return false if it could not be posted.
    using CommandSink = std::function<bool(std::shared_ptr<AgentCommand>* holder)>;
    using EmergencyStop = std::function<void()>;

    AgentServer();
    ~AgentServer();                      // calls Stop()

    AgentServer(const AgentServer&) = delete;
    AgentServer& operator=(const AgentServer&) = delete;

    // Call these before Start().
    void SetCommandSink(CommandSink sink);
    void SetEmergencyStop(EmergencyStop stop);
    void SetCommandTimeouts(int takeMs, int finishMs);   // defaults 5000 / 30000

    // host must be a loopback address ("127.0.0.1"); anything else is refused.
    bool Start(const std::string& host, int port, const std::string& tokenFileUtf8, std::string* err);
    void Stop();                         // safe to call twice
    bool IsRunning() const;
    int  Port() const;

    // Called from the UI thread. Each value must be a complete JSON value.
    void UpdateSnapshot(std::map<std::string, std::string> sections);

    // Something the agent should hear about happened (batch ended, loop round done, motor
    // reconnect/failure). Safe from any thread (one atomic increment). Clients waiting on
    // GET /api/v1/events get an answer with the first snapshot taken after this call.
    void PublishEvent();

    // ---- helpers for the UI-thread side of a command ----
    // Takes ownership of the posted holder. Returns nullptr if lParam is null.
    static std::shared_ptr<AgentCommand> TakeCommand(void* lParam);
    // Returns false if the server has already abandoned the command: then do NOT execute it.
    static bool BeginCommand(AgentCommand& cmd);
    static void FinishCommand(AgentCommand& cmd, int status, const std::string& resultJson);

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
};
