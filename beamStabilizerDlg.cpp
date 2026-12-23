
// beamStabilizerDlg.cpp : implementation file
//

#include "pch.h"
#include "framework.h"
#include "beamStabilizer.h"
#include "beamStabilizerDlg.h"
#include "afxdialogex.h"
#include <opencv2/opencv.hpp>
#include "Thorlabs.MotionControl.KCube.InertialMotor.h"
#include "sc10_cmd_library.h"
#include "CAndorCtrl.h"
#include "ATMCD32D.H"
#include "DataProcessingModule.h"
#include "MappingParams.h"
#include "LINMotorParams.h"
#include "andorParams.h"
#include "beamStabilizerParams.h"
#include "MontanaParams.h"
#include "delayStageParams.h"
#include "CryoATSM.h"
#include "AppMessage.h"
#include "MagnetParams.h"
#include <SetupAPI.h>
#include <devguid.h>
#include <regstr.h>
#include <io.h> 
#include <tchar.h>
#include <shlwapi.h>
#include <stdlib.h>
#include <filesystem>
#include <chrono>
#include <OleAuto.h>  // SAFEARRAY

#pragma comment(lib, "Setupapi.lib")

#ifdef _DEBUG
#define new DEBUG_NEW
#endif


typedef short(__cdecl* TLI_BuildDeviceList_t)(void);

// DC Servo
typedef short(__cdecl* DCTLI_GetDeviceList_t)(SAFEARRAY** stringsReceiver);
typedef short(__cdecl* CC_Open_t)(const char*);
typedef short(__cdecl* CC_StartPolling_t)(const char*, int);
typedef short(__cdecl* CC_MoveRelative_t)(const char*, int);
typedef short(__cdecl* CC_MoveToPosition_t)(const char*, int);
typedef short(__cdecl* CC_Home_t)(const char*);
typedef short(__cdecl* CC_GetMotorParams_t)(const char*,long*,long*,float*);
typedef short(__cdecl* CC_Close_t)(const char*);
typedef int(__cdecl* CC_GetPosition_t)(const char*);
typedef short(__cdecl* CC_RequestStatusBits_t)(char const* serialNo);
typedef short(__cdecl* CC_StopImmediate_t)(char const* serialNo);
typedef DWORD (__cdecl* CC_GetStatusBits_t)(char const* serialNo);
// Stepper
typedef short(__cdecl* ISC_Open_t)(const char*);
typedef short(__cdecl* ISC_Close_t)(const char*);
typedef short(__cdecl* ISC_StartPolling_t)(const char*, int);
typedef short(__cdecl* ISC_SetVelParams_t)(const char*, int, int);
typedef short(__cdecl* ISC_GetVelParams_t)(const char*, int*, int*);
typedef short(__cdecl* ISC_StopImmediate_t)(const char*);
typedef short(__cdecl* ISC_EnableChannel_t)(const char*);
typedef short(__cdecl* ISC_MoveRelative_t)(const char*, int);
typedef short(__cdecl* ISC_MoveToPosition_t)(const char*, int);
typedef short(__cdecl* ISC_Home_t)(const char*);
typedef int(__cdecl* ISC_GetPosition_t)(const char*);
typedef short(__cdecl* ISC_RequestStatusBits_t)(char const* serialNo);
typedef DWORD(__cdecl* ISC_GetStatusBits_t)(char const* serialNo);
//TDC Servo
typedef short(__cdecl* TCC_Open_t)(const char*);
typedef short(__cdecl* TCC_StartPolling_t)(const char*, int);
typedef short(__cdecl* TCC_MoveRelative_t)(const char*, int);
typedef short(__cdecl* TCC_MoveToPosition_t)(const char*, int);
typedef short(__cdecl* TCC_Home_t)(const char*);
typedef short(__cdecl* TCC_GetMotorParams_t)(const char*, long*, long*, float*);
typedef short(__cdecl* TCC_Close_t)(const char*);
typedef int(__cdecl* TCC_GetPosition_t)(const char*);
typedef short(__cdecl* TCC_RequestStatusBits_t)(char const* serialNo);
typedef short(__cdecl* TCC_StopImmediate_t)(char const* serialNo);
typedef DWORD(__cdecl* TCC_GetStatusBits_t)(char const* serialNo);

//KCube Solenoid Shutter
typedef short(__cdecl* SC_Open_t)(const char* serialNo);
typedef short(__cdecl* SC_SetOperatingState_t)(const char* serialNo, short state);
typedef short(__cdecl* SC_Close_t)(const char* serialNo);

//TLI_BuildDeviceList_t TLI_BuildDeviceList = nullptr;
HMODULE hDevice = nullptr;
HMODULE hDC = nullptr;
HMODULE hTDC = nullptr;
HMODULE hST = nullptr;
HMODULE hSShutter = nullptr;
// DC
DCTLI_GetDeviceList_t DCTLI_GetDeviceList = nullptr;
CC_Open_t CC_Open = nullptr;
CC_StartPolling_t CC_StartPolling = nullptr;
CC_MoveRelative_t CC_MoveRelative = nullptr;
CC_MoveToPosition_t CC_MoveToPosition = nullptr;
CC_GetPosition_t CC_GetPosition = nullptr;
CC_Home_t CC_Home = nullptr;
CC_GetMotorParams_t CC_GetMotorParams = nullptr;
CC_Close_t CC_Close = nullptr;
CC_GetStatusBits_t CC_GetStatusBits = nullptr;
CC_StopImmediate_t CC_StopImmediate = nullptr;
CC_RequestStatusBits_t CC_RequestStatusBits = nullptr;

// Stepper
ISC_Open_t ISC_Open = nullptr;
ISC_Close_t ISC_Close = nullptr;
ISC_StartPolling_t ISC_StartPolling = nullptr;
ISC_MoveRelative_t ISC_MoveRelative = nullptr;
ISC_MoveToPosition_t ISC_MoveToPosition = nullptr;
ISC_SetVelParams_t ISC_SetVelParams = nullptr;
ISC_GetVelParams_t ISC_GetVelParams = nullptr;
ISC_EnableChannel_t ISC_EnableChannel = nullptr;
ISC_StopImmediate_t ISC_StopImmediate = nullptr;
ISC_Home_t ISC_Home = nullptr;
ISC_GetPosition_t ISC_GetPosition = nullptr;
ISC_GetStatusBits_t ISC_GetStatusBits = nullptr;
ISC_RequestStatusBits_t ISC_RequestStatusBits = nullptr;

// TDC
TCC_Open_t TCC_Open = nullptr;
TCC_StartPolling_t TCC_StartPolling = nullptr;
TCC_MoveRelative_t TCC_MoveRelative = nullptr;
TCC_MoveToPosition_t TCC_MoveToPosition = nullptr;
TCC_GetPosition_t TCC_GetPosition = nullptr;
TCC_Home_t TCC_Home = nullptr;
TCC_GetMotorParams_t TCC_GetMotorParams = nullptr;
TCC_Close_t TCC_Close = nullptr;
TCC_GetStatusBits_t TCC_GetStatusBits = nullptr;
TCC_StopImmediate_t TCC_StopImmediate = nullptr;
TCC_RequestStatusBits_t TCC_RequestStatusBits = nullptr;

// KCube Solenoid
SC_Open_t SC_Open = nullptr;
SC_SetOperatingState_t SC_SetOperatingState = nullptr;
SC_Close_t SC_Close = nullptr;

// CbeamStabilizerDlg dialog
class CAboutDlg : public CDialogEx
{
public:
	CAboutDlg();

	// 
	enum { IDD = IDD_ABOUTBOX };

protected:
	virtual void DoDataExchange(CDataExchange* pDX);    // DDX/DDV 

	//
protected:
	DECLARE_MESSAGE_MAP()
};

CAboutDlg::CAboutDlg() : CDialogEx(CAboutDlg::IDD)
{
}

void CAboutDlg::DoDataExchange(CDataExchange* pDX)
{
	CDialogEx::DoDataExchange(pDX);
}

BEGIN_MESSAGE_MAP(CAboutDlg, CDialogEx)

END_MESSAGE_MAP()


CbeamStabilizerDlg::CbeamStabilizerDlg(CWnd* pParent /*=nullptr*/)
	: CDialogEx(IDD_BEAMSTABILIZER_DIALOG, pParent)
	, m_KIM_serial(_T(""))
	, m_perf_check(TRUE)
	, m_KIM_directive_time(1.5)
	, m_iteration_edit(2)
	, m_stop_stab_threshold_edit(500)
	, m_ang_to_pos_r_edit(2)
	, m_axis1_amplitude_V(50)
	, m_axis2_amplitude_V(50)
	, m_axis3_amplitude_V(50)
	, m_axis4_amplitude_V(50)
	, m_axis5_amplitude_V(50)
	, m_axis1_frequency_Hz(120)
	, m_axis2_frequency_Hz(100)
	, m_axis3_frequency_Hz(100)
	, m_axis4_frequency_Hz(100)
	, m_axis5_frequency_Hz(100)
	, m_axis1_steps(10)
	, m_axis2_steps(10)
	, m_axis3_steps(10)
	, m_axis4_steps(10)
	, m_axis5_steps(10)
	, m_anc300_x_flip(FALSE)
	, m_anc300_y_flip(FALSE)
	, m_anc300_z_flip(FALSE)
	, m_anc300_x_tilt_flip(FALSE)
	, m_anc300_y_tilt_flip(FALSE)
	, m_shutter_waittime_edit(60)
	, m_andor_enable_motor(FALSE)
	, m_andor_enable_shutter(FALSE)
	, m_andor_enable_calculate(FALSE)
	, m_andor_follow_stabilizer(FALSE)
	, m_pshg_angle_bin(72)
	, m_shutter_enable_motor(FALSE)
	, m_shutter_autoOpen(FALSE)
{
	m_hIcon = AfxGetApp()->LoadIcon(IDR_MAINFRAME);
}

void CbeamStabilizerDlg::DoDataExchange(CDataExchange* pDX)
{
	CDialogEx::DoDataExchange(pDX);
	//---------------Jog Button Control----------------
	DDX_Control(pDX, IDC_BUTTON10, m_btn_angx_pos);
	DDX_Control(pDX, IDC_BUTTON11, m_btn_angx_neg);
	DDX_Control(pDX, IDC_BUTTON12, m_btn_angy_pos);
	DDX_Control(pDX, IDC_BUTTON13, m_btn_angy_neg);
	DDX_Control(pDX, IDC_BUTTON14, m_btn_posx_pos);
	DDX_Control(pDX, IDC_BUTTON15, m_btn_posx_neg);
	DDX_Control(pDX, IDC_BUTTON16, m_btn_posy_pos);
	DDX_Control(pDX, IDC_BUTTON17, m_btn_posy_neg);
	//---------------ANC 300---------------------------
	DDX_Text(pDX, IDC_EDIT1, m_axis1_amplitude_V);
	DDX_Text(pDX, IDC_EDIT23, m_axis2_amplitude_V);
	DDX_Text(pDX, IDC_EDIT25, m_axis3_amplitude_V);
	DDX_Text(pDX, IDC_EDIT27, m_axis4_amplitude_V);
	DDX_Text(pDX, IDC_EDIT29, m_axis5_amplitude_V);
	DDX_Text(pDX, IDC_EDIT22, m_axis1_frequency_Hz);
	DDX_Text(pDX, IDC_EDIT24, m_axis2_frequency_Hz);
	DDX_Text(pDX, IDC_EDIT26, m_axis3_frequency_Hz);
	DDX_Text(pDX, IDC_EDIT28, m_axis4_frequency_Hz);
	DDX_Text(pDX, IDC_EDIT30, m_axis5_frequency_Hz);
	DDX_Text(pDX, IDC_EDIT31, m_axis1_steps);
	DDX_Text(pDX, IDC_EDIT32, m_axis2_steps);
	DDX_Text(pDX, IDC_EDIT33, m_axis3_steps);
	DDX_Text(pDX, IDC_EDIT34, m_axis4_steps);
	DDX_Text(pDX, IDC_EDIT35, m_axis5_steps);
	DDX_Check(pDX, IDC_CHECK11, m_anc300_x_flip);
	DDX_Check(pDX, IDC_CHECK12, m_anc300_y_flip);
	DDX_Check(pDX, IDC_CHECK13, m_anc300_z_flip);
	DDX_Check(pDX, IDC_CHECK14, m_anc300_x_tilt_flip);
	DDX_Check(pDX, IDC_CHECK15, m_anc300_y_tilt_flip);
	DDX_Control(pDX, IDC_COMBO8, m_anc300_comport_combo);
	DDX_Control(pDX, IDC_BUTTON44, m_anc_y_up);
	DDX_Control(pDX, IDC_BUTTON45, m_anc_y_down);
	DDX_Control(pDX, IDC_BUTTON51, m_anc_x_down);
	DDX_Control(pDX, IDC_BUTTON46, m_anc_x_up);
	DDX_Control(pDX, IDC_BUTTON60, m_anc_z_up);
	DDX_Control(pDX, IDC_BUTTON61, m_anc_z_down);
	DDX_Control(pDX, IDC_BUTTON52, m_anc_y_tilt_up);
	DDX_Control(pDX, IDC_BUTTON53, m_anc_y_tilt_down);
	DDX_Control(pDX, IDC_BUTTON56, m_anc_x_tilt_up);
	DDX_Control(pDX, IDC_BUTTON59, m_anc_x_tilt_down);
	DDX_Control(pDX, IDC_COMBO10, m_anc_x_combo);
	DDX_Control(pDX, IDC_COMBO11, m_anc_y_combo);
	DDX_Control(pDX, IDC_COMBO12, m_anc_z_combo);
	DDX_Control(pDX, IDC_COMBO13, m_anc_x_tilt_combo);
	DDX_Control(pDX, IDC_COMBO14, m_anc_y_tilt_combo);
	DDX_Control(pDX, IDC_COMBO9, m_anc300_config_combo);

	DDX_Text(pDX, IDC_EDIT38, m_shutter_waittime_edit);
	DDX_Control(pDX, IDC_PROGRESS2, m_shutter_progress);
	DDX_Control(pDX, IDC_PROGRESS1, m_andor_acquisition_progress);
	DDX_Check(pDX, IDC_CHECK19, m_andor_enable_motor);
	DDX_Check(pDX, IDC_CHECK20, m_andor_enable_shutter);
	DDX_Check(pDX, IDC_CHECK21, m_andor_enable_calculate);
	DDX_Check(pDX, IDC_CHECK22, m_andor_follow_stabilizer);
	DDX_Check(pDX, IDC_CHECK4, m_shutter_enable_motor);
	DDX_Control(pDX, IDC_TAB1, m_pumpTabs);
	DDX_Check(pDX, IDC_CHECK7, m_shutter_autoOpen);
	DDX_Control(pDX, IDC_LIST1, m_orderList);
}

BEGIN_MESSAGE_MAP(CbeamStabilizerDlg, CDialogEx)
	ON_WM_SYSCOMMAND()
	ON_WM_PAINT()
	ON_WM_QUERYDRAGICON()
	ON_WM_TIMER()
	ON_WM_DESTROY()
	//-------------------------Motor Message-----------------------------
	ON_MESSAGE(WM_BTN_JOG, &CbeamStabilizerDlg::OnMotorJog)
	ON_MESSAGE(WM_BTN_STOP, &CbeamStabilizerDlg::OnMotorStop)
	//-------------------------ANC300 Message----------------------------
	ON_MESSAGE(WM_ANC_BTN_JOG, &CbeamStabilizerDlg::OnANCJog)
	ON_MESSAGE(WM_ANC_BTN_STOP, &CbeamStabilizerDlg::OnANCStop)
	//-------------------------Montana Message---------------------------
	ON_MESSAGE(WM_ATSM_TEMP_READY, &CbeamStabilizerDlg::OnAtsmTempReady)
	ON_MESSAGE(WM_ATSM_OP_DONE, &CbeamStabilizerDlg::OnAtsmOpDone)
	ON_MESSAGE(WM_ATSM_RAMP_PROGRESS, &CbeamStabilizerDlg::OnAtsmRampProgress)
	ON_MESSAGE(WM_ATSM_RAMP_DONE, &CbeamStabilizerDlg::OnAtsmRampDone)
	//-------------------------Agent Message------------------------
	ON_MESSAGE(WM_AGENT_COMMAND, &CbeamStabilizerDlg::OnAgentCommand)
	//-------------------------GUI Message-------------------------------
	ON_MESSAGE(WM_UPDATE_BATCH,
		&CbeamStabilizerDlg::updateUIinBatch)
	ON_MESSAGE(WM_MAGNET_MSG, &CbeamStabilizerDlg::updateMagnet)
	ON_MESSAGE(WM_MOVE_POLARIZERS, &CbeamStabilizerDlg::movePolarizers)
	ON_BN_CLICKED(IDC_BUTTON1, &CbeamStabilizerDlg::OnBnClickedButton1)
	ON_BN_CLICKED(IDC_BUTTON3, &CbeamStabilizerDlg::OnBnClickedButton3)

	ON_BN_CLICKED(IDC_BUTTON8, &CbeamStabilizerDlg::OnBnClickedButton8)
	ON_BN_CLICKED(IDC_BUTTON22, &CbeamStabilizerDlg::OnBnClickedButton22)
	ON_BN_CLICKED(IDC_BUTTON18, &CbeamStabilizerDlg::OnBnClickedButton18)
	ON_BN_CLICKED(IDC_BUTTON32, &CbeamStabilizerDlg::OnBnClickedButton32)
	ON_BN_CLICKED(IDC_BUTTON33, &CbeamStabilizerDlg::OnBnClickedButton33)
	ON_BN_CLICKED(IDC_BUTTON36, &CbeamStabilizerDlg::OnBnClickedButton36)
	ON_BN_CLICKED(IDC_BUTTON65, &CbeamStabilizerDlg::OnBnClickedButton65)
	ON_BN_CLICKED(IDC_BUTTON64, &CbeamStabilizerDlg::OnBnClickedButton64)
	ON_BN_CLICKED(IDC_BUTTON37, &CbeamStabilizerDlg::OnBnClickedButton37)
	ON_BN_CLICKED(IDC_BUTTON38, &CbeamStabilizerDlg::OnBnClickedButton38)
	ON_BN_CLICKED(IDC_BUTTON39, &CbeamStabilizerDlg::OnBnClickedButton39)
	ON_BN_CLICKED(IDC_BUTTON40, &CbeamStabilizerDlg::OnBnClickedButton40)
	ON_BN_CLICKED(IDC_BUTTON41, &CbeamStabilizerDlg::OnBnClickedButton41)
	ON_BN_CLICKED(IDC_BUTTON66, &CbeamStabilizerDlg::OnBnClickedButton66)
	ON_BN_CLICKED(IDC_BUTTON48, &CbeamStabilizerDlg::OnBnClickedButton48)
	ON_BN_CLICKED(IDC_BUTTON47, &CbeamStabilizerDlg::OnBnClickedButton47)
	ON_BN_CLICKED(IDC_BUTTON50, &CbeamStabilizerDlg::OnBnClickedButton50)
	ON_BN_CLICKED(IDC_BUTTON49, &CbeamStabilizerDlg::OnBnClickedButton49)
	ON_BN_CLICKED(IDC_BUTTON63, &CbeamStabilizerDlg::OnBnClickedButton63)
	ON_BN_CLICKED(IDC_BUTTON62, &CbeamStabilizerDlg::OnBnClickedButton62)
	ON_BN_CLICKED(IDC_BUTTON55, &CbeamStabilizerDlg::OnBnClickedButton55)
	ON_BN_CLICKED(IDC_BUTTON54, &CbeamStabilizerDlg::OnBnClickedButton54)
	ON_BN_CLICKED(IDC_BUTTON57, &CbeamStabilizerDlg::OnBnClickedButton57)
	ON_BN_CLICKED(IDC_BUTTON58, &CbeamStabilizerDlg::OnBnClickedButton58)
	ON_BN_CLICKED(IDC_BUTTON42, &CbeamStabilizerDlg::OnBnClickedButton42)
	ON_BN_CLICKED(IDC_BUTTON43, &CbeamStabilizerDlg::OnBnClickedButton43)
	ON_BN_CLICKED(IDC_BUTTON21, &CbeamStabilizerDlg::OnBnClickedButton21)
	ON_BN_CLICKED(IDC_BUTTON69, &CbeamStabilizerDlg::OnBnClickedButton69)
	ON_BN_CLICKED(IDC_BUTTON34, &CbeamStabilizerDlg::OnBnClickedButton34)
	ON_BN_CLICKED(IDC_BUTTON35, &CbeamStabilizerDlg::OnBnClickedButton35)
	ON_BN_CLICKED(IDC_BUTTON68, &CbeamStabilizerDlg::OnBnClickedButton68)
	ON_BN_CLICKED(IDC_BUTTON67, &CbeamStabilizerDlg::OnBnClickedButton67)
	ON_BN_CLICKED(IDC_BUTTON76, &CbeamStabilizerDlg::OnBnClickedButton76)
	ON_BN_CLICKED(IDC_BUTTON77, &CbeamStabilizerDlg::OnBnClickedButton77)
	ON_BN_CLICKED(IDC_BUTTON78, &CbeamStabilizerDlg::OnBnClickedButton78)
	ON_BN_CLICKED(IDC_BUTTON71, &CbeamStabilizerDlg::OnBnClickedButton71)
	ON_BN_CLICKED(IDC_BUTTON70, &CbeamStabilizerDlg::OnBnClickedButton70)
	ON_BN_CLICKED(IDC_BUTTON80, &CbeamStabilizerDlg::OnBnClickedButton80)
	ON_BN_CLICKED(IDC_BUTTON72, &CbeamStabilizerDlg::OnBnClickedButton72)
	ON_BN_CLICKED(IDC_BUTTON73, &CbeamStabilizerDlg::OnBnClickedButton73)
	ON_BN_CLICKED(IDC_BUTTON79, &CbeamStabilizerDlg::OnBnClickedButton79)
	ON_BN_CLICKED(IDC_BUTTON74, &CbeamStabilizerDlg::OnBnClickedButton74)
	ON_BN_CLICKED(IDC_BUTTON75, &CbeamStabilizerDlg::OnBnClickedButton75)
	//ON_BN_CLICKED(IDC_BUTTON83, &CbeamStabilizerDlg::OnBnClickedButton83)
	//ON_BN_CLICKED(IDC_BUTTON82, &CbeamStabilizerDlg::OnBnClickedButton82)
	ON_BN_CLICKED(IDC_BUTTON84, &CbeamStabilizerDlg::OnBnClickedButton84)
	ON_BN_CLICKED(IDC_BUTTON85, &CbeamStabilizerDlg::OnBnClickedButton85)
	ON_BN_CLICKED(IDC_BUTTON86, &CbeamStabilizerDlg::OnBnClickedButton86)
	ON_BN_CLICKED(IDC_BUTTON20, &CbeamStabilizerDlg::OnBnClickedButton20)

	ON_BN_CLICKED(IDC_BUTTON2, &CbeamStabilizerDlg::OnBnClickedButton2)
	ON_BN_CLICKED(IDC_BUTTON4, &CbeamStabilizerDlg::OnBnClickedButton4)
	ON_BN_CLICKED(IDC_BUTTON5, &CbeamStabilizerDlg::OnBnClickedButton5)
	ON_BN_CLICKED(IDC_BUTTON6, &CbeamStabilizerDlg::OnBnClickedButton6)
	ON_BN_CLICKED(IDC_BUTTON90, &CbeamStabilizerDlg::OnBnClickedButton90)
	ON_BN_CLICKED(IDC_BUTTON91, &CbeamStabilizerDlg::OnBnClickedButton91)
	ON_BN_CLICKED(IDC_BUTTON92, &CbeamStabilizerDlg::OnBnClickedButton92)
	ON_BN_CLICKED(IDC_BUTTON7, &CbeamStabilizerDlg::OnBnClickedButton7)
	//ON_BN_CLICKED(IDC_BUTTON94, &CbeamStabilizerDlg::OnBnClickedButton94)
	ON_BN_CLICKED(IDC_BUTTON93, &CbeamStabilizerDlg::OnBnClickedButton93)
	ON_BN_CLICKED(IDC_BUTTON25, &CbeamStabilizerDlg::OnBnClickedButton25)
	ON_BN_CLICKED(IDC_BUTTON9, &CbeamStabilizerDlg::OnBnClickedButton9)
	ON_BN_CLICKED(IDC_BUTTON19, &CbeamStabilizerDlg::OnBnClickedButton19)
	ON_BN_CLICKED(IDC_BUTTON24, &CbeamStabilizerDlg::OnBnClickedButton24)
	ON_BN_CLICKED(IDC_BUTTON26, &CbeamStabilizerDlg::OnBnClickedButton26)
	ON_BN_CLICKED(IDC_BUTTON96, &CbeamStabilizerDlg::OnBnClickedButton96)
	//ON_BN_CLICKED(IDC_BUTTON97, &CbeamStabilizerDlg::OnBnClickedButton97)
	ON_BN_CLICKED(IDC_BUTTON30, &CbeamStabilizerDlg::OnBnClickedButton30)
	ON_BN_CLICKED(IDC_BUTTON87, &CbeamStabilizerDlg::OnBnClickedButton87)
	ON_BN_CLICKED(IDC_BUTTON100, &CbeamStabilizerDlg::OnBnClickedButton100)
	ON_BN_CLICKED(IDC_BUTTON98, &CbeamStabilizerDlg::OnBnClickedButton98)
	ON_BN_CLICKED(IDC_BUTTON_DELAY_CONNECT, &CbeamStabilizerDlg::OnBnClickedButtonDelayConnect)
	ON_BN_CLICKED(IDC_BUTTON27, &CbeamStabilizerDlg::OnBnClickedButton27)
	ON_BN_CLICKED(IDC_BUTTON28, &CbeamStabilizerDlg::OnBnClickedButton28)
	ON_BN_CLICKED(IDC_BUTTON29, &CbeamStabilizerDlg::OnBnClickedButton29)
	ON_BN_CLICKED(IDC_BUTTON89, &CbeamStabilizerDlg::OnBnClickedButton89)
	ON_BN_CLICKED(IDC_BUTTON_LOCKINUPDATE, &CbeamStabilizerDlg::OnBnClickedButtonLockinupdate)
	ON_BN_CLICKED(IDC_BUTTON102, &CbeamStabilizerDlg::OnBnClickedButton102)
	ON_BN_CLICKED(IDC_BUTTON82, &CbeamStabilizerDlg::OnBnClickedButton82)
	ON_BN_CLICKED(IDC_BUTTON99, &CbeamStabilizerDlg::OnBnClickedButton99)
	ON_NOTIFY(TCN_SELCHANGE, IDC_TAB1, &CbeamStabilizerDlg::OnTcnSelchangeTab1)
	ON_BN_CLICKED(IDC_BUTTON23, &CbeamStabilizerDlg::OnBnClickedButton23)
	ON_BN_CLICKED(IDC_BUTTON83, &CbeamStabilizerDlg::OnBnClickedButton83)
	ON_BN_CLICKED(IDC_BUTTON31, &CbeamStabilizerDlg::OnBnClickedButton31)
	ON_BN_CLICKED(IDC_BUTTON88, &CbeamStabilizerDlg::OnBnClickedButton88)
	ON_BN_CLICKED(IDC_BUTTON103, &CbeamStabilizerDlg::OnBnClickedButton103)
	ON_BN_CLICKED(IDC_BUTTON_2MEASUREINFO, &CbeamStabilizerDlg::OnBnClickedButton2measureinfo)
	ON_BN_CLICKED(IDC_BUTTONMTA, &CbeamStabilizerDlg::OnBnClickedButtonmta)
	ON_BN_CLICKED(IDC_BUTTON104, &CbeamStabilizerDlg::OnBnClickedButton104)
	END_MESSAGE_MAP()

// CbeamStabilizerDlg message handlers
#include <Shlwapi.h>  // PathRemoveFileSpec
#pragma comment(lib, "Shlwapi.lib")

// get exe dir
static CString GetExeDir()
{
	TCHAR path[MAX_PATH] = { 0 };
	GetModuleFileName(nullptr, path, MAX_PATH);

	PathRemoveFileSpec(path);
	return CString(path);
}
static CString GetMappingConfigFilePath()
{
	CString exeDir = GetExeDir();

	CString configDir = exeDir + _T("\\config");

	// 如果目录不存在则创建
	if (!PathFileExists(configDir))
	{
		CreateDirectory(configDir, NULL);
	}

	return configDir + _T("\\mappingConfigs.txt");
}
// --------------------------------- Threading Design ----------------------------------------------
bool calcCenterAndRadiusFromGrayFloat(
	const cv::Mat& grayFloat,
	cv::Point2f& center,
	float& radius)
{
	// 1. Check Type
	if (grayFloat.empty() || grayFloat.type() != CV_32FC1)
		return false;

	cv::Mat img = grayFloat.clone();   // Copy one
	int rows = img.rows;
	int cols = img.cols;
	int totalPixels = rows * cols;

	if (totalPixels <= 0)
		return false;

	double minDynamicRange = 0.1;
	double gMin = 0.0, gMax = 0.0;
	cv::minMaxLoc(grayFloat, &gMin, &gMax);
	if (!std::isfinite(gMin) || !std::isfinite(gMax))
	{
		return false;                       // 图里有 NaN/Inf，minMaxLoc 结果不可靠
	}
		
	if ((gMax - gMin) < minDynamicRange)
		return false;                       // 对比度太低，判为无有效信号
	
	//double range = gMax - gMin;

	//char buf[256];
	//std::snprintf(buf, sizeof(buf),
	//	"[calcCenter] min=%.4f max=%.4f range=%.4f -> %s\n",
	//	gMin, gMax, range, (range < minDynamicRange) ? "REJECT" : "OK");
	//OutputDebugStringA(buf);

	// 2. find 10% threshold
	int k = static_cast<int>(totalPixels * 0.1f);  // 10%
	if (k <= 0) k = 1;
	if (k >= totalPixels) k = totalPixels - 1;

	std::vector<float> vals;
	vals.reserve(totalPixels);
	vals.assign((float*)img.datastart, (float*)img.dataend);

	// nth_element
	std::nth_element(vals.begin(), vals.begin() + k, vals.end());
	float thresh = vals[k];

	// erase <= thresh
	{
		cv::Mat mask = (img <= thresh);    // CV_8U mask
		img.setTo(0.0f, mask);
	}

	// 4. calculate center
	cv::Moments m = cv::moments(img, false);   //
	if (m.m00 <= 0.0)
		return false;   // failed due to all erased

	center.x = static_cast<float>(m.m10 / m.m00);
	center.y = static_cast<float>(m.m01 / m.m00);

	// 5. calculate radius
	double minVal, maxVal;
	cv::minMaxLoc(img, &minVal, &maxVal, nullptr, nullptr);

	if (maxVal <= 0.0)
		return false;   // 

	double sumVal = m.m00;  // 

	radius = static_cast<float>(std::sqrt(sumVal / (maxVal * CV_PI)));

	return true;
}
// ------------------Ang Camera Threads---------------------------
void CbeamStabilizerDlg::CaptureThreadFunc_Ang(int camIndex)
{
	cv::VideoCapture cap(camIndex, cv::CAP_DSHOW);
	if (!cap.isOpened())
	{
		//AfxMessageBox(_T("Cannot Open Camera"));
		m_ang_running = false;
		return;
	}
	cap.set(cv::CAP_PROP_FRAME_WIDTH, 1280);
	cap.set(cv::CAP_PROP_FRAME_HEIGHT, 720);
	cap.set(cv::CAP_PROP_AUTO_EXPOSURE, 0.25);   // close auto exposure
	cap.set(cv::CAP_PROP_EXPOSURE, m_beamStabilizerParams.camera_exposures[0]);

	cv::Mat frame;

	while (m_ang_running.load())
	{
		if (!cap.read(frame) || frame.empty())
		{
			std::this_thread::sleep_for(std::chrono::milliseconds(10));
			continue;
		}

		// Transfer cv::Mat to FrameData
		auto fd = std::make_shared<FrameData>();
		fd->width = frame.cols;
		fd->height = frame.rows;
		fd->type = frame.type();
		fd->frameId = ++m_ang_frameCounter;

		const size_t dataSize = static_cast<size_t>(frame.total() * frame.elemSize());
		fd->data.resize(dataSize);
		std::memcpy(fd->data.data(), frame.data, dataSize);

		// unlocked update
		std::atomic_store_explicit(&m_ang_latestFrame, fd, std::memory_order_release);

		std::this_thread::sleep_for(std::chrono::milliseconds(5));
	}

	cap.release();
}

void CbeamStabilizerDlg::ProcessThreadFunc_Ang()
{
	m_ang_cnts = 0;
	cv::namedWindow("Camera_Ang", cv::WINDOW_AUTOSIZE);

	unsigned long long lastFrameId = 0;

	while (m_ang_running.load())
	{
		// Get lastest frame from atomic_load
		std::shared_ptr<FrameData> fd =
			std::atomic_load_explicit(&m_ang_latestFrame, std::memory_order_acquire);

		if (!fd)
		{
			std::this_thread::sleep_for(std::chrono::milliseconds(5));
			continue;
		}

		// processed
		if (fd->frameId == lastFrameId)
		{
			std::this_thread::sleep_for(std::chrono::milliseconds(5));
			continue;
		}
		lastFrameId = fd->frameId;

		// create cv::Mat from FrameData
		if (fd->width <= 0 || fd->height <= 0 || fd->data.empty())
			continue;

		cv::Mat frame(fd->height, fd->width, fd->type);
		const size_t expectedSize = static_cast<size_t>(frame.total() * frame.elemSize());
		if (fd->data.size() < expectedSize)
			continue;

		std::memcpy(frame.data, fd->data.data(), expectedSize);

		// Find circle from gray
		cv::Mat gray;
		if (frame.channels() == 3)
		{
			cv::cvtColor(frame, gray, cv::COLOR_BGR2GRAY);
		}
		else
		{
			gray = frame.clone();
		}
		cv::Mat grayFloat;
		gray.convertTo(grayFloat, CV_32F, 1.0 / 255.0); // normalize to [0,1]

		// nonlinear index n

		float n = m_beamStabilizerParams.camera_contrasts[0];  // 

		// x^n
		cv::pow(grayFloat, n, grayFloat);

		cv::Point2f center;
		float radius;

		if (m_ang_erase_cnts.load())
		{
			m_ang_cnts.store(0);
			m_ang_erase_cnts.store(false);
		}
		cv::Point or_ang_center;
		or_ang_center.x = m_beamStabilizerParams.centers[0];
		or_ang_center.y = m_beamStabilizerParams.centers[1];
		
		if (calcCenterAndRadiusFromGrayFloat(grayFloat, center, radius))
		{
			m_stopStabilizerForIncorrectFrame.store(true);
			double dist = std::hypot(center.x - m_beamStabilizerParams.centers[0], center.y - m_beamStabilizerParams.centers[1]);
			if (dist < m_beamStabilizerParams.max_position_range[0])
			{
				m_ang_cnts += 1;
				m_ang_circlex = (double)center.x;
				m_ang_circley = (double)center.y;
				m_ang_circlex_avg = (m_ang_circlex_avg * (m_ang_cnts - 1) + m_ang_circlex) / (m_ang_cnts);
				m_ang_circley_avg = (m_ang_circley_avg * (m_ang_cnts - 1) + m_ang_circley) / (m_ang_cnts);


				cv::Point rc_plot = (cv::Point)center;

				//	// plot out
				cv::circle(frame, rc_plot, 3, cv::Scalar(0, 0, 255), -1);
				cv::circle(frame, rc_plot, radius, cv::Scalar(0, 255, 0), 2);
				char text[128];
				sprintf_s(text, "(%.1f, %.1f)", center.x, center.y);

				// plot text
				cv::putText(
					frame,                   // image
					text,                    // show string
					rc_plot + cv::Point(10, -10),  // right upside
					cv::FONT_HERSHEY_SIMPLEX,
					0.6,                     // font size
					cv::Scalar(255, 255, 0), // color
					2                        // thickness
				);
			}
		}
		else {
			m_stopStabilizerForIncorrectFrame.store(false);
		}
		cv::circle(frame, or_ang_center, (int)m_beamStabilizerParams.min_stabilization_range[0], cv::Scalar(255, 0, 0), 1);
		cv::Mat disp_frame;
		cv::resize(frame, disp_frame, cv::Size(), 1 / m_cam_scaling, 1 / m_cam_scaling, cv::INTER_AREA);
		cv::imshow("Camera_Ang", disp_frame);
		//cv::imshow("Camera_Ang", frame);
		int key = cv::waitKey(1);
		if (key == 27) // ESC
		{
			m_ang_running = false;
			break;
		}
	}
	cv::destroyWindow("Camera_Ang");
}

// ------------------Pos Camera Threads---------------------------
void CbeamStabilizerDlg::CaptureThreadFunc_Pos(int camIndex)
{
	cv::VideoCapture cap(camIndex, cv::CAP_DSHOW);
	if (!cap.isOpened())
	{
		//AfxMessageBox(_T("Cannot Open Camera"));
		m_pos_running = false;
		return;
	}
	cap.set(cv::CAP_PROP_FRAME_WIDTH, 1280);
	cap.set(cv::CAP_PROP_FRAME_HEIGHT, 720);
	cap.set(cv::CAP_PROP_AUTO_EXPOSURE, 0.25);   // close auto exposure
	cap.set(cv::CAP_PROP_EXPOSURE, m_beamStabilizerParams.camera_exposures[1]);
	cv::Mat frame;

	while (m_pos_running.load())
	{
		if (!cap.read(frame) || frame.empty())
		{
			std::this_thread::sleep_for(std::chrono::milliseconds(10));
			continue;
		}

		// Transfer cv::Mat to FrameData
		auto fd = std::make_shared<FrameData>();
		fd->width = frame.cols;
		fd->height = frame.rows;
		fd->type = frame.type();
		fd->frameId = ++m_pos_frameCounter;

		const size_t dataSize = static_cast<size_t>(frame.total() * frame.elemSize());
		fd->data.resize(dataSize);
		std::memcpy(fd->data.data(), frame.data, dataSize);

		// unlocked update
		std::atomic_store_explicit(&m_pos_latestFrame, fd, std::memory_order_release);

		std::this_thread::sleep_for(std::chrono::milliseconds(5));
	}

	cap.release();
}

void CbeamStabilizerDlg::ProcessThreadFunc_Pos()
{
	cv::namedWindow("Camera_Pos", cv::WINDOW_AUTOSIZE);

	unsigned long long lastFrameId = 0;

	while (m_pos_running.load())
	{
		// Get lastest frame from atomic_load
		std::shared_ptr<FrameData> fd =
			std::atomic_load_explicit(&m_pos_latestFrame, std::memory_order_acquire);

		if (!fd)
		{
			std::this_thread::sleep_for(std::chrono::milliseconds(5));
			continue;
		}

		// processed
		if (fd->frameId == lastFrameId)
		{
			std::this_thread::sleep_for(std::chrono::milliseconds(5));
			continue;
		}
		lastFrameId = fd->frameId;

		// create cv::Mat from FrameData
		if (fd->width <= 0 || fd->height <= 0 || fd->data.empty())
			continue;

		cv::Mat frame(fd->height, fd->width, fd->type);
		const size_t expectedSize = static_cast<size_t>(frame.total() * frame.elemSize());
		if (fd->data.size() < expectedSize)
			continue;

		std::memcpy(frame.data, fd->data.data(), expectedSize);

		// Find circle from gray
		cv::Mat gray;
		if (frame.channels() == 3)
		{
			cv::cvtColor(frame, gray, cv::COLOR_BGR2GRAY);
		}
		else
		{
			gray = frame.clone();
		}
		cv::Mat grayFloat;
		gray.convertTo(grayFloat, CV_32F, 1.0 / 255.0); // normalize to [0,1]

		// nonlinear index n

		float n = m_beamStabilizerParams.camera_contrasts[1];  // 

		// x^n
		cv::pow(grayFloat, n, grayFloat);

		cv::Point2f center;
		float radius;

		if (m_pos_erase_cnts.load())
		{
			m_pos_cnts.store(0);
			m_pos_erase_cnts.store(false);
		}
		cv::Point or_pos_center;
		or_pos_center.x = m_beamStabilizerParams.centers[2];
		or_pos_center.y = m_beamStabilizerParams.centers[3];
		
		if (calcCenterAndRadiusFromGrayFloat(grayFloat, center, radius))
		{
			double dist = std::hypot(center.x - m_beamStabilizerParams.centers[2], center.y - m_beamStabilizerParams.centers[3]);
			if (dist < m_beamStabilizerParams.max_position_range[1])
			{
				m_pos_cnts += 1;
				m_pos_circlex = (double)center.x;
				m_pos_circley = (double)center.y;
				m_pos_circlex_avg = (m_pos_circlex_avg * (m_pos_cnts - 1) + m_pos_circlex) / (m_pos_cnts);
				m_pos_circley_avg = (m_pos_circley_avg * (m_pos_cnts - 1) + m_pos_circley) / (m_pos_cnts);

				cv::Point rc_plot = (cv::Point)center;
				cv::circle(frame, rc_plot, 3, cv::Scalar(0, 0, 255), -1);
				cv::circle(frame, rc_plot, radius, cv::Scalar(0, 255, 0), 2);
				char text[128];
				sprintf_s(text, "(%.1f, %.1f)", center.x, center.y);

				// plot text
				cv::putText(
					frame,                   // image
					text,                    // show string
					rc_plot + cv::Point(10, -10),  // right upside
					cv::FONT_HERSHEY_SIMPLEX,
					0.6,                     // font size
					cv::Scalar(255, 255, 0), // color
					2                        // thickness
				);
			}
		}
		cv::circle(frame, or_pos_center, (int)m_beamStabilizerParams.min_stabilization_range[1], cv::Scalar(255, 0, 0), 1);
		cv::Mat disp_frame;
		cv::resize(frame, disp_frame, cv::Size(), 1/m_cam_scaling, 1 / m_cam_scaling, cv::INTER_AREA);
		cv::imshow("Camera_Pos", disp_frame);
		int key = cv::waitKey(1);
		if (key == 27) // ESC
		{
			m_pos_running = false;
			break;
		}
	}

	cv::destroyWindow("Camera_Pos");
}

//----------------------------Movement threads-Fast mode-------------------------
void CbeamStabilizerDlg::fast_mode_moveThread()
{
	double cam_angx;
	double cam_angy;
	double cam_posx;
	double cam_posy; 
	KIM_TravelDirection dir;
	double px_devs[4];
	int devs[4];
	int directionParam;
	m_inTurbo_moving = 0;
	//UpdateData(TRUE);
	PostMessage(WM_UPDATE_BATCH, 17, 0);
	if (!m_no_motion_test){
		if (!m_connected)
		{
			return;
		}
	}
	
	if (!m_pos_running)
	{
		StartThreads_Pos();
	}
	if (!m_ang_running)
	{
		StartThreads_Ang();
	}
	while (m_fast_running.load())
	{
		cam_angx = m_ang_circlex;
		cam_angy = m_ang_circley;
		cam_posx = m_pos_circlex;
		cam_posy = m_pos_circley;
		
		
		px_devs[0] = (cam_angx - m_beamStabilizerParams.centers[0]);
		px_devs[1] = (cam_angy - m_beamStabilizerParams.centers[1]);
		px_devs[2] = (cam_posx - m_beamStabilizerParams.centers[2]);
		px_devs[3] = (cam_posy - m_beamStabilizerParams.centers[3]);

		
		int i_verf;
		bool skip = false;
		for (i_verf = 0; i_verf < 4; i_verf++)
		{
			if (px_devs[i_verf] > m_beamStabilizerParams.max_position_range[i_verf / 2])
			{
				skip = true;
				continue;
			}
		}
		if (skip) continue;
		if (m_warning_beam_stabilizer_state.load() == 1)
		{
			m_warning_beam_stabilizer_state.store(2);
		}
		else if (m_warning_beam_stabilizer_state.load() == 2)
		{
			m_warning_beam_stabilizer_state.store(3);
		}
		if (m_inTurbo_moving == 0) {
			// 1, 2, 3, 4 -> in moving different
			if (std::abs(px_devs[2]) > m_beamStabilizerParams.min_stabilization_range[1]) {
				m_inTurbo_moving = 3;
				m_warning_beam_stabilizer_state.store(1);
				dir =
					(px_devs[2] < 0 ? KIM_TravelDirection::Forward
						: KIM_TravelDirection::Reverse);
				directionParam = -px_devs[2];
				KIM_MoveJog(CT2A(m_bs1_KIM_serial), (KIM_Channels)GetChannels(2, 0), dir);
			}
			else if (std::abs(px_devs[3]) > m_beamStabilizerParams.min_stabilization_range[1]) {
				m_inTurbo_moving = 4;
				m_warning_beam_stabilizer_state.store(1);
				dir =
					(px_devs[3] < 0 ? KIM_TravelDirection::Forward
						: KIM_TravelDirection::Reverse);
				directionParam = -px_devs[3];
				KIM_MoveJog(CT2A(m_bs1_KIM_serial), (KIM_Channels)GetChannels(3, 0), dir);
			}
			else if (std::abs(px_devs[0]) > m_beamStabilizerParams.min_stabilization_range[0]) {
				m_inTurbo_moving = 1;
				m_warning_beam_stabilizer_state.store(1);
				dir =
					(px_devs[0] < 0 ? KIM_TravelDirection::Forward
						: KIM_TravelDirection::Reverse);
				directionParam = -px_devs[0];
				KIM_MoveJog(CT2A(m_bs1_KIM_serial), (KIM_Channels)GetChannels(0, 0), dir);
				//CString str;
				//str.Format(L"Move X %d", direction);
				//AfxMessageBox(str);
			}
			else if (std::abs(px_devs[1]) > m_beamStabilizerParams.min_stabilization_range[0]) {
				m_inTurbo_moving = 2;
				m_warning_beam_stabilizer_state.store(1);
				dir =
					(px_devs[1] < 0 ? KIM_TravelDirection::Forward
						: KIM_TravelDirection::Reverse);
				directionParam = - px_devs[1];
				KIM_MoveJog(CT2A(m_bs1_KIM_serial), (KIM_Channels)GetChannels(1, 0), dir);
			}
		}
		else {
			if ((std::abs(px_devs[m_inTurbo_moving - 1]) <= std::abs(directionParam / 2)) || (px_devs[m_inTurbo_moving - 1] * directionParam >=0)) {
				KIM_MoveStop(CT2A(m_bs1_KIM_serial), (KIM_Channels)GetChannels(m_inTurbo_moving - 1, 0));
				m_inTurbo_moving = 0;
				::Sleep(1);
			}
			else {
				m_warning_beam_stabilizer_state.store(1);
			}
		}
		
		
	}
	return;
}
//----------------------------Movement threads-Performance mode-------------------------
void CbeamStabilizerDlg::perf_mode_moveThread()
{
	//UpdateData(TRUE);
	PostMessage(WM_UPDATE_BATCH, 17, 0);
	if (!m_no_motion_test) {
		if (!m_connected)
		{
			return;
		}
	}
	if (!m_pos_running)
	{
		StartThreads_Pos();
	}
	if (!m_ang_running)
	{
		StartThreads_Ang();
	}
	//int cnts = 0;
	while (m_perf_running.load())
	{
		if (!m_stopStabilizerForIncorrectFrame.load()) {
			continue;
		}
		double cam_angx;
		double cam_posx;
		double cam_angy;
		double cam_posy;

		if (!m_perf_running.load()) {
			m_warning_beam_stabilizer_state.store(0);
			return;
		}

		measurement(cam_angx, cam_angy, cam_posx, cam_posy, 2, m_beamStabilizerParams.integration_time[0]); // Get Current Deviation

		if (!m_perf_running.load()) {
			m_warning_beam_stabilizer_state.store(0);
			return;
		}

		if ((cam_angx == 0) || (cam_angy == 0) || (cam_posx == 0) || (cam_posy == 0)) continue;
		int devs[4];
		devs[0] = beamStabilizerMovementCalcAng(cam_angx, m_beamStabilizerParams.centers[2], 0, 0);
		devs[1] = beamStabilizerMovementCalcAng(cam_angy, m_beamStabilizerParams.centers[3], 0, 1);
		devs[2] = beamStabilizerMovementCalcPos(m_beamStabilizerParams.centers[0], cam_posx, 0, 0);
		devs[3] = beamStabilizerMovementCalcPos(m_beamStabilizerParams.centers[1], cam_posy, 0, 1);
		
		double px_devs[4];
		px_devs[0] = (cam_angx - m_beamStabilizerParams.centers[0]);
		px_devs[1] = (cam_angy - m_beamStabilizerParams.centers[1]);
		px_devs[2] = (cam_posx - m_beamStabilizerParams.centers[2]);
		px_devs[3] = (cam_posy - m_beamStabilizerParams.centers[3]);

		if (!m_perf_running.load()) {
			m_warning_beam_stabilizer_state.store(0);
			return;
		}


		int i_verf;
		bool skip = false;
		for (i_verf = 0; i_verf < 4; i_verf++)
		{
			if (px_devs[i_verf] > m_beamStabilizerParams.max_position_range[i_verf / 2])
			{
				if (!m_perf_running.load()) {
					m_warning_beam_stabilizer_state.store(0);
					return;
				}
				skip = true;
				continue;
			}
		}
		if (!m_perf_running.load()) {
			m_warning_beam_stabilizer_state.store(0);
			return;
		}
		if (skip) continue;
		//CString msg;
		//msg.Format(L"px_Devs: %lf, %lf, %lf, %lf; centers: (%lf, %lf), (%lf, %lf)", px_devs[0], px_devs[1], px_devs[2], px_devs[3], m_beamStabilizerParams.centers[0], m_beamStabilizerParams.centers[1], m_beamStabilizerParams.centers[2], m_beamStabilizerParams.centers[3]);
		//AfxMessageBox(msg);
		// state machine: from 1 to 2; from 2 to 3; 3 means ready.
		if (m_warning_beam_stabilizer_state.load() == 1)
		{
			if (!m_perf_running.load()) {
				m_warning_beam_stabilizer_state.store(0);
				return;
			}
			m_warning_beam_stabilizer_state.store(2);
		} 
		else if(m_warning_beam_stabilizer_state.load() == 2)
		{
			if (!m_perf_running.load()) {
				m_warning_beam_stabilizer_state.store(0);
				return;
			}
			m_warning_beam_stabilizer_state.store(3);
		}
		// first test the position camera; then find the angle camera while assume the position camera is correct.

		if (std::fabs(px_devs[2]) > m_beamStabilizerParams.min_stabilization_range[1])
		{
			if (!m_perf_running.load()) {
				m_warning_beam_stabilizer_state.store(0);
				return;
			}
			if (m_andor_follow_stabilizer) m_warning_beam_stabilizer_state.store(1);
			//posx

			move_given_steps(2, devs[2], 0);
			if (!m_perf_running.load()) {
				m_warning_beam_stabilizer_state.store(0);
				return;
			}
			waitseconds(m_beamStabilizerParams.directive_time[1]);
			if (!m_perf_running.load()) {
				m_warning_beam_stabilizer_state.store(0);
				return;
			}
			double x_cam_angx;
			double x_cam_posx;
			double x_cam_angy;
			double x_cam_posy;
			int stp_comp_iterx;
			int iter_cntsx = (int)m_beamStabilizerParams.internal_iteration[0];
			if (!m_perf_running.load()) {
				m_warning_beam_stabilizer_state.store(0);
				return;
			}
			while (iter_cntsx > 0)
			{
				if (!m_perf_running.load()) {
					m_warning_beam_stabilizer_state.store(0);
					return;
				}
				measurement(x_cam_angx, x_cam_angy, x_cam_posx, x_cam_posy, 0, m_beamStabilizerParams.integration_time[0] / m_beamStabilizerParams.internal_iteration[0]);
				if (!m_perf_running.load()) {
					m_warning_beam_stabilizer_state.store(0);
					return;
				}
				stp_comp_iterx = beamStabilizerMovementCalcAng(x_cam_angx, m_beamStabilizerParams.centers[2], 0, 0);
				move_given_steps(0, stp_comp_iterx, 0);
				if (!m_perf_running.load()) {
					m_warning_beam_stabilizer_state.store(0);
					return;
				}
				waitseconds(m_beamStabilizerParams.directive_time[0]);
				iter_cntsx -= 1;
			}
			if (!m_perf_running.load()) {
				m_warning_beam_stabilizer_state.store(0);
				return;
			}
		} 
		else if (std::fabs(px_devs[0]) > m_beamStabilizerParams.min_stabilization_range[0])
		{
			if (!m_perf_running.load()) {
				m_warning_beam_stabilizer_state.store(0);
				return;
			}
			//AfxMessageBox(L"Start Stabilization 1");
			if (m_andor_follow_stabilizer) m_warning_beam_stabilizer_state.store(1);
			//angx
			int stp_angx = beamStabilizerMovementCalcAng(cam_angx, m_beamStabilizerParams.centers[2], 0, 0);
			move_given_steps(0, stp_angx, 0);
			if (!m_perf_running.load()) {
				m_warning_beam_stabilizer_state.store(0);
				return;
			}
			waitseconds(m_beamStabilizerParams.directive_time[0]);
			if (!m_perf_running.load()) {
				m_warning_beam_stabilizer_state.store(0);
				return;
			}
		}

		if (!m_perf_running.load()) {
			m_warning_beam_stabilizer_state.store(0);
			return;
		}
		if (std::fabs(px_devs[3]) > m_beamStabilizerParams.min_stabilization_range[1])
		{
			if (!m_perf_running.load()) {
				m_warning_beam_stabilizer_state.store(0);
				return;
			}
			if (m_andor_follow_stabilizer) m_warning_beam_stabilizer_state.store(1);
			move_given_steps(3, devs[3], 0);
			if (!m_perf_running.load()) {
				m_warning_beam_stabilizer_state.store(0);
				return;
			}
			waitseconds(m_beamStabilizerParams.directive_time[1]);
			if (!m_perf_running.load()) {
				m_warning_beam_stabilizer_state.store(0);
				return;
			}
			double y_cam_angx;
			double y_cam_posx;
			double y_cam_angy;
			double y_cam_posy;
			int stp_comp_itery;
			int iter_cntsy = (int)m_beamStabilizerParams.internal_iteration[0];
			while (iter_cntsy > 0)
			{
				if (!m_perf_running.load()) {
					m_warning_beam_stabilizer_state.store(0);
					return;
				}
				measurement(y_cam_angx, y_cam_angy, y_cam_posx, y_cam_posy, 1, m_beamStabilizerParams.integration_time[0] / m_beamStabilizerParams.internal_iteration[0]);
				stp_comp_itery = beamStabilizerMovementCalcAng(y_cam_angy, m_beamStabilizerParams.centers[3], 0, 1);
				if (!m_perf_running.load()) {
					m_warning_beam_stabilizer_state.store(0);
					return;
				}
				move_given_steps(1, stp_comp_itery, 0);
				if (!m_perf_running.load()) {
					m_warning_beam_stabilizer_state.store(0);
					return;
				}
				waitseconds(m_beamStabilizerParams.directive_time[0]);
				iter_cntsy -= 1;
			}
		} 
		else if (std::fabs(px_devs[1]) > m_beamStabilizerParams.min_stabilization_range[0])
		{
			if (!m_perf_running.load()) {
				m_warning_beam_stabilizer_state.store(0);
				return;
			}
			//angy
			if (m_andor_follow_stabilizer) m_warning_beam_stabilizer_state.store(1);
			int stp_angy = beamStabilizerMovementCalcAng(cam_angy, m_beamStabilizerParams.centers[3], 0, 1);
			move_given_steps(1, stp_angy, 0);
			if (!m_perf_running.load()) {
				m_warning_beam_stabilizer_state.store(0);
				return;
			}
			waitseconds(m_beamStabilizerParams.directive_time[0]);
		}
		waitseconds(1);
	}
	return;
}

//------------------ANC300 Moving Thread-----------------------------
void CbeamStabilizerDlg::ANC_MovingThreadFunc(int axis, int steps, int direction)
{
	//if (!m_anc300_connected) return;
	//UpdateData(true);
	PostMessage(WM_UPDATE_BATCH, 17, 0);
	CString cmd;
	if (direction == 1) {
		cmd.Format(_T("stepu %d %d"), axis, steps);
	}
	else {
		cmd.Format(_T("stepd %d %d"), axis, steps);
	}
	SendANCCommand(cmd);
	cmd.Format(_T("stepw %d"), axis);
	SendANCCommand(cmd);
	m_anc_running.store(false);
	return;
}
//------------------------------------Measurement Thread Function-----------------------------
LRESULT CbeamStabilizerDlg::movePolarizers(WPARAM wp, LPARAM lp) {
	if (wp == 0) {
		CC_MoveToPosition(m_dcSerial, lp);
	}
	else {
		TCC_MoveToPosition(m_tdcSerial, lp);
	}
	return 0;
}

LRESULT CbeamStabilizerDlg::updateUIinBatch(WPARAM wp, LPARAM lp) {
	// wp = 10: probe shutter; 11: pump shutter; 12: Acquisition Timer; 13: Thread End, 14: update moving states: Moving, 15: Update Lockin
	CString str;
	bool wasRunning;
	switch (wp) {
	case 0:
		m_pageMontana.UpdateData(FALSE);
		OnBnClickedButton100();
		break;
	case 2:
		m_pageDelayStage.UpdatePositions();
		break;
	case 5:
		m_pagePSHGParams.updatePosition();
		m_pagePSHGParams.updateStatus(0);
		break;
	case 6:
		m_pagePumpPower.updatePosition(0);
		m_pagePumpPol.updatePosition(0);
		break;
	case 7:
		m_pageMagnet.MainDlgUpdate(2);
		break;
	case 10:
		if (m_shutter_isOpen) {
			SetDlgItemText(IDC_BUTTON71, L"Open");
		}
		else {
			SetDlgItemText(IDC_BUTTON71, L"Close");
		}
		break;
	case 11:
		if (m_pump_shutter_isOpen) {
			SetDlgItemText(IDC_BUTTON82, L"Opened");
		}
		else {
			SetDlgItemText(IDC_BUTTON82, L"Closed");
		}
		break;
	case 12:
		if (SetAcquisitionMode(1) != DRV_SUCCESS) {
			AfxMessageBox(L"Failed to set acquisition mode to single scan");
		}
		if (SetReadMode(4) != DRV_SUCCESS)
		{
			AfxMessageBox(L"Failed to set Read Mode");
		}
		//m_andor_acquisition_progress.SetPos(0);
		SetDlgItemText(IDC_STATIC_ANDOR_STAT, L"In Acquisition");
		if (!m_andor_acquisition_pause) {
			if (StartAcquisition() != DRV_SUCCESS) { 
				AfxMessageBox(L"Failed to start acquisition"); 
			}
		}
		m_andor_acquisition_progress.SetPos(0);
		SetDlgItemText(IDC_STATIC_ANDOR_STAT, L"In Acquisition");
		m_andor_acquisition_waittick = GetTickCount();
		SetTimer(17, 100, NULL);
		//AfxMessageBox(L"Start Acquisition");
		break;
	case 13:
		// Stop it
		wasRunning = m_inBatchMeas;
		SetDlgItemText(IDC_BUTTON7, L"Batch Measurement");
		if (m_andor_inAcquisition.load()) {
			OnBnClickedButton68();
		}
		if (m_thread_integratedMeasurement.joinable()) {
			m_thread_integratedMeasurement.join();
		}
		if (m_measureInfo.hardwareConnection[3]) {
			CC_StopImmediate(m_dcSerial);
			TCC_StopImmediate(m_tdcSerial);
		}
		if (m_measureInfo.hardwareConnection[7]) {
			CC_StopImmediate(m_pumpSerial);
		}
		// close probe shutter
		if (m_measureInfo.hardwareConnection[1]) {
			if (m_shutter_isOpen) {
				//ToggleEnable(m_hSC10);
				//m_shutter_isOpen = false;
				//SetDlgItemText(IDC_BUTTON71, L"Close");
				OnBnClickedButton70();
			}
		}
		if (m_measureInfo.hardwareConnection[6]) {
			if (m_pump_shutter_isOpen) {
				//SC_SetOperatingState(m_scSerial, 0);
				//m_pump_shutter_isOpen = false;
				//SetDlgItemText(IDC_BUTTON101, L"Closed");
				OnBnClickedButton82();
			}
		}
		if (m_measureInfo.hardwareConnection[2]) {
			CString cmdA;
			cmdA.Format(_T("/1T\r"),
				m_LINMotorParams.running_current,
				m_LINMotorParams.step_size,
				m_LINMotorParams.velocity,
				m_LINMotorParams.acceleration);
			CStringA cmd(cmdA);
			DWORD dwWritten = 0;
			WriteFile(
				m_rotation_motor_handle,
				cmd.GetString(),
				cmd.GetLength(),
				&dwWritten,
				NULL
			);
		}
		m_thread_integratedMeasurement_running.store(false);
		if (wasRunning) OnAgentBatchEnded();
		m_inBatchMeas = false;
		break;
	case 14:
		m_pagePSHGParams.updateStatus(1);
		break;
	case 15:
		m_pageLockin.updateValue();
		break;
	case 16:
		// Stop it
		if (m_thread_integratedMeasurement.joinable()) {
			m_thread_integratedMeasurement.join();
			OnAgentBatchRoundDone();
		}
		m_thread_integratedMeasurement_running.store(false);
		m_inBatchMeas = false;
		//loop
		if (m_measureInfo.temp_dep) {
			m_montanaParams.temperature_dep[0] = m_current_temperature;
			m_pageMontana.m_dep_end_temp = m_current_temperature;
			m_pageMontana.UpdateData(FALSE);
		}
		else if (m_measureInfo.magnetic_dep) {
			m_magnetParams.fields[0] = m_pageMagnet.m_endField;
			m_magnetParams.fields[1] = m_pageMagnet.m_startField;
			m_pageMagnet.m_endField = m_magnetParams.fields[1];
			m_pageMagnet.m_startField = m_magnetParams.fields[0];
			m_pageMontana.UpdateData(FALSE);
		}
		else if (m_measureInfo.pump_type == 0) {
			m_pumpParams.starts[0] = m_pagePumpPower.m_power_end;
			m_pumpParams.ends[0] = m_pagePumpPower.m_power_start;
			m_pagePumpPower.m_power_start = m_pumpParams.starts[0];
			m_pagePumpPower.m_power_end = m_pumpParams.ends[0];
			m_pagePumpPower.UpdateData(FALSE);
		}
		
		::Sleep(1000);
		ResetEvent(m_hBatchStopEvent);
		m_loop_enabled = false;
		m_thread_integratedMeasurement_running = true;
		m_thread_integratedMeasurement = std::thread(&CbeamStabilizerDlg::ThreadFunc_intergratedMeasurement, this);
		m_inBatchMeas = true;
		break;
	case 17:
		UpdateData(TRUE);
		break;
	default:
		break;
	}
	return 0;
}

void CbeamStabilizerDlg::moveToPosition(int index, int position) {
	short err = (index == 0) ? CC_MoveToPosition(m_dcSerial, position)
		: TCC_MoveToPosition(m_tdcSerial, position);
	if (err != 0) {
		DWORD st = (index == 0) ? CC_GetStatusBits(m_dcSerial) : TCC_GetStatusBits(m_tdcSerial);
		int   pos = (index == 0) ? CC_GetPosition(m_dcSerial) : TCC_GetPosition(m_tdcSerial);
		CString line;
		line.Format(L"%s\tMoveToPosition FAILED\tmotor=%d target=%d (%.2f deg from home) pos=%d err=%d status=0x%08X\r\n",
			(LPCWSTR)CTime::GetCurrentTime().Format(L"%Y-%m-%d %H:%M:%S"), index, position,
			(position - m_pSHGParams.absPositions[index]) / m_pSHGParams.realToStep[index],
			pos, (int)err, st);
		CStdioFile f;
		if (f.Open(GetExeDir() + L"\\motor_log.txt", CFile::modeCreate | CFile::modeNoTruncate | CFile::modeWrite)) {
			f.SeekToEnd(); f.WriteString(line); f.Close();
		}
	}
}

float CbeamStabilizerDlg::GetPolarizerNextPosition(int type, int index) {
	CString name = (type == 0) ? L"\\co_pol.txt" : L"\\cross_pol.txt";
	int pol_ana_index = m_pSHGParams.pol_ana_index[0];
	CString filePath = GetExeDir() + name;
	CFileException ex;
	CStdioFile file;
	int index2 = 0;
	if (file.Open(filePath,
		CFile::modeRead |
		CFile::typeText,
		&ex))
	{
		CString line;
		// 逐行读取
		while (file.ReadString(line))
		{
			if (index2 == index) {
				return _tstof(line);
			}
			index2 += 1;
		}
		file.Close();
		return (float)(index2 + 1);
	}
	return 0.0;
}

bool CbeamStabilizerDlg::initialize_coding() {
	// temp dep
	if (m_measureInfo.temp_dep) {
		m_number_coding[m_coding_index[0]] = 0;
		m_max_number_coding[m_coding_index[0]] = (int)std::ceil(std::abs((m_montanaParams.temperature_dep[0] - m_current_temperature) / m_montanaParams.temperature_dep[1]));
	}
	else {
		m_number_coding[m_coding_index[0]] = -1;
		m_max_number_coding[m_coding_index[0]] = 0;
	}
	// magnetic system
	if (m_measureInfo.magnetic_dep) {
		m_number_coding[m_coding_index[1]] = 0;
		m_max_number_coding[m_coding_index[1]] = m_magnetParams.fieldBinning + 1;
	}
	else {
		m_number_coding[m_coding_index[1]] = -1;
		m_max_number_coding[m_coding_index[1]] = 0;
	}
	
	// time resolve
	if (m_measureInfo.time_resolve || (m_measureInfo.meas_type == 3)) {
		m_number_coding[m_coding_index[2]] = 0;
		m_max_number_coding[m_coding_index[2]] = (int)std::ceil(std::abs((m_delayStage.positions[5] - m_delayStage.positions[4]) / m_delayStage.positions[6]));
	}
	else {
		m_number_coding[m_coding_index[2]] = -1;
		m_max_number_coding[m_coding_index[2]] = 0;
	}
	bool meastype_pshg = (m_measureInfo.meas_type == 1) || (m_measureInfo.meas_type == 2);
	if (meastype_pshg) {
		// PSHG, Imaging
		m_number_coding[m_coding_index[3]] = 0;
		m_max_number_coding[m_coding_index[3]] = m_pSHGParams.average_iteration;
		switch (m_pSHGParams.measurement_mode) {
		case 0:
			m_number_coding[m_coding_index[4]] = 0;
			m_number_coding[m_coding_index[5]] = 0;
			m_max_number_coding[m_coding_index[4]] = 1;
			break;
		case 1:
			m_number_coding[m_coding_index[4]] = 2;
			m_number_coding[m_coding_index[5]] = 0;
			m_max_number_coding[m_coding_index[4]] = 1;
			break;
		case 2:
			m_number_coding[m_coding_index[4]] = 0;
			m_number_coding[m_coding_index[5]] = 0;
			m_max_number_coding[m_coding_index[4]] = 2;
			break;
		default:
			m_number_coding[m_coding_index[4]] = -1;
			m_number_coding[m_coding_index[5]] = -1;
			break;
		}
		if (m_pSHGParams.measurement_mode <= 2) {
			if (m_pSHGParams.enable_full_round == 0) {
				m_cocro_numbers[0] = (int)std::ceil(m_pSHGParams.SHG_angleBinning);
				m_cocro_numbers[1] = (int)std::ceil(m_pSHGParams.SHG_angleBinning);
				m_max_number_coding[m_coding_index[5]] = (int)std::ceil(m_pSHGParams.SHG_angleBinning);
				//m_max_number_coding[m_coding_index[5] + 1] = (int)std::ceil(m_pSHGParams.SHG_angleBinning);
			}
			else {
				
				m_cocro_numbers[0] = (int)GetPolarizerNextPosition(0, -1) - 1;
				m_cocro_numbers[1] = (int)GetPolarizerNextPosition(1, -1) - 1;
				m_max_number_coding[m_coding_index[5]] = (int)GetPolarizerNextPosition(0, -1) - 1;
				//m_max_number_coding[m_coding_index[5] + 1] = (int)GetPolarizerNextPosition(1, -1) - 1;
			}
		}
		else {
			m_number_coding[m_coding_index[4]] = -1;
			m_number_coding[m_coding_index[5]] = -1;
		}
		
	}
	else {
		m_number_coding[m_coding_index[3]] = -1;
		m_number_coding[m_coding_index[4]] = -1;
		m_number_coding[m_coding_index[5]] = -1;
	}

	// Pump 
	if (m_measureInfo.pump_type < 2) {
		// non static
		m_number_coding[m_coding_index[6]] = 0;
		int addition = (m_pumpParams.enable_full_round && (m_measureInfo.pump_type == 1)) ? 0 : 1;
		m_max_number_coding[m_coding_index[6]] = m_pumpParams.binning[m_measureInfo.pump_type] + addition;
	}
	else {
		// static or none
		m_number_coding[m_coding_index[6]] = -1;
	}

	int length = sizeof(m_number_coding) / sizeof(m_number_coding[0]);

	for (int i = 0; i < length; i++) {
		if (m_number_coding[i] >= 0) {
			return true;
		}
	}
	return false;
}

int CbeamStabilizerDlg::integrationMeasurement_coding_addOne() {
	int last_index = sizeof(m_number_coding) / sizeof(m_number_coding[0]) - 1;
	int i;
	int max_index;
	while (last_index >= 0) {
		i = last_index;
		while (i >= 0) {
			if (m_number_coding[i].load() >= 0) {
				last_index = i;
				break;
			}
			i -= 1;
		}
		max_index = last_index;
		if ((last_index == m_coding_index[5])) {
			if (m_number_coding[m_coding_index[4]].load() >= 1) {
				// cross
				//max_index += 1;
				m_max_number_coding[m_coding_index[5]] = m_cocro_numbers[1];
			}
			else if (m_number_coding[m_coding_index[4]].load() == 0) {
				//co
				m_max_number_coding[m_coding_index[5]] = m_cocro_numbers[0];
			}
			
		}
		if (m_max_number_coding[max_index] <= 1) {
			last_index -= 1;
			continue;
		}
		m_number_coding[i].store(m_number_coding[i].load() + 1);
		if (m_number_coding[last_index].load() < m_max_number_coding[max_index]) {
			//普通增加
			break;
		}
		else if (m_number_coding[last_index].load() == m_max_number_coding[max_index]) {
			//进位
			m_number_coding[last_index].store(0);
			last_index -= 1;
		}
		//else {
		//	// cross-pol type:
		//	m_number_coding[last_index].store(m_number_coding[last_index].load() + 1);
		//	last_index -= 1;
		//}
	}
	return last_index;
}

bool CbeamStabilizerDlg::DoNextStep(int index, bool status) { // true: next; false: reset
	float nextValue;
	CString str;
	std::string cmd;
	int pol_index, ana_index;
	pol_index = m_pSHGParams.pol_ana_index[0];
	ana_index = m_pSHGParams.pol_ana_index[1];
	int waitTicks = 100;
	if (index == m_coding_index[0]) {
		// temperature will automatrically updated
		if (status) {
			nextValue = m_montanaParams.temperature_dep[1] * (((m_montanaParams.temperature_dep[0] - m_current_temperature) > 0.0) ? 1 : -1) * m_number_coding[m_coding_index[0]] + m_current_temperature;
		}
		else {
			if (m_measureInfo.magnetic_dep) {
				moveToMagnet(0);
				DWORD ret = WaitForSingleObject(m_hBatchStopEvent, 500);
				if (ret == WAIT_OBJECT_0)
				{
					// Stop 被触发
					return false;
				}
			}
			
			nextValue = m_current_temperature;
		}
		if (m_shutter_isOpen && m_andor_enable_shutter && m_shutter_autoOpen) {
			ToggleEnable(m_hSC10);
			m_shutter_isOpen = false;
			PostMessage(WM_UPDATE_BATCH, 10, 0);
		}
		m_montanaParams.target_temperature = nextValue;
		m_pageMontana.m_target_temperature = nextValue;
		PostMessage(WM_UPDATE_BATCH, 0, 0);
		DWORD ret = WaitForSingleObject(m_hBatchStopEvent, 200);
		if (ret == WAIT_OBJECT_0)
		{
			// Stop 被触发
			return false;
		}
		while (m_montana_atsm.IsRamping())
		{
			ret = WaitForSingleObject(m_hBatchStopEvent, 200);
			if (ret == WAIT_OBJECT_0)
			{
				// Stop 被触发
				return false;
			}
		}
		// extra waiting time for stablization
		ret = WaitForSingleObject(m_hBatchStopEvent, 2000);
		if (ret == WAIT_OBJECT_0)
		{
			// Stop 被触发
			return false;
		}
		if (!status && m_measureInfo.magnetic_dep) {
			double target = (m_magnetParams.fields[1] - m_magnetParams.fields[0]) * m_number_coding[m_coding_index[1]] / (m_max_number_coding[m_coding_index[1]] - 1) + m_magnetParams.fields[0];
			moveToMagnet(target);
			ret = WaitForSingleObject(m_hBatchStopEvent, 500);
			if (ret == WAIT_OBJECT_0)
			{
				// Stop 被触发
				return false;
			}
		}
	}
	else if (index == m_coding_index[2]) {
		// Time resolve
		if (status) {
			nextValue = ((m_delayStage.positions[5] - m_delayStage.positions[4]) > 0) ? (m_delayStage.positions[4] + m_delayStage.positions[2] + m_number_coding[index] * m_delayStage.positions[6]) : (m_delayStage.positions[4] + m_delayStage.positions[2] - m_number_coding[index] * m_delayStage.positions[6]);
		}
		else {
			nextValue = m_delayStage.positions[4] + m_delayStage.positions[2];
		}
			
		str.Format(L"1PA%.5f", nextValue);
		cmd = CT2A(str);
		m_delayStage_COM.SendCommand(cmd);
		while (m_delayStage_COM.IsMoving())
		{
			DWORD ret = WaitForSingleObject(m_hBatchStopEvent, 200);
			if (ret == WAIT_OBJECT_0)
			{
				// Stop 被触发
				return false;
			}
		}
		while (waitTicks > 0)
		{

			DWORD ret = WaitForSingleObject(m_hBatchStopEvent, 20);
			if (ret == WAIT_OBJECT_0)
			{
				// Stop 被触发
				return false;
			}
			waitTicks--;
		}
		m_delayStage.positions[0] = m_delayStage_COM.GetPosition();
		PostMessage(WM_UPDATE_BATCH, 2, 0);
	}
	else if (index == m_coding_index[5]) {
		// P SHG
		// 在两个分支外面声明，后面等待时还要用到
		int pol_index = m_pSHGParams.pol_ana_index[0];
		int ana_index = m_pSHGParams.pol_ana_index[1];
		int pol_pos = 0, ana_pos = 0;

		if (m_pSHGParams.enable_full_round == 0) {
			if (status) {
				pol_pos = m_pSHGParams.rotation_dir[pol_index] * m_number_coding[index] * 360 / m_pSHGParams.SHG_angleBinning * m_pSHGParams.realToStep[pol_index] + m_pSHGParams.absPositions[pol_index];
				if (m_number_coding[m_coding_index[4]] == 0) {
					ana_pos = m_pSHGParams.rotation_dir[ana_index] * m_number_coding[index] * 360 / m_pSHGParams.SHG_angleBinning * m_pSHGParams.realToStep[ana_index] + m_pSHGParams.absPositions[ana_index];
				}
				else {
					ana_pos = m_pSHGParams.rotation_dir[ana_index] * (m_number_coding[index] * 360 / m_pSHGParams.SHG_angleBinning + 90) * m_pSHGParams.realToStep[ana_index] + m_pSHGParams.absPositions[ana_index];
				}
			}
			else {
				pol_pos = m_pSHGParams.absPositions[pol_index];
				if (m_number_coding[m_coding_index[4]] == 0) {
					ana_pos = m_pSHGParams.absPositions[ana_index];
				}
				else {
					ana_pos = m_pSHGParams.rotation_dir[ana_index] * 90 * m_pSHGParams.realToStep[ana_index] + m_pSHGParams.absPositions[ana_index];
				}
			}
		}
		else {
			float pos;
			if (status) {
				pos = GetPolarizerNextPosition(m_number_coding[m_coding_index[4]], m_number_coding[index]);
			}
			else {
				pos = GetPolarizerNextPosition(m_number_coding[m_coding_index[4]], 0);
			}
			pol_pos = (int)(pos * m_pSHGParams.realToStep[pol_index] + m_pSHGParams.absPositions[pol_index]);
			if (m_number_coding[m_coding_index[4]] == 0) {
				ana_pos = (int)(pos * m_pSHGParams.realToStep[ana_index] + m_pSHGParams.absPositions[ana_index]);
			}
			else {
				ana_pos = (int)((pos + 90) * m_pSHGParams.realToStep[ana_index] + m_pSHGParams.absPositions[ana_index]);
			}
		}

		PostMessage(WM_UPDATE_BATCH, 14, 0);
		moveToPosition(pol_index, pol_pos);
		moveToPosition(ana_index, ana_pos);

		// 原来的 while (true) 只看"停没停"，命令被拒绝时会立刻退出，然后在错误的角度继续测。
		// 现在要求"停了并且到位"，没到位会重试一次，仍然失败就返回 false：
		// 调用方收到 false 会自己 PostMessage(WM_UPDATE_BATCH, 13, 0) 停止 Batch，这里不用再发。
		if (!WaitPolarizersAt(pol_index, pol_pos, ana_index, ana_pos)) {
			return false;
		}

		// 和原来一样：currPositions 按控制器编号（0 = DC，1 = TDC）记录相对 home 的位置
		if (m_dcConnected)  m_pSHGParams.currPositions[0] = CC_GetPosition(m_dcSerial) - m_pSHGParams.absPositions[0];
		if (m_tdcConnected) m_pSHGParams.currPositions[1] = TCC_GetPosition(m_tdcSerial) - m_pSHGParams.absPositions[1];
		PostMessage(WM_UPDATE_BATCH, 5, 0);
	}
	else if (index == m_coding_index[6]) {
		// Pump motor
		int type = m_measureInfo.pump_type;
		float start = m_pumpParams.starts[type];
		float end = m_pumpParams.ends[type];
		float max = std::max(start, end);
		float min = std::min(start, end);
		float nextAngle;
		int nextStep;
		if (type == 0) {
			if (status) {
				
				if (max > m_pumpParams.meas_powers[0]) {
					max = m_pumpParams.meas_powers[0];
				}
				if (min < m_pumpParams.meas_powers[0]) {
					min = m_pumpParams.meas_powers[0];
				}
				// P = (a-b) sin^2 (x - meas_angle[1]) + b (from b to a, a > b)
				float nextPower = (end - start) / m_pumpParams.binning[0] * m_number_coding[m_coding_index[6]] + start;
				nextAngle = m_pagePumpPower.powToAngle(nextPower, m_pumpParams.meas_powers[0], m_pumpParams.meas_powers[1], m_pumpParams.meas_angles[1]);
				nextStep = nextAngle * m_pumpParams.real_to_step + m_pumpParams.absPosition[0];
			}
			else {
				if (start > m_pumpParams.meas_powers[1]) {
					if (start < m_pumpParams.meas_powers[0]) {
						float nextPower = (end - start) / m_pumpParams.binning[0] * m_number_coding[m_coding_index[6]] + start;
						nextAngle = m_pagePumpPower.powToAngle(nextPower, m_pumpParams.meas_powers[0], m_pumpParams.meas_powers[1], m_pumpParams.meas_angles[1]);
					}
					else {
						nextAngle = 90;
					}

				}
				else {
					nextAngle = 0;
				}
				nextStep = nextAngle * m_pumpParams.real_to_step + m_pumpParams.absPosition[0];
			}
		}
		else {
			if (status) {
				if (m_pumpParams.enable_full_round) {
					nextAngle = 360 / m_pumpParams.binning[1] * m_number_coding[m_coding_index[6]] + start;
				}
				else {
					nextAngle = (end - start) / m_pumpParams.binning[1] * m_number_coding[m_coding_index[6]] + start;
				}
				nextStep = nextAngle * m_pumpParams.real_to_step + m_pumpParams.absPosition[1];
			}
			else {
				nextAngle = m_pumpParams.enable_full_round ? 0 : start;
				nextStep = nextAngle * m_pumpParams.real_to_step + m_pumpParams.absPosition[1];
			}
		}
		
		// Move to next step
		CC_MoveToPosition(m_pumpSerial, nextStep);
		while (waitTicks > 0)
		{

			DWORD ret = WaitForSingleObject(m_hBatchStopEvent, 30);
			if (ret == WAIT_OBJECT_0)
			{
				// Stop 被触发
				return false;
			}
			waitTicks--;
		}
		int pumpPos;
		while (true)
		{
			DWORD ret = WaitForSingleObject(m_hBatchStopEvent, 20);
			if (ret == WAIT_OBJECT_0)
			{
				// Stop 被触发
				return false;
			}
			bool pumpfinished = false;

			CC_RequestStatusBits(m_pumpSerial);
			DWORD status = CC_GetStatusBits(m_pumpSerial);

			int movingCW = status & 0x10;
			int movingCCW = status & 0x20;

			if (!movingCW && !movingCCW) {
				pumpfinished = true;
				pumpPos = CC_GetPosition(m_pumpSerial);
			}
			
			if (pumpfinished) {
				break;
			}
		}
		int waitTicks2 = 100;
		while (waitTicks2 > 0)
		{

			DWORD ret = WaitForSingleObject(m_hBatchStopEvent, 10);
			if (ret == WAIT_OBJECT_0)
			{
				// Stop 被触发
				return false;
			}
			waitTicks2--;
		}
		pumpPos = CC_GetPosition(m_pumpSerial);
		pumpPos = CC_GetPosition(m_pumpSerial);
		m_pumpParams.currPosition = pumpPos;
		PostMessage(WM_UPDATE_BATCH, 6, 0);
	}
	else if (index == m_coding_index[1]) {
		// Magnetic Field
		if (status) {
			double target = (m_magnetParams.fields[1] - m_magnetParams.fields[0]) * m_number_coding[m_coding_index[1]] / (m_max_number_coding[m_coding_index[1]] - 1) + m_magnetParams.fields[0];
			moveToMagnet(target);
			DWORD ret = WaitForSingleObject(m_hBatchStopEvent, 500);
			if (ret == WAIT_OBJECT_0)
			{
				// Stop 被触发
				return false;
			}
		}
		else {
			// initialize
			moveToMagnet(m_magnetParams.fields[0]);
			DWORD ret = WaitForSingleObject(m_hBatchStopEvent, 500);
			if (ret == WAIT_OBJECT_0)
			{
				// Stop 被触发
				return false;
			}
		}
		PostMessage(WM_UPDATE_BATCH, 7, 0);
		
	}
	else {
		return true;
	}
	return true;
}

bool CbeamStabilizerDlg::CheckState(int mode) {
	// single measurement
	if (m_measureInfo.meas_type == 3) {
		//DRR
		int lenDRR = sizeof(m_DRR_Hardware) / sizeof(m_DRR_Hardware[0]);
		for (int i = 0; i < lenDRR; i++) {
			if (!m_measureInfo.hardwareConnection[m_DRR_Hardware[i]]) {
				return false;
			}
		}
	}
	else if (m_measureInfo.meas_type == 0) {
		//RA SHG
		int lenRA = sizeof(m_RASHG_Hardware) / sizeof(m_RASHG_Hardware[0]);
		for (int i = 0; i < lenRA; i++) {
			if (!m_measureInfo.hardwareConnection[m_RASHG_Hardware[i]]) {
				return false;
			}
		}
	}
	else if ((m_measureInfo.meas_type == 1) || (m_measureInfo.meas_type == 2)) {
		// PSHG
		int lenPSHG = sizeof(m_PSHG_Hardware) / sizeof(m_PSHG_Hardware[0]);
		for (int i = 0; i < lenPSHG; i++) {
			if (!m_measureInfo.hardwareConnection[m_PSHG_Hardware[i]]) {
				return false;
			}
		}
	}
	else if (m_measureInfo.meas_type == 4) {
		// White Light
		if (!m_measureInfo.hardwareConnection[0]) {
			return false;
		}
	}

	if (m_measureInfo.pump_type != 3) {
		// enable pump
		if (!m_measureInfo.hardwareConnection[6]) {
			return false;
		}
		
	}

	if (m_andor_follow_stabilizer) {
		// enable stabilizer
		if (!m_measureInfo.hardwareConnection[4]) {
			return false;
		}
	}

	if (mode != 0) {
		// Batch measurement
		if (m_measureInfo.time_resolve) {
			if (!m_measureInfo.hardwareConnection[8]) {
				return false;
			}
		}
		if (m_measureInfo.temp_dep) {
			if (!m_measureInfo.hardwareConnection[9]) {
				return false;
			}
		}
		if (m_measureInfo.magnetic_dep) {
			if (!m_measureInfo.hardwareConnection[12]) {
				return false;
			}
		}
		// non static
		if ((m_measureInfo.pump_type == 0) || (m_measureInfo.pump_type == 1)) {
			if (!m_measureInfo.hardwareConnection[7]) {
				return false;
			}
		}
	}
	return true;
}

bool CbeamStabilizerDlg::SingleMeasurementStart() {
	if (m_andor_inAcquisition.load()) {
		return false;
	}
	//AfxMessageBox(L"Started");
	// not DRR
	if (m_measureInfo.meas_type != 3) {
		// single acquisition from Andor
		if (!m_andor_follow_stabilizer || (m_warning_beam_stabilizer_state.load() == 0)) {
			if (m_measureInfo.pump_type != 3) {
				// open pump shutter
				// TR mode
				if (!m_pump_shutter_isOpen && m_andor_enable_shutter) {
					// open pump shutter
					SC_SetOperatingState(m_scSerial, 1);
					m_pump_shutter_isOpen = true;
					PostMessage(WM_UPDATE_BATCH, 11, 0);
				}
			}
			// open probe shutter
			if (!m_shutter_isOpen && m_andor_enable_shutter) {
				ToggleEnable(m_hSC10);
				m_shutter_isOpen = true;
				PostMessage(WM_UPDATE_BATCH, 10, 0);
			}
			// start motor
			if (m_measureInfo.meas_type == 0) {
				if (m_andor_enable_motor) {
					CString cmdA;
					cmdA.Format(_T("/1m%dh0j%dV%dL%dP9000000000R\r"),
						m_LINMotorParams.running_current,
						m_LINMotorParams.step_size,
						m_LINMotorParams.velocity,
						m_LINMotorParams.acceleration);
					CStringA cmd(cmdA);
					DWORD dwWritten = 0;
					WriteFile(
						m_rotation_motor_handle,
						cmd.GetString(),
						cmd.GetLength(),
						&dwWritten,
						NULL
					);
				}
			}
			m_andor_acquisition_pause = false;
		}
		else {
			if (m_measureInfo.meas_type != 4) {
				// close probe shutter
				if (m_shutter_isOpen && m_andor_enable_shutter) {
					ToggleEnable(m_hSC10);
					m_shutter_isOpen = false;
					PostMessage(WM_UPDATE_BATCH, 10, 0);
				}
				// close pump shutter
				if (m_measureInfo.pump_type != 3) {
					if (m_pump_shutter_isOpen && m_andor_enable_shutter) {
						//close pump shutter
						SC_SetOperatingState(m_scSerial, 2);
						m_pump_shutter_isOpen = false;
						PostMessage(WM_UPDATE_BATCH, 11, 0);
					}
				}
			}
			// end motor
			if (m_measureInfo.meas_type == 0) {
				if (m_andor_enable_motor) {
					CString cmdA;
					cmdA.Format(_T("/1T\r"),
						m_LINMotorParams.running_current,
						m_LINMotorParams.step_size,
						m_LINMotorParams.velocity,
						m_LINMotorParams.acceleration);
					CStringA cmd(cmdA);
					DWORD dwWritten = 0;
					WriteFile(
						m_rotation_motor_handle,
						cmd.GetString(),
						cmd.GetLength(),
						&dwWritten,
						NULL
					);
				}
			}
			m_andor_acquisition_pause = true;
		}
		// start Andor
		m_andor_inAcquisition.store(true);
		PostMessage(WM_UPDATE_BATCH, 12, 0);
		
		return true;
	}
	else {
		//DRR
		int waittime = 0;
		switch (m_lockinParams.time_const - 7) {
		case 0:
			waittime = 30;
			break;
		case 1:
			waittime = 90;
			break;
		case 2:
			waittime = 300;
			break;
		case 3:
			waittime = 900;
			break;
		case 4:
			waittime = 3000;
			break;
		case 5:
			waittime = 9000;
			break;
		default:
			break;
		}
		DWORD ret = WaitForSingleObject(m_hBatchStopEvent, waittime);
		if (ret == WAIT_OBJECT_0)
		{
			// Stop 被触发
			return false;
		}
		if (!m_shutter_isOpen) {
			ToggleEnable(m_hSC10);
			m_shutter_isOpen = true;
			PostMessage(WM_UPDATE_BATCH, 10, 0);
		}
		// open pump shutter
		if (!m_pump_shutter_isOpen) {
			// open pump shutter
			SC_SetOperatingState(m_scSerial, 1);
			m_pump_shutter_isOpen = true;
			PostMessage(WM_UPDATE_BATCH, 11, 0);
		}
		m_lockinParams.values[0] = m_lockinCom.GetValueX();
		m_lockinParams.values[1] = m_lockinCom.GetValueY();
		RecordDrrPoint(m_lockinParams.values[0], m_lockinParams.values[1]);
		PostMessage(WM_UPDATE_BATCH, 15, 0);

		CString savePath;
		if (m_measureInfo.manually_select_save_path && !m_andor_isSettingROI) {
			savePath = m_measureInfo.manual_folder_path.c_str();
			savePath += L"\\";
		}
		else {
			savePath = GetImageSavePathVer0622();
			savePath += L"\\";
		}
		CString savedFilename;
		CTime now = CTime::GetCurrentTime();
		savedFilename.Format(_T("%04d%02d%02d_%02d%02d%02d"),
			now.GetYear(), now.GetMonth(), now.GetDay(), now.GetHour(), now.GetMinute(), now.GetSecond());
		CString database_path = savePath + L"\\database.csv";
		
		// 检查文件是否存在
		bool exists = (_waccess(database_path, 0) != -1);

		CStdioFile file;

		if (!file.Open(
			database_path,
			CFile::modeWrite |
			CFile::modeNoTruncate |
			CFile::modeCreate |
			CFile::typeText))
		{
			return false;
		}

		file.SeekToEnd();

		// 新文件先写表头
		if (!exists)
		{
			file.WriteString(GetSaveInfo(savedFilename, 1));
		}

		file.WriteString(GetSaveInfo(savedFilename, 0));

		file.Close();

		return true;
	}
}

void CbeamStabilizerDlg::ThreadFunc_intergratedMeasurement() {
	int carry_index;
	int lens = sizeof(m_number_coding) / sizeof(m_number_coding[0]);
	if (!initialize_coding()) {
		PostMessage(WM_UPDATE_BATCH, 13, 0);
		return;
	}
	//初始化设备
	int reset_i = lens - 1;
	while (reset_i >= 0) {
		// NO Reset Temperature
		if (m_number_coding[reset_i] >= 0) {
			if (!DoNextStep(reset_i, false)) {
				PostMessage(WM_UPDATE_BATCH, 13, 0);
				return;
			}
		}
		reset_i--;
	}
	if (m_andor_follow_stabilizer) {
		m_warning_beam_stabilizer_state.store(0);
		// 等 perf 线程确认一次稳定
		while (m_thread_integratedMeasurement_running.load()) {
			DWORD ret = WaitForSingleObject(m_hBatchStopEvent, 200);
			if (ret == WAIT_OBJECT_0) { 
				PostMessage(WM_UPDATE_BATCH, 13, 0);
				return; 
			}
			if (m_warning_beam_stabilizer_state.load() == 0) break;
		}
	}
	while (m_thread_integratedMeasurement_running.load()) {
		//获取数据
		if (m_andor_follow_stabilizer && (m_measureInfo.meas_type == 3)) {
			// DRR 要停
			if (m_warning_beam_stabilizer_state.load() != 0) {
				WaitForSingleObject(m_hBatchStopEvent, 200);
				if (m_warning_beam_stabilizer_state.load() == 3) {
					m_warning_beam_stabilizer_state.store(0);
				}
				continue;
			}
		}
		if (!m_thread_integratedMeasurement_running.load()) {
			PostMessage(WM_UPDATE_BATCH, 13, 0);
			return;
		}
		
		if (!SingleMeasurementStart()) {
			PostMessage(WM_UPDATE_BATCH, 13, 0);
			return;
		}
		while (true)
		{
			DWORD ret = WaitForSingleObject(m_hBatchStopEvent, 200);
			if (ret == WAIT_OBJECT_0)
			{
				// Stop 被触发
				PostMessage(WM_UPDATE_BATCH, 13, 0);
				return;
			}
			if (m_andor_inAcquisition.load() == false)
			{
				break;
			}
		}

		//进位
		if (!m_thread_integratedMeasurement_running.load()) {
			PostMessage(WM_UPDATE_BATCH, 13, 0);
			return;
		}
		carry_index = integrationMeasurement_coding_addOne();
		if (carry_index == -1) {
			// Finished
			if (m_loop_enabled) {

				PostMessage(WM_UPDATE_BATCH, 16, 0);
			}
			else {
				m_batchEndReason.store(BatchEnd_Completed);
				PostMessage(WM_UPDATE_BATCH, 13, 0);
			}
			return;
		}
		else if ((carry_index == m_coding_index[0]) || (carry_index == m_coding_index[1]) || (carry_index == m_coding_index[6])) {
			if (m_measureInfo.enable_wait) {
				if (m_shutter_isOpen && m_andor_enable_shutter) {
					ToggleEnable(m_hSC10);
					m_shutter_isOpen = false;
					PostMessage(WM_UPDATE_BATCH, 10, 0);
				}
				int wait_ms = m_measureInfo.wait_seconds * 1000.0;
				DWORD ret = WaitForSingleObject(m_hBatchStopEvent, wait_ms);
				if (ret == WAIT_OBJECT_0)
				{
					// Stop 被触发
					PostMessage(WM_UPDATE_BATCH, 13, 0);
					return;
				}
			}
		}
		//根据进位检索需要移动的设备
		if (!m_thread_integratedMeasurement_running.load()) {
			PostMessage(WM_UPDATE_BATCH, 13, 0);
			return;
		}
		if (!DoNextStep(carry_index, true)) {
			PostMessage(WM_UPDATE_BATCH, 13, 0);
			return;
		}
		if (!m_thread_integratedMeasurement_running.load()) {
			PostMessage(WM_UPDATE_BATCH, 13, 0);
			return;
		}
		carry_index += 1;
		while (carry_index < lens) {
			if (!m_thread_integratedMeasurement_running.load()) {
				PostMessage(WM_UPDATE_BATCH, 13, 0);
				return;
			}
			if (m_number_coding[carry_index] >= 0) {
				if (!DoNextStep(carry_index, false)) {
					PostMessage(WM_UPDATE_BATCH, 13, 0);
					return;
				}
			}
			carry_index += 1;
		}
	}
	PostMessage(WM_UPDATE_BATCH, 13, 0);
	
	return;
}



// ------------------Initialization System------------------------

void EnumerateComPorts(CComboBox& combo)
{
	combo.ResetContent();

	HDEVINFO hDevInfo = SetupDiGetClassDevs(
		&GUID_DEVCLASS_PORTS,
		NULL,
		NULL,
		DIGCF_PRESENT);

	if (hDevInfo == INVALID_HANDLE_VALUE)
		return;

	SP_DEVINFO_DATA devInfoData;
	devInfoData.cbSize = sizeof(SP_DEVINFO_DATA);

	for (DWORD i = 0; SetupDiEnumDeviceInfo(hDevInfo, i, &devInfoData); i++)
	{
		TCHAR szFriendlyName[256];
		TCHAR szPortName[256];

		// Get Friendly Name
		if (SetupDiGetDeviceRegistryProperty(
			hDevInfo,
			&devInfoData,
			SPDRP_FRIENDLYNAME,
			NULL,
			(PBYTE)szFriendlyName,
			sizeof(szFriendlyName),
			NULL))
		{
			CString str = szFriendlyName;
			int start = str.Find(_T("(COM"));
			if (start != -1)
			{
				CString port = str.Mid(start + 1);
				port.Remove(')');
				combo.AddString(port);
			}
			//combo.AddString(szFriendlyName);
		}
	}

	SetupDiDestroyDeviceInfoList(hDevInfo);
}

CString CbeamStabilizerDlg::GetSavePath()
{
	// 1 生成日期前缀：YYYYMMDD_
	CTime now = CTime::GetCurrentTime();
	CString datePrefix;
	datePrefix.Format(_T("%04d%02d%02d_"),
		now.GetYear(), now.GetMonth(), now.GetDay());

	// 2 生成材料名：20260226_material
	CString material_name(m_measureInfo.material_name.c_str());
	CString materialWithDate = datePrefix + material_name;

	// 3 base 路径：C:\user\20260226_material
    CString basePath1;
	basePath1.Format(_T("C:\\%s\\"),
		m_measureInfo.user_name.c_str());
	CString basePath2;
	basePath2.Format(_T("Data\\"));
	CString basePath3;
	basePath3.Format(_T("%s\\"),
		materialWithDate.GetString());

	// 4 子目录
	CString subFolder1;
	subFolder1.Format(_T("%.3fmW_%.2fK\\"),
		m_measureInfo.power,
		m_measureInfo.temperature);
	CString subFolder2;
	subFolder2.Format(_T("spot_%s_%.0fs\\"),
		m_measureInfo.spot_index.c_str(),
		m_andorParams.exposure_time);

	CString fullPath = basePath1 + basePath2 + basePath3 + subFolder1 + subFolder2;

	// 5 只创建缺失的目录（逐级创建，不创建多余的）
	auto EnsureDir = [](const CString& path)
		{
			if (_taccess(path, 0) != 0)
				_tmkdir(path);
		};

	// 逐级确保存在
	EnsureDir(basePath1);
	EnsureDir(basePath1 + basePath2);
	EnsureDir(basePath1 + basePath2 + basePath3);
	EnsureDir(basePath1 + basePath2 + basePath3 + subFolder1);
	EnsureDir(fullPath);

	return fullPath;
}

CString CbeamStabilizerDlg::GetImageSavePathVer0622()
{
	CString fullPath;
	if (!m_measureInfo.manually_select_save_path) {
		// 1 生成日期前缀：YYYYMMDD_
		CTime now = CTime::GetCurrentTime();
		CString datePrefix;
		if (m_inBatchMeas) {
			datePrefix = m_expDate;
		}
		else {
			datePrefix.Format(_T("%04d%02d%02d_"),
				now.GetYear(), now.GetMonth(), now.GetDay());
		}
		

		// 2 生成材料名：20260226_material
		CString material_name(m_measureInfo.material_name.c_str());
		CString materialWithDate = datePrefix + material_name;

		// 3 base 路径：C:\user\Data\20260226_material
		CString basePath1;
		basePath1.Format(_T("C:\\%s\\"),
			m_measureInfo.user_name.c_str());
		CString basePath2;
		basePath2.Format(_T("Data\\"));
		if (m_inBatchMeas) {

		}
		else {

		}
		CString basePath3;
		basePath3.Format(_T("%s\\"),
			materialWithDate.GetString());

		// 4 子目录
		CString subFolder1 = GetSaveMeas();
		

		// 5 只创建缺失的目录（逐级创建，不创建多余的）
		auto EnsureDir = [](const CString& path)
			{
				if (_taccess(path, 0) != 0)
					_tmkdir(path);
			};

		fullPath = basePath1 + basePath2 + basePath3 + subFolder1;
		// 逐级确保存在
		EnsureDir(basePath1);
		EnsureDir(basePath1 + basePath2);
		EnsureDir(basePath1 + basePath2 + basePath3);
		EnsureDir(fullPath);
	}
	else {
		fullPath = m_measureInfo.manual_folder_path.c_str();
	}
	
	return fullPath;
}

void CbeamStabilizerDlg::save_config() {
	CString folder = GetExeDir();
	CString filePath = folder + _T("\\beamstabilizer_config.txt");
	CStdioFile file;
	if (!file.Open(filePath, CFile::modeCreate | CFile::modeWrite | CFile::typeText))
	{
		AfxMessageBox(_T("Failed to open file for writing!"));
		return;
	}

	// helper lambda 写数组
	auto WriteIntArray = [&](const int* arr, int size)
		{
			CString line;
			for (int i = 0; i < size; ++i)
				line.AppendFormat(_T("%d "), arr[i]);
			line.TrimRight();
			file.WriteString(line + _T("\n"));
		};

	auto WriteFloatArray = [&](const float* arr, int size)
		{
			CString line;
			for (int i = 0; i < size; ++i)
				line.AppendFormat(_T("%.6f "), arr[i]);
			line.TrimRight();
			file.WriteString(line + _T("\n"));
		};

	auto WriteBoolArray = [&](const bool* arr, int size)
		{
			CString line;
			for (int i = 0; i < size; ++i)
				line.AppendFormat(_T("%d "), arr[i] ? 1 : 0);
			line.TrimRight();
			file.WriteString(line + _T("\n"));
		};

	// 写所有数组
	WriteIntArray(m_beamStabilizerParams.camera_series, 4);
	WriteFloatArray(m_beamStabilizerParams.camera_contrasts, 4);
	WriteIntArray(m_beamStabilizerParams.camera_exposures, 4);
	WriteFloatArray(m_beamStabilizerParams.max_position_range, 4);
	WriteFloatArray(m_beamStabilizerParams.min_stabilization_range, 4);

	WriteIntArray(m_beamStabilizerParams.internal_iteration, 2);
	WriteFloatArray(m_beamStabilizerParams.directive_time, 4);
	WriteFloatArray(m_beamStabilizerParams.integration_time, 2);
	WriteBoolArray(m_beamStabilizerParams.enable_perf_mode, 2);

	WriteIntArray(m_beamStabilizerParams.axis_series, 8);
	WriteIntArray(m_beamStabilizerParams.axis_frequencies, 8);
	WriteIntArray(m_beamStabilizerParams.axis_voltages, 8);
	WriteFloatArray(m_beamStabilizerParams.centers, 8);
	WriteFloatArray(m_beamStabilizerParams.stp_to_px, 16);
	WriteFloatArray(m_beamStabilizerParams.angle_by_def, 8);

	file.Close();
	return;
}

CString CbeamStabilizerDlg::GetSaveMeas() {
	if (m_andorParams.enable_preview) {
		return L"preview";
	}
	CString meas_type;
	switch (m_measureInfo.meas_type) {
	case 0:
		meas_type = L"RASHG_";
		break;
	case 1:
		meas_type = L"PSHG_";
		break;
	case 2:
		meas_type = L"SHGImage_";
		break;
	case 3:
		meas_type = L"DRR_";
		break;
	case 4:
		meas_type = L"WhiteLightImage_";
		break;
	default:
		meas_type = L"undefined_";
		break;
	}
	CString pump_type;
	switch (m_measureInfo.pump_type) {
	case 0:
		pump_type = L"PumpPowDep";
		break;
	case 1:
		pump_type = L"PumpPolDep";
		break;
	case 2:
		pump_type = L"PumpStatic";
		break;
	case 3:
		pump_type = L"NoPump";
		break;
	default:
		pump_type = L"undefinedPump";
		break;
	}
	CString final_name = meas_type + pump_type;
	if (m_measureInfo.time_resolve) {
		final_name += L"_Tr";
	}
	if (m_measureInfo.temp_dep) {
		final_name += L"_TempDep";
	}
	if (m_measureInfo.magnetic_dep) {
		final_name += L"_MagDep";
	}
	if (m_inBatchMeas) {
		final_name += L"_Batch";
		final_name += m_expTime;
	}
	return final_name;
}

CString CbeamStabilizerDlg::GetSaveInfo(CString timestamp, int mode = 0) {
	float angle = ((m_pumpParams.currPosition - m_pumpParams.absPosition[0]) / m_pumpParams.real_to_step);
	float pumpangle = (m_pumpParams.currPosition - m_pumpParams.absPosition[1]) / m_pumpParams.real_to_step;
	float pump_power = m_pagePumpPower.angleToPow(angle, m_pumpParams.meas_powers[0], m_pumpParams.meas_powers[1], m_pumpParams.meas_angles[1]);;
	CString final_name;
	if (mode == 0) {
		final_name.Format(L"\n"
						  L"%s"
						  L",%s"
						  L",%f"
			              L",%f"
			              L",%f"
			              L",%f"
			              L",%f"
			              L",%f"
			              L",%s"
						  L",%s"
						  L",%f"
						  L",%f"
						  L",%f"
						  L",%f"
		               	  L",%f"
		        	      L",%d"
			              L",%dx%d"
			              L",%d_%d_%d_%d"
						  L",%s"
						  L",%f"
						  L",%.7g"
						  L",%.7g"
						  ,timestamp
			              ,m_andor_isSettingROI ? L"TestForROI" : m_measureInfo.spot_index.c_str()
						  ,m_measureInfo.hardwareConnection[9] ? m_montanaParams.current_temperature : m_measureInfo.temperature
						  , m_measureInfo.hardwareConnection[12] ? m_magnetParams.currentField : m_measureInfo.magnetic_field
						  ,m_measureInfo.power
			              ,(m_measureInfo.pump_type == 0) ? pump_power : m_measureInfo.pump_pow
			              ,m_measureInfo.wavelength
			              ,m_measureInfo.pump_wavelength
			              ,m_measureInfo.input_polarization.c_str()
			              ,m_measureInfo.output_polarization.c_str()
			              , m_pSHGParams.rotation_dir[m_pSHGParams.pol_ana_index[0]] * m_pSHGParams.currPositions[m_pSHGParams.pol_ana_index[0]] / m_pSHGParams.realToStep[m_pSHGParams.pol_ana_index[0]]
			              , m_pSHGParams.rotation_dir[m_pSHGParams.pol_ana_index[1]] * m_pSHGParams.currPositions[m_pSHGParams.pol_ana_index[1]] / m_pSHGParams.realToStep[m_pSHGParams.pol_ana_index[1]]
						  , (m_measureInfo.pump_type == 1) ? pumpangle : m_measureInfo.pump_pol
						  ,(m_delayStage.positions[0] - m_delayStage.positions[2])/0.15
						  ,m_andorParams.exposure_time
			              ,m_andorParams.EMGain
			              ,(1<<m_andorParams.binning),(1<<m_andorParams.binning)
						  ,m_andorParams.roi[0], m_andorParams.roi[1], m_andorParams.roi[2], m_andorParams.roi[3]
			              ,m_andorParams.enable_roi ? L"enabled" : L"not_enabled"
						  , m_delayStage.positions[2] / 0.15
						  , m_measureInfo.hardwareConnection[10] ? m_lockinParams.values[0] : 0.0
						  , m_measureInfo.hardwareConnection[10] ? m_lockinParams.values[1] : 0.0
		);
	}
	else if (mode == 1) {
		final_name = L"Timestamp"
			L",Spot_Index"
			L",Temperature"
			L",Magnetism"
			L",Probe_power"
			L",Pump_power"
			L",Probe_wavelength"
			L",Pump_wavelength"
			L",Probe_RA_Polarizer"
			L",Probe_RA_Analyzer"
			L",Probe_P_Polarizer"
			L",Probe_P_Analyzer"
			L",Pump_Pol"
			L",Time_delay(ps)"
			L",Acquisition_time"
			L",EMGain"
			L",Binning"
			L",ROI"
			L",ROI_mode"
			L",TimeZero"
			L",LockinValueX"
			L",LockinValueY";
	}
	else {

	}
	return final_name;
}


CString CbeamStabilizerDlg::SaveImageAndSpecVer0622()
{
	UpdateData(TRUE);

	CString savePath;
	if (m_measureInfo.manually_select_save_path && !m_andor_isSettingROI) {
		savePath = m_measureInfo.manual_folder_path.c_str();
		savePath += L"\\";
	}
	else {
		savePath = GetImageSavePathVer0622();
		savePath += L"\\";
	}
	CString savedFilename;
	CTime now = CTime::GetCurrentTime();
	savedFilename.Format(_T("%04d%02d%02d_%02d%02d%02d"),
		now.GetYear(), now.GetMonth(), now.GetDay(), now.GetHour(), now.GetMinute(), now.GetSecond());
	// can be disable
	CString filenamePlus;
	if ((m_measureInfo.meas_type == 1) || (m_measureInfo.meas_type == 2)) {
		int polindex = m_pSHGParams.pol_ana_index[0];
		int anaindex = m_pSHGParams.pol_ana_index[1];
		filenamePlus.Format(L"_P%.0fA%.0f", m_pSHGParams.currPositions[polindex] / m_pSHGParams.realToStep[polindex], m_pSHGParams.currPositions[anaindex] / m_pSHGParams.realToStep[anaindex]);
		savedFilename += filenamePlus;
	}
	else if (m_measureInfo.meas_type == 0) {
		filenamePlus.Format(L"_%s%s", m_measureInfo.input_polarization, m_measureInfo.output_polarization);
		savedFilename += filenamePlus;
	}

	if (m_measureInfo.pump_type == 0) {
		float angle = (m_pumpParams.currPosition - m_pumpParams.absPosition[0]) / m_pumpParams.real_to_step;
		float pump_power = m_pagePumpPower.angleToPow(angle, m_pumpParams.meas_powers[0], m_pumpParams.meas_powers[1], m_pumpParams.meas_angles[1]);
		filenamePlus.Format(L"_Pump%.2fmW", pump_power);
		savedFilename += filenamePlus;
	}
	else if (m_measureInfo.pump_type == 1) {
		float pumpangle = (m_pumpParams.currPosition - m_pumpParams.absPosition[1]) / m_pumpParams.real_to_step;
		filenamePlus.Format(L"_Pump%.0fdeg", pumpangle);
		savedFilename += filenamePlus;
	}

	if (m_measureInfo.time_resolve) {
		filenamePlus.Format(L"_timedelay%.2fps", (m_delayStage.positions[0] - m_delayStage.positions[2]) / 0.15);
		savedFilename += filenamePlus;
	}

	if (m_measureInfo.magnetic_dep) {
		filenamePlus.Format(L"_mag%.2fmT", m_magnetParams.currentField);
		savedFilename += filenamePlus;
	}
	CString ascFile, specFile;
	ascFile = savePath + savedFilename + _T(".asc");
	specFile = savePath + savedFilename + _T(".raw");

	CString database_path = savePath + L"\\database.csv";
	int hsize, vsize;

	// 获取图像尺寸
	unsigned long size;
	if (m_andorParams.enable_roi) {
		hsize = std::abs(m_andorParams.roi[0] - m_andorParams.roi[1]) + 1;
		hsize = hsize / (1 << m_andorParams.binning);
		vsize = std::abs(m_andorParams.roi[2] - m_andorParams.roi[3]) + 1;
		vsize = vsize / (1 << m_andorParams.binning);
	}
	else {
		hsize = 512 / (1 << m_andorParams.binning);
		vsize = 512 / (1 << m_andorParams.binning);
	}
	size = hsize * vsize;

	// 获取最近图像数据
	long* pImage = new long[size];
	memset(pImage, 0, sizeof(long) * size);

	unsigned int msg = GetAcquiredData(pImage, size);

	if (msg != DRV_SUCCESS)
	{
		if (msg == DRV_P2INVALID) {
			AfxMessageBox(L"Failed to Get Most Recent Image: Wrong Array Size");
		}
		else {
			AfxMessageBox(L"Failed to Get Most Recent Image");
		}
		delete[] pImage;
		return L"";
	}
	else {
		RecordAndorFrame(pImage, hsize, vsize);
		int szlengthx;
		int szlengthy;
		szlengthx = hsize;
		szlengthy = vsize;
		// -------- 保存 ASC 文件 --------
		std::ofstream ascOut(CT2A(ascFile), std::ios::out);
		for (int y = 0; y < szlengthy; y++)
		{
			ascOut << y << "\t";
			for (int x = 0; x < szlengthx; x++)
			{

				ascOut << pImage[y * szlengthx + x];
				if (x != szlengthx - 1) ascOut << "\t";
			}
			ascOut << "\n";
		}
		ascOut.close();
		delete[] pImage;
	}
	// -------- 保存 SPEC 文件 --------
	int ret = SaveAsRaw(CT2A(specFile), 2);
	if (ret != DRV_SUCCESS)
	{
		switch (ret)
		{
		case DRV_NOT_INITIALIZED:
			AfxMessageBox(L"Failed to Save RAW: System not initialized.");
			break;
		case DRV_ACQUIRING:
			AfxMessageBox(L"Failed to Save RAW: Acquisition in progress.");
			break;
		case DRV_ERROR_ACK:
			AfxMessageBox(L"Failed to Save RAW: Unable to communicate with card.");
			break;
		case DRV_P1INVALID:
			AfxMessageBox(L"Failed to Save RAW: Path invalid.");
			break;
		case DRV_P2INVALID:
			AfxMessageBox(L"Failed to Save RAW: Invalid mode.");
			break;
		case DRV_ERROR_PAGELOCK:
			AfxMessageBox(L"Failed to Save RAW: File too large to be generated in memory.");
			break;
		default:
		{
			CString errinfo;
			errinfo.Format(L"Failed to Save RAW: Unknown error %d", ret);
			AfxMessageBox(errinfo);
			break;
		}
		}
	}

	// 检查文件是否存在
	bool exists = (_waccess(database_path, 0) != -1);

	CStdioFile file;

	if (!file.Open(
		database_path,
		CFile::modeWrite |
		CFile::modeNoTruncate |
		CFile::modeCreate |
		CFile::typeText))
	{
		return ascFile;
	}

	file.SeekToEnd();

	// 新文件先写表头
	if (!exists)
	{
		file.WriteString(GetSaveInfo(savedFilename, 1));
	}

	file.WriteString(GetSaveInfo(savedFilename));

	file.Close();

	return ascFile;
}


void CbeamStabilizerDlg::OnTimer(UINT_PTR nIDEvent)
{
	if (nIDEvent == AGENT_SNAPSHOT_TIMER) {
		m_agentServer.UpdateSnapshot(BuildAgentSnapshot());
		return;
	}
	if (nIDEvent == m_TimerDelayID) {
		if (m_delayStage_COM.IsMoving()) {
			updateDelayPosition();
		}
		else {
			static int ticks = 40;

			updateDelayPosition();

			if (--ticks <= 0)
			{
				KillTimer(m_TimerDelayID);
				ticks = 40;
			}
		}
	}
	if (nIDEvent == m_TimerLockinID) {
		updateValues();
	}
	if (nIDEvent == 3)
	{ 
		static int ticks = 40;
		// TDC Measurement
		bool dcfinished = false;
		bool tdcfinished = false;
		if (m_dcConnected) {
			CC_RequestStatusBits(m_dcSerial);
			DWORD status = CC_GetStatusBits(m_dcSerial);

			int movingCW = status & 0x10;
			int movingCCW = status & 0x20;

			if (!movingCW && !movingCCW) {
				dcfinished = true;
				CC_GetPosition(m_dcSerial);
			}
			else {
				dcfinished = false;
				ticks = 40;
			}
				
		}
		if (m_tdcConnected) {
			TCC_RequestStatusBits(m_tdcSerial);
			DWORD status = TCC_GetStatusBits(m_tdcSerial);
			bool movingCW = status & 0x10;
			bool movingCCW = status & 0x20;

			if (!movingCW && !movingCCW) {
				tdcfinished = true;
				TCC_GetPosition(m_tdcSerial);
			}
			else {
				tdcfinished = false;
				ticks = 40;
			}
			
		}
		ticks--;
		if (dcfinished && tdcfinished) {
			if (ticks < 0) {
				KillTimer(3);
				ticks = 40;
				m_pagePSHGParams.updateStatus(0);
			}
			
		}
		
	}

	//----------------------Montana-----------------------
	if (nIDEvent == 11) {
		m_montana_atsm.ReadTemperatureAsync();
		m_pageMontana.updateTemp();
		//CString str;
		//str.Format(L"%f", m_montanaParams.current_temperature);
		//AfxMessageBox(str);
	}

	if (nIDEvent == 12 && m_measureInfo.hardwareConnection[0])
	{
		float temp = 0;

		GetTemperatureF(&temp);
		m_andor_temperature_c = temp;
		m_andor_temperature_valid = true;
		CString str;
		str.Format(L"Temperature: %.2f °C", temp);
		if (m_andorParams.enable_change == 1) {
			m_andorParams.enable_change = 2;
			m_measureInfo.softwareConnection[0] = false;
			m_pageMeasureInfo.ListControlMode();
		}
		SetDlgItemText(IDC_STATIC_ANDOR_TEMP, str);
	}

	if (nIDEvent == 17)
	{
		if (m_andor_follow_stabilizer) {
			if (m_warning_beam_stabilizer_state.load() == 1)
			{ // pause when stabilizer warns
				SetDlgItemText(IDC_STATIC_ANDOR_STAT, L"Paused");
				if (!m_andor_acquisition_pause) {
					AbortAcquisition();
					m_andor_acquisition_pause = true;
				}

				if (m_andor_enable_shutter) {
					if (m_shutter_isOpen) {
						OnBnClickedButton70();
					}
					if ((m_measureInfo.pump_type != 3)) {
						if (m_pump_shutter_isOpen) {
							OnBnClickedButton82();
						}
					}
				}
				if (m_andor_enable_motor) {
					OnBnClickedButton75();
				}
				m_andor_acquisition_waittick = GetTickCount();//refresh time
			}
			else if (m_warning_beam_stabilizer_state.load() == 2) {
				SetDlgItemText(IDC_STATIC_ANDOR_STAT, L"Waiting For Stabilization");
				m_andor_acquisition_waittick = GetTickCount();//refresh time
			}
			else if (m_warning_beam_stabilizer_state.load() == 3) {
				SetDlgItemText(IDC_STATIC_ANDOR_STAT, L"In Acquisition");
				// RA SHG, enable motor
				if ((m_andor_enable_motor) && (m_measureInfo.meas_type == 0)) {
					OnBnClickedButton74();
				}
				// open shutter
				if (m_andor_enable_shutter) {
					if (!m_shutter_isOpen) {
						OnBnClickedButton70();
					}
					if (m_measureInfo.pump_type != 3) {
						if (!m_pump_shutter_isOpen) {
							OnBnClickedButton82();
						}
					}
				}
				m_andor_acquisition_progress.SetPos(0);
				if (StartAcquisition() != DRV_SUCCESS) {
					AfxMessageBox(L"Failed to start acquisition");
				}
				m_andor_acquisition_pause = false;
				m_warning_beam_stabilizer_state.store(0);
				m_andor_acquisition_waittick = GetTickCount();//刷新时间
			}
		}
		
		DWORD andor_elapsed = GetTickCount() - m_andor_acquisition_waittick;

		int andor_percent = (andor_elapsed) / (m_andorParams.exposure_time * 10 + 5);
		if (andor_percent > 100) andor_percent = 100;

		m_andor_acquisition_progress.SetPos(andor_percent);

		if (andor_elapsed >= (m_andorParams.exposure_time + 0.5) * 1000)
		{
			//AfxMessageBox(L"Ended");
			
			WaitForAcquisition();
			SetDlgItemText(IDC_STATIC_ANDOR_STAT, L"Acquisition Done");
			KillTimer(17);
			// single capture close shutter
			if (m_shutter_isOpen && (!m_thread_integratedMeasurement_running.load()) && m_andor_enable_shutter) {
				OnBnClickedButton70();
				if ((m_measureInfo.pump_type != 3) && m_pump_shutter_isOpen) {
					OnBnClickedButton82();
				}
			}
			// RA drive RA motor
			if (m_andor_enable_motor && (m_measureInfo.meas_type == 0)) {
				OnBnClickedButton75();
			}
			m_pageMeasureInfo.OnBnClickedButton81();
			CString filePath;
			filePath = SaveImageAndSpecVer0622();
			RecordAndorFile(filePath);
			//AfxMessageBox(filePath);
			if (m_andor_isSettingROI) {
				PSHG_Extract_ROI(filePath);
			}
			if (m_andor_enable_calculate)
			{
				if (m_measureInfo.meas_type == 2) { // RA SHG
					SetDlgItemText(IDC_STATIC_ANDOR_STAT, L"Calculating");
					process_data(filePath);
				}
			}
			SetDlgItemText(IDC_STATIC_ANDOR_STAT, L"Idle");
			m_andor_inAcquisition.store(false);
			if ((m_andorParams.enable_preview) && !m_andor_isSettingROI && (!m_thread_integratedMeasurement_running.load() || m_shutter_autoOpen)) {
				Andor_PreviewImage(filePath);
			}
		}
	}
	if (nIDEvent == 20)
	{
		DWORD elapsed = GetTickCount() - m_shutter_waitStartTick;

		int percent = (elapsed) / (m_shutter_waittime_edit * 10);
		if (percent > 100) percent = 100;

		m_shutter_progress.SetPos(percent);

		if (elapsed >= m_shutter_waittime_edit * 1000)
		{
			KillTimer(20);
			int ret = ToggleEnable(m_hSC10);
			if (ret == 0) {
					SetDlgItemText(IDC_BUTTON71, _T("Close"));
					m_shutter_isOpen = false;
			}
			m_shutter_isWaiting = false;
			if (m_shutter_enable_motor) {
				if (m_motor_isConnected) {
					OnBnClickedButton73();
				}
			}
		}
	}
	if (nIDEvent == m_TimerPumpID)
	{
		static int Pumpticks = 40;
		bool pumpfinished = false;
		if (m_measureInfo.hardwareConnection[7]) {
			CC_RequestStatusBits(m_pumpSerial);
			DWORD status = CC_GetStatusBits(m_pumpSerial);

			int movingCW = status & 0x10;
			int movingCCW = status & 0x20;

			if (!movingCW && !movingCCW)
			{
				if (--Pumpticks <= 0)
				{
					Pumpticks = 40;
					KillTimer(m_TimerPumpID);

					m_pumpParams.currPosition = CC_GetPosition(m_pumpSerial);
					m_pagePumpPol.updatePosition(0);
					m_pagePumpPower.updatePosition(0);
					return;
				}
			}
			else
			{
				Pumpticks = 40;

				m_pumpParams.currPosition = CC_GetPosition(m_pumpSerial);

				m_pagePumpPol.updatePosition(1);
				m_pagePumpPower.updatePosition(1);
			}
		}
	}
	if (nIDEvent == m_magnetResetTimer) {
		m_magnetCOM.GoToSetpoint(m_pageMagnet.calculatePWM(m_magnetParams.targetField, m_magnetParams.direction));
		KillTimer(m_magnetResetTimer);
		return;
	}
	CDialogEx::OnTimer(nIDEvent);
}
bool LoadMappingParams(MappingParams& params)
{
	CString filePath = GetMappingConfigFilePath();

	if (!PathFileExists(filePath))
		return false;

	CStdioFile file;
	if (!file.Open(filePath,
		CFile::modeRead |
		CFile::typeText))
	{
		return false;
	}

	CString line;

	file.ReadString(line);
	params.xlength = _ttoi(line);

	file.ReadString(line);
	params.xstep = _ttoi(line);

	file.ReadString(line);
	params.xbackward_length = _ttoi(line);

	file.ReadString(line);
	params.ylength = _ttoi(line);

	file.ReadString(line);
	params.ystep = _ttoi(line);

	file.ReadString(line);
	params.ybackward_length = _ttoi(line);

	file.ReadString(line);
	params.enable_acq = _ttoi(line);

	file.ReadString(line);
	params.enable_mov = _ttoi(line);

	file.Close();
	return true;
}

bool LoadDataProcessingParams(MappingParams& params)
{
	CString filePath = GetMappingConfigFilePath();

	if (!PathFileExists(filePath))
		return false;

	CStdioFile file;
	if (!file.Open(filePath,
		CFile::modeRead |
		CFile::typeText))
	{
		return false;
	}

	CString line;

	file.ReadString(line);
	params.xlength = _ttoi(line);

	file.ReadString(line);
	params.xstep = _ttoi(line);

	file.ReadString(line);
	params.ylength = _ttoi(line);

	file.ReadString(line);
	params.ystep = _ttoi(line);

	file.ReadString(line);
	params.enable_acq = _ttoi(line);

	file.ReadString(line);
	params.enable_mov = _ttoi(line);

	file.Close();
	return true;
}

BOOL CbeamStabilizerDlg::InitializeLINMotor() {
	m_LINMotorParams.velocity = 2500;
	m_LINMotorParams.running_current = 70;
	m_LINMotorParams.step_size = (2);
	m_LINMotorParams.acceleration = (5);
	m_LINMotorParams.step_length = (1);
	CString folder = GetExeDir();
	CString filePath = folder + _T("\\linmotor_config.txt");

	CStdioFile file;
	if (!file.Open(filePath, CFile::modeRead | CFile::typeText))
	{
		AfxMessageBox(L"No LIN Motor config file found.");
		return FALSE;
	}

	CString line;
	while (file.ReadString(line))
	{
		line.Trim();
		if (line.IsEmpty())
			continue;

		int pos = line.Find(_T('='));
		if (pos == -1)
			continue;

		CString key = line.Left(pos);
		CString value = line.Mid(pos + 1);

		if (key == _T("velocity"))
		{
			m_LINMotorParams.velocity = _tstof(value);
		}
		else if (key == _T("acceleration"))
		{
			m_LINMotorParams.acceleration = _ttoi(value);
		}
		else if (key == _T("step_size"))
		{
			m_LINMotorParams.step_size = _ttoi(value);
		}
		else if (key == _T("step_length"))
		{
			m_LINMotorParams.step_length = _ttoi(value);
		}
	}

	file.Close();
	return TRUE;
}

void CbeamStabilizerDlg::InitializeStabilizerParams() {
	int i00;
	for (i00 = 0; i00 < 4; i00++)
	{
		m_beamStabilizerParams.camera_series[i00] = i00;
		m_beamStabilizerParams.camera_contrasts[i00] = 10;
		m_beamStabilizerParams.camera_exposures[i00] = -10;
		m_beamStabilizerParams.max_position_range[i00] = 300;
		m_beamStabilizerParams.min_stabilization_range[i00] = 10 / (1 + i00 % 2);
		m_beamStabilizerParams.directive_time[i00] = 5;
		m_beamStabilizerParams.integration_time[i00] = 30;
		m_beamStabilizerParams.angle_by_def[i00 + 4] = 0;
		m_beamStabilizerParams.centers[i00 + 4] = 400;
	}
	m_beamStabilizerParams.internal_iteration[0] = 3;
	m_beamStabilizerParams.internal_iteration[1] = 3;
	m_beamStabilizerParams.enable_perf_mode[0] = true;
	m_beamStabilizerParams.enable_perf_mode[1] = true;

	m_beamStabilizerParams.axis_series[0] = 4;
	m_beamStabilizerParams.axis_series[1] = 3;
	m_beamStabilizerParams.axis_series[2] = 2;
	m_beamStabilizerParams.axis_series[3] = 1;
	m_beamStabilizerParams.axis_series[4] = 4;
	m_beamStabilizerParams.axis_series[5] = 3;
	m_beamStabilizerParams.axis_series[6] = 2;
	m_beamStabilizerParams.axis_series[7] = 1;

	for (i00 = 0; i00 < 8; i00++)
	{
		m_beamStabilizerParams.axis_frequencies[i00] = 50;
		m_beamStabilizerParams.axis_voltages[i00] = 90;
		m_beamStabilizerParams.stp_to_px[i00+8] = 0.3;
	}

	m_beamStabilizerParams.stp_to_px[0] = 0.3276525747;
	m_beamStabilizerParams.stp_to_px[1] = 0.3687958291;
	m_beamStabilizerParams.stp_to_px[2] = 0.2125832918;
	m_beamStabilizerParams.stp_to_px[3] = 0.1209114166;
	m_beamStabilizerParams.stp_to_px[4] = 0.273434928;
	m_beamStabilizerParams.stp_to_px[5] = 0.2303795851;
	m_beamStabilizerParams.stp_to_px[6] = 0.2364508178;
	m_beamStabilizerParams.stp_to_px[7] = 0.2045719907;

	m_beamStabilizerParams.angle_by_def[0] = 0.03631198486;
	m_beamStabilizerParams.angle_by_def[1] = 3.12967519;
	m_beamStabilizerParams.angle_by_def[2] = 3.064849172;
	m_beamStabilizerParams.angle_by_def[3] = 2.998554952;

	m_beamStabilizerParams.centers[0] = 599.5492158;
	m_beamStabilizerParams.centers[1] = 352.4772835;
	m_beamStabilizerParams.centers[2] = 639.6501215; 
	m_beamStabilizerParams.centers[3] = 405.1247841;

	m_beamStabilizerParams.page_selected = 0;
	return;
}

void CbeamStabilizerDlg::loadBeamStabilizerParams()
{
	CString folder = GetExeDir();
	CString filePath = folder + _T("\\beamstabilizer_config.txt");
	CStdioFile file;
	if (!file.Open(filePath, CFile::modeRead | CFile::typeText))
	{
		AfxMessageBox(_T("Failed to open stabilizer configs for reading!"));
		return;
	}

	CString line;
	auto ReadIntArray = [&](int* arr, int size)
		{
			file.ReadString(line);
			_stscanf_s(line, _T("%d %d %d %d %d %d %d %d %d %d %d %d %d %d %d %d"),
				&arr[0], &arr[1], &arr[2], &arr[3],
				&arr[4], &arr[5], &arr[6], &arr[7],
				&arr[8], &arr[9], &arr[10], &arr[11],
				&arr[12], &arr[13], &arr[14], &arr[15]);
			// 上面长度够用，读取小数组也没事
		};

	auto ReadFloatArray = [&](float* arr, int size)
		{
			file.ReadString(line);
			_stscanf_s(line,
				_T("%f %f %f %f %f %f %f %f %f %f %f %f %f %f %f %f"),
				&arr[0], &arr[1], &arr[2], &arr[3],
				&arr[4], &arr[5], &arr[6], &arr[7],
				&arr[8], &arr[9], &arr[10], &arr[11],
				&arr[12], &arr[13], &arr[14], &arr[15]);
		};

	auto ReadBoolArray = [&](bool* arr, int size)
		{
			file.ReadString(line);
			int tmp[2] = { 0 };
			_stscanf_s(line, _T("%d %d"), &tmp[0], &tmp[1]);
			for (int i = 0; i < size; ++i) arr[i] = tmp[i] != 0;
		};

	// 按顺序读取
	ReadIntArray(m_beamStabilizerParams.camera_series, 4);
	ReadFloatArray(m_beamStabilizerParams.camera_contrasts, 4);
	ReadIntArray(m_beamStabilizerParams.camera_exposures, 4);
	ReadFloatArray(m_beamStabilizerParams.max_position_range, 4);
	ReadFloatArray(m_beamStabilizerParams.min_stabilization_range, 4);

	ReadIntArray(m_beamStabilizerParams.internal_iteration, 2);
	ReadFloatArray(m_beamStabilizerParams.directive_time, 4);
	ReadFloatArray(m_beamStabilizerParams.integration_time, 2);
	ReadBoolArray(m_beamStabilizerParams.enable_perf_mode, 2);
	ReadIntArray(m_beamStabilizerParams.axis_series, 8);
	ReadIntArray(m_beamStabilizerParams.axis_frequencies, 8);
	ReadIntArray(m_beamStabilizerParams.axis_voltages, 8);
	ReadFloatArray(m_beamStabilizerParams.centers, 8);
	ReadFloatArray(m_beamStabilizerParams.stp_to_px, 16);
	ReadFloatArray(m_beamStabilizerParams.angle_by_def, 8);

	file.Close();
}

BOOL CbeamStabilizerDlg::OnInitDialog()
{
	CDialogEx::OnInitDialog();
	ModifyStyle(WS_THICKFRAME, 0);
	// Add "About..." menu item to system menu.

	// IDM_ABOUTBOX must be in the system command range.
	ASSERT((IDM_ABOUTBOX & 0xFFF0) == IDM_ABOUTBOX);
	ASSERT(IDM_ABOUTBOX < 0xF000);

	CMenu* pSysMenu = GetSystemMenu(FALSE);
	if (pSysMenu != nullptr)
	{
		BOOL bNameValid;
		CString strAboutMenu;
		bNameValid = strAboutMenu.LoadString(IDS_ABOUTBOX);
		ASSERT(bNameValid);
		if (!strAboutMenu.IsEmpty())
		{
			pSysMenu->AppendMenu(MF_SEPARATOR);
			//pSysMenu->AppendMenu(MF_STRING, IDM_ABOUTBOX, strAboutMenu);
		}
	}

	// Set the icon for this dialog.  The framework does this automatically
	//  when the application's main window is not a dialog
	SetIcon(m_hIcon, TRUE);			// Set big icon
	SetIcon(m_hIcon, FALSE);		// Set small icon

	// TODO: Add extra initialization here
	HWND hwnd = GetSafeHwnd();
	// 写命令：交给 UI 线程，像点按钮一样执行
	m_agentServer.SetCommandSink([hwnd](std::shared_ptr<AgentCommand>* holder) {
		return ::PostMessage(hwnd, WM_AGENT_COMMAND, 0, reinterpret_cast<LPARAM>(holder)) != FALSE;
		});
	// 停止：直接在服务器线程执行，内容和 Stop 按钮（OnBnClickedButton99）完全一样，UI 卡住时也能停

	m_agentServer.SetEmergencyStop([this] {
		{ int none = BatchEnd_None; m_batchEndReason.compare_exchange_strong(none, BatchEnd_StoppedByUser); }
		SetEvent(m_hBatchStopEvent);
		m_thread_integratedMeasurement_running.store(false);
		});
	std::string err;
	CString tokenPath = GetExeDir() + L"\\agent_token.txt";
	if (!m_agentServer.Start("127.0.0.1", 8765, std::string(CW2A(tokenPath, CP_UTF8)), &err)) {
		TRACE("AgentServer not started: %s\n", err.c_str());   // 启动失败不影响采集软件运行
	}
	SetTimer(AGENT_SNAPSHOT_TIMER, 500, nullptr);

	PSHG_LoadAndorROI();

	InitializeStabilizerParams();
	loadBeamStabilizerParams();

	m_bspart.InsertString(0, L"BS1: Angle Camera");
	m_bspart.InsertString(1, L"BS1: Position Camera");
	m_bspart.InsertString(2, L"BS2: Angle Camera");
	m_bspart.InsertString(3, L"BS2: Position Camera");
	m_bspart.SetCurSel(0);

	CMenu menu;
	menu.CreatePopupMenu();

	menu.AppendMenu(MF_STRING, 114514, L"Move POL.");
	menu.AppendMenu(MF_STRING, 114515, L"Move ANA.");
	menu.AppendMenu(MF_STRING, 114516, L"Move Both");
	//SetDropDownMenu(menu.GetSafeHmenu());


	CWnd* pDataPlaceholder = GetDlgItem(IDC_STATIC_DATA_CONTAINER);
	CRect rectData;
	pDataPlaceholder->GetWindowRect(&rectData);
	ScreenToClient(&rectData);
	m_pageDataParams.Create(IDD_CDATAPROCESSING, this);
	m_pageDataParams.MoveWindow(rectData);
	m_pageDataParams.ShowWindow(SW_SHOW);
	m_pageDataParams.m_pDataParams = &m_dataParams;
	m_pageDataParams.loadPlotConfigs();

	CWnd* pMeasPlaceholder = GetDlgItem(IDC_STATIC_MEASUREINFO_CONTAINER);
	CRect rectMeas;
	pMeasPlaceholder->GetWindowRect(&rectMeas);
	ScreenToClient(&rectMeas);
	m_pageMeasureInfo.Create(IDD_CMEASUREINFO, this);
	m_pageMeasureInfo.MoveWindow(rectMeas);
	m_pageMeasureInfo.ShowWindow(SW_SHOW);
	m_pageMeasureInfo.m_pMeasureInfo = &m_measureInfo;
	m_pageMeasureInfo.loadConfigs();
	
	CWnd* pAndorPlaceholder = GetDlgItem(IDC_STATIC_ANDOR_PARAMS);
	CRect rectAndor;
	pAndorPlaceholder->GetWindowRect(&rectAndor);
	ScreenToClient(&rectAndor);
	m_pageAndorParams.Create(IDD_CANDOR_PARAMS, this);
	m_pageAndorParams.MoveWindow(rectAndor);
	m_pageAndorParams.ShowWindow(SW_SHOW);
	m_pageAndorParams.m_pAndorParams = &m_andorParams;
	m_pageAndorParams.InitializeAndorConfigs();

	CWnd* pPSHGPlaceholder = GetDlgItem(IDC_STATIC_PSHG_CONTROLPANEL);
	CRect rectPSHG;
	pPSHGPlaceholder->GetWindowRect(&rectPSHG);
	ScreenToClient(&rectPSHG);
	m_pagePSHGParams.Create(IDD_CPSHG, this);
	m_pagePSHGParams.MoveWindow(rectPSHG);
	m_pagePSHGParams.ShowWindow(SW_SHOW);
	m_pagePSHGParams.m_pPSHGParams = &m_pSHGParams;
	m_pagePSHGParams.loadConfigs();
	m_pagePSHGParams.saveConfigs();

	CWnd* pMontanaPlaceholder = GetDlgItem(IDC_STATIC_MONTANA);
	CRect rectMontana;
	pMontanaPlaceholder->GetWindowRect(&rectMontana);
	ScreenToClient(&rectMontana);
	m_pageMontana.Create(IDD_CMONTANA, this);
	m_pageMontana.MoveWindow(rectMontana);
	m_pageMontana.ShowWindow(SW_SHOW);
	m_pageMontana.m_pMontanaParams = &m_montanaParams;
	m_pageMontana.loadConfigs();
	m_pageMontana.saveConfigs();
	
	CWnd* pDelayPlaceholder = GetDlgItem(IDC_STATIC_DELAY);
	CRect rectDelay;
	pDelayPlaceholder->GetWindowRect(&rectDelay);
	ScreenToClient(&rectDelay);
	m_pageDelayStage.Create(IDD_DELAY, this);
	m_pageDelayStage.MoveWindow(rectDelay);
	m_pageDelayStage.ShowWindow(SW_SHOW);
	m_pageDelayStage.m_pDelayStageParams = &m_delayStage;
	m_pageDelayStage.loadConfigs();

	CWnd* pLockinPlaceholder = GetDlgItem(IDC_STATIC_LOCKIN);
	CRect rectLockin;
	pLockinPlaceholder->GetWindowRect(&rectLockin);
	ScreenToClient(&rectLockin);
	m_pageLockin.Create(IDD_CLOCKIN, this);
	m_pageLockin.MoveWindow(rectLockin);
	m_pageLockin.ShowWindow(SW_SHOW);
	m_pageLockin.m_pLockinParams = &m_lockinParams;
	m_pageLockin.initialize();

	CWnd* pMagnetPlaceholder = GetDlgItem(IDC_MAGNETDLG);
	CRect rectMagnet;
	pMagnetPlaceholder->GetWindowRect(&rectMagnet);
	m_pageMagnet.Create(IDD_CMAGNET);
	m_pageMagnet.MoveWindow(rectMagnet);
	m_pageMagnet.ShowWindow(SW_SHOW);
	m_pageMagnet.m_pMagnetParams = &m_magnetParams;
	m_pageMagnet.initialize();

	//apply_config();
	EnumerateCameras();
	search_KIM();
	EnumerateComPorts(m_anc300_comport_combo);
	for (int i = 1; i <= 5; i++)
	{
		CString str;
		str.Format(_T("%d"), i);
		m_anc_x_combo.AddString(str);
		m_anc_y_combo.AddString(str);
		m_anc_z_combo.AddString(str);
		m_anc_x_tilt_combo.AddString(str);
		m_anc_y_tilt_combo.AddString(str);
	}

	m_anc_x_combo.SetCurSel(0);
	m_anc_y_combo.SetCurSel(1);
	m_anc_z_combo.SetCurSel(2);
	m_anc_x_tilt_combo.SetCurSel(3);
	m_anc_y_tilt_combo.SetCurSel(4);

	LoadConfigFiles();
	
	SetTimer(12, 500, NULL);
	InitializeLINMotor();
	//CString exeDir = GetExeDir();
	//CString plotfilePath = exeDir + _T("\\config\\plot_config.txt");

	// =========================
	// 1️ DeviceManager
	// =========================
	hDevice = LoadLibraryA("Thorlabs.MotionControl.DeviceManager.dll");
	TLI_BuildDeviceList_t TLI_BuildDeviceList =
		(TLI_BuildDeviceList_t)GetProcAddress(hDevice, "TLI_BuildDeviceList");

	if (TLI_BuildDeviceList)
		TLI_BuildDeviceList();

	// =========================
	// 2️ DC Servo DLL
	// =========================
	hDC = LoadLibraryA("Thorlabs.MotionControl.KCube.DCServo.dll");
	DCTLI_GetDeviceList = (DCTLI_GetDeviceList_t)GetProcAddress(hDevice, "TLI_GetDeviceList");

	if (!TLI_GetDeviceList)
	{
		AfxMessageBox(_T("TLI_GetDeviceList load FAILED"));
	}
	CC_Open = (CC_Open_t)GetProcAddress(hDC, "CC_Open");
	CC_StartPolling = (CC_StartPolling_t)GetProcAddress(hDC, "CC_StartPolling");
	CC_MoveRelative = (CC_MoveRelative_t)GetProcAddress(hDC, "CC_MoveRelative");
	CC_MoveToPosition = (CC_MoveToPosition_t)GetProcAddress(hDC, "CC_MoveToPosition");
	CC_GetPosition = (CC_GetPosition_t)GetProcAddress(hDC, "CC_GetPosition");
	CC_Home = (CC_Home_t)GetProcAddress(hDC, "CC_Home");
	CC_GetMotorParams = (CC_GetMotorParams_t)GetProcAddress(hDC, "CC_GetMotorParams");
	CC_GetStatusBits = (CC_GetStatusBits_t)GetProcAddress(hDC, "CC_GetStatusBits");
	CC_RequestStatusBits = (CC_RequestStatusBits_t)GetProcAddress(hDC, "CC_RequestStatusBits");
	CC_StopImmediate = (CC_StopImmediate_t)GetProcAddress(hDC, "CC_StopImmediate");
	CC_Close = (CC_Close_t)GetProcAddress(hDC, "CC_Close");

	if (!CC_Open || !CC_StartPolling || !CC_MoveRelative || !CC_GetMotorParams)
	{
		AfxMessageBox(_T("Function load failed"));
		return TRUE;
	}
	// =========================
	// 3️ Stepper (K10CR2/M)
	// =========================
	hST = LoadLibraryA("Thorlabs.MotionControl.IntegratedStepperMotors.dll");

	ISC_Open = (ISC_Open_t)GetProcAddress(hST, "ISC_Open");
	ISC_Close = (ISC_Close_t)GetProcAddress(hST, "ISC_Close");
	ISC_StartPolling = (ISC_StartPolling_t)GetProcAddress(hST, "ISC_StartPolling");
	ISC_MoveRelative = (ISC_MoveRelative_t)GetProcAddress(hST, "ISC_MoveRelative");
	ISC_MoveToPosition = (ISC_MoveToPosition_t)GetProcAddress(hST, "ISC_MoveToPosition");
	ISC_SetVelParams = (ISC_SetVelParams_t)GetProcAddress(hST, "ISC_SetVelParams");
	ISC_GetVelParams = (ISC_GetVelParams_t)GetProcAddress(hST, "ISC_GetVelParams");
	ISC_StopImmediate = (ISC_StopImmediate_t)GetProcAddress(hST, "ISC_StopImmediate");
	ISC_EnableChannel = (ISC_EnableChannel_t)GetProcAddress(hST, "ISC_EnableChannel");
	ISC_Home = (ISC_Home_t)GetProcAddress(hST, "ISC_Home");
	ISC_GetPosition = (ISC_GetPosition_t)GetProcAddress(hST, "ISC_GetPosition");
	ISC_GetStatusBits = (ISC_GetStatusBits_t)GetProcAddress(hST, "ISC_GetStatusBits");
	ISC_RequestStatusBits = (ISC_RequestStatusBits_t)GetProcAddress(hST, "ISC_RequestStatusBits");


	hTDC = LoadLibraryA("Thorlabs.MotionControl.TCube.DCServo.dll");

	TCC_Open = (TCC_Open_t)GetProcAddress(hTDC, "CC_Open");
	TCC_StartPolling = (TCC_StartPolling_t)GetProcAddress(hTDC, "CC_StartPolling");
	TCC_MoveRelative = (TCC_MoveRelative_t)GetProcAddress(hTDC, "CC_MoveRelative");
	TCC_MoveToPosition = (TCC_MoveToPosition_t)GetProcAddress(hTDC, "CC_MoveToPosition");
	TCC_GetPosition = (TCC_GetPosition_t)GetProcAddress(hTDC, "CC_GetPosition");
	TCC_Home = (TCC_Home_t)GetProcAddress(hTDC, "CC_Home");
	TCC_GetMotorParams = (TCC_GetMotorParams_t)GetProcAddress(hTDC, "CC_GetMotorParams");
	TCC_GetStatusBits = (TCC_GetStatusBits_t)GetProcAddress(hTDC, "CC_GetStatusBits");
	TCC_RequestStatusBits = (TCC_RequestStatusBits_t)GetProcAddress(hTDC, "CC_RequestStatusBits");
	TCC_StopImmediate = (TCC_StopImmediate_t)GetProcAddress(hTDC, "CC_StopImmediate");
	TCC_Close = (TCC_Close_t)GetProcAddress(hTDC, "CC_Close");


	hSShutter = LoadLibraryA("Thorlabs.MotionControl.KCube.Solenoid.dll");

	if (!hSShutter)
	{
		AfxMessageBox(L"Solenoid DLL load failed!");
		return FALSE;
	}

	// 2. 获取函数（必须用“成员变量”，不能重新声明！）
	SC_Open = (SC_Open_t)GetProcAddress(hSShutter, "SC_Open");
	SC_SetOperatingState = (SC_SetOperatingState_t)GetProcAddress(hSShutter, "SC_SetOperatingState");
	SC_Close = (SC_Close_t)GetProcAddress(hSShutter, "SC_Close");

	// 3. 检查
	if (!SC_Open || !SC_SetOperatingState || !SC_Close)
	{
		AfxMessageBox(L"GetProcAddress failed!");
		return FALSE;
	}


	m_pumpTabs.InsertItem(0, L"Power Dep.");
	m_pumpTabs.InsertItem(1, L"Pol. Dep.");
	CRect rc;
	m_pumpTabs.GetClientRect(&rc);
	m_pumpTabs.AdjustRect(FALSE, &rc);
	m_pagePumpPower.Create(IDD_CPUMP_POW, &m_pumpTabs);
	m_pagePumpPower.MoveWindow(rc);
	m_pagePumpPower.ShowWindow(SW_SHOW);
	m_pagePumpPol.Create(IDD_CPUMP_POL, &m_pumpTabs);
	m_pagePumpPol.MoveWindow(rc);
	m_pagePumpPol.ShowWindow(SW_HIDE);
	m_pagePumpPower.m_pPumpParams = &m_pumpParams;
	m_pagePumpPol.m_pPumpParams = &m_pumpParams;
	m_pagePumpPol.loadConfigs();
	m_pagePumpPower.loadConfigs();

	LoadScanOrder();     // 从文件读 m_coding_index；没有文件或内容不对，就保留代码里的默认值
	FillOrderList();


	m_hBatchStopEvent = CreateEvent(
		nullptr,   // 安全属性
		TRUE,      // 手动复位（manual reset）
		FALSE,     // 初始状态：未触发
		nullptr);

	return TRUE;  // return TRUE  unless you set the focus to a control
}

//-------------------------Initialization End-----------------------------------

//-------------------------System Functions-------------------------------------


void CbeamStabilizerDlg::OnSysCommand(UINT nID, LPARAM lParam)
{
	CDialogEx::OnSysCommand(nID, lParam);
	
}

// If you add a minimize button to your dialog, you will need the code below
//  to draw the icon.  For MFC applications using the document/view model,
//  this is automatically done for you by the framework.

void CbeamStabilizerDlg::OnPaint()
{
	if (IsIconic())
	{
		CPaintDC dc(this); // device context for painting

		SendMessage(WM_ICONERASEBKGND, reinterpret_cast<WPARAM>(dc.GetSafeHdc()), 0);

		// Center icon in client rectangle
		int cxIcon = GetSystemMetrics(SM_CXICON);
		int cyIcon = GetSystemMetrics(SM_CYICON);
		CRect rect;
		GetClientRect(&rect);
		int x = (rect.Width() - cxIcon + 1) / 2;
		int y = (rect.Height() - cyIcon + 1) / 2;

		// Draw the icon
		dc.DrawIcon(x, y, m_hIcon);
	}
	else
	{
		CDialogEx::OnPaint();
	}
}

// The system calls this function to obtain the cursor to display while the user drags
//  the minimized window.
HCURSOR CbeamStabilizerDlg::OnQueryDragIcon()
{
	return static_cast<HCURSOR>(m_hIcon);
}


// -----------------------------------Self-designed System Functions-------------------------------





CString CbeamStabilizerDlg::GetANCConfigFolder()
{
	CString folder = GetExeDir() + _T("\\ancconfig");

	if (!PathFileExists(folder))
	{
		CreateDirectory(folder, NULL);
	}

	return folder;
}

void CbeamStabilizerDlg::LoadConfigFiles()
{
	m_anc300_config_combo.ResetContent();

	CString folder = GetANCConfigFolder();
	CString searchPath = folder + _T("\\*.anc");

	CFileFind finder;
	BOOL bWorking = finder.FindFile(searchPath);

	while (bWorking)
	{
		bWorking = finder.FindNextFile();

		if (finder.IsDots())
			continue;

		CString fileName = finder.GetFileName();

		int pos = fileName.ReverseFind('.');
		if (pos != -1)
			fileName = fileName.Left(pos);

		m_anc300_config_combo.AddString(fileName);
	}

	finder.Close();

	if (m_anc300_config_combo.GetCount() > 0)
		m_anc300_config_combo.SetCurSel(0);
	return;
}

void CbeamStabilizerDlg::SaveCurrentConfig(const CString& name)
{
	UpdateData(TRUE);
	CString folder = GetANCConfigFolder();
	CString filePath = folder + _T("\\") + name + _T(".anc");

	CStdioFile file;

	if (file.Open(filePath,
		CFile::modeCreate | CFile::modeWrite | CFile::typeText))
	{
		int xflip = 0;
		if (m_anc300_x_flip) xflip = 1;
		int yflip = 0;
		if (m_anc300_y_flip) yflip = 1;
		int zflip = 0;
		if (m_anc300_z_flip) zflip = 1;
		int xtflip = 0;
		if (m_anc300_x_tilt_flip) xtflip = 1;
		int ytflip = 0;
		if (m_anc300_y_tilt_flip) ytflip = 1;
		CString content;
		content.Format(_T("axis 1: frequency=%f\nvoltage=%f\nflip=%d\naxeNum=%d\naxis 2: frequency=%f\nvoltage=%f\nflip=%d\naxeNum=%d\naxis 3: frequency=%f\nvoltage=%f\nflip=%d\naxeNum=%d\naxis 4: frequency=%f\nvoltage=%f\nflip=%d\naxeNum=%d\naxis 5: frequency=%f\nvoltage=%f\nflip=%d\naxeNum=%d\n"),
			m_axis1_frequency_Hz,
			m_axis1_amplitude_V,
			xflip,
			m_anc_x_combo.GetCurSel(),
			m_axis2_frequency_Hz,
			m_axis2_amplitude_V,
			yflip,
			m_anc_y_combo.GetCurSel(),
			m_axis3_frequency_Hz,
			m_axis3_amplitude_V,
			zflip,
			m_anc_z_combo.GetCurSel(),
			m_axis4_frequency_Hz,
			m_axis4_amplitude_V,
			xtflip,
			m_anc_x_tilt_combo.GetCurSel(),
			m_axis5_frequency_Hz,
			m_axis5_amplitude_V,
			ytflip,
			m_anc_y_tilt_combo.GetCurSel());

		file.WriteString(content);
		file.Close();
	}
	return;
}

void CbeamStabilizerDlg::LoadANCConfigs() {
	CString name;   // 

	m_anc300_config_combo.GetWindowText(name);
	CString folder = GetANCConfigFolder();
	CString filePath = folder + _T("\\") + name + _T(".anc");

	CStdioFile file;
	if (!file.Open(filePath, CFile::modeRead | CFile::typeText))
	{
		AfxMessageBox(L"Cannot open config file");
		return;
	}

	CString line;
	int axisIndex = 0;

	while (file.ReadString(line))
	{
		line.Trim();

		if (line.Left(4) == _T("axis"))
		{
			axisIndex++;
			continue;
		}


		int pos = line.Find('=');
		if (pos == -1)
			continue;

		CString valueStr = line.Mid(pos + 1);
		valueStr.Trim();

		double value = _tstof(valueStr);
		int ivalue = _ttoi(valueStr);

		switch (axisIndex)
		{
		case 1:
			if (line.Find(_T("frequency")) != -1)
				m_axis1_frequency_Hz = value;
			else if (line.Find(_T("voltage")) != -1)
				m_axis1_amplitude_V = value;
			else if (line.Find(_T("flip")) != -1)
			{
				if (ivalue == 1) {
					m_anc300_x_flip = true;
				}
			}
			else if (line.Find(_T("axeNum")) != -1)
				m_anc_x_combo.SetCurSel(ivalue);
			break;

		case 2:
			if (line.Find(_T("frequency")) != -1)
				m_axis2_frequency_Hz = value;
			else if (line.Find(_T("voltage")) != -1)
				m_axis2_amplitude_V = value;
			else if (line.Find(_T("flip")) != -1) {
				if (ivalue == 1) {
					m_anc300_y_flip = true;
				}
			}
			else if (line.Find(_T("axeNum")) != -1)
				m_anc_y_combo.SetCurSel(ivalue);
			break;

		case 3:
			if (line.Find(_T("frequency")) != -1)
				m_axis3_frequency_Hz = value;
			else if (line.Find(_T("voltage")) != -1)
				m_axis3_amplitude_V = value;
			else if (line.Find(_T("flip")) != -1)
			{
				if (ivalue == 1) {
					m_anc300_z_flip = true;
				}
			}
			else if (line.Find(_T("axeNum")) != -1)
				m_anc_z_combo.SetCurSel(ivalue);
			break;

		case 4:
			if (line.Find(_T("frequency")) != -1)
				m_axis4_frequency_Hz = value;
			else if (line.Find(_T("voltage")) != -1)
				m_axis4_amplitude_V = value;
			else if (line.Find(_T("flip")) != -1)
			{
				if (ivalue == 1) {
					m_anc300_x_tilt_flip = true;
				}
			}
			else if (line.Find(_T("axeNum")) != -1)
				m_anc_x_tilt_combo.SetCurSel(ivalue);
			break;

		case 5:
			if (line.Find(_T("frequency")) != -1)
				m_axis5_frequency_Hz = value;
			else if (line.Find(_T("voltage")) != -1)
				m_axis5_amplitude_V = value;
			else if (line.Find(_T("flip")) != -1)
			{
				if (ivalue == 1) {
					m_anc300_y_tilt_flip = true;
				}
			}
			else if (line.Find(_T("axeNum")) != -1)
				m_anc_y_tilt_combo.SetCurSel(ivalue);
			break;
		}
	}

	file.Close();
	UpdateData(FALSE); 
	return;
}

void CbeamStabilizerDlg::SaveAndorConfigs()
{
	m_pageAndorParams.SaveAndorConfigsToFile();

	if (m_measureInfo.hardwareConnection[0])
	{
		//if (m_andorParams.exposure_time)
		//CString str;
		//str.Format(L"%f", m_andorParams.exposure_time);
		//AfxMessageBox(str);
		if (SetExposureTime(m_andorParams.exposure_time) != DRV_SUCCESS) {
			AfxMessageBox(L"Failed to set Exposure time");
		}
		if (SetEMCCDGain(m_andorParams.EMGain) != DRV_SUCCESS) {
			AfxMessageBox(L"Failed to set EM Gain");
		}
		if (SetPreAmpGain(m_andorParams.pre_amplifier_gain) != DRV_SUCCESS) {
			AfxMessageBox(L"Failed to set Pre Amplifier");
		}
		if (SetVSSpeed(m_andorParams.shift_speed) != DRV_SUCCESS) {
			AfxMessageBox(L"Failed to set shift speed");
		}
		if (SetHSSpeed(0, m_andorParams.read_out_rate) != DRV_SUCCESS) {
			AfxMessageBox(L"Failed to set readout rate");
		}
		int bin = 1 << (m_andorParams.binning);
		if (m_andorParams.enable_roi) {
			PSHG_LoadAndorROI();

			int left = std::min(m_andorParams.roi[0], m_andorParams.roi[1]);
			int right = std::max(m_andorParams.roi[0], m_andorParams.roi[1]);
			int bottom = std::min(m_andorParams.roi[2], m_andorParams.roi[3]);
			int top = std::max(m_andorParams.roi[2], m_andorParams.roi[3]);



			int hbin = 1 << (m_andorParams.binning);
			int vbin = 1 << (m_andorParams.binning);

			int hsize = (right - left + 1) / hbin;
			int vsize = (top - bottom + 1) / vbin;

			int hmargin = right - left + 1 - hsize * hbin;
			int vmargin = top - bottom + 1 - vsize * vbin;

			if ((hmargin % 2) == 0) {
				left += hmargin / 2;
				right -= hmargin / 2;
			}
			else {
				left += hmargin / 2;
				right -= hmargin / 2 + 1;
			}

			if ((vmargin % 2) == 0) {
				bottom += vmargin / 2;
				top -= vmargin / 2;
			}
			else {
				bottom += vmargin / 2;
				top -= vmargin / 2 + 1;
			}
			CString msg;
			//msg.Format(L"%d, %d, %d, %d, %d", m_andorParams.binning, hmargin, vmargin, hmargin / 2, vmargin / 2);
			//AfxMessageBox(msg);


			int hstart = left + 1;
			int hend = right + 1;
			int vstart = bottom + 1;
			int vend = top + 1;

			//msg.Format(L"%d, %d, %d, %d", hstart, hend, vstart, vend);
			//AfxMessageBox(msg);


			if (SetImage(hbin, vbin, hstart, hend, vstart, vend) != DRV_SUCCESS) {
				AfxMessageBox(L"Failed to set ROI");
				return;
			}
		}
		else {
			if (SetImage(bin, bin, 1, 512, 1, 512) != DRV_SUCCESS) {
				AfxMessageBox(L"Failed to set image size");
			}
		}
		
	}
	return;
}




void CbeamStabilizerDlg::OnDestroy()
{
	//AfxMessageBox(L"Des");
	KillTimer(AGENT_SNAPSHOT_TIMER);
	m_agentServer.Stop();      
	
	
	if (m_measureInfo.hardwareConnection[0]) ShutDown();
	StopThreads_Ang();
	StopThreads_Pos();
	end_fast_mode_thread();
	end_perf_mode_thread();
	if (m_connected)
	{
		CString serial_cs = m_bs1_KIM_serial;
		//m_kim101_serial_list.GetWindowText(serial_cs);
		KIM_MoveStop(CT2A(serial_cs), (KIM_Channels)1);
		waitseconds(0.5);
		KIM_MoveStop(CT2A(serial_cs), (KIM_Channels)2);
		waitseconds(0.5);
		KIM_MoveStop(CT2A(serial_cs), (KIM_Channels)3);
		waitseconds(0.5);
		KIM_MoveStop(CT2A(serial_cs), (KIM_Channels)4);
		waitseconds(0.5);
		KIM_Close(CT2A(serial_cs));
		m_connected = FALSE;
	}
	CDialogEx::OnDestroy();
}

//------------------------------------Camera Functions------------------------------------
// Enumerate All Cameras
void CbeamStabilizerDlg::EnumerateCameras()
{


	CString text = _T("Detected Web Camera:");
	CString idxform;
	// search Camera From 0 to 9
	for (int idx = 0; idx < 20; ++idx)
	{
		cv::VideoCapture cap(idx, cv::CAP_DSHOW);
		if (cap.isOpened())
		{
			idxform.Format(_T("%d, "), idx);
			text += idxform;
			cap.release();
			
		}
	}

	SetDlgItemText(IDC_STATIC_DETECTED_CAMERA, text);

	return;
}

void CbeamStabilizerDlg::measurement(double &angx, double &angy, double &posx, double &posy, int xy_index, float wait_time)
{
	if (xy_index == 0) // x
	{
		int n_start_angx = m_ang_cnts;
		double pos_start_angx = m_ang_circlex_avg;
		int n_start_posx = m_pos_cnts;
		double pos_start_posx = m_pos_circlex_avg;
		waitseconds(wait_time); // about 100 points
		int n_end_angx = m_ang_cnts;
		double pos_end_angx = m_ang_circlex_avg;
		int n_end_posx = m_pos_cnts;
		double pos_end_posx = m_pos_circlex_avg;

		angx = (pos_end_angx * n_end_angx - pos_start_angx * n_start_angx) / (n_end_angx - n_start_angx);
		posx = (pos_end_posx * n_end_posx - pos_start_posx * n_start_posx) / (n_end_posx - n_start_posx);
	}
	else if (xy_index == 1)
	{
		int n_start_angy = m_ang_cnts;
		
		double pos_start_angy = m_ang_circley_avg;
		int n_start_posy = m_pos_cnts;
		
		double pos_start_posy = m_pos_circley_avg;
		waitseconds(wait_time); // about 100 points
		int n_end_angy = m_ang_cnts;
		
		double pos_end_angy = m_ang_circley_avg;
		int n_end_posy = m_pos_cnts;
		double pos_end_posy = m_pos_circley_avg;

		angy = (pos_end_angy * n_end_angy - pos_start_angy * n_start_angy) / (n_end_angy - n_start_angy);
		posy = (pos_end_posy * n_end_posy - pos_start_posy * n_start_posy) / (n_end_posy - n_start_posy);
	}
	else
	{
		int n_start_ang = m_ang_cnts;
		double pos_start_angx = m_ang_circlex_avg;
		double pos_start_angy = m_ang_circley_avg;
		int n_start_pos = m_pos_cnts;
		double pos_start_posx = m_pos_circlex_avg;
		double pos_start_posy = m_pos_circley_avg;
		waitseconds(wait_time); // about 100 points
		int n_end_ang = m_ang_cnts;
		double pos_end_angx = m_ang_circlex_avg;
		double pos_end_angy = m_ang_circley_avg;
		int n_end_pos = m_pos_cnts;
		double pos_end_posx = m_pos_circlex_avg;
		double pos_end_posy = m_pos_circley_avg;

		angx = (pos_end_angx * n_end_ang - pos_start_angx * n_start_ang) / (n_end_ang - n_start_ang);
		posx = (pos_end_posx * n_end_pos - pos_start_posx * n_start_pos) / (n_end_pos - n_start_pos);
		angy = (pos_end_angy * n_end_ang - pos_start_angy * n_start_ang) / (n_end_ang - n_start_ang);
		posy = (pos_end_posy * n_end_pos - pos_start_posy * n_start_pos) / (n_end_pos - n_start_pos);
	}
	m_ang_erase_cnts.store(true);
	m_pos_erase_cnts.store(true);
	waitseconds(0.1);
	return;
}

//--------------------------Ang Camera Threads function----------------------------------
void CbeamStabilizerDlg::StartThreads_Ang()
{
	if (m_ang_running.load())
		return;

	int sel = m_beamStabilizerParams.camera_series[0];
	if (sel == CB_ERR)
	{
		AfxMessageBox(_T("please select camera first"));
		return;
	}

	int camIndex = static_cast<int>(m_beamStabilizerParams.camera_series[0]);

	m_ang_running = true;
	m_ang_frameCounter = 0;
	// clear previous frame
	std::atomic_store_explicit(&m_ang_latestFrame, std::shared_ptr<FrameData>(nullptr), std::memory_order_release);

	// capture threads
	m_ang_captureThread = std::thread(&CbeamStabilizerDlg::CaptureThreadFunc_Ang, this, camIndex);

	// process threads
	m_ang_processThread = std::thread(&CbeamStabilizerDlg::ProcessThreadFunc_Ang, this);
}

void CbeamStabilizerDlg::StopThreads_Ang()
{
	if (!m_ang_running.load())
		return;

	m_ang_running = false;

	if (m_ang_captureThread.joinable())
		m_ang_captureThread.join();
	if (m_ang_processThread.joinable())
		m_ang_processThread.join();

	std::atomic_store_explicit(&m_ang_latestFrame, std::shared_ptr<FrameData>(nullptr), std::memory_order_release);
}
//--------------------------Pos Camera Threads function----------------------------------
void CbeamStabilizerDlg::StartThreads_Pos()
{
	if (m_pos_running.load())
		return;

	int sel = m_beamStabilizerParams.camera_series[1];
	if (sel == CB_ERR)
	{
		AfxMessageBox(_T("please select camera first"));
		return;
	}

	int camIndex = static_cast<int>(m_beamStabilizerParams.camera_series[1]);

	m_pos_running = true;
	m_pos_frameCounter = 0;
	// clear previous frame
	std::atomic_store_explicit(&m_pos_latestFrame, std::shared_ptr<FrameData>(nullptr), std::memory_order_release);

	// capture threads
	m_pos_captureThread = std::thread(&CbeamStabilizerDlg::CaptureThreadFunc_Pos, this, camIndex);

	// process threads
	m_pos_processThread = std::thread(&CbeamStabilizerDlg::ProcessThreadFunc_Pos, this);
}

void CbeamStabilizerDlg::StopThreads_Pos()
{
	if (!m_pos_running.load())
		return;

	m_pos_running = false;

	if (m_pos_captureThread.joinable())
		m_pos_captureThread.join();
	if (m_pos_processThread.joinable())
		m_pos_processThread.join();

	std::atomic_store_explicit(&m_pos_latestFrame, std::shared_ptr<FrameData>(nullptr), std::memory_order_release);
}
//------------------------------------Stabilization Threads functions----------------------
void CbeamStabilizerDlg::start_fast_mode_thread()
{
	if (m_fast_running.load() || m_perf_running.load()) { return; }
	m_fast_running = true;
	m_fast_moveThread = std::thread(&CbeamStabilizerDlg::fast_mode_moveThread, this);
}
void CbeamStabilizerDlg::end_fast_mode_thread()
{
	if (!m_fast_running.load())
		return;
	m_fast_running = false;
	if (m_fast_moveThread.joinable())
		m_fast_moveThread.join();
}
void CbeamStabilizerDlg::start_perf_mode_thread()
{
	if (m_fast_running.load() || m_perf_running.load())
	{
		AfxMessageBox(L"Beam Stabilization Already Started");
		return;
	}
	
	m_perf_running = true;
	m_perf_moveThread = std::thread(&CbeamStabilizerDlg::perf_mode_moveThread, this);
}
void CbeamStabilizerDlg::end_perf_mode_thread()
{
	if (!m_perf_running.load())
		return;
	m_perf_running = false;
	if (m_perf_moveThread.joinable())
		m_perf_moveThread.join();
}

//------------------------------------KIM Controller Function--------------------------
LRESULT CbeamStabilizerDlg::OnMotorJog(WPARAM wp, LPARAM lp)
{
	//AfxMessageBox(L"Start Moving");
	CString serial_cs;
	int bs_index = m_bspart.GetCurSel() / 2;
	if (bs_index == 0) {
		serial_cs = m_bs1_KIM_serial;
	}
	else {
		serial_cs = m_bs2_KIM_serial;
	}

	int channel = (int)wp;
	int direction = (int)lp;
	KIM_TravelDirection dir =
		(direction > 0 ? KIM_TravelDirection::Forward
					   : KIM_TravelDirection::Reverse);
	KIM_MoveJog(CT2A(serial_cs), (KIM_Channels)channel, dir);
	return 0;
}

LRESULT CbeamStabilizerDlg::OnMotorStop(WPARAM wp, LPARAM lp)
{
	CString serial_cs;
	int bs_index = m_bspart.GetCurSel() / 2;
	if (bs_index == 0) {
		serial_cs = m_bs1_KIM_serial;
	}
	else {
		serial_cs = m_bs2_KIM_serial;
	}
	int channel = (int)wp;
	KIM_MoveStop(CT2A(serial_cs), (KIM_Channels)channel);
	return 0;
}

void CbeamStabilizerDlg::search_KIM()
{
	// Get device list
	if (TLI_BuildDeviceList() != 0)
	{
		AfxMessageBox(_T("Failed to build device list"));
		return;
	}

	// Get String with delimiter = ","
	char serials[1024] = { 0 };
	if (TLI_GetDeviceListExt(serials, sizeof(serials)) != 0)
	{
		AfxMessageBox(_T("Failed to get device list"));
		return;
	}

	// Get first serial number
	CString listA(serials);
	//AfxMessageBox(listA);

	UpdateData(TRUE);
	
}


int CbeamStabilizerDlg::beamStabilizerMovementCalcAng(double ang, double pos, int bs_index, int xy_index)
{
	// bs_index = 0 or 1; xy_index = 0 (x) or 1 (y)
	// ang m_beamStabilizerParams.angle_by_def[bs_index * 4 + xy_index]
	// pos m_beamStabilizerParams.angle_by_def[bs_index * 4 + xy_index + 2]
	double ang_angle = m_beamStabilizerParams.angle_by_def[bs_index * 4 + xy_index];
	double pos_angle = m_beamStabilizerParams.angle_by_def[bs_index * 4 + xy_index + 2];
	double buttnum = -std::sin(ang_angle - pos_angle);
	if (std::fabs(buttnum) < m_colinear_threshold) // Highly risky modulation
	{
		return 0;
	}
	else
	{
		double r1 = ang - m_beamStabilizerParams.centers[bs_index * 4 + xy_index];
		double r2 = pos - m_beamStabilizerParams.centers[bs_index * 4 + xy_index + 2];

		double dist = r1 * std::sin(pos_angle) - r2 * std::cos(pos_angle);
		double res = - dist / buttnum;
		if (res > 0)
		{
			int steps = res / m_beamStabilizerParams.stp_to_px[bs_index * 8 + xy_index * 2];
			return steps;
		}
		else {
			int steps = res / m_beamStabilizerParams.stp_to_px[bs_index * 8 + xy_index * 2 + 1];
			return steps;
		}
	}
}

int CbeamStabilizerDlg::beamStabilizerMovementCalcPos(double ang, double pos, int bs_index, int xy_index)
{
	// bs_index = 0 or 1; xy_index = 0 (x) or 1 (y)
	// ang m_beamStabilizerParams.angle_by_def[bs_index * 4 + xy_index]
	// pos m_beamStabilizerParams.angle_by_def[bs_index * 4 + xy_index + 2]
	double ang_angle = m_beamStabilizerParams.angle_by_def[bs_index * 4 + xy_index];
	double pos_angle = m_beamStabilizerParams.angle_by_def[bs_index * 4 + xy_index + 2];
	double buttnum = -std::sin(ang_angle - pos_angle);
	if (std::fabs(buttnum) < m_colinear_threshold) // Highly risky modulation
	{
		return 0;
	}
	else
	{
		double r1 = ang - m_beamStabilizerParams.centers[bs_index * 4 + xy_index];
		double r2 = pos - m_beamStabilizerParams.centers[bs_index * 4 + xy_index + 2];

		double dist = r2 * std::cos(ang_angle) - r1 * std::sin(ang_angle);
		double res = - dist / buttnum;
		if (res > 0)
		{
			int steps = res / m_beamStabilizerParams.stp_to_px[bs_index * 8 + xy_index * 2 + 4];
			return steps;
		}
		else {
			int steps = res / m_beamStabilizerParams.stp_to_px[bs_index * 8 + xy_index * 2 + 5];
			return steps;
		}
	}
}


void CbeamStabilizerDlg::move_given_steps(int channel, int steps, int bs_index)
{
	if (!m_connected)
	{
		AfxMessageBox(L"Please Connect to Motor Controller First!");
		return;
	}
	else
	{

		if (bs_index == 0) {
			if ((channel <= 3) && (channel >= 0))
			{
				KIM_MoveRelative(CT2A(m_bs1_KIM_serial), (KIM_Channels)GetChannels(channel, bs_index), steps);
			}
		}
		else {

		}
		
		return;
	}
}
//------------------------------------ANC300 Functions---------------------------------
LRESULT CbeamStabilizerDlg::OnANCJog(WPARAM wParam, LPARAM lParam)
{
	int axis = (int)wParam;
	int direction = (int)lParam;

	switch (axis)
	{
	case 1:
		if (!m_axis1_stp_mode) {
			AfxMessageBox(L"Please Enable Axis");
			return 0;
		}
		break;
	case 2:
		if (!m_axis2_stp_mode) {
			AfxMessageBox(L"Please Enable Axis");
			return 0;
		}
		break;
	case 3:
		if (!m_axis3_stp_mode) {
			AfxMessageBox(L"Please Enable Axis");
			return 0;
		}
		break;
	case 4:
		if (!m_axis4_stp_mode) {
			AfxMessageBox(L"Please Enable Axis");
			return 0;
		}
		break;
	case 5:
		if (!m_axis5_stp_mode) {
			AfxMessageBox(L"Please Enable Axis");
			return 0;
		}
		break;
	default:
		AfxMessageBox(L"Invalid Axis Number");
		return 0;
	}

	CString cmd;
	if (direction == 1) {
		cmd.Format(_T("stepu %d c"), axis);
	}
	else {
		cmd.Format(_T("stepd %d c"), axis);
	}
	   // 连续运动
	SendANCCommand(cmd);

	return 0;
}
LRESULT CbeamStabilizerDlg::OnANCStop(WPARAM wParam, LPARAM lParam)
{
	int axis = (int)wParam;
	switch (axis)
	{
	case 1:
		if (!m_axis1_stp_mode) {
			AfxMessageBox(L"Please Enable Axis");
			return 0;
		}
		break;
	case 2:
		if (!m_axis2_stp_mode) {
			AfxMessageBox(L"Please Enable Axis");
			return 0;
		}
		break;
	case 3:
		if (!m_axis3_stp_mode) {
			AfxMessageBox(L"Please Enable Axis");
			return 0;
		}
		break;
	case 4:
		if (!m_axis4_stp_mode) {
			AfxMessageBox(L"Please Enable Axis");
			return 0;
		}
		break;
	case 5:
		if (!m_axis5_stp_mode) {
			AfxMessageBox(L"Please Enable Axis");
			return 0;
		}
		break;
	default:
		AfxMessageBox(L"Invalid Axis Number");
		return 0;
	}
	CString cmd;
	cmd.Format(_T("stop %d"), axis);

	SendANCCommand(cmd);

	return 0;
}


void CbeamStabilizerDlg::anc300_refresh()
{
	
	if (!m_anc300_connected)
	{
		return;
	}
	// ------------------------------------------axis 1----------------------------------------------------
	CString cmd;
	cmd.Format(_T("getv 1"));
	CString rep;
	rep = SendANCCommand(cmd);
	// reply: frequency = 100 Hz
	int posEqual = rep.Find(_T('='));
	if (posEqual != -1)
	{
		CString valuePart = rep.Mid(posEqual + 1);

		valuePart.Trim();

		int posHz = valuePart.Find(_T("V"));
		if (posHz != -1)
		{
			valuePart = valuePart.Left(posHz);
		}

		valuePart.Trim();
		m_axis1_amplitude_V = _ttoi(valuePart);
	}

	cmd.Format(_T("getf 1"));
	rep = SendANCCommand(cmd);

	posEqual = rep.Find(_T('='));
	if (posEqual != -1)
	{
		CString valuePart = rep.Mid(posEqual + 1);

		valuePart.Trim();

		int posHz = valuePart.Find(_T("Hz"));
		if (posHz != -1)
		{
			valuePart = valuePart.Left(posHz);
		}

		valuePart.Trim();
		m_axis1_frequency_Hz = _ttoi(valuePart);
	}

	cmd.Format(_T("getc 1"));
	rep = SendANCCommand(cmd);

	posEqual = rep.Find(_T('='));
	if (posEqual != -1)
	{
		CString valuePart = rep.Mid(posEqual + 1);

		valuePart.Trim();

		int posHz = valuePart.Find(_T("nF"));
		if (posHz != -1)
		{
			valuePart = valuePart.Left(posHz);
		}

		valuePart.Trim();
		SetDlgItemText(IDC_STATIC_CAP_AX1, valuePart);
	}

	cmd.Format(_T("getm 1"));
	rep = SendANCCommand(cmd);
	posEqual = rep.Find(_T('='));
	if (posEqual != -1)
	{
		CString valuePart = rep.Mid(posEqual + 1);

		valuePart.Trim();

		int posHz = valuePart.Find(_T("OK"));
		if (posHz != -1)
		{
			valuePart = valuePart.Left(posHz);
		}

		valuePart.Trim();
		if (valuePart == "gnd") {
			m_axis1_stp_mode = false;
			SetDlgItemText(IDC_BUTTON37, L"gnd");
		}
		else if (valuePart == "stp") {
			m_axis1_stp_mode = true;
			SetDlgItemText(IDC_BUTTON37, L"stp");
		}

	}
	// ------------------------------------------axis 2----------------------------------------------------
	cmd.Format(_T("getv 2"));
	rep = SendANCCommand(cmd);
	// reply: frequency = 100 Hz
	posEqual = rep.Find(_T('='));
	if (posEqual != -1)
	{
		CString valuePart = rep.Mid(posEqual + 1);

		valuePart.Trim();

		int posHz = valuePart.Find(_T("V"));
		if (posHz != -1)
		{
			valuePart = valuePart.Left(posHz);
		}

		valuePart.Trim();
		m_axis2_amplitude_V = _ttoi(valuePart);
	}

	cmd.Format(_T("getf 2"));
	rep = SendANCCommand(cmd);

	posEqual = rep.Find(_T('='));
	if (posEqual != -1)
	{
		CString valuePart = rep.Mid(posEqual + 1);

		valuePart.Trim();

		int posHz = valuePart.Find(_T("Hz"));
		if (posHz != -1)
		{
			valuePart = valuePart.Left(posHz);
		}

		valuePart.Trim();
		m_axis2_frequency_Hz = _ttoi(valuePart);
	}

	cmd.Format(_T("getc 2"));
	rep = SendANCCommand(cmd);

	posEqual = rep.Find(_T('='));
	if (posEqual != -1)
	{
		CString valuePart = rep.Mid(posEqual + 1);

		valuePart.Trim();

		int posHz = valuePart.Find(_T("nF"));
		if (posHz != -1)
		{
			valuePart = valuePart.Left(posHz);
		}

		valuePart.Trim();
		SetDlgItemText(IDC_STATIC_CAP_AX2, valuePart);
	}

	cmd.Format(_T("getm 2"));
	rep = SendANCCommand(cmd);
	posEqual = rep.Find(_T('='));
	if (posEqual != -1)
	{
		CString valuePart = rep.Mid(posEqual + 1);

		valuePart.Trim();

		int posHz = valuePart.Find(_T("OK"));
		if (posHz != -1)
		{
			valuePart = valuePart.Left(posHz);
		}

		valuePart.Trim();
		if (valuePart == "gnd") {
			m_axis2_stp_mode = false;
			SetDlgItemText(IDC_BUTTON38, L"gnd");
		}
		else if (valuePart == "stp") {
			m_axis2_stp_mode = true;
			SetDlgItemText(IDC_BUTTON38, L"stp");
		}

	}
	// ------------------------------------------axis 3----------------------------------------------------
	cmd.Format(_T("getv 3"));
	rep = SendANCCommand(cmd);
	// reply: frequency = 100 Hz
	posEqual = rep.Find(_T('='));
	if (posEqual != -1)
	{
		CString valuePart = rep.Mid(posEqual + 1);

		valuePart.Trim();

		int posHz = valuePart.Find(_T("V"));
		if (posHz != -1)
		{
			valuePart = valuePart.Left(posHz);
		}

		valuePart.Trim();
		m_axis3_amplitude_V = _ttoi(valuePart);
	}

	cmd.Format(_T("getf 3"));
	rep = SendANCCommand(cmd);

	posEqual = rep.Find(_T('='));
	if (posEqual != -1)
	{
		CString valuePart = rep.Mid(posEqual + 1);

		valuePart.Trim();

		int posHz = valuePart.Find(_T("Hz"));
		if (posHz != -1)
		{
			valuePart = valuePart.Left(posHz);
		}

		valuePart.Trim();
		m_axis3_frequency_Hz = _ttoi(valuePart);
	}

	cmd.Format(_T("getc 3"));
	rep = SendANCCommand(cmd);

	posEqual = rep.Find(_T('='));
	if (posEqual != -1)
	{
		CString valuePart = rep.Mid(posEqual + 1);

		valuePart.Trim();

		int posHz = valuePart.Find(_T("nF"));
		if (posHz != -1)
		{
			valuePart = valuePart.Left(posHz);
		}

		valuePart.Trim();
		SetDlgItemText(IDC_STATIC_CAP_AX3, valuePart);
	}

	cmd.Format(_T("getm 3"));
	rep = SendANCCommand(cmd);
	posEqual = rep.Find(_T('='));
	if (posEqual != -1)
	{
		CString valuePart = rep.Mid(posEqual + 1);

		valuePart.Trim();

		int posHz = valuePart.Find(_T("OK"));
		if (posHz != -1)
		{
			valuePart = valuePart.Left(posHz);
		}

		valuePart.Trim();
		if (valuePart == "gnd") {
			m_axis3_stp_mode = false;
			SetDlgItemText(IDC_BUTTON39, L"gnd");
		}
		else if (valuePart == "stp") {
			m_axis3_stp_mode = true;
			SetDlgItemText(IDC_BUTTON39, L"stp");
		}

	}
	// ------------------------------------------axis 4----------------------------------------------------
	cmd.Format(_T("getv 4"));
	rep = SendANCCommand(cmd);
	// reply: frequency = 100 Hz
	posEqual = rep.Find(_T('='));
	if (posEqual != -1)
	{
		CString valuePart = rep.Mid(posEqual + 1);

		valuePart.Trim();

		int posHz = valuePart.Find(_T("V"));
		if (posHz != -1)
		{
			valuePart = valuePart.Left(posHz);
		}

		valuePart.Trim();
		m_axis4_amplitude_V = _ttoi(valuePart);
	}

	cmd.Format(_T("getf 4"));
	rep = SendANCCommand(cmd);

	posEqual = rep.Find(_T('='));
	if (posEqual != -1)
	{
		CString valuePart = rep.Mid(posEqual + 1);

		valuePart.Trim();

		int posHz = valuePart.Find(_T("Hz"));
		if (posHz != -1)
		{
			valuePart = valuePart.Left(posHz);
		}

		valuePart.Trim();
		m_axis4_frequency_Hz = _ttoi(valuePart);
	}

	cmd.Format(_T("getc 4"));
	rep = SendANCCommand(cmd);

	posEqual = rep.Find(_T('='));
	if (posEqual != -1)
	{
		CString valuePart = rep.Mid(posEqual + 1);

		valuePart.Trim();

		int posHz = valuePart.Find(_T("nF"));
		if (posHz != -1)
		{
			valuePart = valuePart.Left(posHz);
		}

		valuePart.Trim();
		SetDlgItemText(IDC_STATIC_CAP_AX4, valuePart);
	}

	cmd.Format(_T("getm 4"));
	rep = SendANCCommand(cmd);
	posEqual = rep.Find(_T('='));
	if (posEqual != -1)
	{
		CString valuePart = rep.Mid(posEqual + 1);

		valuePart.Trim();

		int posHz = valuePart.Find(_T("OK"));
		if (posHz != -1)
		{
			valuePart = valuePart.Left(posHz);
		}

		valuePart.Trim();
		if (valuePart == "gnd") {
			m_axis4_stp_mode = false;
			SetDlgItemText(IDC_BUTTON40, L"gnd");
		}
		else if (valuePart == "stp") {
			m_axis4_stp_mode = true;
			SetDlgItemText(IDC_BUTTON40, L"stp");
		}

	}
	// ------------------------------------------axis 5----------------------------------------------------
	cmd.Format(_T("getv 5"));
	rep = SendANCCommand(cmd);
	// reply: frequency = 100 Hz
	posEqual = rep.Find(_T('='));
	if (posEqual != -1)
	{
		CString valuePart = rep.Mid(posEqual + 1);

		valuePart.Trim();

		int posHz = valuePart.Find(_T("V"));
		if (posHz != -1)
		{
			valuePart = valuePart.Left(posHz);
		}

		valuePart.Trim();
		m_axis5_amplitude_V = _ttoi(valuePart);
	}

	cmd.Format(_T("getf 5"));
	rep = SendANCCommand(cmd);

	posEqual = rep.Find(_T('='));
	if (posEqual != -1)
	{
		CString valuePart = rep.Mid(posEqual + 1);

		valuePart.Trim();

		int posHz = valuePart.Find(_T("Hz"));
		if (posHz != -1)
		{
			valuePart = valuePart.Left(posHz);
		}

		valuePart.Trim();
		m_axis5_frequency_Hz = _ttoi(valuePart);
	}

	cmd.Format(_T("getc 5"));
	rep = SendANCCommand(cmd);

	posEqual = rep.Find(_T('='));
	if (posEqual != -1)
	{
		CString valuePart = rep.Mid(posEqual + 1);

		valuePart.Trim();

		int posHz = valuePart.Find(_T("nF"));
		if (posHz != -1)
		{
			valuePart = valuePart.Left(posHz);
		}

		valuePart.Trim();
		SetDlgItemText(IDC_STATIC_CAP_AX5, valuePart);
	}

	cmd.Format(_T("getm 5"));
	rep = SendANCCommand(cmd);
	posEqual = rep.Find(_T('='));
	if (posEqual != -1)
	{
		CString valuePart = rep.Mid(posEqual + 1);

		valuePart.Trim();

		int posHz = valuePart.Find(_T("OK"));
		if (posHz != -1)
		{
			valuePart = valuePart.Left(posHz);
		}

		valuePart.Trim();
		if (valuePart == "gnd") {
			m_axis5_stp_mode = false;
			SetDlgItemText(IDC_BUTTON41, L"gnd");
		}
		else if (valuePart == "stp") {
			m_axis5_stp_mode = true;
			SetDlgItemText(IDC_BUTTON41, L"stp");
		}

	}
	UpdateData(FALSE);
}



void CbeamStabilizerDlg::OnANCEdit(int axis, int attribute)
{
	CString cmd;
	if (attribute == 0)
	{
		double newAmp;
		switch (axis) {
		case 1:
			newAmp = m_axis1_amplitude_V;
			break;
		case 2:
			newAmp = m_axis2_amplitude_V;
			break;
		case 3:
			newAmp = m_axis3_amplitude_V;
			break;
		case 4:
			newAmp = m_axis4_amplitude_V;
			break;
		case 5:
			newAmp = m_axis5_amplitude_V;
			break;
		default:
			return;
		}
		cmd.Format(_T("setv %d %f"), axis, newAmp);
		SendANCCommand(cmd);
	}
	else {
		double newFreq;
		switch (axis) {
		case 1:
			newFreq = m_axis1_frequency_Hz;
			break;
		case 2:
			newFreq = m_axis2_frequency_Hz;
			break;
		case 3:
			newFreq = m_axis3_frequency_Hz;
			break;
		case 4:
			newFreq = m_axis4_frequency_Hz;
			break;
		case 5:
			newFreq = m_axis5_frequency_Hz;
			break;
		default:
			return;
		}
		cmd.Format(_T("setf %d %f"), axis, newFreq);
		SendANCCommand(cmd);
	}
	
}

BOOL CbeamStabilizerDlg::PreTranslateMessage(MSG* pMsg)
{
	if (pMsg->message == WM_KEYDOWN &&
		pMsg->wParam == VK_RETURN)
	{

		if (GetFocus()->GetSafeHwnd() == GetDlgItem(IDC_EDIT1)->GetSafeHwnd())
		{
			UpdateData(TRUE);
			OnANCEdit(1, 0); 
			return TRUE;
		} 
		else if (GetFocus()->GetSafeHwnd() == GetDlgItem(IDC_EDIT22)->GetSafeHwnd())
		{
			UpdateData(TRUE);
			OnANCEdit(1, 1);
			return TRUE;
		}
		else if (GetFocus()->GetSafeHwnd() == GetDlgItem(IDC_EDIT23)->GetSafeHwnd())
		{
			UpdateData(TRUE);
			OnANCEdit(2, 0);
			return TRUE;
		}
		else if (GetFocus()->GetSafeHwnd() == GetDlgItem(IDC_EDIT24)->GetSafeHwnd())
		{
			UpdateData(TRUE);
			OnANCEdit(2, 1);
			return TRUE;
		}
		else if (GetFocus()->GetSafeHwnd() == GetDlgItem(IDC_EDIT25)->GetSafeHwnd())
		{
			UpdateData(TRUE);
			OnANCEdit(3, 0);
			return TRUE;
		}
		else if (GetFocus()->GetSafeHwnd() == GetDlgItem(IDC_EDIT26)->GetSafeHwnd())
		{
			UpdateData(TRUE);
			OnANCEdit(3, 1);
			return TRUE;
		}
		else if (GetFocus()->GetSafeHwnd() == GetDlgItem(IDC_EDIT27)->GetSafeHwnd())
		{
			UpdateData(TRUE);
			OnANCEdit(4, 0);
			return TRUE;
		}
		else if (GetFocus()->GetSafeHwnd() == GetDlgItem(IDC_EDIT28)->GetSafeHwnd())
		{
			UpdateData(TRUE);
			OnANCEdit(4, 1);
			return TRUE;
		}
		else if (GetFocus()->GetSafeHwnd() == GetDlgItem(IDC_EDIT29)->GetSafeHwnd())
		{
			UpdateData(TRUE);
			OnANCEdit(5, 0);
			return TRUE;
		}
		else if (GetFocus()->GetSafeHwnd() == GetDlgItem(IDC_EDIT30)->GetSafeHwnd())
		{
			UpdateData(TRUE);
			OnANCEdit(5, 1);
			return TRUE;
		}
	}

	return CDialogEx::PreTranslateMessage(pMsg);
}


//------------------------------------GUI Functions------------------------------------


//void CbeamStabilizerDlg::OnBnClickedButton7()
//{
//	// TODO: Add your control notification handler code here
//	save_config();
//}

//void CbeamStabilizerDlg::OnBnClickedButton9()
//{
//	// TODO: Add your control notification handler code here
//	apply_config();
//}

void CbeamStabilizerDlg::OnBnClickedButton1()
{
	// TODO: Add your control notification handler code here
	UpdateData(TRUE);
	int bs_index = 0;
	int ap_index = 0;
	if (bs_index == 0) {
		if (ap_index == 0) {
			StartThreads_Ang();
		}
		else {
			StartThreads_Pos();
		}
	}
}


void CbeamStabilizerDlg::Andor_PreviewImage(CString filepath) {
	// TODO: Add your control notification handler code here
// 1. check file path
	if (filepath.IsEmpty())
	{
		AfxMessageBox(_T("Please select a .asc file first!"), MB_OK | MB_ICONWARNING);
		return;
	}

	if (_access(CT2A(filepath), 0) != 0)
	{
		CString msg;
		msg.Format(_T("file not exist\n%s"), filepath);
		AfxMessageBox(msg, MB_OK | MB_ICONERROR);
		return;
	}

	CString ext = PathFindExtension(filepath);
	if (ext.CompareNoCase(_T(".asc")) != 0)
	{
		CString msg;
		msg.Format(_T("file is not .asc form: \n%s"), filepath);
		AfxMessageBox(msg, MB_OK | MB_ICONERROR);
		return;
	}

	// 2. read .asc file
	std::vector<double> imgRaw;
	int width = 0, height = 0;

	CStringA ascPathA(filepath);
	if (!LoadAscFile(std::string(ascPathA), imgRaw, width, height))
	{
		CString msg;
		msg.Format(_T("cannot read .asc file: \n%s"), filepath);
		AfxMessageBox(msg, MB_OK | MB_ICONERROR);
		return;
	}

	if (imgRaw.empty() || width <= 0 || height <= 0)
	{
		AfxMessageBox(_T("Invalid Image File"), MB_OK | MB_ICONERROR);
		return;
	}
	// 3. 转成 cv::Mat
	cv::Mat img(height, width, CV_64F, imgRaw.data());

	// ⚠️ clone一份，避免vector生命周期问题
	img = img.clone();

	// 4. 创建窗口
	cv::namedWindow("ASC Viewer", cv::WINDOW_NORMAL);
	//cv::namedWindow("ASC Viewer", cv::WINDOW_NORMAL);
	cv::resizeWindow("ASC Viewer", 1200, 900);  // ⭐设置窗口大小
	cv::waitKey(1);
	// 全局变量（简单起见）
	static cv::Mat g_src;
	static cv::Mat g_show;
	g_src = img;

	// 找原始最值
	double minVal, maxVal;
	cv::minMaxLoc(g_src, &minVal, &maxVal);

	// trackbar范围（放大100倍避免全是整数问题）
	int tbMin = (int)minVal;
	int tbMax = (int)maxVal;
	int tbMinVal = tbMin;
	int tbMaxVal = tbMax;

	// 回调函数
	auto on_trackbar = [](int, void*)
		{
			try
			{
				int minv = cv::getTrackbarPos("Min", "ASC Viewer");
				int maxv = cv::getTrackbarPos("Max", "ASC Viewer");

				if (maxv <= minv) return;

				cv::Mat temp;
				g_src.convertTo(temp, CV_64F);

				temp = (temp - minv) / (maxv - minv) * 255.0;

				temp.convertTo(g_show, CV_8U);

				cv::imshow("ASC Viewer", g_show);
			}
			catch (const cv::Exception&)
			{
				return; // 防止崩溃
			}
		};

	// 5. 创建滑动条
	cv::createTrackbar("Min", "ASC Viewer", &tbMinVal, tbMax, on_trackbar);
	cv::createTrackbar("Max", "ASC Viewer", &tbMaxVal, tbMax, on_trackbar);

	// 6. 初始显示
	on_trackbar(0, 0);

	// 7. 刷新窗口（关键，不然有时不显示）
	cv::waitKey(1);

	return;
}


void CbeamStabilizerDlg::OnBnClickedButton3()
{
	// TODO: Add your control notification handler code here
	UpdateData(TRUE);
	int bs_index = 0;
	int ap_index = 0;
	if (bs_index == 0) {
		if (ap_index == 0) {
			StopThreads_Ang();
		}
		else {
			StopThreads_Pos();
		}
	}
	
}


void CbeamStabilizerDlg::OnBnClickedButton8()
{
	// TODO: Add your control notification handler code here
	UpdateData(TRUE);
	double time = 0;
	if (!m_ang_running) { StartThreads_Ang(); time = 5.0; }
	if (!m_pos_running) { StartThreads_Pos(); time = 5.0; }
	waitseconds(time);
	double cam_angx;
	double cam_posx;
	double cam_angy;
	double cam_posy;
	measurement(cam_angx, cam_angy, cam_posx, cam_posy, 2, m_beamStabilizerParams.integration_time[0]); // Get Current Deviation
	m_beamStabilizerParams.centers[0] = cam_angx;
	m_beamStabilizerParams.centers[1] = cam_angy;
	m_beamStabilizerParams.centers[2] = cam_posx;
	m_beamStabilizerParams.centers[3] = cam_posy;
	save_config();
	CString msg;
	msg.Format(L"Origin Set: (%.1f, %.1f), (%.1f, %.1f)", cam_angx, cam_angy, cam_posx, cam_posy);
	AfxMessageBox(msg);
}

//----------------Connection and Disconnection Button-----------------------------
int CbeamStabilizerDlg::GetChannels(int index, int bs_index)
{
	// angxy, posxy = 0,1,2,3
	return m_beamStabilizerParams.axis_series[index + bs_index * 4];
}

void CbeamStabilizerDlg::OnBnClickedButton22()
{
	// TODO: Add your control notification handler code here
	if (m_connected)
	{

		CT2A conv(m_bs1_KIM_serial);       // CString -> ANSI
		char* serial = conv;  // ANSI -> char*
		KIM_Close(serial);
		SetDlgItemText(IDC_BUTTON22, _T("connect"));
		m_connected = FALSE;
		m_measureInfo.hardwareConnection[4] = false;
		m_pageMeasureInfo.ListControlMode();
	}
	else
	{
		
		//m_kim101_serial_list.GetWindowText(text);

		CT2A conv(m_bs1_KIM_serial);       // CString → ANSI
		char *serial = conv;  // ANSI -> char*
		short ok = KIM_Open(serial);
		if (ok == 0)
		{
			
			m_connected = TRUE;
			KIM_Enable(serial);
			SetDlgItemText(IDC_BUTTON22, _T("disconnect"));
			UpdateData(TRUE);
			CString serial_cs;
			//int bs_index = m_bspart.GetCurSel() / 2;
			//int ap_index = m_bspart.GetCurSel() % 2;
			//if (bs_index == 0) {
			//	//AfxMessageBox(L"Now connecting to bs1");
			//}

			serial_cs = m_bs1_KIM_serial;
			CT2A conv(serial_cs);
			char* serial = conv;

			auto SetOneChannel = [&](int index, int voltage, int freq)
				{
					int ch = GetChannels(index, 0);   // 0: angx, 1:angy, 2:posx, 3:posy
					if (ch <= 0)
						return;

					__int16 maxVoltage = (__int16)voltage;   //
					__int32 stepRate = (__int32)freq;      //
					__int32 stepAcceleration = stepRate * 10;     // 

					short err = KIM_SetDriveOPParameters(
						serial,
						(KIM_Channels)ch,
						maxVoltage,
						stepRate,
						stepAcceleration
					);

					if (err != 0)
					{
						CString msg;
						msg.Format(L"Failed to set params to channel %d, error code = %d", ch, err);
						AfxMessageBox(msg);
					}
				};


			//AfxMessageBox(serial_cs);
			m_btn_angx_pos.SetParameters(serial_cs, m_connected, m_beamStabilizerParams.axis_series[0], 1);
			m_btn_angx_neg.SetParameters(serial_cs, m_connected, m_beamStabilizerParams.axis_series[0], -1);
			m_btn_angy_pos.SetParameters(serial_cs, m_connected, m_beamStabilizerParams.axis_series[1], 1);
			m_btn_angy_neg.SetParameters(serial_cs, m_connected, m_beamStabilizerParams.axis_series[1], -1);
			m_btn_posx_pos.SetParameters(serial_cs, m_connected, m_beamStabilizerParams.axis_series[2], 1);
			m_btn_posx_neg.SetParameters(serial_cs, m_connected, m_beamStabilizerParams.axis_series[2], -1);
			m_btn_posy_pos.SetParameters(serial_cs, m_connected, m_beamStabilizerParams.axis_series[3], 1);
			m_btn_posy_neg.SetParameters(serial_cs, m_connected, m_beamStabilizerParams.axis_series[3], -1);
			// 0: angx, 1: angy, 2: posx, 3: posy
			SetOneChannel(0, m_beamStabilizerParams.axis_voltages[0], m_beamStabilizerParams.axis_frequencies[0]);
			SetOneChannel(1, m_beamStabilizerParams.axis_voltages[1], m_beamStabilizerParams.axis_frequencies[1]);
			SetOneChannel(2, m_beamStabilizerParams.axis_voltages[2], m_beamStabilizerParams.axis_frequencies[2]);
			SetOneChannel(3, m_beamStabilizerParams.axis_voltages[3], m_beamStabilizerParams.axis_frequencies[3]);

			m_measureInfo.hardwareConnection[4] = true;
			m_pageMeasureInfo.ListControlMode();
		}
		else {
			AfxMessageBox(_T("Cannot connect to KIM101 controller"), ok);
		}

	}
}

void CbeamStabilizerDlg::waitseconds(double sec)
{
	DWORD ms = (DWORD)(sec * 1000);

	DWORD start = GetTickCount();
	MSG msg;

	while (GetTickCount() - start < ms)
	{
		if (::PeekMessage(&msg, NULL, 0, 0, PM_REMOVE))
		{
			::TranslateMessage(&msg);
			::DispatchMessage(&msg);
		}
		::Sleep(1);
	}
}


void CbeamStabilizerDlg::OnBnClickedButton18()
{
	// Test Mapping Relation
	// TODO: Add your control notification handler code here
	UpdateData(TRUE);
	int index = m_bspart.GetCurSel();
	int bs_index = 0;
	int ap_index = 0;
	// index / 2-> bs_index; index % 2 -> ang / pos
	CString text;

	if (bs_index == 0) {
		text = m_bs1_KIM_serial;
	}
	else {
		text = m_bs2_KIM_serial;
	}

	
	if (!m_pos_running)
	{
		StartThreads_Pos();
	}
	if (!m_ang_running)
	{
		StartThreads_Ang();
	}

	waitseconds(5);
	// test ang x axis
	// meassurement
	int n_start_angx = m_ang_cnts;
	double pos_start_angx = m_ang_circlex_avg;
	int n_start_posx = m_pos_cnts;
	double pos_start_posx = m_pos_circlex_avg;
	waitseconds(m_test_time); // about 10x points
	int n_end_angx = m_ang_cnts;
	double pos_end_angx = m_ang_circlex_avg;
	int n_end_posx = m_pos_cnts;
	double pos_end_posx = m_pos_circlex_avg;

	double meas_angx_st = (pos_end_angx * n_end_angx - pos_start_angx * n_start_angx) / (n_end_angx - n_start_angx);
	double meas_posx_st = (pos_end_posx * n_end_posx - pos_start_posx * n_start_posx) / (n_end_posx - n_start_posx);

	//CString msg;
	//msg.Format(L"Positions: %.1f, %.1f", meas_angx_st, meas_posx_st);
	//AfxMessageBox(msg);

	if (m_connected)
	{
		KIM_MoveRelative(CT2A(text), (KIM_Channels)GetChannels(2 * ap_index, bs_index), m_test_length);
		waitseconds(8);
	}

	waitseconds(5);

	int n_start_angx_ed = m_ang_cnts;
	double pos_start_angx_ed = m_ang_circlex_avg;
	int n_start_posx_ed = m_pos_cnts;
	double pos_start_posx_ed = m_pos_circlex_avg;
	waitseconds(m_test_time); // about 10x points
	int n_end_angx_ed = m_ang_cnts;
	double pos_end_angx_ed = m_ang_circlex_avg;
	int n_end_posx_ed = m_pos_cnts;
	double pos_end_posx_ed = m_pos_circlex_avg;

	double meas_angx_ed = (pos_end_angx_ed * n_end_angx_ed - pos_start_angx_ed * n_start_angx_ed) / (n_end_angx_ed - n_start_angx_ed);
	double meas_posx_ed = (pos_end_posx_ed * n_end_posx_ed - pos_start_posx_ed * n_start_posx_ed) / (n_end_posx_ed - n_start_posx_ed);

	double diff_angx = meas_angx_ed - meas_angx_st;
	double diff_posx = meas_posx_ed - meas_posx_st;
	int x_index8 = 2 * ap_index + bs_index * 4;
	int x_index16 = x_index8 * 2;
	m_beamStabilizerParams.angle_by_def[x_index8] = std::atan2(diff_posx, diff_angx);// get angle of x
	m_beamStabilizerParams.stp_to_px[x_index16] = std::hypot(diff_posx, diff_angx) / m_test_length;


	if (m_connected)
	{
		KIM_MoveRelative(CT2A(text), (KIM_Channels)GetChannels(2 * ap_index, bs_index), - m_test_length);
		waitseconds(8);
	}

	int n_start_angx_ed2 = m_ang_cnts;
	double pos_start_angx_ed2 = m_ang_circlex_avg;
	int n_start_posx_ed2 = m_pos_cnts;
	double pos_start_posx_ed2 = m_pos_circlex_avg;
	waitseconds(m_test_time); // about 10x points
	int n_end_angx_ed2 = m_ang_cnts;
	double pos_end_angx_ed2 = m_ang_circlex_avg;
	int n_end_posx_ed2 = m_pos_cnts;
	double pos_end_posx_ed2 = m_pos_circlex_avg;

	double meas_angx_ed2 = (pos_end_angx_ed2 * n_end_angx_ed2 - pos_start_angx_ed2 * n_start_angx_ed2) / (n_end_angx_ed2 - n_start_angx_ed2);
	double meas_posx_ed2 = (pos_end_posx_ed2 * n_end_posx_ed2 - pos_start_posx_ed2 * n_start_posx_ed2) / (n_end_posx_ed2 - n_start_posx_ed2);

	double diff_angx2 = meas_angx_ed2 - meas_angx_ed;
	double diff_posx2 = meas_posx_ed2 - meas_posx_ed;

	m_beamStabilizerParams.stp_to_px[x_index16 + 1] = std::hypot(diff_posx2, diff_angx2) / m_test_length;

	BOOL test = FALSE;
	if (!test)
	{
		// test ang y axis
	// meassurement
		int n_start_angy = m_ang_cnts;
		double pos_start_angy = m_ang_circley_avg;
		int n_start_posy = m_pos_cnts;
		double pos_start_posy = m_pos_circley_avg;
		waitseconds(m_test_time); // about 10x points
		int n_end_angy = m_ang_cnts;
		double pos_end_angy = m_ang_circley_avg;
		int n_end_posy = m_pos_cnts;
		double pos_end_posy = m_pos_circley_avg;

		double meas_angy_st = (pos_end_angy * n_end_angy - pos_start_angy * n_start_angy) / (n_end_angy - n_start_angy);
		double meas_posy_st = (pos_end_posy * n_end_posy - pos_start_posy * n_start_posy) / (n_end_posy - n_start_posy);

		if (m_connected)
		{
			KIM_MoveRelative(CT2A(text), (KIM_Channels)GetChannels(1 + 2 * ap_index, bs_index), m_test_length);
			waitseconds(8);
		}

		waitseconds(5);

		int n_start_angy_ed = m_ang_cnts;
		double pos_start_angy_ed = m_ang_circley_avg;
		int n_start_posy_ed = m_pos_cnts;
		double pos_start_posy_ed = m_pos_circley_avg;
		waitseconds(m_test_time); // about 10x points
		int n_end_angy_ed = m_ang_cnts;
		double pos_end_angy_ed = m_ang_circley_avg;
		int n_end_posy_ed = m_pos_cnts;
		double pos_end_posy_ed = m_pos_circley_avg;

		double meas_angy_ed = (pos_end_angy_ed * n_end_angy_ed - pos_start_angy_ed * n_start_angy_ed) / (n_end_angy_ed - n_start_angy_ed);
		double meas_posy_ed = (pos_end_posy_ed * n_end_posy_ed - pos_start_posy_ed * n_start_posy_ed) / (n_end_posy_ed - n_start_posy_ed);

		double diff_angy = meas_angy_ed - meas_angy_st;
		double diff_posy = meas_posy_ed - meas_posy_st;

		int y_index8 = 1 + 2 * ap_index + bs_index * 4;
		int y_index16 = x_index8 * 2;

		m_beamStabilizerParams.angle_by_def[y_index8] = std::atan2(diff_posy, diff_angy);// get angle of y
		m_beamStabilizerParams.stp_to_px[y_index16] = std::hypot(diff_posy, diff_angy) / m_test_length;


		if (m_connected)
		{
			KIM_MoveRelative(CT2A(text), (KIM_Channels)GetChannels(1 + 2 * ap_index, bs_index), -m_test_length);
			waitseconds(8);
		}

		int n_start_angy_ed2 = m_ang_cnts;
		double pos_start_angy_ed2 = m_ang_circley_avg;
		int n_start_posy_ed2 = m_pos_cnts;
		double pos_start_posy_ed2 = m_pos_circley_avg;
		waitseconds(m_test_time); // about 10x points
		int n_end_angy_ed2 = m_ang_cnts;
		double pos_end_angy_ed2 = m_ang_circley_avg;
		int n_end_posy_ed2 = m_pos_cnts;
		double pos_end_posy_ed2 = m_pos_circley_avg;

		double meas_angy_ed2 = (pos_end_angy_ed2 * n_end_angy_ed2 - pos_start_angy_ed2 * n_start_angy_ed2) / (n_end_angy_ed2 - n_start_angy_ed2);
		double meas_posy_ed2 = (pos_end_posy_ed2 * n_end_posy_ed2 - pos_start_posy_ed2 * n_start_posy_ed2) / (n_end_posy_ed2 - n_start_posy_ed2);

		double diff_angy2 = meas_angy_ed2 - meas_angy_ed;
		double diff_posy2 = meas_posy_ed2 - meas_posy_ed;

		m_beamStabilizerParams.stp_to_px[y_index16 + 1] = std::hypot(diff_posy2, diff_angy2) / m_test_length;
	}
	AfxMessageBox(L"Test Accomplished");
	save_config();
}

//void CbeamStabilizerDlg::OnBnClickedButton23()
//{
//	// TODO: Add your control notification handler code here
//	if (!m_connected)
//	{
//		AfxMessageBox(L"Please Connect to Motor Controller First!");
//		return;
//	}
//	else
//	{
//		UpdateData(TRUE); 
//		CString serial_cs;
//		int bs_index = m_bspart.GetCurSel() / 2;
//		int ap_index = m_bspart.GetCurSel() % 2;
//		if (bs_index == 0) {
//			//AfxMessageBox(L"Now connecting to bs1");
//		}
//
//		serial_cs = m_bs1_KIM_serial;
//		CT2A conv(serial_cs);
//		char* serial = conv;
//
//		auto SetOneChannel = [&](int index, int voltage, int freq)
//			{
//				int ch = GetChannels(index, bs_index);   // 0: angx, 1:angy, 2:posx, 3:posy
//				if (ch <= 0)
//					return;
//
//				__int16 maxVoltage = (__int16)voltage;   //
//				__int32 stepRate = (__int32)freq;      //
//				__int32 stepAcceleration = stepRate * 10;     // 
//
//				short err = KIM_SetDriveOPParameters(
//					serial,
//					(KIM_Channels)ch,
//					maxVoltage,
//					stepRate,
//					stepAcceleration
//				);
//
//				if (err != 0)
//				{
//					CString msg;
//					msg.Format(L"Failed to set params to channel %d, error code = %d", ch, err);
//					AfxMessageBox(msg);
//				}
//			};
//
//
//		//AfxMessageBox(serial_cs);
//		m_btn_angx_pos.SetParameters(serial_cs, m_connected, m_beamStabilizerParams.axis_series[bs_index * 4 + ap_index * 2], 1);
//		m_btn_angx_neg.SetParameters(serial_cs, m_connected, m_beamStabilizerParams.axis_series[bs_index * 4 + ap_index * 2], -1);
//		m_btn_angy_pos.SetParameters(serial_cs, m_connected, m_beamStabilizerParams.axis_series[bs_index * 4 + ap_index * 2 + 1], 1);
//		m_btn_angy_neg.SetParameters(serial_cs, m_connected, m_beamStabilizerParams.axis_series[bs_index * 4 + ap_index * 2 + 1], -1);
//		// 0: angx, 1: angy, 2: posx, 3: posy
//		SetOneChannel(0, m_beamStabilizerParams.axis_voltages[bs_index * 4], m_beamStabilizerParams.axis_frequencies[bs_index * 4]);
//		SetOneChannel(1, m_beamStabilizerParams.axis_voltages[bs_index * 4 + 1], m_beamStabilizerParams.axis_frequencies[bs_index * 4 + 1]);
//		SetOneChannel(2, m_beamStabilizerParams.axis_voltages[bs_index * 4 + 2], m_beamStabilizerParams.axis_frequencies[bs_index * 4 + 2]);
//		SetOneChannel(3, m_beamStabilizerParams.axis_voltages[bs_index * 4 + 3], m_beamStabilizerParams.axis_frequencies[bs_index * 4 + 3]);
//
//		
//	}
//}


void CbeamStabilizerDlg::OnBnClickedButton32()
{
	// TODO: Add your control notification handler code here
	if (!m_connected) {
		AfxMessageBox(L"Please Connect to KIM Piezo Mirror First");
		return;
	}
	if (m_perf_running || m_fast_running) return;
	UpdateData(TRUE);
	//OnBnClickedButton22();
	if (m_beamStabilizerParams.enable_perf_mode[0])
	{
		start_perf_mode_thread();
		SetDlgItemText(IDC_BUTTON32, _T("Stabilization Started (P)"));
	}
	else {
		start_fast_mode_thread();
		SetDlgItemText(IDC_BUTTON32, _T("Stabilization Started (T)"));
	}
	m_measureInfo.softwareConnection[1] = true;
	m_pageMeasureInfo.ListControlMode();
}

void CbeamStabilizerDlg::OnBnClickedButton33()
{
	
	if (m_anc300_connected)
	{
		SendANCCommand(_T("stop 1"));
		SendANCCommand(_T("stop 2"));
		SendANCCommand(_T("stop 3"));
		SendANCCommand(_T("stop 4"));
		SendANCCommand(_T("stop 5"));
	}
	end_fast_mode_thread();
	end_perf_mode_thread();
	// TODO: Add your control notification handler code here
	if (m_connected)
	{
		
		KIM_MoveStop(CT2A(m_bs1_KIM_serial), (KIM_Channels)1);
		KIM_MoveStop(CT2A(m_bs1_KIM_serial), (KIM_Channels)2);
		KIM_MoveStop(CT2A(m_bs1_KIM_serial), (KIM_Channels)3);
		KIM_MoveStop(CT2A(m_bs1_KIM_serial), (KIM_Channels)4);
		KIM_Close(CT2A(m_bs1_KIM_serial));
		m_connected = FALSE;
		SetDlgItemText(IDC_BUTTON22, _T("connect"));
	}
	StopThreads_Ang();
	StopThreads_Pos();
	SetDlgItemText(IDC_BUTTON32, _T("Start Auto-Stabilization"));
	m_measureInfo.softwareConnection[1] = false;
	m_pageMeasureInfo.ListControlMode();
	return;

}

CString CbeamStabilizerDlg::SendANCCommand(const CString& cmd)
{
	if (m_anc300_hSerial == INVALID_HANDLE_VALUE)
		return _T("Not connected");

	// Convert CString (Unicode) to ASCII
	CStringA asciiCmd(cmd);
	asciiCmd += "\r\n";   // CR + LF (IMPORTANT)

	DWORD bytesWritten = 0;
	if (!WriteFile(m_anc300_hSerial,
		asciiCmd.GetBuffer(),
		(DWORD)asciiCmd.GetLength(),
		&bytesWritten,
		NULL))
	{
		return _T("Write failed");
	}

	// ---- Read Response ----
	char buffer[512] = { 0 };
	DWORD bytesRead = 0;
	CStringA response;

	Sleep(30);   // ANC300 typical response time

	while (ReadFile(m_anc300_hSerial, buffer, sizeof(buffer) - 1, &bytesRead, NULL) && bytesRead > 0)
	{
		buffer[bytesRead] = 0;
		response += buffer;

		// Stop reading when OK or ERROR appears
		if (response.Find("OK") != -1 ||
			response.Find("ERROR") != -1)
			break;

		Sleep(10);
	}

	return CString(response);
}


void CbeamStabilizerDlg::OnBnClickedButton36()
{

	if (m_anc300_connected)
	{
		// Disconnect
		CloseHandle(m_anc300_hSerial);
		m_anc300_hSerial = INVALID_HANDLE_VALUE;
		m_anc300_connected = false;
		SetDlgItemText(IDC_BUTTON36, _T("connect"));
		m_anc_x_up.SetANCParameters(false, 1, -1);
		m_anc_x_down.SetANCParameters(false, 1, 1);
		m_anc_y_up.SetANCParameters(false, 2, -1);
		m_anc_y_down.SetANCParameters(false, 2, 1);
		m_anc_z_up.SetANCParameters(false, 3, -1);
		m_anc_z_down.SetANCParameters(false, 3, 1);
		m_anc_x_tilt_up.SetANCParameters(false, 4, -1);
		m_anc_x_tilt_down.SetANCParameters(false, 4, 1);
		m_anc_y_tilt_up.SetANCParameters(false, 5, -1);
		m_anc_y_tilt_down.SetANCParameters(false, 5, 1);
		return;
	}

	CString selectedPort;
	m_anc300_comport_combo.GetWindowText(selectedPort);

	if (selectedPort.IsEmpty())
	{
		AfxMessageBox(_T("Please select a COM port."));
		return;
	}

	// Extract COM number if friendly name format
	int pos = selectedPort.Find(_T("COM"));
	if (pos != -1)
		selectedPort = selectedPort.Mid(pos);

	selectedPort.Trim(_T(")"));

	CString fullPortName;
	fullPortName.Format(_T("\\\\.\\%s"), selectedPort);

	m_anc300_hSerial = CreateFile(
		fullPortName,
		GENERIC_READ | GENERIC_WRITE,
		0,
		NULL,
		OPEN_EXISTING,
		0,
		NULL);

	if (m_anc300_hSerial == INVALID_HANDLE_VALUE)
	{
		AfxMessageBox(_T("Failed to open port."));
		return;
	}

	// Configure Serial Port
	DCB dcbSerialParams = { 0 };
	dcbSerialParams.DCBlength = sizeof(dcbSerialParams);

	if (!GetCommState(m_anc300_hSerial, &dcbSerialParams))
	{
		AfxMessageBox(_T("GetCommState failed."));
		CloseHandle(m_anc300_hSerial);
		return;
	}

	// ⚠️ Set according to ANC300 manual
	dcbSerialParams.BaudRate = CBR_38400;   // check manual!
	dcbSerialParams.ByteSize = 8;
	dcbSerialParams.StopBits = ONESTOPBIT;
	dcbSerialParams.Parity = NOPARITY;

	if (!SetCommState(m_anc300_hSerial, &dcbSerialParams))
	{
		AfxMessageBox(_T("SetCommState failed."));
		CloseHandle(m_anc300_hSerial);
		return;
	}

	// Set timeouts
	COMMTIMEOUTS timeouts = { 0 };
	timeouts.ReadIntervalTimeout = 50;
	timeouts.ReadTotalTimeoutConstant = 50;
	timeouts.ReadTotalTimeoutMultiplier = 10;
	timeouts.WriteTotalTimeoutConstant = 50;
	timeouts.WriteTotalTimeoutMultiplier = 10;

	SetCommTimeouts(m_anc300_hSerial, &timeouts);

	m_anc300_connected = true;
	if (m_anc300_x_flip) {
		m_anc_x_up.SetANCParameters(true, (m_anc_x_combo.GetCurSel() + 1), -1);
		m_anc_x_down.SetANCParameters(true, (m_anc_x_combo.GetCurSel() + 1), 1);
	}
	else {
		m_anc_x_up.SetANCParameters(true, (m_anc_x_combo.GetCurSel() + 1), 1);
		m_anc_x_down.SetANCParameters(true, (m_anc_x_combo.GetCurSel() + 1), -1);
	}
	if (m_anc300_y_flip) {
		m_anc_y_up.SetANCParameters(true, (m_anc_y_combo.GetCurSel() + 1), -1);
		m_anc_y_down.SetANCParameters(true, (m_anc_y_combo.GetCurSel() + 1), 1);
	}
	else {
		m_anc_y_up.SetANCParameters(true, (m_anc_y_combo.GetCurSel() + 1), 1);
		m_anc_y_down.SetANCParameters(true, (m_anc_y_combo.GetCurSel() + 1), -1);
	}
	if (m_anc300_z_flip) {
		m_anc_z_up.SetANCParameters(true, (m_anc_z_combo.GetCurSel() + 1), -1);
		m_anc_z_down.SetANCParameters(true, (m_anc_z_combo.GetCurSel() + 1), 1);
	}
	else {
		m_anc_z_up.SetANCParameters(true, (m_anc_z_combo.GetCurSel() + 1), 1);
		m_anc_z_down.SetANCParameters(true, (m_anc_z_combo.GetCurSel() + 1), -1);
	}
	if (m_anc300_x_tilt_flip) {
		m_anc_x_tilt_up.SetANCParameters(true, (m_anc_x_tilt_combo.GetCurSel() + 1), -1);
		m_anc_x_tilt_down.SetANCParameters(true, (m_anc_x_tilt_combo.GetCurSel() + 1), 1);
	}
	else {
		m_anc_x_tilt_up.SetANCParameters(true, (m_anc_x_tilt_combo.GetCurSel() + 1), 1);
		m_anc_x_tilt_down.SetANCParameters(true, (m_anc_x_tilt_combo.GetCurSel() + 1), -1);
	}
	if (m_anc300_y_tilt_flip) {
		m_anc_y_tilt_up.SetANCParameters(true, (m_anc_y_tilt_combo.GetCurSel() + 1), -1);
		m_anc_y_tilt_down.SetANCParameters(true, (m_anc_y_tilt_combo.GetCurSel() + 1), 1);
	}
	else {
		m_anc_y_tilt_up.SetANCParameters(true, (m_anc_y_tilt_combo.GetCurSel() + 1), 1);
		m_anc_y_tilt_down.SetANCParameters(true, (m_anc_y_tilt_combo.GetCurSel() + 1), -1);
	}
		
	//AfxMessageBox(_T("Connected successfully."));
	CString rep;
	rep = SendANCCommand(_T("getcser"));
	int trii = rep.Find(_T("OK"));
	if (trii != -1)
	{
		rep = rep.Left(trii);
	}

	rep.Trim();
	CString text;
	text.Format(_T("Serial Number: %s"), rep);
	SetDlgItemText(IDC_STATIC_SELNO, text);
	SetDlgItemText(IDC_BUTTON36, _T("disconnect"));
	anc300_refresh();
}
void CbeamStabilizerDlg::OnBnClickedButton65()
{
	anc300_refresh();
	return ;
}


void CbeamStabilizerDlg::OnBnClickedButton64()
{
	// TODO: Add your control notification handler code here
	SendANCCommand(_T("setm 1 gnd"));
	SendANCCommand(_T("setm 2 gnd"));
	SendANCCommand(_T("setm 3 gnd"));
	SendANCCommand(_T("setm 4 gnd"));
	SendANCCommand(_T("setm 5 gnd"));
	SetDlgItemText(IDC_BUTTON37, L"gnd");
	m_axis1_stp_mode = false;
	SetDlgItemText(IDC_BUTTON38, L"gnd");
	m_axis2_stp_mode = false;
	SetDlgItemText(IDC_BUTTON39, L"gnd");
	m_axis3_stp_mode = false;
	SetDlgItemText(IDC_BUTTON40, L"gnd");
	m_axis4_stp_mode = false;
	SetDlgItemText(IDC_BUTTON41, L"gnd");
	m_axis5_stp_mode = false;
}

void CbeamStabilizerDlg::OnBnClickedButton37()
{
	// TODO: Add your control notification handler code here
	if (!m_anc300_connected) return;
	CString cmd;
	if (m_axis1_stp_mode)
	{
		cmd.Format(_T("setm 1 gnd"));
		SendANCCommand(cmd);
		SetDlgItemText(IDC_BUTTON37, L"gnd");
		m_axis1_stp_mode = false;
	}
	else {
		SendANCCommand(_T("setm 1 stp"));
		SetDlgItemText(IDC_BUTTON37, L"stp");
		m_axis1_stp_mode = true;
	}
}

void CbeamStabilizerDlg::OnBnClickedButton38()
{
	// TODO: Add your control notification handler code here
	if (!m_anc300_connected) return;
	CString cmd;
	if (m_axis2_stp_mode)
	{
		cmd.Format(_T("setm 2 gnd"));
		SendANCCommand(cmd);
		SetDlgItemText(IDC_BUTTON38, L"gnd");
		m_axis2_stp_mode = false;
	}
	else {
		SendANCCommand(_T("setm 2 stp"));
		SetDlgItemText(IDC_BUTTON38, L"stp");
		m_axis2_stp_mode = true;
	}
}

void CbeamStabilizerDlg::OnBnClickedButton39()
{
	// TODO: Add your control notification handler code here
	if (!m_anc300_connected) return;
	CString cmd;
	if (m_axis3_stp_mode)
	{
		cmd.Format(_T("setm 3 gnd"));
		SendANCCommand(cmd);
		SetDlgItemText(IDC_BUTTON39, L"gnd");
		m_axis3_stp_mode = false;
	}
	else {
		SendANCCommand(_T("setm 3 stp"));
		SetDlgItemText(IDC_BUTTON39, L"stp");
		m_axis3_stp_mode = true;
	}
}

void CbeamStabilizerDlg::OnBnClickedButton40()
{
	// TODO: Add your control notification handler code here
	if (!m_anc300_connected) return;
	CString cmd;
	if (m_axis4_stp_mode)
	{
		cmd.Format(_T("setm 4 gnd"));
		SendANCCommand(cmd);
		SetDlgItemText(IDC_BUTTON40, L"gnd");
		m_axis4_stp_mode = false;
	}
	else {
		SendANCCommand(_T("setm 4 stp"));
		SetDlgItemText(IDC_BUTTON40, L"stp");
		m_axis4_stp_mode = true;
	}
}

void CbeamStabilizerDlg::OnBnClickedButton41()
{
	// TODO: Add your control notification handler code here
	if (!m_anc300_connected) return;
	CString cmd;
	if (m_axis5_stp_mode)
	{
		cmd.Format(_T("setm 5 gnd"));
		SendANCCommand(cmd);
		SetDlgItemText(IDC_BUTTON41, L"gnd");
		m_axis5_stp_mode = false;
	}
	else {
		SendANCCommand(_T("setm 5 stp"));
		SetDlgItemText(IDC_BUTTON41, L"stp");
		m_axis5_stp_mode = true;
	}
}

void CbeamStabilizerDlg::OnBnClickedButton66()
{
	// TODO: Add your control notification handler code here
	SendANCCommand(_T("setm 1 cap"));
	SendANCCommand(_T("capw"));
	SendANCCommand(_T("setm 2 cap"));
	SendANCCommand(_T("capw"));
	SendANCCommand(_T("setm 3 cap"));
	SendANCCommand(_T("capw"));
	SendANCCommand(_T("setm 4 cap"));
	SendANCCommand(_T("capw"));
	SendANCCommand(_T("setm 5 cap"));
	SendANCCommand(_T("capw"));
	if (!m_anc300_connected)
	{
		return;
	}
	// ------------------------------------------axis 1----------------------------------------------------
	CString cmd;
	CString rep;

	cmd.Format(_T("getc 1"));
	rep = SendANCCommand(cmd);

	int posEqual = rep.Find(_T('='));
	if (posEqual != -1)
	{
		CString valuePart = rep.Mid(posEqual + 1);

		valuePart.Trim();

		int posHz = valuePart.Find(_T("nF"));
		if (posHz != -1)
		{
			valuePart = valuePart.Left(posHz);
		}

		valuePart.Trim();
		SetDlgItemText(IDC_STATIC_CAP_AX1, valuePart);
	}

	// ------------------------------------------axis 2----------------------------------------------------

	cmd.Format(_T("getc 2"));
	rep = SendANCCommand(cmd);

	posEqual = rep.Find(_T('='));
	if (posEqual != -1)
	{
		CString valuePart = rep.Mid(posEqual + 1);

		valuePart.Trim();

		int posHz = valuePart.Find(_T("nF"));
		if (posHz != -1)
		{
			valuePart = valuePart.Left(posHz);
		}

		valuePart.Trim();
		SetDlgItemText(IDC_STATIC_CAP_AX2, valuePart);
	}

	// ------------------------------------------axis 3----------------------------------------------------

	cmd.Format(_T("getc 3"));
	rep = SendANCCommand(cmd);

	posEqual = rep.Find(_T('='));
	if (posEqual != -1)
	{
		CString valuePart = rep.Mid(posEqual + 1);

		valuePart.Trim();

		int posHz = valuePart.Find(_T("nF"));
		if (posHz != -1)
		{
			valuePart = valuePart.Left(posHz);
		}

		valuePart.Trim();
		SetDlgItemText(IDC_STATIC_CAP_AX3, valuePart);
	}

	// ------------------------------------------axis 4----------------------------------------------------

	cmd.Format(_T("getc 4"));
	rep = SendANCCommand(cmd);

	posEqual = rep.Find(_T('='));
	if (posEqual != -1)
	{
		CString valuePart = rep.Mid(posEqual + 1);

		valuePart.Trim();

		int posHz = valuePart.Find(_T("nF"));
		if (posHz != -1)
		{
			valuePart = valuePart.Left(posHz);
		}

		valuePart.Trim();
		SetDlgItemText(IDC_STATIC_CAP_AX4, valuePart);
	}


	// ------------------------------------------axis 5----------------------------------------------------

	cmd.Format(_T("getc 5"));
	rep = SendANCCommand(cmd);

	posEqual = rep.Find(_T('='));
	if (posEqual != -1)
	{
		CString valuePart = rep.Mid(posEqual + 1);

		valuePart.Trim();

		int posHz = valuePart.Find(_T("nF"));
		if (posHz != -1)
		{
			valuePart = valuePart.Left(posHz);
		}

		valuePart.Trim();
		SetDlgItemText(IDC_STATIC_CAP_AX5, valuePart);
	}


}

void CbeamStabilizerDlg::OnBnClickedButton48()
{
	// TODO: Add your control notification handler code here
	if (m_anc_running.load()) { return; }
	if (m_anc_movingThread.joinable())
	{
		//AfxMessageBox(L"Exit Previous Thread");
		m_anc_running.store(false);
		m_anc_movingThread.join();
	}
	UpdateData(true);
	m_anc_running = true;
	int direction = 1;
	if (m_anc300_y_flip) direction = -1;
	
	m_anc_movingThread = std::thread(&CbeamStabilizerDlg::ANC_MovingThreadFunc, this, (m_anc_y_combo.GetCurSel() + 1), m_axis2_steps, direction);
}


void CbeamStabilizerDlg::OnBnClickedButton47()
{
	// TODO: Add your control notification handler code here
	if (m_anc_running.load()) { return; }
	if (m_anc_movingThread.joinable())
	{
		//AfxMessageBox(L"Exit Previous Thread");
		m_anc_running.store(false);
		m_anc_movingThread.join();
	}
	UpdateData(true);
	m_anc_running = true;
	int direction = -1;
	if (m_anc300_y_flip) direction = 1;

	m_anc_movingThread = std::thread(&CbeamStabilizerDlg::ANC_MovingThreadFunc, this, (m_anc_y_combo.GetCurSel() + 1), m_axis2_steps, direction);
}

void CbeamStabilizerDlg::OnBnClickedButton50()
{
	// TODO: Add your control notification handler code here
	if (m_anc_running.load()) { return; }
	if (m_anc_movingThread.joinable())
	{
		//AfxMessageBox(L"Exit Previous Thread");
		m_anc_running.store(false);
		m_anc_movingThread.join();
	}
	UpdateData(true);
	m_anc_running = true;
	int direction = -1;
	if (m_anc300_x_flip) direction = 1;

	m_anc_movingThread = std::thread(&CbeamStabilizerDlg::ANC_MovingThreadFunc, this, (m_anc_x_combo.GetCurSel() + 1), m_axis1_steps, direction);
}

void CbeamStabilizerDlg::OnBnClickedButton49()
{
	// TODO: Add your control notification handler code here
	if (m_anc_running.load()) { return; }
	if (m_anc_movingThread.joinable())
	{
		//AfxMessageBox(L"Exit Previous Thread");
		m_anc_running.store(false);
		m_anc_movingThread.join();
	}
	UpdateData(true);
	m_anc_running = true;
	int direction = 1;
	if (m_anc300_x_flip) direction = -1;

	m_anc_movingThread = std::thread(&CbeamStabilizerDlg::ANC_MovingThreadFunc, this, (m_anc_x_combo.GetCurSel() + 1), m_axis1_steps, direction);

}

void CbeamStabilizerDlg::OnBnClickedButton63()
{
	// TODO: Add your control notification handler code here
	if (m_anc_running.load()) { return; }
	if (m_anc_movingThread.joinable())
	{
		//AfxMessageBox(L"Exit Previous Thread");
		m_anc_running.store(false);
		m_anc_movingThread.join();
	}
	UpdateData(true);
	m_anc_running = true;
	int direction = 1;
	if (m_anc300_z_flip) direction = -1;

	m_anc_movingThread = std::thread(&CbeamStabilizerDlg::ANC_MovingThreadFunc, this, (m_anc_z_combo.GetCurSel() + 1), m_axis3_steps, direction);
}

void CbeamStabilizerDlg::OnBnClickedButton62()
{
	// TODO: Add your control notification handler code here
	if (m_anc_running.load()) { return; }
	if (m_anc_movingThread.joinable())
	{
		//AfxMessageBox(L"Exit Previous Thread");
		m_anc_running.store(false);
		m_anc_movingThread.join();
	}
	UpdateData(true);
	m_anc_running = true;
	int direction = -1;
	if (m_anc300_z_flip) direction = 1;

	m_anc_movingThread = std::thread(&CbeamStabilizerDlg::ANC_MovingThreadFunc, this, (m_anc_z_combo.GetCurSel() + 1), m_axis3_steps, direction);
}

void CbeamStabilizerDlg::OnBnClickedButton55()
{
	// TODO: Add your control notification handler code here
	if (m_anc_running.load()) { return; }
	if (m_anc_movingThread.joinable())
	{
		//AfxMessageBox(L"Exit Previous Thread");
		m_anc_running.store(false);
		m_anc_movingThread.join();
	}
	UpdateData(true);
	m_anc_running = true;
	int direction = 1;
	if (m_anc300_y_tilt_flip) direction = -1;

	m_anc_movingThread = std::thread(&CbeamStabilizerDlg::ANC_MovingThreadFunc, this, (m_anc_y_tilt_combo.GetCurSel() + 1), m_axis5_steps, direction);
}

void CbeamStabilizerDlg::OnBnClickedButton54()
{
	// TODO: Add your control notification handler code here
	// TODO: Add your control notification handler code here
	if (m_anc_running.load()) { return; }
	if (m_anc_movingThread.joinable())
	{
		//AfxMessageBox(L"Exit Previous Thread");
		m_anc_running.store(false);
		m_anc_movingThread.join();
	}
	UpdateData(true);
	m_anc_running = true;
	int direction = -1;
	if (m_anc300_y_tilt_flip) direction = 1;

	m_anc_movingThread = std::thread(&CbeamStabilizerDlg::ANC_MovingThreadFunc, this, (m_anc_y_tilt_combo.GetCurSel() + 1), m_axis5_steps, direction);
}

void CbeamStabilizerDlg::OnBnClickedButton57()
{
	// TODO: Add your control notification handler code here
	if (m_anc_running.load()) { return; }
	if (m_anc_movingThread.joinable())
	{
		//AfxMessageBox(L"Exit Previous Thread");
		m_anc_running.store(false);
		m_anc_movingThread.join();
	}
	UpdateData(true);
	m_anc_running = true;
	int direction = 1;
	if (m_anc300_x_tilt_flip) direction = -1;

	m_anc_movingThread = std::thread(&CbeamStabilizerDlg::ANC_MovingThreadFunc, this, (m_anc_x_tilt_combo.GetCurSel() + 1), m_axis4_steps, direction);
}

void CbeamStabilizerDlg::OnBnClickedButton58()
{
	// TODO: Add your control notification handler code here
	if (m_anc_running.load()) { return; }
	if (m_anc_movingThread.joinable())
	{
		//AfxMessageBox(L"Exit Previous Thread");
		m_anc_running.store(false);
		m_anc_movingThread.join();
	}
	UpdateData(true);
	m_anc_running = true;
	int direction = -1;
	if (m_anc300_x_tilt_flip) direction = 1;

	m_anc_movingThread = std::thread(&CbeamStabilizerDlg::ANC_MovingThreadFunc, this, (m_anc_x_tilt_combo.GetCurSel() + 1), m_axis4_steps, direction);
}

void CbeamStabilizerDlg::OnBnClickedButton42()
{
	// TODO: Add your control notification handler code here
	CString name;
	m_anc300_config_combo.GetWindowText(name);

	if (name.IsEmpty())
	{
		AfxMessageBox(L"Please enter config name");
		return;
	}

	SaveCurrentConfig(name);

	LoadConfigFiles();
}

void CbeamStabilizerDlg::OnBnClickedButton43()
{
	// TODO: Add your control notification handler code here
	LoadANCConfigs();
}


void CbeamStabilizerDlg::OnBnClickedButton21()
{
	// TODO: Add your control notification handler code here
	if (m_measureInfo.hardwareConnection[0])
	{
		ShutDown();
		m_andor_temperature_valid = false;
		m_andor_connected = false;
		SetDlgItemText(IDC_BUTTON21, _T("connect"));
		m_measureInfo.hardwareConnection[0] = false;
		m_pageMeasureInfo.ListControlMode();
		return;
	}

	long numCameras = 0;
	unsigned int error = GetAvailableCameras(&numCameras);

	if (error != DRV_SUCCESS || numCameras == 0)
	{
		AfxMessageBox(L"No Andor camera detected.");
		return;
	}

	error = ::Initialize(NULL);
	if (error != DRV_SUCCESS)
	{
		AfxMessageBox(L"Camera initialization failed.");
		return;
	}

	m_andor_connected = true;

	SetDlgItemText(IDC_BUTTON21, _T("disconnect"));
	m_measureInfo.hardwareConnection[0] = true;
	m_pageMeasureInfo.ListControlMode();
}

void CbeamStabilizerDlg::OnBnClickedButton69()
{
	// TODO: Add your control notification handler code here
	if (m_measureInfo.hardwareConnection[0]) {
		SaveAndorConfigs();
		m_measureInfo.softwareConnection[0] = true;
		m_pageMeasureInfo.ListControlMode();
		m_andorParams.enable_change = 0;
	}
	
}

void CbeamStabilizerDlg::OnBnClickedButton34()
{
	// TODO: Add your control notification handler code here
	if (!m_measureInfo.hardwareConnection[0])
		return;
	if (m_andor_cooling) {
		CoolerOFF();
		SetDlgItemText(IDC_BUTTON34, L"Cooling");
		m_andor_cooling = false;
		return;
	}
	SetTemperature(-90);
	SetFanMode(0);
	CoolerON();
	SetDlgItemText(IDC_BUTTON34, L"Stop Cooling");
	m_andor_cooling = true;
	return;
}

void CbeamStabilizerDlg::OnBnClickedButton35()
{
	// TODO: Add your control notification handler code here
	if (!m_measureInfo.hardwareConnection[0]) {
		return;
	}
	if (m_andor_inAcquisition.load())
		return;
	UpdateData(true);
	AfxMessageBox(L"1.注意关闭头灯\n2.注意旋转座完全打开\n3.注意关闭白光源\n4.注意打开Beam Splitter\n5.注意遮光");
	if (m_andor_follow_stabilizer)
	{
		if (m_warning_beam_stabilizer_state.load() == 0) {
			if (m_andor_enable_motor) {
				OnBnClickedButton74();
			}
			if (m_andor_enable_shutter) {
				if (!m_shutter_isOpen) {
					OnBnClickedButton70();
					//::Sleep(100);
				}
				if (!m_pump_shutter_isOpen && (m_measureInfo.pump_type != 3)) {
					OnBnClickedButton82();
					//::Sleep(100);
				}
			}
			if (SetAcquisitionMode(1) != DRV_SUCCESS) {
				AfxMessageBox(L"Failed to set acquisition mode to single scan");
			}
			if (SetReadMode(4) != DRV_SUCCESS)
			{
				AfxMessageBox(L"Failed to set Read Mode");
			}
			m_andor_acquisition_progress.SetPos(0);
			SetDlgItemText(IDC_STATIC_ANDOR_STAT, L"In Acquisition");
			if (StartAcquisition() != DRV_SUCCESS) {
				AfxMessageBox(L"Failed to start acquisition");
			}

			m_andor_inAcquisition.store(true);
			m_andor_acquisition_pause = false;
			m_andor_acquisition_waittick = GetTickCount();
			SetTimer(17, 100, NULL);
		}
		else {
			if (m_andor_enable_shutter) {
				if (m_shutter_isOpen) {
					OnBnClickedButton70();
					//::Sleep(100);
				}
				if (m_pump_shutter_isOpen && (m_measureInfo.pump_type != 3)) {
					OnBnClickedButton82();
					//::Sleep(100);
				}
			}
			if (m_andor_enable_motor) {
				OnBnClickedButton75();
			}
			m_andor_inAcquisition.store(true);
			m_andor_acquisition_pause = true;
			m_andor_acquisition_waittick = GetTickCount();
			SetTimer(17, 100, NULL);
		}
	}
	else {
		if (m_andor_enable_motor) {
			OnBnClickedButton74();
		}
		if (m_andor_enable_shutter) {
			if (!m_shutter_isOpen) {
				OnBnClickedButton70();
				//::Sleep(100);
			}
			if (!m_pump_shutter_isOpen && (m_measureInfo.pump_type != 3)) {
				OnBnClickedButton82();
				//::Sleep(100);
			}
		}
		if (SetAcquisitionMode(1) != DRV_SUCCESS) {
			AfxMessageBox(L"Failed to set acquisition mode to single scan");
		}
		if (SetReadMode(4) != DRV_SUCCESS)
		{
			AfxMessageBox(L"Failed to set Read Mode");
		}
		if (StartAcquisition() != DRV_SUCCESS) {
			AfxMessageBox(L"Failed to start acquisition");
		}
		
		m_andor_acquisition_progress.SetPos(0);
		SetDlgItemText(IDC_STATIC_ANDOR_STAT, L"In Acquisition");
		m_andor_inAcquisition.store(true);
		m_andor_acquisition_pause = false;
		m_andor_acquisition_waittick = GetTickCount();
		SetTimer(17, 100, NULL);
	}
	

}

void CbeamStabilizerDlg::OnBnClickedButton68()
{
	// TODO: Add your control notification handler code here
	if (!m_measureInfo.hardwareConnection[0])
		return;
	if (!m_andor_inAcquisition.load())
		return;
	AbortAcquisition();
	KillTimer(17);

	if (m_andor_enable_shutter) {
		OnBnClickedButton70();
	}
	if (m_andor_enable_motor) {
		OnBnClickedButton75();
	}


	m_andor_inAcquisition.store(false);

	m_andor_acquisition_progress.SetPos(0);
	SetDlgItemText(IDC_STATIC_ANDOR_STAT, L"Idle");
}

void CbeamStabilizerDlg::OnBnClickedButton67()
{
	// TODO: Add your control notification handler code here

	CFileDialog dlg(
		TRUE,                   // 
		_T("asc"),              // 
		NULL,
		OFN_HIDEREADONLY | OFN_FILEMUSTEXIST,
		_T("ASC Files (*.asc)|*.asc|All Files (*.*)|*.*||")
	);
	CString strPath;
	if (dlg.DoModal() == IDOK)
	{
		strPath = dlg.GetPathName();
	}
	Andor_PreviewImage(strPath);

}

//---------------------------------------------------------------Data Processing-------------------------------------------------------------------

void CbeamStabilizerDlg::OnBnClickedButton76()
{
	// TODO: Add your control notification handler code here
	CFileDialog dlg(
		TRUE,                   // 
		_T("asc"),              // 
		NULL,
		OFN_HIDEREADONLY | OFN_FILEMUSTEXIST,
		_T("ASC Files (*.asc)|*.asc|All Files (*.*)|*.*||")
	);

	if (dlg.DoModal() == IDOK)
	{
		CString strPath = dlg.GetPathName();

		SetDlgItemText(IDC_STATIC_FILE_PATH, strPath);
		m_file_path = strPath;

	}
}

// Read ROI
bool LoadRoiFromConfig(int& x1, int& y1, int& x2, int& y2)
{
	CString configPath = _T("config\\andor_config.txt");

	CStdioFile file;
	if (!file.Open(configPath, CFile::modeRead))
	{
		return false;
	}

	CString line;
	if (!file.ReadString(line))
	{
		file.Close();
		return false;
	}

	// First Line x1,y1
	int pos = line.Find(_T(','));
	if (pos < 0)
	{
		file.Close();
		return false;
	}
	x1 = _ttoi(line.Left(pos));
	y1 = _ttoi(line.Mid(pos + 1));

	if (!file.ReadString(line))
	{
		file.Close();
		return false;
	}

	// Second Line x2,y2
	pos = line.Find(_T(','));
	if (pos < 0)
	{
		file.Close();
		return false;
	}
	x2 = _ttoi(line.Left(pos));
	y2 = _ttoi(line.Mid(pos + 1));

	file.Close();
	return true;
}


BOOL CbeamStabilizerDlg::savePlotConfigs(const CString& filePath)
{
	
	CW2A pathA(filePath);
	std::ofstream file(pathA);  // CString -> const char*
	if (!file.is_open())
		return false;

	file << "m_enable_processing_calibration," << m_dataParams.enable_calibration << "\n";
	file << "m_weak_peak_ratio," << m_dataParams.weak_peak_ratio << "\n";
	file << "m_noise_remove_threshold_edit," << m_dataParams.noise_remove_threshold << "\n";
	file << "m_bandwidth_edit," << m_dataParams.bandwidth << "\n";
	file << "m_angle_interval_edit," << m_dataParams.angle_interval << "\n";
	file << "m_hot_spot_size," << m_dataParams.hot_spot_size << "\n";
	file << "m_horizontal_flip," << m_dataParams.horizontal_flip << "\n";
	file << "m_vertical_flip," << m_dataParams.vertical_flip << "\n";
	file << "m_measurement_noise_level," << m_dataParams.noise_level << "\n";
	file.close();
	return true;
}



void FlipHorizontal(std::vector<double>& img, int width, int height)
{
	for (int y = 0; y < height; ++y)
	{
		int rowStart = y * width;
		int rowEnd = rowStart + width - 1;

		// 每行交换左右元素
		for (int x = 0; x < width / 2; ++x)
		{
			std::swap(img[rowStart + x], img[rowEnd - x]);
		}
	}
}


void FlipVertical(std::vector<double>& img, int width, int height)
{
    for (int y = 0; y < height / 2; ++y)
    {
        int topRowStart = y * width;
        int bottomRowStart = (height - 1 - y) * width;

        // 交换整行
        for (int x = 0; x < width; ++x)
        {
            std::swap(img[topRowStart + x], img[bottomRowStart + x]);
        }
    }
}
void CbeamStabilizerDlg::process_data(CString filepath)
{
	// TODO: Add your control notification handler code here
	m_pageDataParams.OnBnClickedButton78();
	// 1. check file path
	if (filepath.IsEmpty())
	{
		AfxMessageBox(_T("Please select a .asc file first!"), MB_OK | MB_ICONWARNING);
		return;
	}

	if (_access(CT2A(filepath), 0) != 0)
	{
		CString msg;
		msg.Format(_T("file not exist\n%s"), filepath);
		AfxMessageBox(msg, MB_OK | MB_ICONERROR);
		return;
	}

	CString ext = PathFindExtension(filepath);
	if (ext.CompareNoCase(_T(".asc")) != 0)
	{
		CString msg;
		msg.Format(_T("file is not .asc form: \n%s"), filepath);
		AfxMessageBox(msg, MB_OK | MB_ICONERROR);
		return;
	}

	// 2. read .asc file
	std::vector<double> imgRaw;
	int width = 0, height = 0;

	CStringA ascPathA(filepath);
	if (!LoadAscFile(std::string(ascPathA), imgRaw, width, height))
	{
		CString msg;
		msg.Format(_T("cannot read .asc file: \n%s"), filepath);
		AfxMessageBox(msg, MB_OK | MB_ICONERROR);
		return;
	}

	if (imgRaw.empty() || width <= 0 || height <= 0)
	{
		AfxMessageBox(_T("Invalid Image File"), MB_OK | MB_ICONERROR);
		return;
	}

	//if (m_dataParams.vertical_flip) {
	//	FlipVertical(imgRaw, width, height);
	//}

	if (m_dataParams.horizontal_flip) {
		FlipHorizontal(imgRaw, width, height);
	}

	// 4. Pre-processing
	std::vector<double> imgProcessed;
	PreprocessImage(imgRaw, imgProcessed, width, height, 3.0, m_dataParams.hot_spot_size, 1.2);

	// 5. Read ROI
	int x1, y1, x2, y2;

	if (m_dataParams.enable_calibration)
	{
		// calibration
		if (!CalibrateRoi(imgProcessed, width, height, x1, y1, x2, y2, true, "config\\dataproc_roi.txt"))
		{
			AfxMessageBox(_T("Calibration Failed or Cancelled"), MB_OK | MB_ICONERROR);
			return;
		}
	}
	else
	{
		// Load ROI
		if (!CalibrateRoi(imgProcessed, width, height, x1, y1, x2, y2, false, "config\\dataproc_roi.txt"))
		{
			AfxMessageBox(_T("Cannot Read ROI Configuration"), MB_OK | MB_ICONERROR);
			return;
		}
	}

	// 6. Set Params
	BeamParams params;
	params.width = width;
	params.height = height;
	params.peakRatio = m_dataParams.weak_peak_ratio;
	params.dr = m_dataParams.bandwidth;
	params.thrN = m_dataParams.noise_remove_threshold;
	params.angleBins = (int) (360 / m_dataParams.angle_interval);
	params.noiseLevel = m_dataParams.noise_level;

	// 7. Processing (Can also use ComputeSubpixelCenterAndBand)
	BandResult result;
	BOOL process_success = false;
	if (m_dataParams.enable_subpixel)
	{
		process_success = ComputeSubpixelCenterAndBand(imgProcessed, params, x1, y1, x2, y2, result);
	}
	else {
		process_success = ComputeIntegerCenterAndBand(imgProcessed, params, x1, y1, x2, y2, result);
	}
	if (!process_success)
	{
		AfxMessageBox(_T("Failed: Cannot Find Peaks"), MB_OK | MB_ICONERROR);
		return;
	}

	// 8. Output folder
	TCHAR output_drive[_MAX_DRIVE];
	TCHAR output_dir[_MAX_DIR];
	TCHAR output_fname[_MAX_FNAME];
	TCHAR output_ext[_MAX_EXT];
	_tsplitpath_s(filepath.GetString(), output_drive, _MAX_DRIVE, output_dir, _MAX_DIR, output_fname, _MAX_FNAME, output_ext, _MAX_EXT);

	CString outputDir;
	outputDir.Format(_T("%s%soutput"), output_drive, output_dir);

	// Create output folder
	if (!PathFileExists(outputDir))
	{
		if (!CreateDirectory(outputDir, NULL))
		{
			CString msg;
			msg.Format(_T("Cannot Create Output folder\n%s"), outputDir);
			AfxMessageBox(msg, MB_OK | MB_ICONERROR);
			return;
		}
	}

	CString polarizer, analyzer;
	CString csvPath;
	csvPath.Format(
		L"%s%sdatabase.csv",
		output_drive,
		output_dir);

	CStdioFile file;

	if (!file.Open(
		csvPath,
		CFile::modeRead | CFile::typeText))
	{
		return;
	}

	CString line;
	
	// =========================
	// 读取表头
	// =========================
	if (!file.ReadString(line))
	{
		AfxMessageBox(L"Cannot Get First Line!");
		file.Close();
		return;
	}

	std::vector<CString> headers;

	int curPos = 0;

	while (true)
	{
		CString token =
			line.Tokenize(L",", curPos);

		if (token.IsEmpty())
			break;

		headers.push_back(token);
	}

	int timestampCol = -1;
	int polarizerCol = -1;
	int analyzerCol = -1;

	for (int i = 0; i < headers.size(); i++)
	{
		if (headers[i] == L"Timestamp")
			timestampCol = i;

		else if (headers[i] == L"Probe_RA_Polarizer")
			polarizerCol = i;

		else if (headers[i] == L"Probe_RA_Analyzer")
			analyzerCol = i;
	}

	// 检查列是否存在
	if (timestampCol < 0 ||
		polarizerCol < 0 ||
		analyzerCol < 0)
	{
		file.Close();
		AfxMessageBox(L"Empty database!");
		return;
	}

	CString targetTimestamp = output_fname;

	// =========================
	// 读取数据行
	// =========================
	while (file.ReadString(line))
	{
		std::vector<CString> cols;

		curPos = 0;

		while (true)
		{
			CString token =
				line.Tokenize(L",", curPos);

			if (token.IsEmpty() && curPos == -1)
				break;

			cols.push_back(token);

			if (curPos == -1)
				break;
		}

		if (cols.size() <= std::max(
			timestampCol,
			std::max(polarizerCol, analyzerCol)))
		{
			continue;
		}

		if (cols[timestampCol] == targetTimestamp)
		{
			polarizer = cols[polarizerCol];
			analyzer = cols[analyzerCol];
			break;
		}
	}

	file.Close();
	//AfxMessageBox(L"End Reading");


	// 9. Set Python Path
	CString pythonExe = _T("C:\\Users\\admin\\AppData\\Local\\Programs\\Python\\Python313\\python.exe");  // 
	CString scriptPath = _T("C:\\Xinyun\\projects\\beam_stabilizer\\src_proc\\plot_results.py");  // Python Script Path

	// 10. Save Results
	CString baseName;
	CString timeName(output_fname);
	baseName.Format(L"%s%s", polarizer, analyzer);

	// 10.1 Save Marked Pictures
	CString annotatedPath;
	annotatedPath.Format(_T("%s\\%s_%s_annotated.png"), outputDir, timeName, baseName);
	CStringA annotatedPathA(annotatedPath);
	CStringA pythonExeA(pythonExe);
	CStringA scriptPathA(scriptPath);
	if (!SaveAnnotatedImage(imgProcessed, width, height, result.peakPoints, result.center,
		std::string(annotatedPathA), std::string(pythonExeA), std::string(scriptPathA)))
	{
		AfxMessageBox(_T("Failed to Save Marked Pictures"), MB_OK | MB_ICONWARNING);
	}

	// 10.2 Save Integral Pictures
	CString bandPath;
	bandPath.Format(_T("%s\\%s_%s_band.png"), outputDir, timeName, baseName);
	CStringA bandPathA(bandPath);
	if (!SaveBandImage(imgProcessed, width, height, result.center, result.rLeft, result.rRight,
		std::string(bandPathA), std::string(pythonExeA), std::string(scriptPathA)))
	{
		AfxMessageBox(_T("Failed to Save Integral Band Pictures"), MB_OK | MB_ICONWARNING);
	}

	//// 10.3 Save Results
	CString combinedPath;
	combinedPath.Format(_T("%s\\%s_%s_combined.png"), outputDir, timeName, baseName);
	CStringA combinedPathA(combinedPath);
	CString title;
	title.Format(_T("%s - Original & Pedal Plot"), baseName);
	CStringA titleA(title);
	if (!SaveCombinedPlot(imgProcessed, width, height, result.energy, std::string(titleA),
		std::string(combinedPathA), std::string(pythonExeA), std::string(scriptPathA)))
	{
		AfxMessageBox(_T("Failed to save Results"), MB_OK | MB_ICONWARNING);
	}

	// 10.4 Save Pedal Plots
	CString dataPath;
	dataPath.Format(_T("%s\\%s_pedal_plot_data.csv"), outputDir, timeName);
	CStringA dataPathA(dataPath);
	if (!SavePedalPlotData(result.energy, std::string(dataPathA)))
	{
		AfxMessageBox(_T("Failed to save pedal plots"), MB_OK | MB_ICONWARNING);
	}

	// 10.5 Save Plot Configs
	CString plotConfigPath;
	plotConfigPath.Format(_T("%s\\%s_plotConfig.csv"), outputDir, timeName);
	savePlotConfigs(plotConfigPath);
	//CStringA dataPathA(dataPath);
	//if (!SavePedalPlotData(result.energy, std::string(dataPathA)))
	//{
	//	AfxMessageBox(_T("Failed to save pedal plots"), MB_OK | MB_ICONWARNING);
	//}

	if (!m_thread_integratedMeasurement_running.load()) {
		ShellExecute(NULL, _T("open"), outputDir, NULL, NULL, SW_SHOWNORMAL);
	}
	 
}


void CbeamStabilizerDlg::PSHGRunPythonScript(CString folderPath)
{
	CString pythonExe = _T("C:\\Users\\admin\\AppData\\Local\\Programs\\Python\\Python313\\python.exe");
	CString script = _T("C:\\Xinyun\\projects\\beam_stabilizer\\src_proc\\pshg_processing.py");
	CString params;
	params.Format(_T("/S /C \"\"%s\" \"%s\" \"%s\"\""),
		(LPCTSTR)pythonExe,
		(LPCTSTR)script,
		(LPCTSTR)folderPath);
	ShellExecute(NULL, _T("open"), _T("cmd.exe"), params, NULL, SW_HIDE);
}


CString CbeamStabilizerDlg::PSHG_process_data(CString filepath, int state)
{
	// TODO: Add your control notification handler code here
	m_pageDataParams.OnBnClickedButton78();
	// 1. check file path
	if (filepath.IsEmpty())
	{
		AfxMessageBox(_T("Please select a .asc file first!"), MB_OK | MB_ICONWARNING);
		return L"";
	}

	if (_access(CT2A(filepath), 0) != 0)
	{
		CString msg;
		msg.Format(_T("file not exist\n%s"), filepath);
		AfxMessageBox(msg, MB_OK | MB_ICONERROR);
		return L"";
	}

	CString ext = PathFindExtension(filepath);
	if (ext.CompareNoCase(_T(".asc")) != 0)
	{
		CString msg;
		msg.Format(_T("file is not .asc form: \n%s"), filepath);
		AfxMessageBox(msg, MB_OK | MB_ICONERROR);
		return L"";
	}

	// 2. read .asc file
	std::vector<double> imgRaw;
	int width = 0, height = 0;

	CStringA ascPathA(filepath);
	if (!LoadAscFile(std::string(ascPathA), imgRaw, height, width)) // width, height
	{
		CString msg;
		msg.Format(_T("cannot read .asc file: \n%s"), filepath);
		AfxMessageBox(msg, MB_OK | MB_ICONERROR);
		return L"";
	}

	if (imgRaw.empty() || width <= 0 || height <= 0)
	{
		AfxMessageBox(_T("Invalid Image File"), MB_OK | MB_ICONERROR);
		return L"";
	}
	// 8. Output folder
	TCHAR output_drive[_MAX_DRIVE];
	TCHAR output_dir[_MAX_DIR];
	TCHAR output_fname[_MAX_FNAME];
	TCHAR output_ext[_MAX_EXT];
	_tsplitpath_s(filepath.GetString(), output_drive, _MAX_DRIVE, output_dir, _MAX_DIR, output_fname, _MAX_FNAME, output_ext, _MAX_EXT);

	CString outputDir;
	outputDir.Format(_T("%s%sbs_output"), output_drive, output_dir);

	// Create output folder
	if (!PathFileExists(outputDir))
	{
		if (!CreateDirectory(outputDir, NULL))
		{
			CString msg;
			msg.Format(_T("Cannot Create Output folder\n%s"), outputDir);
			AfxMessageBox(msg, MB_OK | MB_ICONERROR);
			return L"";
		}
	}
	if (state == 0) {
		// 4. Pre-processing
		std::vector<double> imgProcessed;
		PreprocessImage(imgRaw, imgProcessed, width, height, 3.0, m_dataParams.hot_spot_size, 1.2);
		// 5. Read ROI
		int left, right, top, bottom;
		PSHG_LoadBGROI();
		left = std::min(m_pSHGParams.background_ROI[0], m_pSHGParams.background_ROI[1]);
		right = std::max(m_pSHGParams.background_ROI[0], m_pSHGParams.background_ROI[1]);
		top = std::max(m_pSHGParams.background_ROI[2], m_pSHGParams.background_ROI[3]);
		bottom = std::min(m_pSHGParams.background_ROI[2], m_pSHGParams.background_ROI[3]);
		double bg = EstimateBackgroundMAD(
			imgProcessed,
			width,
			height,
			left,
			right,
			top,
			bottom,
			1,
			3);
		double signal = ComputeSignal(
			imgProcessed,
			width,
			height,
			left,
			right,
			top,
			bottom,
			bg * m_dataParams.noise_level);
		CString fname(output_fname);  // PXXAYY
		int posP = fname.Find(_T('P'));
		int posA = fname.Find(_T('A'));
		if (posP != -1 && posA != -1 && posA > posP)
		{
			CString strXX = fname.Mid(posP + 1, posA - posP - 1);
			CString strYY = fname.Mid(posA + 1);
			int XX = _ttoi(strXX);
			int YY = _ttoi(strYY);
			int N = abs(YY - XX);
			CString csvPath;
			csvPath.Format(_T("%s%sbs_output\\PSHG_%d.csv"), output_drive, output_dir, N);
			FILE* fp = nullptr;
			_tfopen_s(&fp, csvPath, _T("a+"));
			if (fp)
			{
				_ftprintf(fp, _T("%d, %.6f\n"), XX, signal);
				fclose(fp);
			}
		}
	}
	return outputDir;
}


void CbeamStabilizerDlg::PSHG_Extract_ROI(CString filepath)
{
	// TODO: Add your control notification handler code here
	// 1. check file path
	if (filepath.IsEmpty())
	{
		AfxMessageBox(_T("Please select a .asc file first!"), MB_OK | MB_ICONWARNING);
		return;
	}

	if (_access(CT2A(filepath), 0) != 0)
	{
		CString msg;
		msg.Format(_T("file not exist\n%s"), filepath);
		AfxMessageBox(msg, MB_OK | MB_ICONERROR);
		return;
	}

	CString ext = PathFindExtension(filepath);
	if (ext.CompareNoCase(_T(".asc")) != 0)
	{
		CString msg;
		msg.Format(_T("file is not .asc form: \n%s"), filepath);
		AfxMessageBox(msg, MB_OK | MB_ICONERROR);
		return;
	}

	// 2. read .asc file
	std::vector<double> imgRaw;
	int width = 0, height = 0;

	CStringA ascPathA(filepath);
	if (!LoadAscFile(std::string(ascPathA), imgRaw, width, height))
	{
		CString msg;
		msg.Format(_T("cannot read .asc file: \n%s"), filepath);
		AfxMessageBox(msg, MB_OK | MB_ICONERROR);
		return;
	}

	if (imgRaw.empty() || width <= 0 || height <= 0)
	{
		AfxMessageBox(_T("Invalid Image File"), MB_OK | MB_ICONERROR);
		return;
	}

	// 4. Pre-processing
	std::vector<double> imgProcessed;
	PreprocessImage(imgRaw, imgProcessed, width, height, 3.0, 10, 1.2);

	// 5. Read ROI
	int x1, y1, x2, y2;
	if (!CalibrateRoi(imgProcessed, width, height, x1, y1, x2, y2, true, "config\\PSHG_roi.txt"))
	{
		AfxMessageBox(_T("Calibration Failed or Cancelled"), MB_OK | MB_ICONERROR);
		return;
	}
}


void CbeamStabilizerDlg::OnBnClickedButton77() {
	process_data(m_file_path);
	return;
}

void CbeamStabilizerDlg::OnBnClickedButton78()
{
	CString exeDir = GetExeDir();
	CString plotfilePath = exeDir + _T("\\config\\plot_config.txt");
	savePlotConfigs(plotfilePath);
}

void CbeamStabilizerDlg::OnBnClickedButton71()
{
	// TODO: Add your control notification handler code here
	if (!m_shutter_isOpen) {
		SetDlgItemText(IDC_BUTTON71, _T("Open"));
		m_shutter_isOpen = true;
	}
	else {
		SetDlgItemText(IDC_BUTTON71, _T("Close"));
		m_shutter_isOpen = false;
	}
}

void CbeamStabilizerDlg::OnBnClickedButton70()
{
	// TODO: Add your control notification handler code here
	if (m_measureInfo.hardwareConnection[1]) {
		int ret = ToggleEnable(m_hSC10);
		if (ret == 0) {
			if (!m_shutter_isOpen) {

				SetDlgItemText(IDC_BUTTON71, _T("Open"));
				m_shutter_isOpen = true;
			}
			else {
				SetDlgItemText(IDC_BUTTON71, _T("Close"));
				m_shutter_isOpen = false;
			}
		}
		else {
			AfxMessageBox(L"Toggle Failed");
		}
		
	}
	else {
		AfxMessageBox(L"Please Connect to Shutter First!");
	}
	return;
}

void CbeamStabilizerDlg::OnBnClickedButton80()
{
	unsigned char buffer[2048] = { 0 };

	int count = List(buffer, sizeof(buffer));

	// TODO: Add your control notification handler code here
	if (m_measureInfo.hardwareConnection[1]) {
		Close(m_hSC10);
		m_hSC10 = -1;
		m_shutter_isConnected = false;
		SetDlgItemText(IDC_BUTTON80, _T("Connect"));
		m_measureInfo.hardwareConnection[1] = false;
		m_pageMeasureInfo.ListControlMode();
	}
	else {
		m_hSC10 = Open("COM5", 9600, 3);
		if (m_hSC10 >= 0) {
			SetDlgItemText(IDC_BUTTON80, _T("Disconnect"));
			m_shutter_isConnected = true;
			m_measureInfo.hardwareConnection[1] = true;
			m_pageMeasureInfo.ListControlMode();
		}
	}
	return;
}

void CbeamStabilizerDlg::OnBnClickedButton72()
{
	UpdateData(true);
	// TODO: Add your control notification handler code here
	if (m_shutter_isWaiting)
		return;
	if (!m_measureInfo.hardwareConnection[1])
		return;
	if (!m_shutter_isOpen) {
		int ret = ToggleEnable(m_hSC10);
		if (ret == 0) {
			SetDlgItemText(IDC_BUTTON71, _T("Open"));
			m_shutter_isOpen = true;
		}
	}
	if (m_shutter_enable_motor) {
		if (m_motor_isConnected) {
			OnBnClickedButton74();
		}
	}
	m_shutter_isWaiting = true;

	m_shutter_waitStartTick = GetTickCount();

	m_shutter_progress.SetRange(0, 100);
	m_shutter_progress.SetPos(0);

	SetTimer(20, 100, NULL);
}

void CbeamStabilizerDlg::OnBnClickedButton73()
{
	// TODO: Add your control notification handler code here
	if (!m_shutter_isWaiting)
		return;

	KillTimer(20);

	m_shutter_isWaiting = false;

	m_shutter_progress.SetPos(0);

}

void CbeamStabilizerDlg::OnBnClickedButton79()
{
	// TODO: Add your control notification handler code here
	if (m_motor_isConnected) {
		CloseHandle(m_rotation_motor_handle);
		m_rotation_motor_handle = INVALID_HANDLE_VALUE;
		m_motor_isConnected = false;
		SetDlgItemText(IDC_BUTTON79, L"Connect");
		m_measureInfo.hardwareConnection[2] = false;
		m_pageMeasureInfo.ListControlMode();
	}
	else {
		m_rotation_motor_handle = CreateFile(
			_T("COM4"),
			GENERIC_READ | GENERIC_WRITE,
			0,
			NULL,
			OPEN_EXISTING,
			0,
			NULL
		);

		if (m_rotation_motor_handle == INVALID_HANDLE_VALUE)
		{
			AfxMessageBox(_T("Failed to open COM4"));
			return;
		}

		DCB dcb = { 0 };
		dcb.DCBlength = sizeof(DCB);
		if (!GetCommState(m_rotation_motor_handle, &dcb))
		{
			AfxMessageBox(_T("Failed to Get Com State"));
			CloseHandle(m_rotation_motor_handle);
			return;
		}

		dcb.BaudRate = CBR_9600; // 9600
		dcb.ByteSize = 8;
		dcb.StopBits = ONESTOPBIT;
		dcb.Parity = NOPARITY;

		if (!SetCommState(m_rotation_motor_handle, &dcb))
		{
			AfxMessageBox(_T("Failed to Set Port State"));
			CloseHandle(m_rotation_motor_handle);
			return;
		}

		COMMTIMEOUTS timeouts = { 0 };
		timeouts.ReadIntervalTimeout = 50;
		timeouts.ReadTotalTimeoutConstant = 50;
		timeouts.ReadTotalTimeoutMultiplier = 10;
		timeouts.WriteTotalTimeoutConstant = 50;
		timeouts.WriteTotalTimeoutMultiplier = 10;

		SetCommTimeouts(m_rotation_motor_handle, &timeouts);

		m_motor_isConnected = true;

		SetDlgItemText(IDC_BUTTON79, L"Disconnect");
		m_measureInfo.hardwareConnection[2] = false;
		m_pageMeasureInfo.ListControlMode();
	}
	
}

void CbeamStabilizerDlg::OnBnClickedButton74()
{
	// TODO: Add your control notification handler code here
	if (!m_motor_isConnected) {
		return;
	}
	CString cmdA;
	cmdA.Format(_T("/1m%dh0j%dV%dL%dP9000000000R\r"),
				m_LINMotorParams.running_current,
				m_LINMotorParams.step_size,
				m_LINMotorParams.velocity,
				m_LINMotorParams.acceleration);
	CStringA cmd(cmdA);
	DWORD dwWritten = 0;

	if (!WriteFile(
		m_rotation_motor_handle,
		cmd.GetString(),
		cmd.GetLength(),
		&dwWritten,
		NULL
	))
	{
		AfxMessageBox(_T("Failed to Send Command"));
	}
	return;
}

void CbeamStabilizerDlg::OnBnClickedButton75()
{
	// TODO: Add your control notification handler code here
	if (!m_motor_isConnected) {
		return;
	}
	CStringA cmd = "/1T\r";
	DWORD dwWritten = 0;



	if (!WriteFile(
		m_rotation_motor_handle,
		cmd.GetString(),
		cmd.GetLength(),
		&dwWritten,
		NULL
	))
	{
		AfxMessageBox(_T("Failed to Send Command"));
	}
	return;
}




void CbeamStabilizerDlg::OnBnClickedButton84()
{
	// TODO: Add your control notification handler code here
	if (!m_measureInfo.hardwareConnection[0]) {
		return;
	}
	if (SetExposureTime(0.01) != DRV_SUCCESS) {
		AfxMessageBox(L"Failed to set Exposure time");
	}
	if (SetEMCCDGain(0) != DRV_SUCCESS) {
		AfxMessageBox(L"Failed to set EM Gain");
	}
	if (SetPreAmpGain(0) != DRV_SUCCESS) {
		AfxMessageBox(L"Failed to set Pre Amplifier");
	}
	StartAcquisition();
	AbortAcquisition();
	return;
}


void CbeamStabilizerDlg::OnBnClickedButton85()
{
	// TODO: Add your control notification handler code here
	m_pPageLINMotorParams = new CLINMotorParams();
	m_pPageLINMotorParams->m_pLINMotorParams = &m_LINMotorParams;
	m_pPageLINMotorParams->Create(IDD_CLINPARAMS);
	m_pPageLINMotorParams->ShowWindow(SW_SHOW);
	m_pPageLINMotorParams->InitializeLinMotorParams();

	
}

void CbeamStabilizerDlg::OnBnClickedButton86()
{
	// TODO: Add your control notification handler code here
	if (!m_motor_isConnected) {
		return;
	}
	CString cmdA;
	cmdA.Format(_T("/1m%dh0j%dV%dL%dP%dR\r"),
		m_LINMotorParams.running_current,
		m_LINMotorParams.step_size,
		m_LINMotorParams.velocity,
		m_LINMotorParams.acceleration,
		m_LINMotorParams.step_length);
	CStringA cmd(cmdA);
	DWORD dwWritten = 0;



	if (!WriteFile(
		m_rotation_motor_handle,
		cmd.GetString(),
		cmd.GetLength(),
		&dwWritten,
		NULL
	))
	{
		AfxMessageBox(_T("Failed to Send Command"));
	}
	return;
}

void CbeamStabilizerDlg::OnBnClickedButton20()
{
	// TODO: Add your control notification handler code here
	UpdateData(TRUE);
	m_beamStabilizerParams.page_selected = 0;
	m_pPageBeamStabilizerParams = new CBeamStabilizerParams();
	m_pPageBeamStabilizerParams->m_pBeamStabilizerParams = &m_beamStabilizerParams;
	m_pPageBeamStabilizerParams->Create(IDD_CBEAMSTABILIZERPARAMS);
	m_pPageBeamStabilizerParams->ShowWindow(SW_SHOW);
	m_pPageBeamStabilizerParams->InitializeStabilizerParamsPage();
}


/*
* We need:
* 1. 2 test buttons for read serial numbers and acquire a photo to select the captured area;
* 2. A config setting panel for set the angle binning.
* 3. A home button to set the zero;
* 4. A start button to start the thread
*/

// read serial numbers
void CbeamStabilizerDlg::OnBnClickedButton2()
{

	if (!DCTLI_GetDeviceList)
	{
		AfxMessageBox(_T("Function not loaded"));
		return;
	}

	SAFEARRAY* psa = nullptr;

	short ret = DCTLI_GetDeviceList(&psa);

	if (ret != 0 || psa == nullptr)
	{
		AfxMessageBox(_T("GetDeviceList failed"));
		return;
	}

	// Release SAFEARRAY
	LONG lBound = 0, uBound = 0;
	SafeArrayGetLBound(psa, 1, &lBound);
	SafeArrayGetUBound(psa, 1, &uBound);

	CString msg;

	for (LONG i = lBound; i <= uBound; i++)
	{
		BSTR bstr = nullptr;

		SafeArrayGetElement(psa, &i, &bstr);

		if (bstr)
		{
			msg += CString(bstr);
			msg += _T("\r\n");

			SysFreeString(bstr); // Release BSTR
		}
	}

	SafeArrayDestroy(psa); // Release SAFEARRAY

	AfxMessageBox(msg);

}
void CbeamStabilizerDlg::PSHG_LoadAndorROI() {
	std::ifstream file("config\\PSHG_roi.txt");
	if (!file.is_open())
		return;

	int x1, y1, x2, y2;
	char comma;

	if (!(file >> x1 >> comma >> y1))
		return;

	if (!(file >> x2 >> comma >> y2))
		return;

	file.close();
	m_andorParams.roi[0] = std::min(x1, x2);
	m_andorParams.roi[1] = std::max(x1, x2);
	m_andorParams.roi[2] = std::min(y1, y2);
	m_andorParams.roi[3] = std::max(y1, y2);
}


void CbeamStabilizerDlg::PSHG_LoadBGROI() {
	std::ifstream file("config\\PSHG_roiB.txt");
	if (!file.is_open())
		return;

	int x1, y1, x2, y2;
	char comma;

	if (!(file >> x1 >> comma >> y1))
		return;

	if (!(file >> x2 >> comma >> y2))
		return;

	file.close();
	m_pSHGParams.background_ROI[0] = std::min(x1, x2);
	m_pSHGParams.background_ROI[1] = std::max(x1, x2);
	m_pSHGParams.background_ROI[2] = std::min(y1, y2);
	m_pSHGParams.background_ROI[3] = std::max(y1, y2);
}

// capture image for selecting the area
void CbeamStabilizerDlg::OnBnClickedButton4()
{
	m_pageAndorParams.SaveAndorConfigsToFile();
	if (m_andorParams.roi_mode == 0) {
		if (m_measureInfo.hardwareConnection[0]) {
			m_andor_isSettingROI = true;
			OnBnClickedButton35();
			while (m_andor_inAcquisition.load()) {
				DWORD result = MsgWaitForMultipleObjects(
					0,              // 不等内核对象
					NULL,
					FALSE,
					200,             // 等200ms
					QS_ALLINPUT     // 监听所有UI消息
				);

				if (result == WAIT_OBJECT_0)
				{
					MSG msg;
					while (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE))
					{
						TranslateMessage(&msg);
						DispatchMessage(&msg);
					}
				}
			}
		}
		else {
			AfxMessageBox(L"Please connect to Andor");
			return;
		}
	}
	else {
		CFileDialog dlg(
			TRUE,                   // 
			_T("asc"),              // 
			NULL,
			OFN_HIDEREADONLY | OFN_FILEMUSTEXIST,
			_T("ASC Files (*.asc)|*.asc|All Files (*.*)|*.*||")
		);
		CString strPath;
		if (dlg.DoModal() == IDOK)
		{
			strPath = dlg.GetPathName();
		}
		PSHG_Extract_ROI(strPath);
	}
	PSHG_LoadAndorROI();

	int left = std::min(m_andorParams.roi[0], m_andorParams.roi[1]);
	int right = std::max(m_andorParams.roi[0], m_andorParams.roi[1]);
	int bottom = std::min(m_andorParams.roi[2], m_andorParams.roi[3]);
	int top = std::max(m_andorParams.roi[2], m_andorParams.roi[3]);



	int hbin = 1 << (m_andorParams.binning);
	int vbin = 1 << (m_andorParams.binning);

	int hsize = (right - left + 1) / hbin;
	int vsize = (top - bottom + 1) / vbin;

	int hmargin = right - left + 1 - hsize * hbin;
	int vmargin = top - bottom + 1 - vsize * vbin;

	if ((hmargin % 2) == 0) {
		left += hmargin / 2;
		right -= hmargin / 2;
	}
	else {
		left += hmargin / 2;
		right -= hmargin / 2 + 1;
	}

	if ((vmargin % 2) == 0) {
		bottom += vmargin / 2;
		top -= vmargin / 2;
	}
	else {
		bottom += vmargin / 2;
		top -= vmargin / 2 + 1;
	}
	CString msg;
	//msg.Format(L"%d, %d, %d, %d, %d", m_andorParams.binning, hmargin, vmargin, hmargin / 2, vmargin / 2);
	//AfxMessageBox(msg);


	int hstart = left + 1;
	int hend = right + 1;
	int vstart = bottom + 1;
	int vend = top + 1;

	//msg.Format(L"%d, %d, %d, %d", hstart, hend, vstart, vend);
	//AfxMessageBox(msg);


	if (SetImage(hbin, vbin, hstart, hend, vstart, vend) != DRV_SUCCESS) {
		AfxMessageBox(L"Failed to set ROI");
		return;
	}


	
}

void CbeamStabilizerDlg::OnBnClickedButton5()
{
	// TODO: Add your control notification handler code here
	if (!m_dcConnected && !m_tdcConnected) {
		if (!m_dcConnected) {
			if (CC_Open(m_dcSerial) != 0) {
				AfxMessageBox(L"Failed to connect to KCube DC Motor");

			}
			else {
				CC_StartPolling(m_dcSerial, 200);
				m_dcConnected = true;
			}
		}
		if (!m_tdcConnected) {
			if (TCC_Open(m_tdcSerial) != 0) {
				AfxMessageBox(L"Failed to connect to TCube DC Motor");
			}
			else {
				TCC_StartPolling(m_tdcSerial, 200);
				m_tdcConnected = true;
			}
		}
		if (m_dcConnected && m_tdcConnected) {
			SetDlgItemText(IDC_BUTTON5, L"disconnect");
			m_measureInfo.hardwareConnection[3] = true;
			m_pageMeasureInfo.ListControlMode();
		}
		else if (m_dcConnected) {
			SetDlgItemText(IDC_BUTTON5, L"disconnect DC");
		}
		else if (m_tdcConnected) {
			SetDlgItemText(IDC_BUTTON5, L"disconnect TDC");
		}
	}
	else {
		if (m_dcConnected) {
			CC_Close(m_dcSerial); 
			m_dcConnected= false;
		}
		if (m_tdcConnected) {
			TCC_Close(m_tdcSerial);
			m_tdcConnected = false;
		}
		if (!m_dcConnected && !m_tdcConnected) {
			SetDlgItemText(IDC_BUTTON5, L"connect");
			m_measureInfo.hardwareConnection[3] = false;
			m_pageMeasureInfo.ListControlMode();
		}
	}
	return;
}


void CbeamStabilizerDlg::PSHG_GetCurrentPositions(int& dcPos, int& stPos) {
	if (m_dcConnected) {
		while (true)
		{
			CC_RequestStatusBits(m_dcSerial);   
			DWORD status = CC_GetStatusBits(m_dcSerial);

			int movingCW = status & 0x10;
			int movingCCW = status & 0x20;

			if (!movingCW && !movingCCW)
				break;

			::Sleep(200);
		}
		dcPos = CC_GetPosition(m_dcSerial);
	}
	if (m_tdcConnected) {
		while (true)
		{
			TCC_RequestStatusBits(m_tdcSerial);
			DWORD status = TCC_GetStatusBits(m_tdcSerial);
			bool movingCW = status & 0x10;
			bool movingCCW = status & 0x20;

			if (!movingCW && !movingCCW)
				break;

			::Sleep(200);
		}
		stPos = TCC_GetPosition(m_tdcSerial);
	}
}

void CbeamStabilizerDlg::OnBnClickedButton6()
{
	// TODO: Add your control notification handler code here
	UpdateData(TRUE);
	if (m_dcConnected && (m_tdcConnected)) {
		m_pSHGParams.currPositions[0] = 0;
		m_pSHGParams.currPositions[1] = 0;
		m_pSHGParams.tempPositions[0] = 0;
		m_pSHGParams.tempPositions[1] = 0;
		m_pagePSHGParams.updatePosition();
		PSHG_GetCurrentPositions(m_pSHGParams.absPositions[0], m_pSHGParams.absPositions[1]);
		m_pshg_setHomed = true;
		m_measureInfo.softwareConnection[4] = true;
		m_measureInfo.softwareConnection[5] = true;
		m_pageMeasureInfo.ListControlMode();
	}
	
}

void CbeamStabilizerDlg::OnBnClickedButton90()
{
	// TODO: Add your control notification handler code here
	UpdateData(TRUE);
	
	if(m_dcConnected) {
		CC_MoveToPosition(m_dcSerial, m_pSHGParams.absPositions[0]);
		
		m_pSHGParams.currPositions[0] = 0;
		m_pSHGParams.tempPositions[0] = 0;
	}
	else {
		AfxMessageBox(L"Please Connect to DC devices First");
		return;
	}
	if (m_tdcConnected) {
		TCC_MoveToPosition(m_tdcSerial, m_pSHGParams.absPositions[1]);
		m_pSHGParams.currPositions[1] = 0;
		m_pSHGParams.tempPositions[0] = 0;
	}
	else {
		AfxMessageBox(L"Please Connect to TDC devices First");
		return;
	}
	m_pagePSHGParams.updateStatus(1);
	
	Sleep(1000);
	SetTimer(3, 200, NULL);
	
	m_pagePSHGParams.updatePosition();
	m_pagePSHGParams.saveConfigs();
	
	m_measureInfo.softwareConnection[5] = true;
	m_pageMeasureInfo.ListControlMode();
}

void CbeamStabilizerDlg::OnBnClickedButton91()
{
	// TODO: Add your control notification handler code here
	
	m_pagePSHGParams.saveConfigs();
	m_pagePSHGParams.updateStatus(1);
	int index = m_pSHGParams.pol_ana_index[0];
	m_pSHGParams.currPositions[index] = m_pSHGParams.tempPositions[index];
	if (index == 0) {
		if (m_dcConnected) {
			CC_MoveToPosition(m_dcSerial, m_pSHGParams.currPositions[index] + m_pSHGParams.absPositions[index]);
		}
		else {
			AfxMessageBox(L"Please Connect to DC devices First");
			return;
		}
	}
	else {
		if (m_tdcConnected) {
			TCC_MoveToPosition(m_tdcSerial, (int) (m_pSHGParams.currPositions[index] + m_pSHGParams.absPositions[index]));
		}
		else {
			AfxMessageBox(L"Please Connect to TDC devices First");
			return;
		}
	}
	SetTimer(3, 100, NULL);

	return;
}

void CbeamStabilizerDlg::OnBnClickedButton92()
{
	// TODO: Add your control notification handler code here
	m_pagePSHGParams.saveConfigs();
	m_pagePSHGParams.updateStatus(1);
	m_measureInfo.softwareConnection[5] = false;
	m_pageMeasureInfo.ListControlMode();
	int index = m_pSHGParams.pol_ana_index[1];
	m_pSHGParams.currPositions[index] = m_pSHGParams.tempPositions[index];
	if (index == 0) {
		if (m_dcConnected) {
			CC_MoveToPosition(m_dcSerial, m_pSHGParams.currPositions[index] + m_pSHGParams.absPositions[index]);
		}
		else {
			AfxMessageBox(L"Please Connect to devices First");
			return;
		}
	}
	else {
		if (m_tdcConnected) {
			TCC_MoveToPosition(m_tdcSerial, (m_pSHGParams.currPositions[index] + m_pSHGParams.absPositions[index]));
		}
		else {
			AfxMessageBox(L"Please Connect to devices First");
			return;
		}
	}
	SetTimer(3, 100, NULL);
	return;
}

void CbeamStabilizerDlg::OnBnClickedButton7()
{

	////// TODO: Add your control notification handler code here
	//initialize_coding();
	//CString str;
	//int index2 = sizeof(m_number_coding) / sizeof(m_number_coding[0]);
	////str.Format(L"%d, %d, %d, %d", m_number_coding[3].load(), m_number_coding[4].load(), m_number_coding[5].load(), m_number_coding[6].load());
	//str.Format(L"%d", index2);
	//AfxMessageBox(str);
	////
	//while (true) {
	//	
	//	str.Format(L"Number: %d, %d, %d, %d", m_number_coding[0].load(), m_number_coding[2].load(), m_number_coding[5].load(), m_number_coding[2].load());
	//	AfxMessageBox(str);
	//	str.Format(L"Max: %d, %d, %d, %d", m_max_number_coding[0], m_max_number_coding[2], m_max_number_coding[5], m_max_number_coding[2]);
	//	AfxMessageBox(str);
	//	int type = m_measureInfo.pump_type;
	//	float start = m_pumpParams.starts[type];
	//	float end = m_pumpParams.ends[type];
	//	float max = std::max(start, end);
	//	float min = std::min(start, end);
	//	float nextAngle;
	//	int nextStep;
	//	if (type == 0) {
	//		if (max > m_pumpParams.meas_powers[0]) {
	//			max = m_pumpParams.meas_powers[0];
	//		}
	//		if (min < m_pumpParams.meas_powers[0]) {
	//			min = m_pumpParams.meas_powers[0];
	//		}
	//		// P = (a-b) sin^2 (x - meas_angle[1]) + b (from b to a, a > b)
	//		float nextPower = ((end - start) / m_pumpParams.binning[0] * m_number_coding[m_coding_index[6]] + start - m_pumpParams.meas_powers[1]) / (m_pumpParams.meas_powers[0] - m_pumpParams.meas_powers[1]);
	//		nextPower = std::min(nextPower, (float)1);
	//		nextPower = std::max(nextPower, (float)0);
	//		nextAngle = std::asin(std::sqrt(nextPower)) * 180 / 3.14159265;
	//		nextStep = (nextAngle + m_pumpParams.meas_angles[1]) * m_pumpParams.real_to_step + m_pumpParams.absPosition[0];
	//	}
	//	else {
	//		if (m_pumpParams.enable_full_round) {
	//			nextAngle = 360 / m_pumpParams.binning[1] * m_number_coding[m_coding_index[6]] + start;
	//		}
	//		else {
	//			nextAngle = (end - start) / m_pumpParams.binning[1] * m_number_coding[m_coding_index[6]] + start;
	//		}
	//		nextStep = nextAngle * m_pumpParams.real_to_step + m_pumpParams.absPosition[1];
	//	}
	//	str.Format(L"%f, %d", nextAngle, nextStep);
	//	int index = integrationMeasurement_coding_addOne();
	//	str.Format(L"%d", index);
	//	AfxMessageBox(str);
	//	if (index == -1) {
	//		return;
	//	}
	//	index += 1;
	//	while (index < index2) {
	//		str.Format(L"%d", index);
	//		AfxMessageBox(str);
	//		index += 1;
	//	}
	//}



	if (!CheckState(1)) {
		AfxMessageBox(L"Please check device connection!");
		return;
	}
	if (m_thread_integratedMeasurement_running.load()) {
		return;
	}
	UpdateData(TRUE);
	ResetEvent(m_hBatchStopEvent);
	
	if (m_andorParams.enable_preview) {
		AfxMessageBox(L"Please disable Preview!");
		return;
	}
	if (m_andor_follow_stabilizer && !m_perf_running.load()) {
		AfxMessageBox(L"Please start beam stabilizer first (or disable follow_stabilizer).");
		return;
	}

	std::array<int, 7> order;
	for (int i = 0; i < 7; ++i) order[i] = (int)m_orderList.GetItemData(i);
	CString err;
	if (!ApplyScanOrder(order, err)) {
		AfxMessageBox(err);      // 用户点击开始时弹框没问题；Agent 走的是另一条路径
		FillOrderList();         // 把列表恢复成当前有效的顺序
		return;
	}
	m_orderList.EnableWindow(FALSE);   // 运行中锁住列表

	OnAgentBatchStarted();
	if (m_measureInfo.loop) {
		m_loop_enabled = true;
	}
	if (m_measureInfo.temp_dep) {
		m_current_temperature = m_montanaParams.current_temperature;
	}
	m_thread_integratedMeasurement_running = true;
	m_thread_integratedMeasurement = std::thread(&CbeamStabilizerDlg::ThreadFunc_intergratedMeasurement, this);
	SetDlgItemText(IDC_BUTTON7, L"Measurement Started");
	CTime now = CTime::GetCurrentTime();
	m_expDate.Format(_T("%04d%02d%02d_"),
		now.GetYear(), now.GetMonth(), now.GetDay());
	m_expTime.Format(_T("%02d%02d%02d"),
		now.GetHour(), now.GetMinute(), now.GetSecond());
	
	m_inBatchMeas = true;
}


void CbeamStabilizerDlg::SaveAndorParams(CString filePath) {
	CString filePath2 = filePath + _T("\\AndorConfig.txt");

	CStdioFile file;

	if (file.Open(filePath2,
		CFile::modeCreate | CFile::modeWrite | CFile::typeText))
	{
		CString content;
		content.Format(_T("acquisition_time=%f\nbinning=%d\nEMGain=%d\nPreAmplifierGain=%d"),
			m_andorParams.exposure_time,
			1 << m_andorParams.binning,
			m_andorParams.EMGain,
			m_andorParams.pre_amplifier_gain + 1);
		file.WriteString(content);
		file.Close();
	}
}

void CbeamStabilizerDlg::SavePSHGParams(CString filePath) {
	CString filePath2 = filePath + _T("\\PSHGConfig.txt");

	CStdioFile file;

	if (file.Open(filePath2,
		CFile::modeCreate | CFile::modeWrite | CFile::typeText))
	{
		CString content;
		content.Format(_T("AndorROI_left=%d\nAndorROI_right=%d\nAndorROI_bottom=%d\nAndorROI_top=%d\nBackgroundROI_left=%d\nBackgroundROI_right=%d\nBackgroundROI_bottom=%d\nBackgroundROI_top=%d\nNoise_level=%f\nHot_spot_size=%d\nIteration=%d\nWavelength=%f\nThreshold=%f\nPower=%f\nTemperature=%f"),
			m_andorParams.roi[0],
			m_andorParams.roi[1],
			m_andorParams.roi[2],
			m_andorParams.roi[3],
			m_pSHGParams.background_ROI[0],
			m_pSHGParams.background_ROI[1],
			m_pSHGParams.background_ROI[2],
			m_pSHGParams.background_ROI[3],
			m_dataParams.noise_level,
			m_dataParams.hot_spot_size,
			m_pSHGParams.average_iteration,
			m_measureInfo.wavelength,
			m_dataParams.hotspot_threshold,
			m_measureInfo.power,
			m_measureInfo.temperature);
		file.WriteString(content);
		file.Close();
	}
}


void CbeamStabilizerDlg::OnBnClickedButton93()
{
	// TODO: Add your control notification handler code here
	CString folderPath;
	CFolderPickerDialog dlg(
		NULL,
		OFN_FILEMUSTEXIST,
		this,
		0
	);

	if (dlg.DoModal() == IDOK)
	{
		folderPath = dlg.GetPathName();
	}
	else
	{
		return; // 用户取消
	}
	CString bsOutputPath = folderPath + _T("\\bs_output\\*.csv");

	CString openPath = folderPath + _T("\\bs_output");
	SaveAndorParams(openPath);
	SavePSHGParams(openPath);
	PSHGRunPythonScript(folderPath);

}

void CbeamStabilizerDlg::OnBnClickedButton25()
{
	// TODO: Add your control notification handler code here
	UpdateData(TRUE);
	m_beamStabilizerParams.page_selected = 1;
	m_pPageBeamStabilizerParams = new CBeamStabilizerParams();
	m_pPageBeamStabilizerParams->m_pBeamStabilizerParams = &m_beamStabilizerParams;
	m_pPageBeamStabilizerParams->Create(IDD_CBEAMSTABILIZERPARAMS);
	m_pPageBeamStabilizerParams->ShowWindow(SW_SHOW);
	m_pPageBeamStabilizerParams->InitializeStabilizerParamsPage();
}

void CbeamStabilizerDlg::OnBnClickedButton9()
{
	// TODO: Add your control notification handler code here
	UpdateData(TRUE);
	int bs_index = 0;
	int ap_index = 1;
	if (bs_index == 0) {
		if (ap_index == 0) {
			StartThreads_Ang();
		}
		else {
			StartThreads_Pos();
		}
	}
}

void CbeamStabilizerDlg::OnBnClickedButton19()
{
	// TODO: Add your control notification handler code here
	UpdateData(TRUE);
	int bs_index = 0;
	int ap_index = 1;
	if (bs_index == 0) {
		if (ap_index == 0) {
			StopThreads_Ang();
		}
		else {
			StopThreads_Pos();
		}
	}
}

void CbeamStabilizerDlg::OnBnClickedButton24()
{
	// TODO: Add your control notification handler code here
	// Test Mapping Relation
	// TODO: Add your control notification handler code here
	UpdateData(TRUE);
	int index = m_bspart.GetCurSel();
	int bs_index = 0;
	int ap_index = 1;
	// index / 2-> bs_index; index % 2 -> ang / pos
	CString text;

	if (bs_index == 0) {
		text = m_bs1_KIM_serial;
	}
	else {
		text = m_bs2_KIM_serial;
	}


	if (!m_pos_running)
	{
		StartThreads_Pos();
	}
	if (!m_ang_running)
	{
		StartThreads_Ang();
	}

	waitseconds(5);
	// test ang x axis
	// meassurement
	int n_start_angx = m_ang_cnts;
	double pos_start_angx = m_ang_circlex_avg;
	int n_start_posx = m_pos_cnts;
	double pos_start_posx = m_pos_circlex_avg;
	waitseconds(m_test_time); // about 10x points
	int n_end_angx = m_ang_cnts;
	double pos_end_angx = m_ang_circlex_avg;
	int n_end_posx = m_pos_cnts;
	double pos_end_posx = m_pos_circlex_avg;

	double meas_angx_st = (pos_end_angx * n_end_angx - pos_start_angx * n_start_angx) / (n_end_angx - n_start_angx);
	double meas_posx_st = (pos_end_posx * n_end_posx - pos_start_posx * n_start_posx) / (n_end_posx - n_start_posx);

	//CString msg;
	//msg.Format(L"Positions: %.1f, %.1f", meas_angx_st, meas_posx_st);
	//AfxMessageBox(msg);

	if (m_connected)
	{
		KIM_MoveRelative(CT2A(text), (KIM_Channels)GetChannels(2 * ap_index, bs_index), m_test_length);
		waitseconds(8);
	}

	waitseconds(5);

	int n_start_angx_ed = m_ang_cnts;
	double pos_start_angx_ed = m_ang_circlex_avg;
	int n_start_posx_ed = m_pos_cnts;
	double pos_start_posx_ed = m_pos_circlex_avg;
	waitseconds(m_test_time); // about 10x points
	int n_end_angx_ed = m_ang_cnts;
	double pos_end_angx_ed = m_ang_circlex_avg;
	int n_end_posx_ed = m_pos_cnts;
	double pos_end_posx_ed = m_pos_circlex_avg;

	double meas_angx_ed = (pos_end_angx_ed * n_end_angx_ed - pos_start_angx_ed * n_start_angx_ed) / (n_end_angx_ed - n_start_angx_ed);
	double meas_posx_ed = (pos_end_posx_ed * n_end_posx_ed - pos_start_posx_ed * n_start_posx_ed) / (n_end_posx_ed - n_start_posx_ed);

	double diff_angx = meas_angx_ed - meas_angx_st;
	double diff_posx = meas_posx_ed - meas_posx_st;
	int x_index8 = 2 * ap_index + bs_index * 4;
	int x_index16 = x_index8 * 2;
	m_beamStabilizerParams.angle_by_def[x_index8] = std::atan2(diff_posx, diff_angx);// get angle of x
	m_beamStabilizerParams.stp_to_px[x_index16] = std::hypot(diff_posx, diff_angx) / m_test_length;


	if (m_connected)
	{
		KIM_MoveRelative(CT2A(text), (KIM_Channels)GetChannels(2 * ap_index, bs_index), -m_test_length);
		waitseconds(8);
	}

	int n_start_angx_ed2 = m_ang_cnts;
	double pos_start_angx_ed2 = m_ang_circlex_avg;
	int n_start_posx_ed2 = m_pos_cnts;
	double pos_start_posx_ed2 = m_pos_circlex_avg;
	waitseconds(m_test_time); // about 10x points
	int n_end_angx_ed2 = m_ang_cnts;
	double pos_end_angx_ed2 = m_ang_circlex_avg;
	int n_end_posx_ed2 = m_pos_cnts;
	double pos_end_posx_ed2 = m_pos_circlex_avg;

	double meas_angx_ed2 = (pos_end_angx_ed2 * n_end_angx_ed2 - pos_start_angx_ed2 * n_start_angx_ed2) / (n_end_angx_ed2 - n_start_angx_ed2);
	double meas_posx_ed2 = (pos_end_posx_ed2 * n_end_posx_ed2 - pos_start_posx_ed2 * n_start_posx_ed2) / (n_end_posx_ed2 - n_start_posx_ed2);

	double diff_angx2 = meas_angx_ed2 - meas_angx_ed;
	double diff_posx2 = meas_posx_ed2 - meas_posx_ed;

	m_beamStabilizerParams.stp_to_px[x_index16 + 1] = std::hypot(diff_posx2, diff_angx2) / m_test_length;

	BOOL test = FALSE;
	if (!test)
	{
		// test ang y axis
	// meassurement
		int n_start_angy = m_ang_cnts;
		double pos_start_angy = m_ang_circley_avg;
		int n_start_posy = m_pos_cnts;
		double pos_start_posy = m_pos_circley_avg;
		waitseconds(m_test_time); // about 10x points
		int n_end_angy = m_ang_cnts;
		double pos_end_angy = m_ang_circley_avg;
		int n_end_posy = m_pos_cnts;
		double pos_end_posy = m_pos_circley_avg;

		double meas_angy_st = (pos_end_angy * n_end_angy - pos_start_angy * n_start_angy) / (n_end_angy - n_start_angy);
		double meas_posy_st = (pos_end_posy * n_end_posy - pos_start_posy * n_start_posy) / (n_end_posy - n_start_posy);

		if (m_connected)
		{
			KIM_MoveRelative(CT2A(text), (KIM_Channels)GetChannels(1 + 2 * ap_index, bs_index), m_test_length);
			waitseconds(8);
		}

		waitseconds(5);

		int n_start_angy_ed = m_ang_cnts;
		double pos_start_angy_ed = m_ang_circley_avg;
		int n_start_posy_ed = m_pos_cnts;
		double pos_start_posy_ed = m_pos_circley_avg;
		waitseconds(m_test_time); // about 10x points
		int n_end_angy_ed = m_ang_cnts;
		double pos_end_angy_ed = m_ang_circley_avg;
		int n_end_posy_ed = m_pos_cnts;
		double pos_end_posy_ed = m_pos_circley_avg;

		double meas_angy_ed = (pos_end_angy_ed * n_end_angy_ed - pos_start_angy_ed * n_start_angy_ed) / (n_end_angy_ed - n_start_angy_ed);
		double meas_posy_ed = (pos_end_posy_ed * n_end_posy_ed - pos_start_posy_ed * n_start_posy_ed) / (n_end_posy_ed - n_start_posy_ed);

		double diff_angy = meas_angy_ed - meas_angy_st;
		double diff_posy = meas_posy_ed - meas_posy_st;

		int y_index8 = 1 + 2 * ap_index + bs_index * 4;
		int y_index16 = x_index8 * 2;

		m_beamStabilizerParams.angle_by_def[y_index8] = std::atan2(diff_posy, diff_angy);// get angle of y
		m_beamStabilizerParams.stp_to_px[y_index16] = std::hypot(diff_posy, diff_angy) / m_test_length;


		if (m_connected)
		{
			KIM_MoveRelative(CT2A(text), (KIM_Channels)GetChannels(1 + 2 * ap_index, bs_index), -m_test_length);
			waitseconds(8);
		}

		int n_start_angy_ed2 = m_ang_cnts;
		double pos_start_angy_ed2 = m_ang_circley_avg;
		int n_start_posy_ed2 = m_pos_cnts;
		double pos_start_posy_ed2 = m_pos_circley_avg;
		waitseconds(m_test_time); // about 10x points
		int n_end_angy_ed2 = m_ang_cnts;
		double pos_end_angy_ed2 = m_ang_circley_avg;
		int n_end_posy_ed2 = m_pos_cnts;
		double pos_end_posy_ed2 = m_pos_circley_avg;

		double meas_angy_ed2 = (pos_end_angy_ed2 * n_end_angy_ed2 - pos_start_angy_ed2 * n_start_angy_ed2) / (n_end_angy_ed2 - n_start_angy_ed2);
		double meas_posy_ed2 = (pos_end_posy_ed2 * n_end_posy_ed2 - pos_start_posy_ed2 * n_start_posy_ed2) / (n_end_posy_ed2 - n_start_posy_ed2);

		double diff_angy2 = meas_angy_ed2 - meas_angy_ed;
		double diff_posy2 = meas_posy_ed2 - meas_posy_ed;

		m_beamStabilizerParams.stp_to_px[y_index16 + 1] = std::hypot(diff_posy2, diff_angy2) / m_test_length;
	}
	AfxMessageBox(L"Test Accomplished");
	save_config();
}

void CbeamStabilizerDlg::OnBnClickedButton26()
{
	// TODO: Add your control notification handler code here
	if (!m_connected)
	{
		AfxMessageBox(L"Please connect to device first!");
	}
	else
	{

		//m_kim101_serial_list.GetWindowText(text);

		//CT2A conv(m_bs1_KIM_serial);       // CString → ANSI
		//char* serial = conv;  // ANSI -> char*
		////short ok = KIM_Open(serial);

		UpdateData(TRUE);
		CString serial_cs;

		serial_cs = m_bs1_KIM_serial;
		CT2A conv(serial_cs);
		char* serial = conv;

		auto SetOneChannel = [&](int index, int voltage, int freq)
			{
				int ch = GetChannels(index, 0);   // 0: angx, 1:angy, 2:posx, 3:posy
				if (ch <= 0)
					return;

				__int16 maxVoltage = (__int16)voltage;   //
				__int32 stepRate = (__int32)freq;      //
				__int32 stepAcceleration = stepRate * 10;     // 

				short err = KIM_SetDriveOPParameters(
					serial,
					(KIM_Channels)ch,
					maxVoltage,
					stepRate,
					stepAcceleration
				);

				if (err != 0)
				{
					CString msg;
					msg.Format(L"Failed to set params to channel %d, error code = %d", ch, err);
					AfxMessageBox(msg);
				}
			};


		//AfxMessageBox(serial_cs);
		m_btn_angx_pos.SetParameters(serial_cs, m_connected, m_beamStabilizerParams.axis_series[0], 1);
		m_btn_angx_neg.SetParameters(serial_cs, m_connected, m_beamStabilizerParams.axis_series[0], -1);
		m_btn_angy_pos.SetParameters(serial_cs, m_connected, m_beamStabilizerParams.axis_series[1], 1);
		m_btn_angy_neg.SetParameters(serial_cs, m_connected, m_beamStabilizerParams.axis_series[1], -1);
		m_btn_posx_pos.SetParameters(serial_cs, m_connected, m_beamStabilizerParams.axis_series[2], 1);
		m_btn_posx_neg.SetParameters(serial_cs, m_connected, m_beamStabilizerParams.axis_series[2], -1);
		m_btn_posy_pos.SetParameters(serial_cs, m_connected, m_beamStabilizerParams.axis_series[3], 1);
		m_btn_posy_neg.SetParameters(serial_cs, m_connected, m_beamStabilizerParams.axis_series[3], -1);
		// 0: angx, 1: angy, 2: posx, 3: posy
		SetOneChannel(0, m_beamStabilizerParams.axis_voltages[0], m_beamStabilizerParams.axis_frequencies[0]);
		SetOneChannel(1, m_beamStabilizerParams.axis_voltages[1], m_beamStabilizerParams.axis_frequencies[1]);
		SetOneChannel(2, m_beamStabilizerParams.axis_voltages[2], m_beamStabilizerParams.axis_frequencies[2]);
		SetOneChannel(3, m_beamStabilizerParams.axis_voltages[3], m_beamStabilizerParams.axis_frequencies[3]);


	}
}

void CbeamStabilizerDlg::OnBnClickedButton96()
{
	// TODO: Add your control notification handler code here
	if (!m_measureInfo.hardwareConnection[3]) {
		AfxMessageBox(L"Please connect to polarizer devices first");
		return;
	}
	
	m_pagePSHGParams.saveConfigs();
	m_pagePSHGParams.updateStatus(1);
	m_measureInfo.softwareConnection[5] = false;
	m_pageMeasureInfo.ListControlMode();
	int index = m_pSHGParams.pol_ana_index[0];
	m_pSHGParams.currPositions[index] = m_pSHGParams.tempPositions[index];
	if (index == 0) {
		if (m_dcConnected) {
			CC_MoveToPosition(m_dcSerial, m_pSHGParams.currPositions[index] + m_pSHGParams.absPositions[index]);
			//CC_MoveRelative(m_dcSerial, 1000000);
		}
		else {
			AfxMessageBox(L"Please Connect to DC devices First");
			return;
		}
	}
	else {
		if (m_tdcConnected) {
			TCC_MoveToPosition(m_tdcSerial, (int)(m_pSHGParams.currPositions[index] + m_pSHGParams.absPositions[index]));
		}
		else {
			AfxMessageBox(L"Please Connect to TDC devices First");
			return;
		}
	}
	index = m_pSHGParams.pol_ana_index[1];
	m_pSHGParams.currPositions[index] = m_pSHGParams.tempPositions[index];
	if (index == 0) {
		if (m_dcConnected) {
			CC_MoveToPosition(m_dcSerial, m_pSHGParams.currPositions[index] + m_pSHGParams.absPositions[index]);
		}
		else {
			AfxMessageBox(L"Please Connect to DC devices First");
			return;
		}
	}
	else {
		if (m_tdcConnected) {
			TCC_MoveToPosition(m_tdcSerial, (m_pSHGParams.currPositions[index] + m_pSHGParams.absPositions[index]));
		}
		else {
			AfxMessageBox(L"Please Connect to TDC devices First");
			return;
		}
	}

	SetTimer(3, 100, NULL);

}

LRESULT CbeamStabilizerDlg::OnAtsmTempReady(WPARAM ok, LPARAM)
{
	if (ok && m_montana_atsm.IsTemperatureOK())
	{
		m_montanaParams.current_temperature = m_montana_atsm.GetTemperature();
	}
	else {
		m_montanaParams.current_temperature = 114514;
	}
	return 0;
}
LRESULT CbeamStabilizerDlg::OnAtsmOpDone(WPARAM ok, LPARAM op)
{
	if (!ok) AfxMessageBox(L"Operation failed: " + m_montana_atsm.GetLastErrorMsg());
	return 0;
}

LRESULT CbeamStabilizerDlg::OnAtsmRampProgress(WPARAM pct, LPARAM)
{
	//m_progressCtrl.SetPos((int)pct);          // 假设你放了个 CProgressCtrl
	//m_strProgressText.Format(L"%d %%", (int)pct);
	//UpdateData(FALSE);
	m_montanaParams.progress = (int)pct;
	m_pageMontana.updateProg();
	return 0;
}

LRESULT CbeamStabilizerDlg::OnAtsmRampDone(WPARAM ok, LPARAM)
{
	//m_strProgressText = ok ? L"Ramp 完成" : L"Ramp 已取消/失败";
	//UpdateData(FALSE);
	return 0;
}

void CbeamStabilizerDlg::OnBnClickedButton30()
{
	// TODO: Add your control notification handler code here
	if (!m_measureInfo.hardwareConnection[9]) {
		m_montana_atsm.SetEndpoint(L"192.168.0.102", 47101);
		m_montana_atsm.SetNotifyWnd(GetSafeHwnd());
		SetTimer(11, 200, nullptr);
		SetDlgItemText(IDC_BUTTON30,L"stop");
		m_measureInfo.hardwareConnection[9] = true;
		m_pageMeasureInfo.ListControlMode();
	}
	else {
		m_montana_atsm.CancelRamp();
		//m_montana_atsm.DisableAutoControlAsync();
		KillTimer(11);
		SetDlgItemText(IDC_BUTTON30, L"resume");
		m_measureInfo.hardwareConnection[9] = false;
		m_pageMeasureInfo.ListControlMode();
	}
	
}

void CbeamStabilizerDlg::OnBnClickedButton87()
{
	// TODO: Add your control notification handler code here
	if (m_measureInfo.hardwareConnection[9]) {
		if (m_isAutoEnabled) {
			//m_montana_atsm.DisableAutoControlAsync();
			SetDlgItemText(IDC_BUTTON87, L"enable Auto Ctrl");
		}
		else {
			m_pageMontana.saveConfigs();
			//m_montana_atsm.EnableAutoControlAsync(m_montanaParams.target_temperature);
			SetDlgItemText(IDC_BUTTON87, L"disable Auto Ctrl");
		}
	}
	
	
}

void CbeamStabilizerDlg::OnBnClickedButton100()
{
	// TODO: Add your control notification handler code here
	if (m_measureInfo.hardwareConnection[9]) {
		m_pageMontana.saveConfigs();
		if (m_montanaParams.temp_type == 2) {
			m_montana_atsm.SetTargetTemperatureAsync(m_montanaParams.target_temperature);
		}
		else {
			if (m_montanaParams.temp_type == 0) {
				m_montana_atsm.RampToAsync(m_montanaParams.target_temperature, m_montanaParams.temp_speed, ATSM_RAMP_BY_TEMP, m_montanaParams.by_temp_interval, m_montanaParams.by_time_interval);
			}
			if (m_montanaParams.temp_type == 1) {
				m_montana_atsm.RampToAsync(m_montanaParams.target_temperature, m_montanaParams.temp_speed, ATSM_RAMP_BY_TIME, m_montanaParams.by_temp_interval, m_montanaParams.by_time_interval);
			}
		}
	}
}

void CbeamStabilizerDlg::OnBnClickedButton98()
{
	// TODO: Add your control notification handler code here
	if (!CheckState(0)) {
		AfxMessageBox(L"Please Check Device Connections!");
		return;
	}
	if (m_andor_inAcquisition.load()) {
		return;
	}
	SingleMeasurementStart();
	if (m_measureInfo.meas_type == 3) {
		if (m_shutter_isOpen) {
			ToggleEnable(m_hSC10);
			m_shutter_isOpen = false;
			PostMessage(WM_UPDATE_BATCH, 10, 0);
		}
		if (m_pump_shutter_isOpen) {
			SC_SetOperatingState(m_scSerial, 0);
			m_pump_shutter_isOpen = false;
			PostMessage(WM_UPDATE_BATCH, 11, 0);
		}
	}
	
	return;
}
// 和 Connect 按钮相同：Close -> Open -> StartPolling。Thorlabs 自己的软件重连有时也要 4 s 左右，
// 所以打开后最多等 6 s，直到状态字里出现"电机已连接"位 0x100（你日志里正常时的 0x...508 就带这一位）。
bool CbeamStabilizerDlg::ReconnectPolarizer(int idx)
{
	auto stopRequested = [&](DWORD ms) { return WaitForSingleObject(m_hBatchStopEvent, ms) == WAIT_OBJECT_0; };

	m_motorEvents.reconnecting = true;
	m_motorEvents.reconnects++;
	//m_motorEvents.Report(AgentMotorEvents::Reconnecting, idx);

	bool ok = false;
	if (idx == 0) {
		CC_Close(m_dcSerial);
		if (!stopRequested(1000) && CC_Open(m_dcSerial) == 0) { CC_StartPolling(m_dcSerial, 200); ok = true; }
	}
	else {
		TCC_Close(m_tdcSerial);
		if (!stopRequested(1000) && TCC_Open(m_tdcSerial) == 0) { TCC_StartPolling(m_tdcSerial, 200); ok = true; }
	}

	if (ok) {                                   // 等控制器真正回应
		ok = false;
		DWORD t0 = GetTickCount();
		while (GetTickCount() - t0 < 6000) {
			if (stopRequested(100)) break;
			DWORD st = (idx == 0) ? CC_GetStatusBits(m_dcSerial) : TCC_GetStatusBits(m_tdcSerial);
			if (st & 0x100) { ok = true; break; }
		}
	}

	m_motorEvents.reconnecting = false;
	if (!ok) {
		m_motorEvents.Report(AgentMotorEvents::ReconnectFailed, idx);
	}
	
	return ok;
}

// 返回 true = 两个电机都到位；false = 用户按了 Stop，或者重试、重连之后仍然没到位
//   第 1 次：正常等待
//   第 2 次：重发命令
//   第 3 次：自动断开重连两个控制器（和手动重连一样），再重发命令
bool CbeamStabilizerDlg::WaitPolarizersAt(int polIdx, int polTarget, int anaIdx, int anaTarget)
{
	const int   kTolCounts = 50;      // 约 0.026°（1919.6 counts/°）
	const DWORD kSettleMs = 3000;    // 发出命令后先等这么久：状态和位置都是轮询缓存，不是实时的（沿用你原来的 2 s）
	const DWORD kStableMs = 600;     // 之后要连续这么久都显示"已停止"（约 3 个轮询周期），才去比较位置
	const DWORD kTimeoutMs = 120000;   // 单次移动最长等待时间

	auto connected = [&](int idx) { return idx == 0 ? m_dcConnected : m_tdcConnected; };
	auto status = [&](int idx) { return idx == 0 ? CC_GetStatusBits(m_dcSerial) : TCC_GetStatusBits(m_tdcSerial); };
	auto position = [&](int idx) { return idx == 0 ? CC_GetPosition(m_dcSerial) : TCC_GetPosition(m_tdcSerial); };
	auto waitOrStop = [&](DWORD ms) { return WaitForSingleObject(m_hBatchStopEvent, ms) == WAIT_OBJECT_0; };

	for (int attempt = 0; attempt < 3; ++attempt) {
		if (waitOrStop(kSettleMs)) return false;               // 固定等待，期间可以响应 Stop

		DWORD t0 = GetTickCount();
		DWORD stoppedSince = 0;
		bool reached = false;
		while (GetTickCount() - t0 < kTimeoutMs) {
			if (waitOrStop(50)) return false;
			if (!connected(polIdx) || !connected(anaIdx)) {
				LogMotorProblem(L"controller disconnected", polIdx, polTarget, anaIdx, anaTarget);
				return false;
			}
			bool moving = (status(polIdx) & 0x30) || (status(anaIdx) & 0x30);   // 0x10 顺时针，0x20 逆时针
			if (moving) { stoppedSince = 0; continue; }
			if (stoppedSince == 0) stoppedSince = GetTickCount();
			if (GetTickCount() - stoppedSince < kStableMs) continue;

			reached = abs(position(polIdx) - polTarget) <= kTolCounts &&
				abs(position(anaIdx) - anaTarget) <= kTolCounts;
			break;                                             // 已经确认停下：到位就成功，没到位就进入下一次尝试
		}
		if (reached) {
			
			if (attempt > 0) LogMotorProblem(L"recovered", polIdx, polTarget, anaIdx, anaTarget);
			m_motorEvents.recoveries++;
			////m_motorEvents.Report(AgentMotorEvents::Recovered, -1);
			//m_agentServer.PublishEvent();
			return true;
		}

		if (attempt == 0) {
			LogMotorProblem(L"not at target, resending command", polIdx, polTarget, anaIdx, anaTarget);
		}
		else if (attempt == 1) {
			LogMotorProblem(L"still not at target, reconnecting controllers", polIdx, polTarget, anaIdx, anaTarget);
			if (!ReconnectPolarizer(polIdx) || !ReconnectPolarizer(anaIdx)) {
				LogMotorProblem(L"reconnect FAILED, please reconnect manually", polIdx, polTarget, anaIdx, anaTarget);
				m_motorEvents.failures++;                                                                         // 新增
				{ int none = BatchEnd_None; m_batchEndReason.compare_exchange_strong(none, BatchEnd_MotorFailure); } // 新增
				return false;
			}
			if (waitOrStop(1000)) return false;                // 等轮询送来第一批新状态
		}
		else {
			LogMotorProblem(L"not at target after reconnect, stopping batch", polIdx, polTarget, anaIdx, anaTarget);
			m_motorEvents.failures++;
			{ int none = BatchEnd_None; m_batchEndReason.compare_exchange_strong(none, BatchEnd_MotorFailure); }
			m_motorEvents.Report(AgentMotorEvents::BatchStopped, -1);
			m_agentServer.PublishEvent();
			return false;
		}
		moveToPosition(polIdx, polTarget);
		moveToPosition(anaIdx, anaTarget);
	}
	return false;
}

// 写一行到 exe 目录下的 motor_log.txt：时间、原因、目标位置、实际位置、完整状态字
void CbeamStabilizerDlg::LogMotorProblem(const wchar_t* what, int polIdx, int polTarget, int anaIdx, int anaTarget)
{
	auto status = [&](int idx) { return idx == 0 ? CC_GetStatusBits(m_dcSerial) : TCC_GetStatusBits(m_tdcSerial); };
	auto position = [&](int idx) { return idx == 0 ? CC_GetPosition(m_dcSerial) : TCC_GetPosition(m_tdcSerial); };
	CString line;
	line.Format(L"%s\t%s\tpol[%d] target=%d pos=%d status=0x%08X\tana[%d] target=%d pos=%d status=0x%08X\r\n",
		(LPCWSTR)CTime::GetCurrentTime().Format(L"%Y-%m-%d %H:%M:%S"), what,
		polIdx, polTarget, position(polIdx), status(polIdx),
		anaIdx, anaTarget, position(anaIdx), status(anaIdx));
	CStdioFile f;
	if (f.Open(GetExeDir() + L"\\motor_log.txt", CFile::modeCreate | CFile::modeNoTruncate | CFile::modeWrite)) {
		f.SeekToEnd(); f.WriteString(line); f.Close();
	}
}
void CbeamStabilizerDlg::updateDelayPosition() {
	if (m_measureInfo.hardwareConnection[8]) {
		m_delayStage.positions[0] = m_delayStage_COM.GetPosition();
		m_pageDelayStage.UpdatePositions();
		m_pageDelayStage.saveConfigs(true);
	}
}

void CbeamStabilizerDlg::OnBnClickedButtonDelayConnect()
{
	// TODO: Add your control notification handler code here
	if (m_measureInfo.hardwareConnection[8]) {
		m_delayStage_COM.Disconnect();
		m_measureInfo.hardwareConnection[8] = false;
		m_pageMeasureInfo.ListControlMode();
		SetDlgItemText(IDC_BUTTON_DELAY_CONNECT, L"connect");
	}
	else {
		CString comName;
		comName.Format(L"\\\\.\\COM%d", m_delayStage.comport);

		if (m_delayStage_COM.Connect(comName)) {
			m_delayStage.positions[0] = m_delayStage_COM.GetPosition();
			m_delayStage.positions[1] = m_delayStage_COM.GetPosition() - m_delayStage.positions[2];
			m_pageDelayStage.UpdatePositions();
			m_measureInfo.hardwareConnection[8] = true;
			m_pageMeasureInfo.ListControlMode();
			SetDlgItemText(IDC_BUTTON_DELAY_CONNECT, L"disconnect");
		}
	}
}

void CbeamStabilizerDlg::OnBnClickedButton27()
{
	// TODO: Add your control notification handler code here
	m_delayStage.positions[2] = m_delayStage_COM.GetPosition();
	m_pageDelayStage.UpdatePositions();
	m_pageDelayStage.saveConfigs(true);
}

void CbeamStabilizerDlg::OnBnClickedButton28()
{
	// TODO: Add your control notification handler code here
	m_pageDelayStage.saveConfigs(true);
	CString cmd;
	cmd.Format(L"1PA%.3f", m_delayStage.positions[3] + m_delayStage.positions[2]);
	std::string ws = CT2A(cmd);
	m_delayStage_COM.SendCommand(ws);
	m_TimerDelayID = SetTimer(m_TimerDelayID, 100, NULL);
}

void CbeamStabilizerDlg::OnBnClickedButton29()
{
	// TODO: Add your control notification handler code here
	CString cmd = L"1OR";
	std::string ws = CT2A(cmd);
	m_delayStage_COM.SendCommand(ws);
	m_TimerDelayID = SetTimer(m_TimerDelayID, 100, NULL);
}

void CbeamStabilizerDlg::OnBnClickedButton89()
{
	// TODO: Add your control notification handler code here
	if (m_measureInfo.hardwareConnection[10]) {
		m_lockinCom.Disconnect();
		m_measureInfo.hardwareConnection[10] = false;
		m_pageMeasureInfo.ListControlMode();
		SetDlgItemText(IDC_BUTTON89, L"connect");
		//KillTimer(m_TimerLockinID);
	}
	else {
		CString comName;
		comName.Format(L"\\\\.\\COM%d", m_lockinParams.comport);

		if (m_lockinCom.Connect(comName)) {
			m_measureInfo.hardwareConnection[10] = true;
			m_pageMeasureInfo.ListControlMode();
			SetDlgItemText(IDC_BUTTON89, L"disconnect");
			CString str;
			str.Format(L"SENS %d", m_lockinParams.sens);
			std::string cmd = CT2A(str);
			m_lockinCom.SendCommand(cmd);
			::Sleep(2000);
			str.Format(L"OFLT %d", m_lockinParams.time_const);
			cmd = CT2A(str);
			m_lockinCom.SendCommand(cmd);
			//SetTimer(m_TimerLockinID, 500, NULL);
		}
	}
}

void CbeamStabilizerDlg::updateValues() {
	if (m_measureInfo.hardwareConnection[10]) {
		m_lockinParams.values[0] = m_lockinCom.GetValueX();
		m_lockinParams.values[1] = m_lockinCom.GetValueY();
		m_pageLockin.updateValue();
		//CString str;
		//str.Format(L"%f", m_lockinCom.GetValueX());
		//AfxMessageBox(str);
		//CString str;
		//str.Format(L"SENS %d", m_lockinParams.sens);
		//std::string cmd = CT2A(str);
		//m_lockinCom.SendCommand(cmd);
		//::Sleep(2000);
		//str.Format(L"OFLT %d", m_lockinParams.time_const);
		//cmd = CT2A(str);
		//m_lockinCom.SendCommand(cmd);
	}
}

void CbeamStabilizerDlg::OnBnClickedButtonLockinupdate()
{
	// TODO: Add your control notification handler code here
	
	CString str;
	str.Format(L"SENS %d", m_lockinParams.sens);
	std::string cmd = CT2A(str);
	m_lockinCom.SendCommand(cmd);
	::Sleep(2000);
	str.Format(L"OFLT %d", m_lockinParams.time_const);
	cmd = CT2A(str);
	m_lockinCom.SendCommand(cmd);
	updateValues();
}

void CbeamStabilizerDlg::OnBnClickedButton102()
{
	// TODO: Add your control notification handler code here
	if (m_measureInfo.hardwareConnection[6]) {
		SC_Close(m_scSerial);
		m_measureInfo.hardwareConnection[6] = false;
		SetDlgItemText(IDC_BUTTON102, L"connect");
	}
	else {
		SC_Open(m_scSerial);
		m_measureInfo.hardwareConnection[6] = true;
		SetDlgItemText(IDC_BUTTON102, L"disconnect");
		SC_SetOperatingState(m_scSerial, 2);
		m_pump_shutter_isOpen = false;
		SetDlgItemText(IDC_BUTTON82, L"Closed");
		m_pageMeasureInfo.ListControlMode();
	}
}

void CbeamStabilizerDlg::OnBnClickedButton82()
{
	// TODO: Add your control notification handler code here
	if (m_measureInfo.hardwareConnection[6]) {
		if (m_pump_shutter_isOpen) {
			SC_SetOperatingState(m_scSerial, 2);
			m_pump_shutter_isOpen = false;
			SetDlgItemText(IDC_BUTTON82, L"Closed");
		}
		else {
			SC_SetOperatingState(m_scSerial, 1);
			m_pump_shutter_isOpen = true;
			SetDlgItemText(IDC_BUTTON82, L"Opened");
		}
	}
}

void CbeamStabilizerDlg::OnBnClickedButton99()
{
	// TODO: Add your control notification handler code here
	{ int none = BatchEnd_None; m_batchEndReason.compare_exchange_strong(none, BatchEnd_StoppedByUser); }
	SetEvent(m_hBatchStopEvent);
	m_thread_integratedMeasurement_running.store(false);
}



void CbeamStabilizerDlg::OnTcnSelchangeTab1(NMHDR* pNMHDR, LRESULT* pResult)
{
	// TODO: Add your control notification handler code here
	int index = m_pumpTabs.GetCurSel();
	if (index == 0) {
		m_pagePumpPower.loadConfigs();
	} else{
		m_pagePumpPol.loadConfigs();
	}
	m_pagePumpPower.ShowWindow(index == 0 ? SW_SHOW : SW_HIDE);
	m_pagePumpPol.ShowWindow(index == 1 ? SW_SHOW : SW_HIDE);
	//m_page3.ShowWindow(index == 2 ? SW_SHOW : SW_HIDE);

	//*pResult = 0;
	*pResult = 0;

}

void CbeamStabilizerDlg::OnBnClickedButton23()
{
	// TODO: Add your control notification handler code here
	if (m_measureInfo.hardwareConnection[7]) {
		CC_Close(m_pumpSerial);
		SetDlgItemText(IDC_BUTTON23, L"connect");
		m_measureInfo.hardwareConnection[7] = false;
	}
	else {
		if (CC_Open(m_pumpSerial) != 0) {
			AfxMessageBox(L"Cannot Connect to Motor");
			return;
		}
		CC_StartPolling(m_dcSerial, 200);
		SetDlgItemText(IDC_BUTTON23, L"disconnect");
		m_measureInfo.hardwareConnection[7] = true;
		if (m_pumpTabs.GetCurSel() == 0) {
			m_pagePumpPower.loadConfigs();
			SetTimer(m_TimerPumpID, 100, NULL);
		}
		else {
			m_pagePumpPol.loadConfigs();
			SetTimer(m_TimerPumpID, 100, NULL);
		}
	}
	m_pageMeasureInfo.ListControlMode();
	return;
}

void CbeamStabilizerDlg::OnBnClickedButton83()
{
	// TODO: Add your control notification handler code here
	if (m_measureInfo.hardwareConnection[7]) {
		CC_MoveToPosition(m_pumpSerial, m_pumpParams.absPosition[m_pumpTabs.GetCurSel()]);
		SetTimer(m_TimerPumpID, 100, NULL);
	}

}

void CbeamStabilizerDlg::OnBnClickedButton31()
{
	// TODO: Add your control notification handler code here
	m_pumpParams.absPosition[m_pumpTabs.GetCurSel()];
	if (m_pumpTabs.GetCurSel() == 0) {
		m_pagePumpPower.updatePosition(0);
	}
	else {
		m_pagePumpPol.updatePosition(0);
	}
}

void CbeamStabilizerDlg::OnBnClickedButton88()
{
	// TODO: Add your control notification handler code here
	if (m_measureInfo.hardwareConnection[7]) {
		CC_MoveToPosition(m_pumpSerial, m_pumpParams.targetPosition[m_pumpTabs.GetCurSel()]);
		SetTimer(m_TimerPumpID, 100, NULL);
	}
	
}

void CbeamStabilizerDlg::OnBnClickedButton103()
{
	// TODO: Add your control notification handler code here
	if (m_measureInfo.meas_type == 3) {
		//DRR
		if (!m_measureInfo.hardwareConnection[10]) {
			OnBnClickedButton89();// lockin
		}
		if (!m_measureInfo.hardwareConnection[8]) {
			OnBnClickedButtonDelayConnect(); // delay stage
		}
		// enable pump shutter
		if (!m_measureInfo.hardwareConnection[6]) {
			OnBnClickedButton102();
		}
		if (!m_measureInfo.hardwareConnection[1]) {
			OnBnClickedButton80(); // probe shutter
		}
	}
	else if (m_measureInfo.meas_type == 0) {
		//RA SHG
		if (!m_measureInfo.hardwareConnection[2]) {
			OnBnClickedButton79(); // Motor
		}
		if (!m_measureInfo.hardwareConnection[0]) {
			OnBnClickedButton21(); // Andor
			OnBnClickedButton69();
		}
		if (!m_measureInfo.hardwareConnection[1]) {
			OnBnClickedButton80(); // probe shutter
		}

	}
	else if ((m_measureInfo.meas_type == 1) || (m_measureInfo.meas_type == 2)) {
		// PSHG
		if (!m_measureInfo.hardwareConnection[0]) {
			OnBnClickedButton21(); // Andor
			OnBnClickedButton69();
		}
		if (!m_measureInfo.hardwareConnection[1]) {
			OnBnClickedButton80(); // probe shutter
		}
		if (!m_measureInfo.hardwareConnection[3]) {
			OnBnClickedButton5(); // Polarizers
		}
		
	}
	else if (m_measureInfo.meas_type == 4) {
		// White Light
		if (!m_measureInfo.hardwareConnection[0]) {
			OnBnClickedButton21(); // Andor
			OnBnClickedButton69();
		}
	}

	if (m_measureInfo.pump_type != 3) {
		// enable pump shutter
		if (!m_measureInfo.hardwareConnection[6]) {
			OnBnClickedButton102();
		}
	}

	if (m_andor_follow_stabilizer) {
		// enable stabilizer
		if (!m_measureInfo.hardwareConnection[4]) {
			OnBnClickedButton22();
		}
	}

	// Batch measurement
	if (m_measureInfo.time_resolve) {
		if (!m_measureInfo.hardwareConnection[8]) {
			OnBnClickedButtonDelayConnect(); // delay stage
		}
	}
	if (m_measureInfo.temp_dep) {
		if (!m_measureInfo.hardwareConnection[9]) {
			OnBnClickedButton30(); // Montana
		}
	}
	// non static
	if ((m_measureInfo.pump_type == 0) || (m_measureInfo.pump_type == 1)) {
		if (!m_measureInfo.hardwareConnection[7]) {
			OnBnClickedButton23(); // Pump Motors
		}
	}

	if (m_measureInfo.magnetic_dep) {
		if (!m_measureInfo.hardwareConnection[12]) {
			m_pageMagnet.OnBnClickedConnect2();
		}
	}

	return;
}

void CbeamStabilizerDlg::OnBnClickedButton2measureinfo()
{
	// TODO: Add your control notification handler code here
	if (m_pumpTabs.GetCurSel() == 1) {
		m_measureInfo.pump_pol = (m_pumpParams.currPosition - m_pumpParams.absPosition[1]) / m_pumpParams.real_to_step;
	}
	else {
		float angle = (m_pumpParams.currPosition - m_pumpParams.absPosition[0]) / m_pumpParams.real_to_step; // degree

		float pump_power = m_pagePumpPower.angleToPow(angle, m_pumpParams.meas_powers[0], m_pumpParams.meas_powers[1], m_pumpParams.meas_angles[1]);
		m_measureInfo.pump_pow = pump_power;
	}
	m_pageMeasureInfo.updatePump();
}

void CbeamStabilizerDlg::OnBnClickedButtonmta()
{
	// TODO: Add your control notification handler code here
	if (m_measureInfo.hardwareConnection[8])
	{
		m_pageDelayStage.saveConfigs(true);
		CString cmd;
		if (m_delayStage.positions[0] > 0) {
			cmd.Format(L"1PA-125.00");
		}
		else {
			cmd.Format(L"1PA125.00");
		}


		std::string ws = CT2A(cmd);
		m_delayStage_COM.SendCommand(ws);
		m_TimerDelayID = SetTimer(m_TimerDelayID, 100, NULL);
	}

}

bool CbeamStabilizerDlg::magnetConnect() {
	CString portName;
	portName.Format(L"\\\\.\\COM%d", 4);   // 或者从 UI 读端口号
	if (m_magnetCOM.Connect(portName)) {
		if (m_magnetCOM.Ping()) {
			return true;
		}
		else {
			AfxMessageBox(L"Magnet not responding");
			return false;
		}
	}
	
}

void CbeamStabilizerDlg::magnetDisconnet() {
	m_magnetCOM.Disconnect();
	return;
}

bool CbeamStabilizerDlg::magnetInitReset() {
	
	return m_magnetCOM.GoToSetpoint(m_magnetParams.bounds[1]);;
}

bool CbeamStabilizerDlg::moveToMagnet(double field) {
	// Disconnected
	if (!m_measureInfo.hardwareConnection[12]) {
		return false;
	}
	//Initialize
	CString str;
	if (m_magnetParams.fieldStatus == 0) {
		if (!magnetSwitch()) {
			//AfxMessageBox(L"Failed");
			return false;
		}
	}
	bool not_disorder = 
		((m_magnetParams.fieldStatus == 1) == (m_magnetParams.currentField > field));
	//AfxMessageBox(L"start");
	if (not_disorder) {
		//str.Format(L"Move to %d", m_pageMagnet.calculatePWM(field, (m_magnetParams.fieldStatus == 2)));
		//AfxMessageBox(str);
		//return true;
		if (m_magnetCOM.GoToSetpoint(m_pageMagnet.calculatePWM(field, (m_magnetParams.fieldStatus == 2)))) {
			m_magnetParams.currentField = field;
			return true;
		}
		else {
			return false;
		}
	}
	else {
		if (!magnetSwitch()) {
			return false;
		}
		//str.Format(L"Move to %d", m_pageMagnet.calculatePWM(field, (m_magnetParams.fieldStatus == 2)));
		//AfxMessageBox(str);
		//return true;
		if (m_magnetCOM.GoToSetpoint(m_pageMagnet.calculatePWM(field, (m_magnetParams.fieldStatus == 2)))) {
			m_magnetParams.currentField = field;
			return true;
		}
		else {
			return false;
		}
	}
	return true;
}

LRESULT CbeamStabilizerDlg::updateMagnet(WPARAM wp, LPARAM lp) {
	if (wp == 0) {
		// from Main dlg to sub dlg
		switch (lp) {
		case 0:
			// update current position;
			m_pageMagnet.MainDlgUpdate(2);
			break;
		default:
			break;
		}
	}
	else if (wp == 1) {
		//CString str;
		// from sub to Main
		switch (lp) {
		case 0:
			if (magnetConnect()) {
				m_magnetParams.fieldStatus = 0;
				m_measureInfo.hardwareConnection[12] = true;
				m_pageMagnet.m_connected = true;
				m_pageMeasureInfo.ListControlMode();
			}
			break;
		case 1:
			magnetDisconnet();
			m_pageMagnet.m_connected = false;
			m_measureInfo.hardwareConnection[12] = false;
			m_pageMeasureInfo.ListControlMode();
			break;
		case 2:
			if (abs(m_magnetParams.targetField - m_magnetParams.currentField) > 0.001) {
				moveToMagnet(m_magnetParams.targetField);
				//str.Format(L"step=%d", m_pageMagnet.calculatePWM(m_magnetParams.targetField, (m_magnetParams.fieldStatus == 2)));
				//AfxMessageBox(str);
			}
			break;
		case 3:
			// maximize
			moveToMagnet(0.5);
			break;
		case 4:
			// minimize
			moveToMagnet(-0.5);
			break;
		case 5:
			// 0
			moveToMagnet(0.0);
			break;
		default:
			break;
		}
		m_pageMagnet.MainDlgUpdate(lp);
	}
	return 0;
}

bool CbeamStabilizerDlg::magnetSwitch() {
	if (!m_measureInfo.hardwareConnection[12]) {
		return false;
	}
	DWORD ret;
	switch (m_magnetParams.fieldStatus) {
	case 0:
		// intialize
		m_magnetCOM.GoToSetpoint(2400);
		//AfxMessageBox(L"Move to 2400");
		ret = WaitForSingleObject(m_hBatchStopEvent, 1000);
		if (ret == WAIT_OBJECT_0)
		{
			return false;
		}
		
		//AfxMessageBox(L"Move to 1940");
		m_magnetCOM.GoToSetpoint(1940);
		ret = WaitForSingleObject(m_hBatchStopEvent, 1000);
		if (ret == WAIT_OBJECT_0)
		{
			return false;
		}
		//AfxMessageBox(L"Move to 1820");
		m_magnetCOM.GoToSetpoint(1820);
		m_magnetParams.currentField = 0.6;
		m_magnetParams.fieldStatus = 1;
		break;
	case 1:
		// go to down mode;
		m_magnetCOM.GoToSetpoint(1680);
		//AfxMessageBox(L"Move to 1680");
		ret = WaitForSingleObject(m_hBatchStopEvent, 500);
		if (ret == WAIT_OBJECT_0)
		{
			return false;
		}
		//AfxMessageBox(L"Move to 1750");
		m_magnetCOM.GoToSetpoint(1750);
		m_magnetParams.currentField = -0.6;
		m_magnetParams.fieldStatus = 2;
		break;
	case 2:
		// go to up mode;
		//AfxMessageBox(L"Move to 2400");
		m_magnetCOM.GoToSetpoint(2400);
		ret = WaitForSingleObject(m_hBatchStopEvent, 1000);
		if (ret == WAIT_OBJECT_0)
		{
			return false;
		}
		//AfxMessageBox(L"Move to 1940");
		m_magnetCOM.GoToSetpoint(1940);
		ret = WaitForSingleObject(m_hBatchStopEvent, 1000);
		if (ret == WAIT_OBJECT_0)
		{
			return false;
		}
		//AfxMessageBox(L"Move to 1820");
		m_magnetCOM.GoToSetpoint(1820);
		m_magnetParams.currentField = 0.6;
		m_magnetParams.fieldStatus = 1;
		break;
	}
	return true;
}

void CbeamStabilizerDlg::OnCancel() {
	return;
}
void CbeamStabilizerDlg::OnBnClickedButton104()
{
	// TODO: Add your control notification handler code here
	OnBnClickedButton99();
	::Sleep(1000);
	CDialogEx:OnOK();
}

// pos[a] = 轴 a 排在第几位（0 = 最外层），也就是 m_coding_index 的格式
bool CbeamStabilizerDlg::ValidateCodingIndex(const int pos[AX_COUNT], CString& err) const
{
	bool seen[AX_COUNT] = {};
	for (int a = 0; a < AX_COUNT; ++a) {
		if (pos[a] < 0 || pos[a] >= AX_COUNT || seen[pos[a]]) {
			err = L"Scan order must be a permutation of all axes";
			return false;
		}
		seen[pos[a]] = true;
	}
	if (pos[AX_PSHG_TYPE] > pos[AX_PSHG_ANGLE]) {
		err = L"PSHG co/cross must be outside (above) PSHG angle";
		return false;
	}
	return true;
}

// order[p] = 第 p 位（从外到内）放的是哪个轴，也就是列表里从上到下的顺序
bool CbeamStabilizerDlg::ApplyScanOrder(const std::array<int, AX_COUNT>& order, CString& err)
{
	if (m_thread_integratedMeasurement_running.load()) {
		err = L"Batch is running, scan order cannot be changed";
		return false;
	}
	int pos[AX_COUNT];
	for (int a = 0; a < AX_COUNT; ++a) pos[a] = -1;
	for (int p = 0; p < AX_COUNT; ++p) {
		int a = order[p];
		if (a < 0 || a >= AX_COUNT || pos[a] != -1) {
			err = L"Scan order must be a permutation of all axes";
			return false;
		}
		pos[a] = p;
	}
	if (!ValidateCodingIndex(pos, err)) return false;

	for (int a = 0; a < AX_COUNT; ++a) m_coding_index[a] = pos[a];
	SaveScanOrder();
	return true;
}

std::array<int, AX_COUNT> CbeamStabilizerDlg::OrderFromCodingIndex() const
{
	std::array<int, AX_COUNT> order;
	for (int a = 0; a < AX_COUNT; ++a) order[m_coding_index[a]] = a;
	return order;
}

void CbeamStabilizerDlg::FillOrderList()
{
	static const wchar_t* names[AX_COUNT] = { L"Temperature", L"Magnetic", L"Time resolve",
		L"PSHG iteration", L"PSHG co/cross", L"PSHG angle", L"Pump" };
	std::array<int, AX_COUNT> order = OrderFromCodingIndex();
	m_orderList.ResetContent();
	for (int p = 0; p < AX_COUNT; ++p) {
		int idx = m_orderList.InsertString(-1, names[order[p]]);   // 不受 LBS_SORT 影响
		m_orderList.SetItemData(idx, order[p]);
	}
}

void CbeamStabilizerDlg::LoadScanOrder()
{
	CStdioFile f;
	if (!f.Open(GetExeDir() + L"\\scanOrder.txt", CFile::modeRead | CFile::typeText)) return;
	CString line; f.ReadString(line); f.Close();

	int v[AX_COUNT];
	if (swscanf_s(line, L"%d,%d,%d,%d,%d,%d,%d",
		&v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &v[6]) != AX_COUNT) return;
	CString err;
	if (!ValidateCodingIndex(v, err)) return;          // 文件内容不对，就保留默认顺序
	for (int a = 0; a < AX_COUNT; ++a) m_coding_index[a] = v[a];
}

void CbeamStabilizerDlg::SaveScanOrder()
{
	CStdioFile f;
	if (!f.Open(GetExeDir() + L"\\scanOrder.txt",
		CFile::modeCreate | CFile::modeWrite | CFile::typeText)) return;
	CString s;
	s.Format(L"%d,%d,%d,%d,%d,%d,%d", m_coding_index[0], m_coding_index[1], m_coding_index[2],
		m_coding_index[3], m_coding_index[4], m_coding_index[5], m_coding_index[6]);
	f.WriteString(s);
	f.Close();
}