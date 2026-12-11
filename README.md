# Integrated SHG Data Acquisition System

**A Windows-based laboratory control and data acquisition application for integrated second-harmonic generation (SHG) experiments.**

This project brings experimental instrument control, measurement sequencing, camera acquisition, beam monitoring, data processing, and measurement metadata into a single desktop application. It was developed for a specific laboratory setup and is intended to be adapted to the instruments, wiring, optical geometry, and safety procedures of the laboratory in which it is deployed.

> **Project scope:** This repository contains the **acquisition-side application**. It is designed to complement a separate experimental database management system. The acquisition application generates measurement files and associated metadata; it should not be confused with the database management application itself. No direct database-server integration is claimed here.

## Features

### Integrated experiment control

The application provides a central MFC-based interface for coordinating several experimental subsystems:

- **Andor camera acquisition:** camera configuration, exposure/acquisition operations, ROI selection, binning, and image export.
- **Polarization-resolved SHG:** configurable polarization-related measurement parameters and motorized polarization control.
- **Beam stabilization and monitoring:** image-based beam processing and interfaces for motorized beam-position adjustment.
- **Spatial mapping:** configurable mapping parameters and motor-controlled positioning.
- **Pump–probe experiments:** pump polarization and power controls, delay-stage integration, and time-resolved measurement settings.
- **Environmental and field-dependent measurements:** interfaces for temperature-dependent and magnetic-field-dependent experiments.
- **Lock-in measurements:** communication with a lock-in instrument and acquisition of X/Y readings.
- **Shutter control:** integration of electronically controlled optical shutters into measurement sequences.
- **Batch measurement workflows:** coordinated acquisition routines with measurement status updates and configurable experimental conditions.
- **Mixed-radix scanning:** multi-parameter scans with carry-based progression, disabled-dimension skipping, channel-dependent angular scan lengths, and source-configurable scan priority (`m_coding_index` in `beamStabilizerDlg.h`; not yet exposed in the GUI).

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
| Motion and instrument interfaces | Thorlabs Motion Control libraries, Newport SMC100 interface, SC10 command library, and other device-specific communication modules |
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
├── config/                        # Example local parameter/ROI files
├── icons/                         # Status icon assets
├── libsAndDlls/                   # Bundled device interface libraries
└── plot_results.py                # Python scientific plotting helper
```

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

The table shows the *logical* dimensions. Their actual positions in the counter are determined by `m_coding_index`, so scan priority is not inherently tied to the order in this table. Disabled dimensions are marked with `-1` and excluded from counting.

### How the counter works

For enabled digits, the conceptual scan state is

```text
state = [d0, d1, ..., dk]
          |   |       |
       radix r0 ...   rk

0 <= di < ri
```

The least-significant enabled digit advances first. When it reaches its configured limit, it resets to zero and carries into the next enabled digit. A dimension with at most one state does not need to be incremented. When no further carry is possible, the scan is complete.

For illustration, a three-dimensional scan with **2 magnetic-field settings**, **3 polarization angles**, and **2 pump settings**, ordered from slowest to fastest, visits:

```text
(field, angle, pump)
(0, 0, 0) -> (0, 0, 1)
           -> (0, 1, 0) -> (0, 1, 1)
           -> (0, 2, 0) -> (0, 2, 1)
           -> (1, 0, 0) -> ... -> (1, 2, 1)
```

This is a **conceptual example**, not a claim that the application uses this particular dimension ordering by default.

### Configurable scan priority (source-level)

The **scan order is configurable in the C++ header**, although this setting is **not currently exposed in the graphical user interface**. In `beamStabilizerDlg.h`, the array `m_coding_index` maps each logical experimental dimension to its position in the mixed-radix counter:

```cpp
// Logical dimensions: temperature, magnetic field, delay,
// repetition, polarization channel, SHG angle, pump setting
int m_coding_index[7] = { 1, 0, 6, 3, 4, 5, 2 };
```

For this configuration, the counter positions from least significant (fastest-changing) to most significant (slowest-changing) are:

```text
Magnetic field -> Temperature -> Pump setting -> Repetition
               -> Polarization channel -> SHG angle -> Delay
```

The order above describes **counter priority**, not necessarily physical speed: instrument settling and acquisition timing are handled separately. Changing the permutation of `m_coding_index` in the header and rebuilding the application changes the scheduling hierarchy without rewriting the scan routines. Each logical dimension must map to a **unique counter position from 0 to 6**; duplicated or out-of-range indices would invalidate the mapping. A commented-out alternative ordering is also present in the source.

This is a **developer-configurable** feature, not a runtime GUI control. Users should not expect to reorder scan axes from the current interface.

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

**Why this matters:** Adding or combining experimental dependencies does not require a separate hard-coded nested-loop structure for each measurement combination. The scanning logic can coordinate heterogeneous instruments while preserving a single representation of the measurement state. This is an architectural property of the implementation, not a claim of fully hardware-independent operation.

## Experimental workflow

A typical measurement follows this general sequence:

1. **Connect instruments.** Initialize the camera and the motor, shutter, lock-in, cryogenic, magnetic, or other devices needed for the selected measurement.
2. **Configure the experiment.** Enter sample/measurement metadata and select the measurement type and relevant dependencies.
3. **Configure acquisition.** Set camera acquisition parameters, ROI/binning, polarization settings, mapping parameters, or other scan conditions as applicable.
4. **Check instrument readiness.** The application includes measurement-mode-dependent connection checks; verify device status and physical interlocks before initiating motion or illumination.
5. **Run acquisition.** The relevant measurement routine coordinates instrument operations and captures data.
6. **Save and process results.** Camera data and experiment metadata are written to the selected output location. Image-processing and plotting functions may be used for additional analysis.
7. **Manage acquired data.** Use the companion database management system for downstream organization and retrieval, according to that system's supported import workflow.

The exact controls and ordering depend on the selected measurement mode and laboratory configuration.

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
5. Ensure that required runtime DLLs are available beside the executable or on the Windows DLL search path. Keep Debug/Release and x86/x64 binaries consistent.
6. Build the solution. Resolve any remaining SDK/API-version differences against the installed vendor packages.
7. Configure instrument ports, device identifiers, working directories, and calibration parameters for your setup **before operating physical hardware**.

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

- **`.asc`**: a text representation of the acquired camera frame. In the inspected saving routine, each row begins with its row index, followed by tab-separated pixel values.
- **`.raw`**: saved through the Andor SDK's `SaveAsRaw` function. Treat it as a camera/vendor-format output rather than assuming it is a generic flat binary array.
- **`database.csv`**: an append-oriented measurement index. The saving routine writes a header when the file does not exist and appends subsequent records generated by `GetSaveInfo(...)`.

Depending on the active measurement configuration, filenames may include suffixes such as `_Pump...deg`, `_timedelay...ps`, or `_mag...mT`. These are descriptive filename annotations, **not** a substitute for the structured metadata.

**Data compatibility note:** The exact CSV column definitions and import expectations should be checked against `GetSaveInfo(...)` and the companion database manager before changing the output schema. The README does not assume that the two applications share a live database connection.

## Configuration

The `config/` directory includes example configuration/ROI files, including:

- `andor_config.txt`
- `dataproc_config.txt`
- `dataproc_roi.txt`
- `PSHG_roi.txt`
- `PSHG_roiB.txt`

Additional configuration files are also referenced by application code, including mapping and beam-stabilization settings. Some are generated or read relative to runtime directories. Confirm the executable's working directory and the application's expected configuration paths when deploying it.

**Do not reuse another setup's motor calibration, camera ROI, stage limits, shutter states, or magnetic-field settings without verification.**

## Code architecture

The codebase is organized primarily around a central MFC dialog and device-/feature-specific classes:

- **UI and coordination:** `CbeamStabilizerDlg` contains the main interface, event handlers, mixed-radix scan state, measurement orchestration, timer callbacks, and acquisition-related control logic.
- **Experiment configuration:** dialog classes such as `CMeasureInfo`, `CAndorParams`, `CPSHGParams`, `CMappingParams`, and `CDataProcessingParams` expose parameter configuration.
- **Instrument communication:** classes such as `DelayStageCom`, `LockinCom`, `MagnetCom`, `CANC300COM`, and `CryoATSM` encapsulate parts of the hardware interface.
- **Data processing:** `DataProcessingModule` provides image loading/preprocessing, center and band calculations, ROI calibration, and plotting-related operations.
- **Scientific plotting:** `plot_results.py` supports rendering annotated camera images and processed plots.

This is a **dialog-centered, hardware-integrated desktop application**, not a general-purpose hardware abstraction framework. Hardware behavior and some acquisition logic are closely coupled to the original experiment.

## Deployment and safety

This software operates laboratory hardware. Before running a measurement:

- Verify stage travel limits, axis direction, home/reference positions, and mechanical clearances.
- Confirm shutter polarity and default state; never rely on a GUI indicator as a substitute for a physical laser safety interlock.
- Check camera exposure and optical power limits.
- Confirm cryogenic and magnetic-system limits and the applicable vendor operating procedures.
- Test newly configured device interfaces with low-risk, supervised movements and measurements.
- Back up raw data and metadata before changing acquisition or file-format logic.

The software is supplied for research use in an appropriately supervised laboratory environment. Its presence in a repository does not certify safety or compatibility with arbitrary equipment.

## Known limitations

- **Laboratory-specific build paths:** the `.vcxproj` file contains absolute paths for several SDKs and libraries.
- **Vendor dependency:** successful operation requires matching drivers, libraries, and connected hardware.
- **Windows/MFC dependency:** the application is not designed as a cross-platform package.
- **Centralized orchestration:** a substantial amount of UI and experiment logic resides in `beamStabilizerDlg.cpp`; extensions should be tested carefully for interactions between measurement modes.
- **Hardware-dependent validation:** a repository-only review cannot establish which modes are currently operational on the original experimental apparatus.
- **Database coupling:** data files and `database.csv` provide an acquisition-side output; integration with a separate manager should be documented and tested against that manager's actual import format.

## Extending the application

For a new instrument, a practical approach is to add a communication wrapper, define connection/disconnection and error handling, expose the necessary controls through the relevant dialog, and integrate device readiness checks into the appropriate measurement workflow. Keep device-specific calibration and port settings separate from general measurement metadata where possible.

For a new measurement mode, review `CMeasureInfo`, the measurement-mode readiness checks in `beamStabilizerDlg.cpp`, the acquisition sequencing code, and `GetSaveInfo(...)` so that experimental conditions and saved metadata remain consistent. If the output schema changes, update and test the companion database management system's importer as well.

## Relationship to the companion database manager

The two applications serve different stages of the experimental data lifecycle:

```text
Experimental instruments
         |
         v
Integrated SHG Data Acquisition System
  - instrument control
  - measurement sequencing
  - camera acquisition
  - metadata recording
         |
         v
Measurement files + database.csv
         |
         v
Companion database management system
  - downstream data organization
  - indexing / retrieval (subject to its implementation)
```

This diagram describes their intended roles; it does not assert an automatic synchronization protocol or an implemented network API between the two repositories.

## Contributing

Issues and pull requests are welcome, particularly for portability fixes, documentation, error handling, and separation of hardware-specific configuration from general acquisition logic. Changes to instrument-control routines should be accompanied by clear information about the tested hardware and SDK versions.

## License

**No license file was identified in the supplied repository snapshot.** Until a license is added, do not assume that the code or bundled third-party libraries may be redistributed or reused under an open-source license. Vendor SDK components remain subject to their respective licenses.

## Acknowledgments

The application uses interfaces and SDKs provided by laboratory instrument manufacturers, as well as OpenCV and the Python scientific computing ecosystem. Product and vendor names belong to their respective owners.
