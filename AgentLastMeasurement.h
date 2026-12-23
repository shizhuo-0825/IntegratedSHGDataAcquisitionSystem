#pragma once
// Result of the most recent measurement point (single measurement or batch), for the agent.
// No mutex anywhere:
//   * Andor results are written and read only on the UI thread -> plain struct.
//   * DRR results may be written by the measurement thread -> AgentDrrSlot, all std::atomic,
//     with a version counter so a reader never mixes x of one point with y of another.
// Both kinds take their "seq" from one shared std::atomic counter, so the newer one wins.

#include <atomic>
#include <string>
#include <thread>
#include <ctime>

struct AgentLastMeasurement          // Andor; UI thread only
{
    unsigned long long seq = 0;      // 0 = none yet
    std::string time;                // local time when the point finished
    bool in_batch = false;
    bool ok = false;                 // false if the image could not be read or saved
    std::string file;                // UTF-8 path of the saved .asc
    int width = 0, height = 0;
    double min = 0, max = 0, mean = 0, sum = 0;
    long saturated_pixels = 0;
};

struct AgentDrrSlot                  // DRR; one writer (whichever thread runs the point), any reader
{
    std::atomic<unsigned> version{ 0 };         // odd while a write is in progress
    std::atomic<unsigned long long> seq{ 0 };   // 0 = none yet
    std::atomic<double> x{ 0.0 }, y{ 0.0 };
    std::atomic<bool> inBatch{ false };
    std::atomic<long long> time{ 0 };           // seconds since 1970 (time())

    void Publish(unsigned long long s, double vx, double vy, bool batch, long long t)
    {
        version.fetch_add(1);        // -> odd: readers will retry
        seq.store(s); x.store(vx); y.store(vy); inBatch.store(batch); time.store(t);
        version.fetch_add(1);        // -> even: consistent again
    }

    // Returns false only if a writer kept it busy for 1000 tries (practically never: DRR points
    // are seconds apart, a write takes nanoseconds).
    bool Read(unsigned long long& s, double& vx, double& vy, bool& batch, long long& t) const
    {
        for (int i = 0; i < 1000; ++i) {
            unsigned v1 = version.load();
            if (!(v1 & 1u)) {
                s = seq.load(); vx = x.load(); vy = y.load(); batch = inBatch.load(); t = time.load();
                if (version.load() == v1) return true;   // nothing changed while we read
            }
            std::this_thread::yield();                   // a write is in progress: let it finish
        }
        return false;
    }
};

// Motor recovery events for the agent. Written by the measurement thread (WaitPolarizersAt /
// ReconnectPolarizer), read by the snapshot on the UI thread. Every field is its own std::atomic,
// no lock. The fields of the "last event" are written one after another, so in a rare race a
// reader can pair the time of one event with the kind of the next; for a notification that is fine.
struct AgentMotorEvents
{
    enum Kind { None = 0, Reconnecting = 1, ReconnectOk = 2, ReconnectFailed = 3, Recovered = 4, BatchStopped = 5 };

    std::atomic<bool> reconnecting{ false };   // true while a reconnect is in progress
    std::atomic<int>  reconnects{ 0 };         // reconnect attempts since the program started
    std::atomic<int>  recoveries{ 0 };         // points that reached their target only after a retry
    std::atomic<int>  failures{ 0 };           // points that never reached it (batch stopped)
    std::atomic<int>  lastKind{ None };
    std::atomic<int>  lastController{ -1 };    // 0 = DC (KCube), 1 = TDC (TCube), -1 = both / unknown
    std::atomic<long long> lastTime{ 0 };      // seconds since 1970

    void Report(Kind k, int controller)
    {
        lastTime.store((long long)time(nullptr));
        lastController.store(controller);
        lastKind.store(k);
    }
};

// How the batch ended, for the agent. The reason is set where it is known (measurement thread
// for "completed" / motor failure, any thread for Stop) as one std::atomic<int>; the record
// itself is filled in on the UI thread (case 13 / case 16) and only read there.
enum AgentBatchEndReason { BatchEnd_None = 0, BatchEnd_Completed = 1, BatchEnd_MotorFailure = 2, BatchEnd_StoppedByUser = 3 };

struct AgentBatchRecord                // UI thread only
{
    unsigned long long eventNo = 0;    // increases for every batch event below; 0 = none yet
    std::string kind;                  // "round_completed" (loop: first sweep done) or "batch_ended"
    std::string result;                // batch_ended: completed | stopped_by_user | motor_failure | stopped
    std::string started, ended;        // local time
    long points = 0;                   // points measured in this batch so far
    int rounds = 0;                    // finished sweeps (loop mode: 1 after the first sweep)

    // bookkeeping for the running batch
    unsigned long long startSeq = 0;
    std::string startTime;
    int roundsDone = 0;
};
