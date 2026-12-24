# Integrated SHG Data Acquisition System

**A Windows-based laboratory control and data acquisition application for integrated second-harmonic generation (SHG) experiments.**

This project brings experimental instrument control, measurement sequencing, camera acquisition, beam monitoring, data processing, and measurement metadata into a single desktop application. It was developed for a specific laboratory setup and is intended to be adapted to the instruments, wiring, optical geometry, and safety procedures of the laboratory in which it is deployed.

> **Project scope:** This repository contains the **acquisition-side application**. It complements a separate experimental database manager ([Database-Manager-for-labs](https://github.com/shizhuo-0825/Database-Manager-for-labs)). The acquisition application generates measurement files and metadata, and exposes a **local, token-protected HTTP interface** through which the database manager's AI agent can read the acquisition state and, when explicitly allowed, operate the experiment. There is no shared database or database-server connection between the two applications.

## Features

### Integrated experiment control

The application provides a central MFC-based interface for coordinating several experimental subsystems:

- **Andor camera acquisition:** camera configuration, exposure/acquisition operations, ROI selection, binning, and image export.
- **Polarization-resolved SHG:** configurable polarization-related measurement parameters and motorized polarizer/analyzer control.
- **Beam stabilization and monitoring:** image-based beam processing and interfaces for motorized beam-position adjustment.
- **Spatial mapping:** configurable mapping parameters and motor-controlled positioning.
- **Pump–probe experiments:** pump power and pump polarization control (one shared motor), delay-stage integration, and time-resolved measurement settings.
- **Environmental and field-dependent measurements:** temperature control through the Montana cryostat (ATSM) and magnetic-field control.
- **Lock-in measurements:** communication with a lock-in instrument and acquisition of X/Y readings.
- **Shutter control:** integration of electronically controlled optical shutters into measurement sequences.
- **Batch measurement workflows:** coordinated acquisition routines with measurement status updates and configurable experimental conditions.
- **Mixed-radix scanning:** multi-parameter scans with carry-based progression, disabled-dimension skipping, channel-dependent angular scan lengths, and a **scan order that can be rearranged in the GUI** (drag-and-drop list on the main dialog).
- **Local agent interface:** a loopback-only HTTP API for status queries, parameter changes, scan order, single measurements, instrument moves, and batch start/stop, gated by an on-screen "Allow agent control" switch, plus a long-poll **event channel** that tells the agent when a batch ends, a loop round completes, or a motor problem occurs (see [Local agent interface](#local-agent-interface)).
- **Polarizer motion verification:** during a batch, every polarizer/analyzer move is checked against its target; a motor that stops short is sent the command again and, if needed, its controller is reconnected automatically before the batch continues (see [Polarizer motion verification and automatic reconnection](#polarizer-motion-verification-and-automatic-reconnection)).

These capabilities are present in the source code, but their availability in a particular installation depends on connected hardware, vendor drivers, and the configured experiment.

### Data acquisition and processing

- Save camera frames as tab-separated `.asc` image data and vendor `.raw` files.
- Record measurement information in a `database.csv` file alongside acquisition output.
- Include experiment-dependent values, such as pump polarization angle, delay, or magnetic field, in output filenames for applicable measurement modes.
- Configure regions of interest and process camera images for beam/optical-pattern analysis.
- Perform center estimation and annular-band analysis through the data-processing module.
- Generate annotated image and plot outputs using the included Python plotting helper, where invoked by the processing workflow.

## Technology stack

| Component | Technology |
| --- | --- |
| Main application | C++ / Microsoft Foundation Classes (MFC) |
| IDE and build | Microsoft Visual Studio / MSBuild (`.sln`, `.vcxproj`) |
| Operating system | Windows |
| Computer vision and image processing | OpenCV |
| Camera interface | Andor SDK 2 |
| Motion and instrument interfaces | Thorlabs Motion Control (Kinesis) libraries, Newport SMC100 interface, SC10 command library, and other device-specific communication modules |
| Local agent interface | [cpp-httplib](https://github.com/yhirose/cpp-httplib) 0.18.3 and [nlohmann/json](https://github.com/nlohmann/json) 3.11.3 (both header-only, MIT) |
| Optional plot generation | Python, NumPy, Matplotlib; SciencePlots for optional plot styling |
| Measurement output | `.asc`, `.raw`, `.csv`, and processing-dependent plot/image files |

**Build configuration caveat:** The supplied Visual Studio project contains machine-specific absolute SDK/library paths. It also references different platform toolsets across configurations (including `v143` and `v145`). The project is therefore **not expected to build unmodified on a fresh computer**. See [Building](#building).

## Repository structure

```text
.
├── beamStabilizer.sln              # Visual Studio solution
├── beamStabilizer.vcxproj          # C++/MFC project and build settings
├── beamStabilizer.cpp/.h          # Application entry and initialization
├── beamStabilizerDlg.cpp/.h       # Main experimental control dialog
├── beamStabilizer.rc              # Windows dialog and UI resources
├── resource.h                     # UI resource identifiers
│
├── CMeasureInfo.cpp/.h            # Experiment metadata and measurement setup
├── CAndorParams.cpp/.h            # Camera parameters
├── CPSHGParams.cpp/.h             # Polarization-resolved SHG parameters
├── CMappingParams.cpp/.h          # Mapping parameters
├── CDataProcessingParams.cpp/.h   # Data-processing parameters
├── DataProcessingModule.cpp/.h    # Image analysis and processing
├── CBeamStabilizerParams.cpp/.h   # Beam-stabilization parameters
│
├── CDelayStageParams.cpp/.h       # Delay-stage settings
├── DelayStageCom.cpp/.h           # Delay-stage communication
├── CLockin.cpp/.h                 # Lock-in controls
├── LockinCom.cpp/.h               # Lock-in communication
├── CMagnet.cpp/.h                 # Magnetic-field controls
├── MagnetCom.cpp/.h               # Magnet communication
├── CMontana.cpp/.h                # Montana instrument integration
├── CryoATSM.cpp/.h                # Cryogenic instrument communication
├── CANC300COM.cpp/.h              # ANC300 communication
│
├── AgentServer.cpp/.h             # Local HTTP server (no MFC, no precompiled header)
├── AgentSnapshot.cpp              # Builds the read-only status snapshot (UI thread)
├── AgentCommands.cpp              # Executes agent commands on the UI thread
├── AgentLastMeasurement.h         # Result of the most recent measurement point
├── httplib.h, json.hpp            # Third-party header-only libraries (MIT)
│
├── config/                        # Example local parameter/ROI files
├── icons/                         # Status icon assets
├── libsAndDlls/                   # Bundled device interface libraries
└── plot_results.py                # Python scientific plotting helper
```

Files created at run time next to the executable: `scanOrder.txt` (saved scan order), `agent_token.txt` (access token, deleted on exit), `agent_log.txt` (audit log of agent commands), and `motor_log.txt` (polarizer command failures, retries and reconnections).

This tree highlights the principal files rather than listing every dialog, parameter class, or resource.

## Mixed-radix measurement sequencing

A central design of this acquisition system is its **mixed-radix scan counter**. Instead of implementing every combination of experimental parameters as a separate nest of loops, the application represents the enabled scan axes as digits of one counter. Each digit has its own number of states (radix), determined by the corresponding measurement configuration.

### Scan dimensions

The seven logical dimensions configured in `initialize_coding()` are:

| Logical dimension | Experimental parameter | Activation / range source |
| --- | --- | --- |
| 0 | Temperature | Temperature-dependent measurement and target/step configuration |
| 1 | Magnetic field | Field-dependent measurement and field binning |
| 2 | Pump–probe delay | Time-resolved mode or the corresponding measurement type; delay range and step |
| 3 | Repetition | Polarization-resolved SHG / imaging averaging iterations |
| 4 | Polarization channel | Co-polarized, cross-polarized, or both, according to measurement mode |
| 5 | SHG polarization angle | Angular binning or full-round position sequence |
| 6 | Pump setting | Scanned pump power or pump polarization, depending on pump type |

The table shows the *logical* dimensions. Their positions in the counter are determined by `m_coding_index`, so scan priority is not tied to the order in this table. Disabled dimensions are marked with `-1` and excluded from counting.

**Temperature point count.** The number of temperature points is computed from the temperature **measured when the batch starts**, `ceil(|end − T_start| / step)`, and the points are `T_start + n·step`. Small fluctuations of `T_start` can therefore change the count by one. For example, with end = 90 K and step = 2 K, a start reading of 9.99 K gives 41 points (last ≈ 90 K), whereas 10.02 K gives 40 points (last ≈ 88 K). Check the temperature axis count in the snapshot (`batch.scan_order`) before a long run, or set the end value half a step beyond the last temperature you need.

### How the counter works

For enabled digits, the conceptual scan state is

```text
state = [d0, d1, ..., dk]
          |   |       |
       radix r0 ...   rk

0 <= di < ri
```

The counter advances from its **last** position: the digit at the highest counter position changes fastest. When it reaches its limit, it resets to zero and carries into the next enabled digit toward position 0. A dimension with at most one state does not need to be incremented. When no further carry is possible, the scan is complete.

For illustration, a three-dimensional scan with **2 magnetic-field settings**, **3 polarization angles**, and **2 pump settings**, ordered from slowest to fastest, visits:

```text
(field, angle, pump)
(0, 0, 0) -> (0, 0, 1)
           -> (0, 1, 0) -> (0, 1, 1)
           -> (0, 2, 0) -> (0, 2, 1)
           -> (1, 0, 0) -> ... -> (1, 2, 1)
```

This is a **conceptual example**, not the default ordering.

### Scan order (GUI)

`m_coding_index` maps each logical dimension to its counter position (`0` = outermost, slowest-changing):

```cpp
// Logical dimensions: temperature, magnetic field, delay,
// repetition, polarization channel, SHG angle, pump setting
int m_coding_index[7] = { 1, 0, 6, 3, 4, 5, 2 };   // built-in default
```

With this default, the order from **slowest to fastest** is:

```text
Magnetic field -> Temperature -> Pump setting -> Repetition
               -> Polarization channel -> SHG angle -> Delay
```

The order is shown on the main dialog as a drag-and-drop list (`CDragListBox`), **top = outermost (slowest)**. To change it, drag the rows; the new order is validated and applied when a batch is started, saved to `scanOrder.txt` next to the executable, and loaded again on the next start. The list is locked while a batch is running.

Validation (`ValidateCodingIndex` / `ApplyScanOrder`) requires:

- every dimension appears exactly once (positions 0–6 form a permutation);
- the **polarization channel is outside (above) the SHG angle**, because the number of angle steps depends on the current channel (see below);
- the order cannot be changed while a batch is running.

The order describes **counter priority**, not physical speed. Putting slow axes such as temperature on an inner level is allowed but multiplies their settling time.

### Conditional radix for polarization channels

The counter supports more than fixed Cartesian grids. In `integrationMeasurement_coding_addOne()`, the maximum count of the SHG-angle digit is updated based on the current polarization-channel digit:

```text
Co-polarized channel     -> angle count = m_cocro_numbers[0]
Cross-polarized channel  -> angle count = m_cocro_numbers[1]
```

This allows the number of angular positions to depend on the selected channel, including when full-round scanning uses different position sequences. Consequently, the total number of acquisitions is not necessarily a simple product of globally fixed radices; it can depend on the active parent state.

### From scan state to instrument movement

The mixed-radix counter represents **what to measure next**, while `DoNextStep(index, status)` translates a changed dimension into the corresponding device operation. Its branches include temperature control, magnetic-field targets, delay-stage positioning, polarization motor positioning, and pump-setting adjustments. The integrated measurement thread coordinates these transitions with acquisition and stop handling.

The relevant implementation entry points are:

- `initialize_coding()` — enable/disable dimensions and establish their initial counts and limits.
- `integrationMeasurement_coding_addOne()` — advance the state with skip and carry rules, including channel-dependent angle limits.
- `DoNextStep()` — apply a selected scan state to the relevant instrument.
- `ThreadFunc_intergratedMeasurement()` — orchestrate the integrated acquisition workflow.
- `ApplyScanOrder()` / `FillOrderList()` — validate, apply and display the scan order.

**Why this matters:** Adding or combining experimental dependencies does not require a separate hard-coded nested-loop structure for each measurement combination. The scanning logic can coordinate heterogeneous instruments while preserving a single representation of the measurement state.

### Pump: one motor, two meanings

Pump power and pump polarization share **one motor**. `pump_type` on the measurement page selects how it is used: `0` power dependence, `1` polarization dependence, `2` static, `3` no pump.

- **Power mode:** angle measured from `absPosition[0]`; power and angle are converted with the power calibration `P = Pmin + (Pmax − Pmin)·|sin³(θ − θmin)|` (`CPumpPower::angleToPow` / `powToAngle`).
- **Polarization mode:** angle measured from `absPosition[1]`.
- `database.csv` records the motor-derived value for the scanned quantity and the manually entered value for the other one.

## Local agent interface

The application can be driven by an AI agent running in the companion database manager on the **same computer**. The interface is designed so that the agent does exactly what a person could do with the GUI, through the same code paths, and nothing more.

### Architecture

```text
Database manager (C#/WPF, AI agent)
        |  HTTP on 127.0.0.1:8765, "Authorization: Bearer <token>"
        v
AgentServer  (own threads, no MFC)
   |-- GET   -> reads the latest snapshot (pushed by the UI thread every 500 ms)
   |-- POST  -> wraps the request, PostMessage(WM_AGENT_COMMAND) to the UI thread,
   |            waits with a timeout for the result
   '-- stop  -> SetEvent + atomic flag directly on the server thread
        |
        v
CbeamStabilizerDlg (UI thread)
   fills the page fields, then calls the same Save / Move / Start handler as the button
```

Design rules:

- **The server never touches MFC objects, controls, or hardware.** All writes run on the UI thread, so they cannot race with timers, button handlers, or serial-port access that already happens there.
- **The UI thread never waits for the server.** The server waits for the UI thread, never the other way round, so the two cannot deadlock.
- **A timeout means "not executed".** If the UI thread has not *started* a command within 5 s, the command is abandoned and will never run. If it started but has not finished within 30 s more, the reply says the result is unknown.
- **Stop does not depend on the UI thread.** It only sets the batch stop event and an atomic flag, which is safe from any thread.
- **The snapshot reads cached values only** (no serial, SDK, or HTTP calls) and never shows a message box.
- **No mutex on the application side.** Andor results are written and read on the UI thread only; DRR results, which may be written by the measurement thread, use `std::atomic` fields with a version counter so readers never mix values from two points.

### Endpoints

| Request | Purpose | Runs on |
| --- | --- | --- |
| `GET /api/v1/ping` | Server information and available snapshot sections | server |
| `GET /api/v1/status[/section]` | Snapshot: `meta`, `batch`, `measure_info`, `devices`, `params`, `last_measurement` | server |
| `POST /api/v1/params` | Change measurement parameters (sample info, Andor exposure/gain, PSHG, temperature/magnetic/delay/pump scans) | UI |
| `POST /api/v1/scan_order` | Set the scan order (all seven axes, outer to inner) | UI |
| `POST /api/v1/single_measurement` | One point with the current parameters, like the "Single Measurement" button | UI |
| `POST /api/v1/move` | Move one instrument: polarizers, pump (power or polarization), temperature, magnet, delay stage | UI |
| `POST /api/v1/batch/start` | Start a batch after the same checks as the Start button | UI |
| `POST /api/v1/batch/stop` | Stop the running batch after the current step | server |
| `GET /api/v1/events?after=N&timeout_s=T` | Long poll: answers as soon as an event newer than `N` exists, or after `T` seconds (1–30, default 25) | server |

The server listens on `127.0.0.1:8765` (set in `OnInitDialog`). Every snapshot carries `snapshot_age_ms` and `stale` (true when older than 3 s, e.g. while the UI thread is busy). For devices that are not connected, the snapshot shows last known or configured values rather than live readings.

### Events and notifications

The server cannot call the agent, and the agent (a language model) only runs when the database manager starts a turn. Notifications therefore work by **long polling**: the database manager keeps one `GET /api/v1/events` request open in the background; the acquisition application answers it as soon as something happens, and the database manager then decides whether to start an agent turn or send a message.

**What publishes an event.** `AgentServer::PublishEvent()` increments a counter, `event_seq`. It is called (on the UI thread, after the snapshot has been refreshed) when:

| Source | When |
| --- | --- |
| `OnAgentBatchRoundDone()` | Loop mode: the first sweep finished and the reverse sweep starts (`case 16`) |
| `OnAgentBatchEnded()` | The batch is over, for any reason (`case 13`) |
| `WaitPolarizersAt()` | A polarizer move succeeded only after a resend/reconnection, or the batch is stopped because a motor did not reach its target |

Starting a batch does not publish an event; a batch started through `POST /api/v1/batch/start` returns its own result.

**Reply.** The reply contains `ok`, `changed`, `event_seq`, `reset`, `snapshot_age_ms`, `stale`, and `data` with the `batch`, `motor_events` and `last_measurement` sections taken **after** the event. `batch.last_event` describes the most recent batch event:

| Field | Meaning |
| --- | --- |
| `event_no` | Counter of batch events only (round completed / batch ended) |
| `kind` | `round_completed` or `batch_ended` |
| `result` | For `batch_ended`: `completed`, `stopped_by_user`, `motor_failure`, or `stopped` |
| `started`, `ended` | Local times of batch start and of this event |
| `points`, `rounds` | Measurement points taken in this batch, and completed sweeps |

| `result` | Meaning |
| --- | --- |
| `completed` | All points were measured (in loop mode: both sweeps) |
| `stopped_by_user` | The Stop button was pressed, or the agent sent `batch/stop` |
| `motor_failure` | A polarizer did not reach its target after resend and reconnection |
| `stopped` | Any other reason (device error, failed check, …) |

`motor_events` holds running totals for the session: `reconnecting`, `reconnects`, `recoveries`, `failures`, and the last motor event (`kind`, controller, time).

**Rules for a listener.**

- Use `event_seq` only as the long-poll cursor (`after=`). It counts *all* events, so it does not match `event_no`, and several events between two polls arrive as one reply with `event_seq` advanced by more than one.
- Decide what happened by comparing `batch.last_event.event_no` and `motor_events.failures` with the values seen last time. Remember them from the first reply after the listener starts, without notifying, so old events are not reported again.
- `event_seq` lives in memory and starts from 0 every time the acquisition application starts. If `after` is larger than the current `event_seq`, the server answers immediately with `"reset": true`; the listener should then take the new `event_seq` and reset its remembered values.
- If requests fail (`acquisition_not_running`, connection refused), the application is closed or has crashed. If replies keep arriving with `"stale": true`, the server is alive but the UI thread is not refreshing the snapshot. Both cases can only be detected by the listener, because the acquisition application cannot report them itself.

`AcquisitionClient.cs` (in the database manager integration files) contains `WaitForEventAsync`, `ParseEventSeq`, and an example listener that follows these rules.

### Safety and access control

- **Loopback only.** The server binds `127.0.0.1` with an exclusive bind (`SO_EXCLUSIVEADDRUSE`), so other computers cannot connect and other local programs cannot take over the port.
- **Per-session token.** A random 256-bit token is written to `agent_token.txt` next to the executable at start-up, **only after the port has been bound successfully**, and deleted on a normal exit. It does not change while the application is running. If the application crashes, the file stays behind with a token that no longer works and is overwritten at the next start; if a second instance cannot bind the port, it does not touch the file. Clients should read the file before each request. Requests without a valid token are refused with 401. No CORS headers are sent.
- **Human switch.** Every command that changes something requires the **"Allow agent control"** checkbox on the main dialog (off by default). Stop is always allowed.
- **Checks before acting.** Commands are refused while a batch is running, when the device is not connected, while a motor is still moving or a temperature ramp is running, when the pump mode does not match the request, or when the camera is acquiring (for exposure/gain changes).
- **Hard limits.** Numeric targets are checked against the `LIMITS` block at the top of `AgentCommands.cpp` (temperature, field, delay position, power, exposure, gain, ramp rate, …). The agent cannot change them. **These values must be set for each setup before use.**
- **All-or-nothing parameter changes.** If any field in a request is invalid, nothing is changed and every problem is listed.
- **Audit log.** Every command is appended to `agent_log.txt` with time, command, status, request, and result.

### Behavior notes

- **Agent commands share the UI thread.** While the UI thread is busy (for example during a magnet move, which runs on it), agent commands wait and may be abandoned after 5 s, and the snapshot is reported as stale.
- **Manual vs. batch polarizer direction:** manual polarizer moves (buttons and agent) do not apply `rotation_dir`; batch moves do.
- **Server start failure is silent.** If `m_agentServer.Start` fails (for example because the port is taken), the acquisition application keeps running and only writes a `TRACE` line. See [Troubleshooting the agent interface](#troubleshooting-the-agent-interface).

### Building the agent interface

- Compile `AgentServer.cpp` **without the precompiled header** (C/C++ → Precompiled Headers → Not Using). It must not include MFC headers, because cpp-httplib requires `<winsock2.h>`. `AgentSnapshot.cpp` and `AgentCommands.cpp` use the normal precompiled header.
- `ws2_32.lib` is linked automatically by `httplib.h`.
- With SDL checks enabled, add `_CRT_SECURE_NO_WARNINGS;_WINSOCK_DEPRECATED_NO_WARNINGS` to `AgentServer.cpp` only, if needed.
- The snapshot can be extended by adding fields in `BuildAgentSnapshot()`; only read values already held in memory there.
- To notify the agent of a new kind of event, update the relevant state, then call `m_agentServer.UpdateSnapshot(BuildAgentSnapshot())` followed by `m_agentServer.PublishEvent()`. Do not publish on paths that run for every measurement point.

### Troubleshooting the agent interface

| Symptom | Likely cause | Check |
| --- | --- | --- |
| Every request returns **404**, with an empty body | Another program is listening on the port (for example a .NET `HttpListener`, which shows up as process `System`, PID 4), so the acquisition server never started | `Get-NetTCPConnection -LocalPort 8765 -State Listen`; `netsh http show servicestate`. Move the other program to a different port |
| Every request returns **401** | The token file is from an earlier run, or the client reads a different file | Read `agent_token.txt` next to the running executable; restart the acquisition application |
| `/api/v1/events` returns 404 but `/api/v1/ping` works | The running executable was built from an older `AgentServer.cpp` | Rebuild and check that the executable you start is the one you built |
| No notification although a batch ended | The listener uses a different port or token path, was not started, or remembers `event_seq` from a previous run | Call `/api/v1/events?after=<current>&timeout_s=25` from PowerShell and stop a batch during the wait; it should answer within about 1 s with `changed: true` |
| Events arrive during a normally running batch | `PublishEvent()` is called on a path that runs for every move or point | Search for `PublishEvent` and compare with the table in [Events and notifications](#events-and-notifications); check whether `motor_events.reconnects` increases at the same rate |

A quick manual test from PowerShell:

```powershell
$t = (Get-Content "<exe folder>\agent_token.txt").Trim()
$h = @{ Authorization = "Bearer $t" }
Invoke-RestMethod "http://127.0.0.1:8765/api/v1/ping" -Headers $h
Invoke-RestMethod "http://127.0.0.1:8765/api/v1/events?after=0&timeout_s=1" -Headers $h
```

## Polarizer motion verification and automatic reconnection

The polarizer and analyzer motors are driven by a Thorlabs K-Cube (KDC) and a T-Cube (TDC) DC servo controller through the Kinesis C API. Occasionally a controller (in practice, the older T-Cube) stops executing move commands while still reporting a normal status: the batch continues, but the motor stays where it is. To prevent measuring at the wrong angle, every batch move is verified in `WaitPolarizersAt()`:

1. After sending both move commands, wait `kSettleMs` (3 s). Status and position are polled values cached by Kinesis every 200 ms, not live readings.
2. Wait until both motors report "not moving" (status bits `0x10`/`0x20` clear) continuously for `kStableMs` (600 ms), then compare the positions with the targets (tolerance `kTolCounts` = 50 counts, about 0.026°). A motor that keeps moving is waited for up to `kTimeoutMs` (120 s).
3. **Not at target:** send the commands again and repeat step 2.
4. **Still not at target:** reconnect both controllers (`ReconnectPolarizer()`: `Close` → wait 1 s → `Open` → `StartPolling(200)` → wait up to 6 s for status bit `0x100`, "motor connected"), send the commands again and repeat step 2.
5. **Still not at target, or reconnection failed:** stop the batch; the end reason is `motor_failure`.

A Stop request is honored at every waiting step. Every resend, reconnection and failure is written to `motor_log.txt` with the targets, positions and full status words, and counted in the snapshot's `motor_events`. A typical recovery (resend + reconnection) costs about 10 s for the affected point; the measurement itself is taken only after the motors are confirmed at the target.

If `motor_events.reconnects` grows steadily during long runs, the controller is a candidate for replacement; the K-Cube uses the same `CC_` functions, so only the DLL loaded for `hTDC` and the serial number change.

## Experimental workflow

A typical measurement follows this general sequence:

1. **Connect instruments.** Initialize the camera and the motor, shutter, lock-in, cryogenic, magnetic, or other devices needed for the selected measurement.
2. **Configure the experiment.** Enter sample/measurement metadata and select the measurement type and relevant dependencies.
3. **Configure acquisition.** Set camera acquisition parameters, ROI/binning, polarization settings, mapping parameters, scan order, or other scan conditions as applicable.
4. **Check instrument readiness.** The application includes measurement-mode-dependent connection checks; verify device status and physical interlocks before initiating motion or illumination. A single measurement is a quick way to check signal level and saturation.
5. **Run acquisition.** The relevant measurement routine coordinates instrument operations and captures data.
6. **Save and process results.** Camera data and experiment metadata are written to the selected output location. Image-processing and plotting functions may be used for additional analysis.
7. **Manage acquired data.** Use the companion database manager for downstream organization and retrieval.

Steps 2–5 can also be carried out by the database manager's agent through the [local agent interface](#local-agent-interface) when "Allow agent control" is checked. With the event listener running in the database manager, the agent is told when the batch ends or a motor problem occurs, so it does not need to poll during long runs.

## Building

### Prerequisites

- A Windows computer with **Visual Studio** and the **Desktop development with C++** workload.
- MFC/ATL components for the selected Visual Studio toolset.
- A compatible Windows SDK.
- **OpenCV**, with headers, import libraries, and runtime binaries matching the chosen build architecture/configuration.
- **Andor SDK 2**, where camera support is required.
- Relevant **Thorlabs**, **Newport**, and other vendor libraries and device drivers for the connected hardware.
- Python with `numpy` and `matplotlib` for the supplied plotting script; `scienceplots` is optional.

The repository includes some vendor DLLs, headers, and import libraries under `libsAndDlls/`, but this does not guarantee that all SDK components, device drivers, or runtime dependencies are present.

### Build steps

1. Clone the repository and open `beamStabilizer.sln` in Visual Studio.
2. Select an appropriate **x64** configuration and install the toolset requested by that configuration, or retarget it to an installed compatible toolset.
3. Open **Project Properties** and replace hard-coded absolute paths with the actual local locations of the OpenCV, Andor, and vendor SDK headers and libraries.
4. Check **C/C++ → Additional Include Directories**, **Linker → General → Additional Library Directories**, and **Linker → Input → Additional Dependencies**.
5. Make sure `AgentServer.cpp` is set to **Not Using Precompiled Headers** (see [Building the agent interface](#building-the-agent-interface)).
6. Ensure that required runtime DLLs are available beside the executable or on the Windows DLL search path. Keep Debug/Release and x86/x64 binaries consistent.
7. Build the solution. Resolve any remaining SDK/API-version differences against the installed vendor packages.
8. Configure instrument ports, device identifiers, working directories, calibration parameters, and the agent `LIMITS` for your setup **before operating physical hardware**.

**Important:** Paths found in the project file are original development-machine paths, not portable installation defaults. Do not copy them blindly. A successful compilation does not establish that the application is ready to control a different experimental setup.

### Python plotting dependencies

```bash
python -m pip install numpy matplotlib scienceplots
```

`scienceplots` is optional: the script falls back to Matplotlib's default style when the package is unavailable. The script uses a noninteractive rendering backend for saved figures.

## Measurement files and metadata

The acquisition code includes a workflow that creates a timestamped acquisition name, obtains camera data, and writes the following files:

```text
<measurement-output-folder>/
├── database.csv
├── <acquisition-name>.asc
└── <acquisition-name>.raw
```

- **`.asc`**: a text representation of the acquired camera frame. In the saving routine, each row begins with its row index, followed by tab-separated pixel values.
- **`.raw`**: saved through the Andor SDK's `SaveAsRaw` function. Treat it as a camera/vendor-format output rather than assuming it is a generic flat binary array.
- **`database.csv`**: an append-oriented measurement index. The saving routine writes a header when the file does not exist and appends subsequent records generated by `GetSaveInfo(...)`.

Depending on the active measurement configuration, filenames may include suffixes such as `_Pump...deg`, `_timedelay...ps`, or `_mag...mT`. These are descriptive filename annotations, **not** a substitute for the structured metadata.

**Data compatibility note:** The exact CSV column definitions should be checked against `GetSaveInfo(...)` and the companion database manager's importer before changing the output schema.

## Configuration

The `config/` directory includes example configuration/ROI files, including:

- `andor_config.txt`
- `dataproc_config.txt`
- `dataproc_roi.txt`
- `PSHG_roi.txt`
- `PSHG_roiB.txt`

Additional configuration files are also referenced by application code, including mapping, beam-stabilization, pump, and scan-order (`scanOrder.txt`) settings. Some are generated or read relative to runtime directories. Confirm the executable's working directory and the application's expected configuration paths when deploying it.

**Do not reuse another setup's motor calibration, camera ROI, stage limits, shutter states, magnetic-field settings, or agent limits without verification.**

## Code architecture

The codebase is organized primarily around a central MFC dialog and device-/feature-specific classes:

- **UI and coordination:** `CbeamStabilizerDlg` contains the main interface, event handlers, mixed-radix scan state, measurement orchestration, timer callbacks, and acquisition-related control logic.
- **Experiment configuration:** dialog classes such as `CMeasureInfo`, `CAndorParams`, `CPSHGParams`, `CMappingParams`, and `CDataProcessingParams` expose parameter configuration.
- **Instrument communication:** classes such as `DelayStageCom`, `LockinCom`, `MagnetCom`, `CANC300COM`, and `CryoATSM` encapsulate parts of the hardware interface.
- **Agent interface:** `AgentServer` (transport, authentication, command hand-off), `AgentSnapshot.cpp` (status), and `AgentCommands.cpp` (validated commands executed on the UI thread).
- **Data processing:** `DataProcessingModule` provides image loading/preprocessing, center and band calculations, ROI calibration, and plotting-related operations.
- **Scientific plotting:** `plot_results.py` supports rendering annotated camera images and processed plots.

This is a **dialog-centered, hardware-integrated desktop application**, not a general-purpose hardware abstraction framework. Hardware behavior and some acquisition logic are closely coupled to the original experiment.

## Deployment and safety

This software operates laboratory hardware. Before running a measurement:

- Verify stage travel limits, axis direction, home/reference positions, and mechanical clearances.
- Confirm shutter polarity and default state; never rely on a GUI indicator as a substitute for a physical laser safety interlock.
- Check camera exposure and optical power limits.
- Confirm cryogenic and magnetic-system limits and the applicable vendor operating procedures.
- Set the agent `LIMITS` in `AgentCommands.cpp` for your setup, and leave "Allow agent control" unchecked unless the agent is meant to act.
- Test newly configured device interfaces with low-risk, supervised movements and measurements.
- Back up raw data and metadata before changing acquisition or file-format logic.

The cryostat's automatic temperature control (PID) can no longer be switched off from this application; ramps enable it themselves. Use the Montana's own interface if it must be disabled.

The software is supplied for research use in an appropriately supervised laboratory environment. Its presence in a repository does not certify safety or compatibility with arbitrary equipment.

## Extending the application

For a new instrument, a practical approach is to add a communication wrapper, define connection/disconnection and error handling, expose the necessary controls through the relevant dialog, and integrate device readiness checks into the appropriate measurement workflow. Keep device-specific calibration and port settings separate from general measurement metadata where possible.

To make a new operation available to the agent, add a command in `AgentCommands.cpp` that checks its preconditions first, then fills the page and calls the existing button handler, and add the new state to `BuildAgentSnapshot()`. Do not show message boxes in that path.

For a new measurement mode, review `CMeasureInfo`, the measurement-mode readiness checks in `beamStabilizerDlg.cpp`, the acquisition sequencing code, and `GetSaveInfo(...)` so that experimental conditions and saved metadata remain consistent. If the output schema changes, update and test the companion database manager's importer as well.

## Relationship to the companion database manager

The two applications serve different stages of the experimental data lifecycle and run on the same computer:

```text
Experimental instruments
         ^
         |
Integrated SHG Data Acquisition System  <---- local agent interface (127.0.0.1) ----+
  - instrument control                        status, parameters, moves,           |
  - measurement sequencing                    single measurement, batch start/stop, |
                                              events (long poll)                    |
  - camera acquisition                                                              |
  - metadata recording                                                              |
         |                                                                          |
         v                                                                          |
Measurement files + database.csv  ------------------------------------------>  Database manager
                                                                                - import, indexing, retrieval
                                                                                - AI agent (tool calling)
```

The data path is file-based (`.asc`, `.raw`, `database.csv`); the agent interface carries control, status and event notifications only.

## Contributing

Issues and pull requests are welcome, particularly for portability fixes, documentation, error handling, and separation of hardware-specific configuration from general acquisition logic. Changes to instrument-control routines should be accompanied by clear information about the tested hardware and SDK versions.

## License

**No license file was identified in this repository.** Until a license is added, do not assume that the code or bundled third-party libraries may be redistributed or reused under an open-source license. Vendor SDK components remain subject to their respective licenses. cpp-httplib and nlohmann/json are distributed under the MIT license.

## Acknowledgments

The application uses interfaces and SDKs provided by laboratory instrument manufacturers, as well as OpenCV, cpp-httplib, nlohmann/json, and the Python scientific computing ecosystem. Product and vendor names belong to their respective owners.
