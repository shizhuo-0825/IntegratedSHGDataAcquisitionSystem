
// beamStabilizerDlg.h : header file
//

#pragma once
#include <atomic>
#include <thread>
#include <memory>
#include <vector>
#include <afx.h>       // CString, BOOL, etc
#include <fstream>
#include <string>
// MFC
#include "afxdialogex.h"
#include "MappingParams.h"
#include "dataProcessingParams.h"
#include "MeasureInfo.h"
#include "andorParams.h"
#include "LINMotorParams.h"
#include "beamStabilizerParams.h"
#include "pSHGParams.h"
#include "MontanaParams.h"
#include "CryoATSM.h"
#include "delayStageParams.h"
#include "DelayStageCom.h"
#include "lockinParams.h"
#include "LockinCom.h"
#include "pumpParams.h"
//Self designed lib
#include "CMoveButton.h"
#include "CANC300MoveBtn.h"
#include "CMappingParams.h"
#include "CDataProcessingParams.h"
#include "CMeasureInfo.h"
#include "CAndorParams.h"
#include "CPSHGParams.h"
#include "CLINMotorParams.h"
#include "CBeamStabilizerParams.h"
#include "CMontana.h"
#include "CDelayStageParams.h"
#include "CLockin.h"
#include "CPumpPower.h"
#include "CPumpPol.h"

#include "MagnetParams.h"
#include "MagnetCom.h"
#include "CMagnet.h"
#include <map>
#include "AgentServer.h"
#include "AgentLastMeasurement.h"

constexpr UINT WM_UPDATE_BATCH = WM_USER + 101;
constexpr UINT WM_MOVE_POLARIZERS = WM_USER + 120;
constexpr UINT WM_AGENT_COMMAND = WM_APP + 0x200;
// data for exchange between threads
struct FrameData
{
	int width = 0;
	int height = 0;
	int type = 0;                       // OpenCV: CV_8UC3, etc
	std::vector<unsigned char> data;    // signal by pixel
	unsigned long long frameId = 0;     // Number of frame for consumer
};

enum ScanAxis {
	AX_TEMP = 0, AX_MAG = 1, AX_TIME_RES = 2, AX_PSHG_ITER = 3,
	AX_PSHG_TYPE = 4, AX_PSHG_ANGLE = 5, AX_PUMP = 6, AX_COUNT = 7
};

// CbeamStabilizerDlg dialog
class CbeamStabilizerDlg : public CDialogEx
{
// Construction
public:
	CbeamStabilizerDlg(CWnd* pParent = nullptr);	// standard constructor

// Dialog Data
#ifdef AFX_DESIGN_TIME
	enum { IDD = IDD_BEAMSTABILIZER_DIALOG };
#endif

	protected:
	virtual void DoDataExchange(CDataExchange* pDX);	// DDX/DDV support


// Implementation
protected:
	HICON m_hIcon;

// configurations
public:
	// origins by pixel
	// [angx, angy, posx, posy]
	double m_origins[4] = { 100, 100, 100, 100 };


protected:
	// Generated message map functions
	virtual BOOL OnInitDialog();
	afx_msg void OnSysCommand(UINT nID, LPARAM lParam);
	afx_msg void OnPaint();
	afx_msg HCURSOR OnQueryDragIcon();
	afx_msg void OnDestroy();
	DECLARE_MESSAGE_MAP()

//------------------------------System Functions------------------------------
protected:
	// save & auto-apply configuration
	void save_config();
	void search_KIM();
public:
	//int m_exposure = -9; // exposure
	int m_exposure = -10;
	double m_cam_scaling = 2.5; // scaling factor
	float m_test_time = 100; // time for testing
	int m_test_length = 300;


public:

//---------------------------------Stabilizer Module---------------------------------
	void loadBeamStabilizerParams();
	void InitializeStabilizerParams();
	BeamStabilizerParams m_beamStabilizerParams;
	CBeamStabilizerParams* m_pPageBeamStabilizerParams;

//--------------------------------motion functions---------------------------
public:
	std::atomic<bool> m_ang_erase_cnts{ false };
	std::atomic<bool> m_pos_erase_cnts{ false };
	void waitseconds(double sec);
	double m_pz_to_cam[4] = { 1, 1, 1, 1 }; // piezo mirror to camera: rotation angle
											// x: pz1 -> (cam1, cam2); pz2 -> (cam1, cam2)
											// y: pz1 -> (cam1, cam2); pz2 -> (cam1, cam2)
	double m_stp_to_px[8] = { 1, 1, 1, 1, 1, 1, 1, 1 }; // piezo mirror: step to pixel
											// angx +; posx +; angy +; posy +; angx -; posx -; angy -; posy -;
	BOOL   m_connected = FALSE;
	CString m_bs1_KIM_serial = L"97251414";

	BOOL   m_connected2 = TRUE;
	CString m_bs2_KIM_serial = L"Unknown";

	std::atomic<bool> m_stopStabilizerForIncorrectFrame = false;

	afx_msg LRESULT OnMotorJog(WPARAM wp, LPARAM lp);
	afx_msg LRESULT OnMotorStop(WPARAM wp, LPARAM lp);

	void measurement(double &angx, double &angy, double &posx, double &posy, int xy_index, float wait_time); // for measurement
	void move_given_steps(int channel, int steps, int bs_index); // for stabilization

	BOOL m_no_motion_test = false; // false: disable test mode; true: enable test mode

	int m_inTurbo_moving = 0; // 0: idle; 1: moving; 2:stops

// fast-mode
protected:

	float m_colinear_threshold = 0.01;



	int beamStabilizerMovementCalcAng(double ang, double pos, int bs_index, int xy_index);
	int beamStabilizerMovementCalcPos(double ang, double pos, int bs_index, int xy_index);
	int GetChannels(int index, int bs_index);


	std::atomic<bool> m_fast_running{ false }; // showing whether is running
	std::thread m_fast_moveThread;
	void fast_mode_moveThread();
	void start_fast_mode_thread();
	void end_fast_mode_thread();
	// logic: move both

// performace mode
protected:
	BOOL m_perf_check;
	std::atomic<bool> m_perf_running{ false }; // showing whether is running
	std::thread m_perf_moveThread;
	void perf_mode_moveThread();
	void start_perf_mode_thread();
	void end_perf_mode_thread();
	// logic: if ang camera move -> ang move
	//	      if pos camera move -> pos move + ang compensate
//--------------------------------gui variables------------------------------
public:

	CMoveButton m_btn_angx_pos;
	CMoveButton m_btn_angx_neg;
	CMoveButton m_btn_angy_pos;
	CMoveButton m_btn_angy_neg;
	CMoveButton m_btn_posx_pos;
	CMoveButton m_btn_posx_neg;
	CMoveButton m_btn_posy_pos;
	CMoveButton m_btn_posy_neg;

// -------------------------------Angle Camera Threading--------------------------
protected:
	std::atomic<bool> m_ang_running{ false }; // showing whether is running

	std::shared_ptr<FrameData> m_ang_latestFrame;

	// frame recording in capture thread
	std::atomic<unsigned long long> m_ang_frameCounter{ 0 };

	// Threads
	std::thread m_ang_captureThread;
	std::thread m_ang_processThread;

	// internel functions
	void EnumerateCameras();                 // enumerate camera for comboBox
	void StartThreads_Ang();                     // start threads
	void StopThreads_Ang();                      // stop threads
	void CaptureThreadFunc_Ang(int camIndex);    // capture threads
	void ProcessThreadFunc_Ang();                // processing threads


public: // pixel position of circle center
	std::atomic <double> m_ang_circlex = -1;
	std::atomic <double> m_ang_circley = -1;
	std::atomic <int> m_ang_cnts = 0; // do measurements
	std::atomic <double> m_ang_circlex_avg = -1;
	std::atomic <double> m_ang_circley_avg = -1;
	// if n, a\bar; m. b\bar; then from n to m, (m * b\bar - n * a\bar) / (m - n)

// -------------------------------Position Camera Threading--------------------------------- //
protected:
	std::atomic<bool> m_pos_running{ false }; // showing whether is running

	std::shared_ptr<FrameData> m_pos_latestFrame;

	// frame recording in capture thread
	std::atomic<unsigned long long> m_pos_frameCounter{ 0 };

	// Threads
	std::thread m_pos_captureThread;
	std::thread m_pos_processThread;

	// internel functions
	void StartThreads_Pos();                     // start threads
	void StopThreads_Pos();                      // stop threads
	void CaptureThreadFunc_Pos(int camIndex);    // capture threads
	void ProcessThreadFunc_Pos();                // processing threads
	


public: // pixel position of circle center
	std::atomic <double> m_pos_circlex = -1;
	std::atomic <double> m_pos_circley = -1;
	std::atomic <int> m_pos_cnts = 0;
	std::atomic <double> m_pos_circlex_avg = -1;
	std::atomic <double> m_pos_circley_avg = -1;

//----------------------------------- Test Ang Threading --------------------------------------
protected:
	//std::atomic<bool> m_ang_test_running{ false };
	// Threads
	//std::thread m_pos_captureThread;

public:
	afx_msg void OnBnClickedButton1();
	afx_msg void OnBnClickedButton3();
	double m_ang_contrast_edit;
	double m_pos_contrast_edit;

	afx_msg void OnBnClickedButton8();
	CString m_KIM_serial = L"97251414";
	afx_msg void OnBnClickedButton22();
	

	afx_msg void OnBnClickedButton18();
	//afx_msg void OnBnClickedButton23();


	afx_msg void OnBnClickedButton32();
	
	afx_msg void OnBnClickedButton33();
	// Time for KIM controller moving its axis
	double m_KIM_directive_time;
	double m_iteration_edit;
	double m_stop_stab_threshold_edit;
	double m_ang_to_pos_r_edit;
// -----------------------------------------------ANC300------------------------------------------------
public:
	BOOL m_anc300_connected;
	HANDLE m_anc300_hSerial = INVALID_HANDLE_VALUE;
	BOOL m_axis1_stp_mode = false;
	BOOL m_axis2_stp_mode = false;
	BOOL m_axis3_stp_mode = false;
	BOOL m_axis4_stp_mode = false;
	BOOL m_axis5_stp_mode = false;
	double m_axis1_amplitude_V;
	double m_axis2_amplitude_V;
	double m_axis3_amplitude_V;
	double m_axis4_amplitude_V;
	double m_axis5_amplitude_V;
	double m_axis1_frequency_Hz;
	double m_axis2_frequency_Hz;
	double m_axis3_frequency_Hz;
	double m_axis4_frequency_Hz;
	double m_axis5_frequency_Hz;
	int m_axis1_steps;
	int m_axis2_steps;
	int m_axis3_steps;
	int m_axis4_steps;
	int m_axis5_steps;
	BOOL m_anc300_x_flip;
	BOOL m_anc300_y_flip;
	BOOL m_anc300_z_flip;
	BOOL m_anc300_x_tilt_flip;
	BOOL m_anc300_y_tilt_flip;
	afx_msg void OnBnClickedButton36();
	CComboBox m_anc300_comport_combo;
	CString SendANCCommand(const CString& cmd);

	CANC300MoveBtn m_anc_y_up;
	CANC300MoveBtn m_anc_y_down;
	CANC300MoveBtn m_anc_x_down;
	CANC300MoveBtn m_anc_x_up;
	CANC300MoveBtn m_anc_z_up;
	CANC300MoveBtn m_anc_z_down;
	CANC300MoveBtn m_anc_y_tilt_up;
	CANC300MoveBtn m_anc_y_tilt_down;
	CANC300MoveBtn m_anc_x_tilt_up;
	CANC300MoveBtn m_anc_x_tilt_down;
	CComboBox m_anc_x_combo;
	CComboBox m_anc_y_combo;
	CComboBox m_anc_z_combo;
	CComboBox m_anc_x_tilt_combo;
	CComboBox m_anc_y_tilt_combo;
	void anc300_refresh();
	afx_msg void OnBnClickedButton65();
	afx_msg LRESULT OnANCJog(WPARAM wParam, LPARAM lParam);
	afx_msg LRESULT OnANCStop(WPARAM wParam, LPARAM lParam);
	afx_msg void OnBnClickedButton64();
	afx_msg void OnBnClickedButton37();
	afx_msg void OnBnClickedButton38();
	afx_msg void OnBnClickedButton39();
	afx_msg void OnBnClickedButton40();
	afx_msg void OnBnClickedButton41();
	afx_msg void OnBnClickedButton66();
	void OnANCEdit(int axis, int attribute); // attr = 0: amplitude; 1: frequency

	virtual BOOL PreTranslateMessage(MSG* pMsg);
	afx_msg void OnBnClickedButton48();

	std::atomic <BOOL> m_anc_running;
	std::thread m_anc_movingThread;
	void ANC_MovingThreadFunc(int axis, int steps, int direction);
	afx_msg void OnBnClickedButton47();
	afx_msg void OnBnClickedButton50();
	afx_msg void OnBnClickedButton49();
	afx_msg void OnBnClickedButton63();
	afx_msg void OnBnClickedButton62();
	afx_msg void OnBnClickedButton55();
	afx_msg void OnBnClickedButton54();
	afx_msg void OnBnClickedButton57();
	afx_msg void OnBnClickedButton58();

	CString GetANCConfigFolder();
	void LoadConfigFiles();
	void SaveCurrentConfig(const CString& name);
	CComboBox m_anc300_config_combo;
	void LoadANCConfigs();
	afx_msg void OnBnClickedButton42();
	afx_msg void OnBnClickedButton43();
//------------------------------------------------------------------------------Andor--------------------------------------------------------------------------------
	BOOL m_andor_connected;
	BOOL m_andor_isSettingROI = false;
	BOOL m_andor_isROIset = false;
	int m_andor_capture_mode = 0; // 0 for single capture; 1 for serials
	BOOL m_andor_paramsSaved;
	CProgressCtrl m_andor_acquisition_progress;
	BOOL m_andor_enable_motor;
	BOOL m_andor_enable_shutter;
	BOOL m_andor_enable_calculate;
	BOOL m_andor_acquisition_pause;
	BOOL m_andor_cooling = false;
	std::atomic<bool> m_andor_inAcquisition = false;
	BOOL m_andor_realtime_running = false;
	DWORD m_andor_acquisition_waittick = 0;
	CAndorParams m_pageAndorParams;
	AndorParams m_andorParams;
	BOOL m_andor_follow_stabilizer;
	afx_msg void OnBnClickedButton21();
	void OnTimer(UINT_PTR nIDEvent);
	void SaveAndorConfigs();
	afx_msg void OnBnClickedButton69();
	afx_msg void OnBnClickedButton34();
	afx_msg void OnBnClickedButton35();
	afx_msg void OnBnClickedButton68();
	afx_msg void OnBnClickedButton67();
	void Andor_PreviewImage(CString filepath);
//----------------------------------------------------------Data Processing-----------------------------------------------------------------
	CString m_file_path;
	void process_data(CString filepath);
	afx_msg void OnBnClickedButton76();
	afx_msg void OnBnClickedButton77();
	CDataProcessingParams m_pageDataParams;
	DataParams m_dataParams;

	int m_data_index = 0;
	BOOL savePlotConfigs(const CString& filePath);
	afx_msg void OnBnClickedButton78();
//--------------------------------------------------------------Shutter-------------------------------------------------------------------
	BOOL m_shutter_isOpen = false;
	BOOL m_shutter_isConnected = false;
	int m_hSC10 = -1;
	afx_msg void OnBnClickedButton71();
	afx_msg void OnBnClickedButton70();
	afx_msg void OnBnClickedButton80();
	float m_shutter_waittime_edit;

	CProgressCtrl m_shutter_progress;
	BOOL m_shutter_isWaiting;
	DWORD m_shutter_waitStartTick = 0;
	afx_msg void OnBnClickedButton72();
	afx_msg void OnBnClickedButton73();

	bool m_pump_shutter_isOpen;
	bool m_pump_shutter_isConnected;
	const char* m_scSerial = "68800673";
//------------------------------------------------------------Motor------------------------------------------------------------------------
	HANDLE m_rotation_motor_handle;
	BOOL m_motor_isConnected;
	afx_msg void OnBnClickedButton79();
	afx_msg void OnBnClickedButton74();
	afx_msg void OnBnClickedButton75();
	LINMotorParams m_LINMotorParams;
	CLINMotorParams* m_pPageLINMotorParams;
	BOOL InitializeLINMotor();
	
//------------------------------------------------------------Measurement Information---------------------------------------------------------
	MeasureInfo m_measureInfo;
	CMeasureInfo m_pageMeasureInfo;

	CString GetSavePath(); // Not Used
	//BOOL SaveLatestImageAndSpec();
	CString GetSaveInfo(CString timestamp, int mode);
	CString GetSaveMeas();
//------------------------------------------------------------Warning System-------------------------------------------------------------------
	std::atomic<int> m_warning_beam_stabilizer_state; // 0: idle; 1: unstable; 2: stable; 3: ready


//------------------------------------------------------------Mapping System-------------------------------------------------------------------
public:
	MappingParams m_mappingParams;
	std::atomic<int> m_mapping_state = 0; //0: idle; 1: acquisition ready; 2: in acquisition; 3: moving ready; 4: in moving
	int m_reverse_x = 1;
	CString curr_spot_index = L"(1,1)";
	CMappingParams m_mappingPage;
	time_t startt;
	time_t nowt;
	int remained_cycle;
	int passed_cycle;
	int m_curr_x;
	int m_curr_y;
	int m_x_idx;
	int m_y_idx;


	//afx_msg void OnBnClickedButton83();
	//CString GetImageSavePath(CString Index);
	CString GetImageSavePathVer0622();
	//BOOL SaveImageAndSpec(CString Index);
	//afx_msg void OnBnClickedButton82();
	afx_msg void OnBnClickedButton84();

	

	afx_msg void OnBnClickedButton85();
	afx_msg void OnBnClickedButton86();
	afx_msg void OnBnClickedButton20();
	CComboBox m_bspart;
	//------------------------------------pSHG--------------------------------
	PSHGParams m_pSHGParams;
	CPSHGParams m_pagePSHGParams;
	const char* m_stSerial = "55540674";
	bool m_stConnected = false;
	const char* m_dcSerial = "27269961";
	bool m_dcConnected = false;
	const char* m_tdcSerial = "83852905";
	bool m_tdcConnected = false;
	//double m_dcConversion = 1; // step per degree
	//double m_stConversion = 136533 + 1/3;       // step per degree
	



	int m_pshg_absPositions[2] = { 0, 0 };     // Reference Zero , {DC, STP}
	int m_pshg_currentPositions[2] = { 0, 0 }; // Relative Position{DC, STP}
	int m_pshg_roi[4];// spot1xy; spot2xy
	



	afx_msg void OnBnClickedButton2();
	afx_msg void OnBnClickedButton4();
	afx_msg void OnBnClickedButton5();
	afx_msg void OnBnClickedButton6();
	void PSHG_LoadAndorROI();
	void PSHG_GetCurrentPositions(int& dcPos, int& stPos);
	// Angle binning number
	double m_pshg_angle_bin = 72;

	/* Thread Logic
	*  Rotate to Origin. then 5 deg ++. Only change the current Position 
	* Calibrate Logic
	* When close the motor and open it again, move to the relative position (minus old current Position) Change both the current Position and the absolute Position.
	*/

	std::atomic <bool> m_pshg_running = { false };
	std::thread m_pshg_measurementThread;
	void PSHG_MeasurementThreadFunc();
	void PSHG_Extract_ROI(CString filepath);
	afx_msg void OnBnClickedButton90();
	//CString SaveImageAndSpecCommon(CString Index, CString Channel);
	CString SaveImageAndSpecVer0622();
	afx_msg void OnBnClickedButton91();
	afx_msg void OnBnClickedButton92();
	afx_msg void OnBnClickedButton7();

	void moveToPosition(int index, int position);
	CString PSHG_process_data(CString filepath, int state = 0);
	void PSHG_LoadBGROI();
	void SaveAndorParams(CString filePath);
	void SavePSHGParams(CString filePath);
	//afx_msg void OnBnClickedButton94();
	afx_msg void OnBnClickedButton93();
	void PSHGRunPythonScript(CString folderPath);
	bool m_pshg_setHomed;
	//BOOL m_pshg_initialize;


	BOOL m_shutter_enable_motor;
	afx_msg void OnBnClickedButton25();
	afx_msg void OnBnClickedButton9();
	afx_msg void OnBnClickedButton19();
	afx_msg void OnBnClickedButton24();
	afx_msg void OnBnClickedButton26();
	afx_msg void OnBnClickedButton96();
	afx_msg void OnBnClickedButton97();
	//BOOL m_pshg_SHG_Imaging;
	//------------------------------------------------------------------------------Montana--------------------------------------------------------------------------------
	CMontana m_pageMontana;
	MontanaParams m_montanaParams;
	afx_msg LRESULT OnAtsmTempReady(WPARAM, LPARAM);
	afx_msg LRESULT OnAtsmOpDone(WPARAM, LPARAM);
	LRESULT OnAtsmRampProgress(WPARAM pct, LPARAM);
	LRESULT OnAtsmRampDone(WPARAM ok, LPARAM);
	afx_msg void OnBnClickedButton30();
	CCryoATSM m_montana_atsm;
	afx_msg void OnBnClickedButton87();
	afx_msg void OnBnClickedButton100();
	bool m_isAutoEnabled = false;
	afx_msg void OnBnClickedButton98();
	CSplitButton m_pshg_split_button;
	//--------------------------------------------------------------------------------Delay Stage--------------------------------------------------------------------------
	CDelayStageParams m_pageDelayStage;
	delayStageParams m_delayStage;
	afx_msg void OnBnClickedButtonDelayConnect();
	afx_msg void OnBnClickedButton27();
	DelayStageCom m_delayStage_COM;
	afx_msg void OnBnClickedButton28();
	void updateDelayPosition();
	UINT_PTR m_TimerDelayID = 1;
	afx_msg void OnBnClickedButton29();
	//-------------------------------------------------------------------------------Lockin Amplifier---------------------------------------------------------------------
	CLockin m_pageLockin;
	lockinParams m_lockinParams;
	LockinCom m_lockinCom;
	afx_msg void OnBnClickedButton89();
	void updateValues();
	UINT_PTR m_TimerLockinID = 31;
	afx_msg void OnBnClickedButtonLockinupdate();
	//-------------------------------------------------------------------------Integration Measurement---------------------------------------------------------------------
	std::thread m_thread_integratedMeasurement;
	std::atomic <bool> m_thread_integratedMeasurement_running;

	std::atomic <int> m_number_coding[7]; //
	int m_max_number_coding[7]; // 0: temp, 1: mag, 2: time_resolve, 3: pshg_iteration, 4: pshg_type, 5: pshg_copol, 5 + 1: pshg_crosspol, 6: pump_max_number
	int m_cocro_numbers[2];
	//int m_coding_index[7] = {0, 1, 3, 4, 5, 6, 2};// 0: temp, 1: mag, 2: time_resolve, 3: pshg_iteration, 4: pshg_type, 5: pshg_angle, 6: pump_number
	int m_coding_index[7] = { 1, 0, 6, 3, 4, 5, 2 };// 0: temp, 1: mag, 2: time_resolve, 3: pshg_iteration, 4: pshg_type, 5: pshg_angle, 6: pump_number

	void ThreadFunc_intergratedMeasurement();

	int integrationMeasurement_coding_addOne();
	bool initialize_coding();
	bool DoNextStep(int index, bool status);
	//bool ResetDevice(int index);
	float GetPolarizerNextPosition(int type, int index);
	bool SingleMeasurementStart();
	afx_msg LRESULT updateUIinBatch(WPARAM wp, LPARAM lp); // temperature will auto update; mag not known; time resolve should be update; pshg angle should be update
														   // 10: probe shutter, 11: pump shutter, 12: Andor

	afx_msg LRESULT movePolarizers(WPARAM wp, LPARAM lp);

	HANDLE m_hBatchStopEvent = nullptr;
	afx_msg void OnBnClickedButton102();
	afx_msg void OnBnClickedButton82();

	bool CheckState(int mode);

	// 0: Andor, 1: Probe Shutter, 2: RA Motor; 3: P Polarizers;
	// 4: Stabilizer Motors, 5: Attocube, 6: Pump shutter, 7: Pump motor,
	// 8: Delay Stage, 9: Montana, 10: Lock in, 11: Keitheley
	int m_DRR_Hardware[4] = { 1, 6, 8, 10 };
	int m_PSHG_Hardware[3] = { 0, 1, 3 };
	int m_RASHG_Hardware[3] = { 0, 1, 2 };
	afx_msg void OnBnClickedButton99();
	CTabCtrl m_pumpTabs;
	//void GetPowers();
	pumpParams m_pumpParams;
	const char* m_pumpSerial = "27273301";
	CPumpPower m_pagePumpPower;
	CPumpPol m_pagePumpPol;
	afx_msg void OnTcnSelchangeTab1(NMHDR* pNMHDR, LRESULT* pResult);

	afx_msg void OnBnClickedButton23();
	afx_msg void OnBnClickedButton83();
	afx_msg void OnBnClickedButton31();

	UINT_PTR m_TimerPumpID = 23;
	afx_msg void OnBnClickedButton88();
	afx_msg void OnBnClickedButton103();
	afx_msg void OnBnClickedButton2measureinfo();
	afx_msg void OnBnClickedButtonmta();
	CString m_expDate;
	CString m_expTime;
	bool m_inBatchMeas = false;
	BOOL m_shutter_autoOpen;
	bool m_loop_enabled = false;
	double m_current_temperature;
	// --------------------------------------------------Magnetization Control---------------------------------------------------
	MagnetParams m_magnetParams;
	MagnetCom m_magnetCOM;
	CMagnet m_pageMagnet;
	UINT_PTR m_magnetResetTimer = 75;

	afx_msg LRESULT updateMagnet(WPARAM wp, LPARAM lp);

	bool magnetConnect();
	void magnetDisconnet();
	bool magnetInitReset();
	bool moveToMagnet(double field);

	bool magnetSwitch();
	void OnCancel();
	afx_msg void OnBnClickedButton104();
	
	// ------------------------------------------------Scan order---------------------------------------------------

	CDragListBox m_orderList;
	std::array<int, AX_COUNT> OrderFromCodingIndex() const;
	void FillOrderList();
	bool ValidateCodingIndex(const int pos[AX_COUNT], CString& err) const;
	bool ApplyScanOrder(const std::array<int, AX_COUNT>& order, CString& err);
	void LoadScanOrder();
	void SaveScanOrder();

	//-------------------------------------------------Agent Server---------------------------------------------------
	public:
		std::map<std::string, std::string> BuildAgentSnapshot();   // 实现在 AgentSnapshot.cpp
	private:
		static const UINT_PTR AGENT_SNAPSHOT_TIMER = 41;           // 现有定时器 ID 是 1/3/11/12/17/20/23/31/75
		AgentServer m_agentServer;
		float m_andor_temperature_c = 0.f;
		bool  m_andor_temperature_valid = false;
		afx_msg LRESULT OnAgentCommand(WPARAM wParam, LPARAM lParam);
		friend struct AgentCommandImpl;    // AgentCommands.cpp 需要访问页面和成员，又不想把 json.hpp 引入头文件

	public:
		void RecordAndorFrame(const long* img, int width, int height);   // 实现在 AgentSnapshot.cpp
		void RecordAndorFile(const CString& path);
		void RecordDrrPoint(double x, double y);
	private:
		std::atomic<unsigned long long> m_measSeq{ 0 };   // 只是一个序号，用 atomic 整数
		AgentLastMeasurement m_lastAndor;                 // 普通变量，不加 atomic
		AgentLastMeasurement m_pendingAndorStats;         // 普通变量
		bool m_hasPendingAndorStats = false;              // 普通变量
		AgentDrrSlot m_lastDrr;
	public:
		void OnAgentBatchStarted();      // 实现在 AgentSnapshot.cpp，都在 UI 线程调用
		void OnAgentBatchRoundDone();
		void OnAgentBatchEnded();
	private:
		AgentMotorEvents m_motorEvents;                        // 测量线程写：全部是 std::atomic
		std::atomic<int> m_batchEndReason{ BatchEnd_None };    // 结束原因：在知道原因的地方设置
		AgentBatchRecord m_batchRecord;                        // 只在 UI 线程读写
		bool WaitPolarizersAt(int polIdx, int polTarget, int anaIdx, int anaTarget);
		void LogMotorProblem(const wchar_t* what, int polIdx, int polTarget, int anaIdx, int anaTarget);
		bool ReconnectPolarizer(int idx);
};
