// CMeasureInfo.cpp : implementation file
//

#include "pch.h"
#include "beamStabilizer.h"
#include "afxdialogex.h"
#include "CMeasureInfo.h"
#include "MeasureInfo.h"

// CMeasureInfo dialog

IMPLEMENT_DYNAMIC(CMeasureInfo, CDialogEx)

CMeasureInfo::CMeasureInfo(CWnd* pParent /*=nullptr*/)
	: CDialogEx(IDD_CMEASUREINFO, pParent)
	, m_material_name(_T(""))
	, m_user_name(_T(""))
	, m_power(0)
	, m_spot_index(_T(""))
	, m_temperature(0)
	//, m_enable_PSHG(FALSE)
	, m_wavelength(0)
	, m_manually_save_data(FALSE)
	, m_meas_type(0)
	, m_time_resolved(FALSE)
	, m_temperature_dependence(FALSE)
	, m_pump_type(3)
	, m_magnetic_dependence(FALSE)
	, m_pump_wavelength(800)
	, m_pump_pol(0)
	, m_pump_power(0)
	, m_loop(FALSE)
	, m_wait(0)
	, m_enable_wait(FALSE)
{

}

CMeasureInfo::~CMeasureInfo()
{
}

void CMeasureInfo::DoDataExchange(CDataExchange* pDX)
{
	CDialogEx::DoDataExchange(pDX);
	DDX_Text(pDX, IDC_EDIT44, m_material_name);
	DDX_Text(pDX, IDC_EDIT48, m_user_name);
	DDX_Text(pDX, IDC_EDIT45, m_power);
	DDX_Text(pDX, IDC_EDIT47, m_spot_index);
	DDX_Text(pDX, IDC_EDIT46, m_temperature);
	DDX_Control(pDX, IDC_COMBO21, m_output_polarization);
	DDX_Control(pDX, IDC_COMBO20, m_input_polarization);
	DDX_Text(pDX, IDC_EDIT49, m_wavelength);
	DDX_Check(pDX, IDC_CHECK2, m_manually_save_data);
	DDX_Radio(pDX, IDC_RADIO1, m_meas_type);
	DDX_Check(pDX, IDC_CHECK3, m_time_resolved);
	DDX_Check(pDX, IDC_CHECK4, m_temperature_dependence);
	DDX_Radio(pDX, IDC_RADIO6, m_pump_type);
	DDX_Check(pDX, IDC_CHECK5, m_magnetic_dependence);
	DDX_Text(pDX, IDC_EDIT61, m_pump_wavelength);
	DDX_Control(pDX, IDC_LIST2, m_status_List);
	DDX_Text(pDX, IDC_EDIT63, m_pump_pol);
	DDX_Text(pDX, IDC_EDIT62, m_pump_power);
	DDX_Check(pDX, IDC_CHECK8, m_loop);
	DDX_Text(pDX, IDC_EDIT64, m_wait);
	DDX_Check(pDX, IDC_CHECK9, m_enable_wait);
}


BEGIN_MESSAGE_MAP(CMeasureInfo, CDialogEx)
	ON_BN_CLICKED(IDC_BUTTON81, &CMeasureInfo::OnBnClickedButton81)
	ON_BN_CLICKED(IDC_BUTTON95, &CMeasureInfo::OnBnClickedButton95)
	ON_BN_CLICKED(IDC_RADIO1, &CMeasureInfo::ListControlMode)
	ON_BN_CLICKED(IDC_RADIO2, &CMeasureInfo::ListControlMode)
	ON_BN_CLICKED(IDC_RADIO3, &CMeasureInfo::ListControlMode)
	ON_BN_CLICKED(IDC_RADIO4, &CMeasureInfo::ListControlMode)
	ON_BN_CLICKED(IDC_RADIO5, &CMeasureInfo::ListControlMode)
	ON_BN_CLICKED(IDC_CHECK3, &CMeasureInfo::ListControlMode)
	ON_BN_CLICKED(IDC_CHECK4, &CMeasureInfo::ListControlMode)
	ON_BN_CLICKED(IDC_RADIO6, &CMeasureInfo::ListControlMode)
	ON_BN_CLICKED(IDC_RADIO5, &CMeasureInfo::ListControlMode)
	ON_BN_CLICKED(IDC_RADIO9, &CMeasureInfo::ListControlMode)
	ON_BN_CLICKED(IDC_RADIO7, &CMeasureInfo::ListControlMode)
	ON_BN_CLICKED(IDC_RADIO8, &CMeasureInfo::ListControlMode)
	ON_BN_CLICKED(IDC_RADIO12, &CMeasureInfo::ListControlMode)
	ON_BN_CLICKED(IDC_RADIO13, &CMeasureInfo::ListControlMode)
	ON_BN_CLICKED(IDC_RADIO14, &CMeasureInfo::ListControlMode)
	ON_BN_CLICKED(IDC_CHECK5, &CMeasureInfo::ListControlMode)
	ON_BN_CLICKED(IDC_CHECK8, &CMeasureInfo::ListControlMode)
	ON_BN_CLICKED(IDC_CHECK9, &CMeasureInfo::ListControlMode)
END_MESSAGE_MAP()


// CMeasureInfo message handlers
static CString GetExeDir()
{
	TCHAR path[MAX_PATH] = { 0 };
	GetModuleFileName(nullptr, path, MAX_PATH);

	PathRemoveFileSpec(path);
	return CString(path);
}



void CMeasureInfo::loadConfigs() {
	CString filePath = GetExeDir() + _T("\\measInfo.txt");

	CStdioFile file;
	CFileException ex;
	m_input_polarization.InsertString(0, _T("P"));
	m_input_polarization.InsertString(1, _T("S"));
	m_input_polarization.InsertString(2, _T("R"));
	m_input_polarization.InsertString(3, _T("L"));
	m_input_polarization.SetCurSel(0);
	m_output_polarization.InsertString(0, _T("P"));
	m_output_polarization.InsertString(1, _T("S"));
	m_output_polarization.InsertString(2, _T("R"));
	m_output_polarization.InsertString(3, _T("L"));
	m_output_polarization.SetCurSel(0);
	if (!file.Open(filePath, CFile::modeRead | CFile::typeText, &ex))
		return;

	CString line;

	// 逐行读取
	if (!file.ReadString(m_material_name)) return;
	UpdateData(false);
	if (!file.ReadString(line)) return;
	m_power = (float)_tstof(line);
	UpdateData(false);
	if (!file.ReadString(line)) return;
	m_temperature = (float)_tstof(line);
	UpdateData(false);
	if (!file.ReadString(m_spot_index)) return;
	UpdateData(false);
	if (!file.ReadString(m_user_name)) return;
	if (!file.ReadString(line)) return;
	m_wavelength = (float)_tstof(line);
	if (!file.ReadString(line)) return;
	SetDlgItemText(IDC_STATIC_MANUAL_SAVE_PATH, line);
	m_pMeasureInfo->manual_folder_path = std::wstring(line.GetString());
	if (!file.ReadString(line)) return;
	m_pump_power = (float)_tstof(line);
	if (!file.ReadString(line)) return;
	m_pump_pol = (float)_tstof(line);
	if (!file.ReadString(line)) return;
	m_pump_wavelength = (float)_tstof(line);
	if (!file.ReadString(line)) return;
	m_wait = (float)_tstof(line);
	//if (!file.ReadString(line)) return;
	//m_measurement_noise_level = (float)_tstof(line);
	file.Close();

	UpdateData(FALSE);
	int lensHardware = sizeof(m_pMeasureInfo->hardwareConnection) / sizeof(m_pMeasureInfo->hardwareConnection[0]);
	for (int i = 0; i < lensHardware; i++) {
		m_pMeasureInfo->hardwareConnection[i] = false;
	}
	int lensSoftware = sizeof(m_pMeasureInfo->softwareConnection) / sizeof(m_pMeasureInfo->softwareConnection[0]);
	for (int i = 0; i < lensSoftware; i++) {
		m_pMeasureInfo->softwareConnection[i] = false;
	}

	m_pMeasureInfo->material_name = std::wstring(m_material_name.GetString());
	m_pMeasureInfo->spot_index = std::wstring(m_spot_index.GetString());
	m_pMeasureInfo->user_name = std::wstring(m_user_name.GetString());
	m_pMeasureInfo->power = m_power;
	m_pMeasureInfo->temperature = m_temperature;
	m_pMeasureInfo->pump_pow = m_pump_power;
	m_pMeasureInfo->pump_pol = m_pump_pol;
	m_pMeasureInfo->pump_wavelength = m_pump_wavelength;
	m_pMeasureInfo->wavelength = m_wavelength;
	m_pMeasureInfo->loop = m_loop;
	m_pMeasureInfo->enable_wait = m_enable_wait;
	m_pMeasureInfo->wait_seconds = m_wait;
	CString inputText, outputText;
	int inputSel = m_input_polarization.GetCurSel();
	int outputSel = m_output_polarization.GetCurSel();
	m_input_polarization.GetLBText(inputSel, inputText);
	m_output_polarization.GetLBText(outputSel, outputText);
	m_pMeasureInfo->input_polarization = std::wstring(inputText.GetString());
	m_pMeasureInfo->output_polarization = std::wstring(outputText.GetString());
	ListControlMode();
	return;
}
void CMeasureInfo::ListControlMode() {
	UpdateData(TRUE);
	m_pMeasureInfo->meas_type = m_meas_type;
	m_pMeasureInfo->pump_type = m_pump_type;
	m_pMeasureInfo->time_resolve = m_time_resolved;
	m_pMeasureInfo->magnetic_dep = m_magnetic_dependence;
	m_pMeasureInfo->temp_dep = m_temperature_dependence;
	m_pMeasureInfo->loop = m_loop;
	m_pMeasureInfo->enable_wait = m_enable_wait;
	m_pMeasureInfo->wait_seconds = m_wait;

	if (m_status_image_List.GetSafeHandle() == NULL) {
		m_status_image_List.Create(16, 16, ILC_COLOR32 | ILC_MASK, 3, 1);
		CBitmap bmpG, bmpY, bmpR;
		bmpG.LoadBitmap(IDB_BITMAP_G);
		bmpY.LoadBitmap(IDB_BITMAP_Y);
		bmpR.LoadBitmap(IDB_BITMAP_R);
		m_status_image_List.Add(&bmpR, RGB(255, 255, 255)); // 0: Red
		m_status_image_List.Add(&bmpY, RGB(255, 255, 255)); // 1: Yellow
		m_status_image_List.Add(&bmpG, RGB(255, 255, 255)); // 2: Green
		m_status_List.SetImageList(&m_status_image_List, LVSIL_SMALL);
	}

	int g = 2;
	int y = 1;
	int r = 0;

	m_status_List.DeleteAllItems();
	m_status_List.DeleteColumn(0);
	m_status_List.ModifyStyle(
		LVS_TYPEMASK,
		LVS_REPORT);

	switch (m_pMeasureInfo->meas_type) {
	case 0:
		m_status_List.DeleteColumn(0);
		m_status_List.InsertColumn(
			g,
			_T("RA SHG Hardware Status"),
			LVCFMT_LEFT,
			250);
		break;
	case 1:
		m_status_List.DeleteColumn(0);
		m_status_List.InsertColumn(
			g,
			_T("P SHG Hardware Status"),
			LVCFMT_LEFT,
			250);
		break;
	case 2:
		m_status_List.DeleteColumn(0);
		m_status_List.InsertColumn(
			g,
			_T("SHG Imaging Hardware Status"),
			LVCFMT_LEFT,
			250);
		break;
	case 3:
		m_status_List.DeleteColumn(0);
		m_status_List.InsertColumn(
			g,
			_T("DRR Hardware Status"),
			LVCFMT_LEFT,
			250);
		break;
	case 4:
		m_status_List.DeleteColumn(0);
		m_status_List.InsertColumn(
			g,
			_T("White Light Imaging Hardware Status"),
			LVCFMT_LEFT,
			250);
		break;
	default:
		m_status_List.DeleteColumn(0);
		m_status_List.InsertColumn(
			g,
			_T("Unknown Status"),
			LVCFMT_LEFT,
			250);
		break;
	}
	if (m_pMeasureInfo->time_resolve || m_pMeasureInfo->meas_type == 3) {
		if (!m_pMeasureInfo->hardwareConnection[8]) {
			m_status_List.InsertItem(
				r,
				_T("Delay Stage Disconnected"),
				r);
		}
		else {
			m_status_List.InsertItem(
				g,
				_T("Delay Connected"),
				g);
		}
	}
	if (!m_pMeasureInfo->hardwareConnection[9]) {
		if (m_temperature_dependence) {
			m_status_List.InsertItem(
				r,
				_T("Montana Disconnected"),
				r);
		}
		else {
			m_status_List.InsertItem(
				y,
				_T("Montana Disconnected"),
				y);
		}

	}
	else {
		m_status_List.InsertItem(
			g,
			_T("Montana Connected"),
			g);
	}
	if (m_pMeasureInfo->meas_type <= 3) {
		if (!m_pMeasureInfo->hardwareConnection[1]) {
			m_status_List.InsertItem(
				r,
				_T("Probe Shutter Disconnected"),
				r);
		}
		else {
			m_status_List.InsertItem(
				g,
				_T("Probe Shutter Ready"),
				g);
		}
	}
	if (!m_pMeasureInfo->hardwareConnection[4]) {
		m_status_List.InsertItem(
			y,
			_T("Stabilizer Disconnected"),
			y);
	}
	else if (!m_pMeasureInfo->softwareConnection[1]) {
		m_status_List.InsertItem(
			y,
			_T("Stabilizer Stopped"),
			y);
	}
	else {
		m_status_List.InsertItem(
			g,
			_T("Stabilizer Started"),
			g);
	}
	if (m_meas_type == 0) {
		if (!m_pMeasureInfo->hardwareConnection[2]) {
			m_status_List.InsertItem(
				r,
				_T("RA Motor Disconnected"),
				r);
		}
		else {
			m_status_List.InsertItem(
				g,
				_T("RA Motor Ready"),
				g);
		}
	}
	if (m_meas_type == 1 || m_meas_type == 2) {
		if (!m_pMeasureInfo->hardwareConnection[3]) {
			m_status_List.InsertItem(
				r,
				_T("Probe Polarizers Disconnected"),
				r);
		}
		else if (!m_pMeasureInfo->softwareConnection[4]) {
			m_status_List.InsertItem(
				y,
				_T("Probe Polarizers Home not set"),
				y);
		}
		else if (!m_pMeasureInfo->softwareConnection[5]) {
			m_status_List.InsertItem(
				y,
				_T("Probe Polarizers Not Homed"),
				y);
		}
		else {
			m_status_List.InsertItem(
				g,
				_T("Probe Polarizers Ready"),
				g);
		}
	}
	if (m_pMeasureInfo->meas_type <= 2 || m_pMeasureInfo->meas_type == 4) {
		if (!m_pMeasureInfo->hardwareConnection[0]) {
			m_status_List.InsertItem(
				r,
				_T("Andor Disconnected"),
				r);
		}
		else if (!m_pMeasureInfo->softwareConnection[0]) {
			m_status_List.InsertItem(
				y,
				_T("Andor Config Not Saved"),
				y);
		}
		else {
			m_status_List.InsertItem(
				g,
				_T("Andor Ready"),
				g);
		}
	}
	if (m_pMeasureInfo->pump_type < 2 || m_pMeasureInfo->meas_type == 3) {
		if (!m_pMeasureInfo->hardwareConnection[7]) {
			m_status_List.InsertItem(
				r,
				_T("Pump Motor Disconnected"),
				r);
		}
		else {
			m_status_List.InsertItem(
				g,
				_T("Pump Motor Ready"),
				g);
		}
	}
	if (m_pMeasureInfo->pump_type < 3) {
		if (!m_pMeasureInfo->hardwareConnection[6]) {
			m_status_List.InsertItem(
				r,
				_T("Pump Shutter Disconnected"),
				r);
		}
		else {
			m_status_List.InsertItem(
				g,
				_T("Pump Shutter Ready"),
				g);
		}
	}
	if (m_pMeasureInfo->meas_type == 3) {
		if (!m_pMeasureInfo->hardwareConnection[10]) {
			m_status_List.InsertItem(
				r,
				_T("Lock-in Amplifier Disconnected"),
				r);
		}
		else {
			m_status_List.InsertItem(
				g,
				_T("Lock-in Amplifier Ready"),
				g);
		}
	}

	if (m_pMeasureInfo->magnetic_dep) {
		if (!m_pMeasureInfo->hardwareConnection[12]) {
			m_status_List.InsertItem(
				r,
				_T("Magnetic System Offline"),
				r);
		}
		else {
			m_status_List.InsertItem(
				g,
				_T("Magnetic System Ready"),
				g);
		}
	}

}
void CMeasureInfo::OnBnClickedButton81()
{
	// TODO: Add your control notification handler code here
	UpdateData(TRUE);
	ListControlMode();
	//m_pMeasureInfo->enable_pshg = m_enable_PSHG;
	m_pMeasureInfo->material_name = std::wstring(m_material_name.GetString());
	m_pMeasureInfo->spot_index = std::wstring(m_spot_index.GetString());
	m_pMeasureInfo->user_name = std::wstring(m_user_name.GetString());
	m_pMeasureInfo->power = m_power;
	m_pMeasureInfo->temperature = m_temperature;
	m_pMeasureInfo->wavelength = m_wavelength;
	m_pMeasureInfo->manually_select_save_path = m_manually_save_data;
	m_pMeasureInfo->meas_type = m_meas_type;
	m_pMeasureInfo->pump_type = m_pump_type;
	m_pMeasureInfo->time_resolve = m_time_resolved;
	m_pMeasureInfo->magnetic_dep = m_magnetic_dependence;
	m_pMeasureInfo->temp_dep = m_temperature_dependence;
	m_pMeasureInfo->pump_pow = m_pump_power;
	m_pMeasureInfo->pump_pol = m_pump_pol;
	m_pMeasureInfo->pump_wavelength = m_pump_wavelength;
	m_pMeasureInfo->loop = m_loop;
	m_pMeasureInfo->enable_wait = m_enable_wait;
	m_pMeasureInfo->wait_seconds = m_wait;
	CString inputText, outputText;
	int inputSel = m_input_polarization.GetCurSel();
	int outputSel = m_output_polarization.GetCurSel();
	m_input_polarization.GetLBText(inputSel, inputText);
	m_output_polarization.GetLBText(outputSel, outputText);
	m_pMeasureInfo->input_polarization = std::wstring(inputText.GetString());
	m_pMeasureInfo->output_polarization = std::wstring(outputText.GetString());
	CString filePath = GetExeDir() + _T("\\measInfo.txt");

	CStdioFile file;
	CFileException ex;

	if (file.Open(filePath, CFile::modeCreate | CFile::modeWrite | CFile::typeText, &ex))
	{
		// 按行写入每个变量
		CString folder_path_to_res = m_pMeasureInfo->manual_folder_path.c_str();
		file.WriteString(m_material_name + _T("\n"));
		file.WriteString(CString(std::to_string(m_power).c_str()) + _T("\n"));
		file.WriteString(CString(std::to_string(m_temperature).c_str()) + _T("\n"));
		file.WriteString(m_spot_index + _T("\n"));
		file.WriteString(m_user_name + _T("\n"));
		file.WriteString(CString(std::to_string(m_wavelength).c_str()) + _T("\n"));
		file.WriteString(folder_path_to_res + _T("\n"));
		file.WriteString(CString(std::to_string(m_pump_power).c_str()) + _T("\n"));
		file.WriteString(CString(std::to_string(m_pump_pol).c_str()) + _T("\n"));
		file.WriteString(CString(std::to_string(m_pump_wavelength).c_str()) + _T("\n"));
		file.WriteString(CString(std::to_string(m_wait).c_str()) + _T("\n"));
		file.Close();
	}
	else
	{
		TCHAR szErr[1024];
		ex.GetErrorMessage(szErr, 1024);
		AfxMessageBox(_T("Failed to save measInfo.txt: ") + CString(szErr));
	}
	return;
}

void CMeasureInfo::OnOK() {
	return;
}

void CMeasureInfo::OnCancel() {
	return;
}

void CMeasureInfo::OnBnClickedButton95()
{
	// TODO: Add your control notification handler code here
	// TODO: Add your control notification handler code here
	CFolderPickerDialog dlg(
		NULL,
		OFN_FILEMUSTEXIST,
		this,
		0
	);

	if (dlg.DoModal() == IDOK)
	{
		CString strPath = dlg.GetPathName();

		SetDlgItemText(IDC_STATIC_MANUAL_SAVE_PATH, strPath);
		m_pMeasureInfo->manual_folder_path= std::wstring(strPath.GetString()) ;
	}
}

void CMeasureInfo::updatePump() {
	m_pump_power = m_pMeasureInfo->pump_pow;
	m_pump_pol = m_pMeasureInfo->pump_pol;
	UpdateData(FALSE);
	OnBnClickedButton81();
}