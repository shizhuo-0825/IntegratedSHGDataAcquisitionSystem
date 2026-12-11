// CPumpPower.cpp : implementation file
//

#include "pch.h"
#include "beamStabilizer.h"
#include "afxdialogex.h"
#include "CPumpPower.h"
#include "pumpParams.h"
#include <cmath>
// CPumpPower dialog

IMPLEMENT_DYNAMIC(CPumpPower, CDialogEx)

CPumpPower::CPumpPower(CWnd* pParent /*=nullptr*/)
	: CDialogEx(IDD_CPUMP_POW, pParent)
	, m_min_power(0)
	, m_min_angle(0)
	, m_max_power(100)
	, m_max_angle(90)
	, m_target_power(10)
	, m_power_binning(10)
	, m_power_start(0)
	, m_power_end(90)
{

}

CPumpPower::~CPumpPower()
{
}

void CPumpPower::DoDataExchange(CDataExchange* pDX)
{
	CDialogEx::DoDataExchange(pDX);
	DDX_Text(pDX, IDC_EDIT1, m_min_power);
	DDX_Text(pDX, IDC_EDIT7, m_min_angle);
	DDX_Text(pDX, IDC_EDIT6, m_max_power);
	DDX_Text(pDX, IDC_EDIT8, m_max_angle);
	DDX_Text(pDX, IDC_EDIT9, m_target_power);
	DDX_Text(pDX, IDC_EDIT10, m_power_binning);
	DDX_Text(pDX, IDC_EDIT11, m_power_start);
	DDX_Text(pDX, IDC_EDIT13, m_power_end);
}


BEGIN_MESSAGE_MAP(CPumpPower, CDialogEx)
	ON_BN_CLICKED(IDC_BUTTON1, &CPumpPower::OnBnClickedButton1)
	ON_BN_CLICKED(IDC_BUTTON2, &CPumpPower::OnBnClickedButton2)
	ON_EN_CHANGE(IDC_EDIT1, &CPumpPower::saveConfigs)
	ON_EN_CHANGE(IDC_EDIT6, &CPumpPower::saveConfigs)
	ON_EN_CHANGE(IDC_EDIT7, &CPumpPower::saveConfigs)
	ON_EN_CHANGE(IDC_EDIT8, &CPumpPower::saveConfigs)
	ON_EN_CHANGE(IDC_EDIT9, &CPumpPower::saveConfigs)
	ON_EN_CHANGE(IDC_EDIT10, &CPumpPower::saveConfigs)
	ON_EN_CHANGE(IDC_EDIT11, &CPumpPower::saveConfigs)
	ON_EN_CHANGE(IDC_EDIT13, &CPumpPower::saveConfigs)
END_MESSAGE_MAP()


// CPumpPower message handlers
static CString GetExeDir()
{
	TCHAR path[MAX_PATH] = { 0 };
	GetModuleFileName(nullptr, path, MAX_PATH);

	PathRemoveFileSpec(path);
	return CString(path);
}


// CPSHGParams message handlers
void CPumpPower::saveConfigs()
{
	UpdateData(TRUE);
	m_pPumpParams->meas_angles[0] = m_max_angle;
	m_pPumpParams->meas_angles[1] = m_min_angle;
	m_pPumpParams->meas_powers[0] = m_max_power;
	m_pPumpParams->meas_powers[1] = m_min_power;
	m_pPumpParams->binning[0] = m_power_binning;
	float nextAngle;
	if (m_target_power > m_pPumpParams->meas_powers[1]) {
		if (m_target_power < m_pPumpParams->meas_powers[0]) {
			nextAngle = powToAngle(m_target_power, m_pPumpParams->meas_powers[0], m_pPumpParams->meas_powers[1], m_pPumpParams->meas_angles[1]);
			
		}
		else {
			nextAngle = 90;
		}
	}
	else {
		nextAngle = 0;
	}

	int nextStep;
	nextStep = nextAngle * m_pPumpParams->real_to_step + m_pPumpParams->absPosition[0];

	m_pPumpParams->starts[0] = m_power_start;
	m_pPumpParams->ends[0] = m_power_end;
	m_pPumpParams->targetPosition[0] = nextStep;


	CString folder = GetExeDir();
	CString filePath = folder + _T("\\pumpParams_config.txt");

	CStdioFile file;

	if (file.Open(filePath,
		CFile::modeCreate | CFile::modeWrite | CFile::typeText))
	{
		CString content;

		content.Format(L"absPosition0=%d"
			L"\nabsPosition1=%d"
			L"\ntargetPosition0=%d"
			L"\ntargetPosition1=%d"
			L"\ncurrPosition=%d"
			L"\nbinning0=%d"
			L"\nbinning1=%d"
			L"\nmeas_powers0=%f"
			L"\nmeas_powers1=%f"
			L"\nmeas_angle0=%f"
			L"\nmeas_angle1=%f"
			L"\nrealToStep=%f"
			L"\nstart0=%f"
			L"\nstart1=%f"
			L"\nend0=%f"
			L"\nend1=%f"
			, m_pPumpParams->absPosition[0]
			, m_pPumpParams->absPosition[1]
			, m_pPumpParams->targetPosition[0]
			, m_pPumpParams->targetPosition[1]
			, m_pPumpParams->currPosition
			, m_pPumpParams->binning[0]
			, m_pPumpParams->binning[1]
			, m_pPumpParams->meas_powers[0]
			, m_pPumpParams->meas_powers[1]
			, m_pPumpParams->meas_angles[0]
			, m_pPumpParams->meas_angles[1]
			, m_pPumpParams->real_to_step
			, m_pPumpParams->starts[0]
			, m_pPumpParams->starts[1]
			, m_pPumpParams->ends[0]
			, m_pPumpParams->ends[1]
		);
		file.WriteString(content);
		file.Close();
	}
	return;
}

void CPumpPower::OnBnClickedButton1()
{
	// TODO: Add your control notification handler code here
	//UpdateData(TRUE);
	m_pPumpParams->meas_angles[1] = (m_pPumpParams->currPosition - m_pPumpParams->absPosition[0]) / m_pPumpParams->real_to_step;
	m_min_angle = m_pPumpParams->meas_angles[1];
	UpdateData(FALSE);
	saveConfigs();
}

void CPumpPower::OnBnClickedButton2()
{
	// TODO: Add your control notification handler code here
	//UpdateData(TRUE);
	m_pPumpParams->meas_angles[0] = (m_pPumpParams->currPosition - m_pPumpParams->absPosition[0]) / m_pPumpParams->real_to_step;
	m_max_angle = m_pPumpParams->meas_angles[0];
	UpdateData(FALSE);
	saveConfigs();
}

void CPumpPower::loadConfigs()
{
	CString folder = GetExeDir();
	CString filePath = folder + _T("\\pumpParams_config.txt");

	CStdioFile file;
	if (!file.Open(filePath, CFile::modeRead | CFile::typeText))
	{
		AfxMessageBox(L"No pump Params config file found.");
		return;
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

		if (key == _T("absPosition0"))
		{
			m_pPumpParams->absPosition[0] = _ttoi(value);
		}
		else if (key == _T("absPosition1"))
		{
			m_pPumpParams->absPosition[1] = _ttoi(value);
		} 
		else if (key == _T("targetPosition0"))
		{
			m_pPumpParams->targetPosition[0] = _ttoi(value);
		}
		else if (key == _T("targetPosition1"))
		{
			m_pPumpParams->targetPosition[1] = _ttoi(value);
		}
		else if (key == _T("currPosition"))
		{
			m_pPumpParams->currPosition = _ttoi(value);
		}
		else if (key == _T("binning0"))
		{
			m_pPumpParams->binning[0] = _ttoi(value);
		}
		else if (key == _T("binning1"))
		{
			m_pPumpParams->binning[1] = _ttoi(value);
		}
		else if (key == _T("meas_powers0"))
		{
			m_pPumpParams->meas_powers[0] = _tstof(value);
		}
		else if (key == _T("meas_powers1"))
		{
			m_pPumpParams->meas_powers[1] = _tstof(value);
		}
		else if (key == _T("meas_angle0"))
		{
			m_pPumpParams->meas_angles[0] = _tstof(value);
		}
		else if (key == _T("meas_angle1"))
		{
			m_pPumpParams->meas_angles[1] = _tstof(value);
		}
		else if (key == _T("realToStep"))
		{
			m_pPumpParams->real_to_step = _tstof(value);
		}
		else if (key == _T("start0"))
		{
			m_pPumpParams->starts[0] = _tstof(value);
		}
		else if (key == _T("start1"))
		{
			m_pPumpParams->starts[1] = _tstof(value);
		}
		else if (key == _T("end0"))
		{
			m_pPumpParams->ends[0] = _tstof(value);
		}
		else if (key == _T("end1"))
		{
			m_pPumpParams->ends[1] = _tstof(value);
		}
	}

	file.Close();

	float angle = (m_pPumpParams->currPosition - m_pPumpParams->absPosition[0]) / m_pPumpParams->real_to_step;
	float pow = angleToPow(angle, m_pPumpParams->meas_powers[0], m_pPumpParams->meas_powers[1], m_pPumpParams->meas_angles[1]);

	m_power_binning = m_pPumpParams->binning[0];
	m_power_start = m_pPumpParams->starts[0];
	m_power_end = m_pPumpParams->ends[0];
	m_target_power = pow;
	m_max_angle = m_pPumpParams->meas_angles[0];
	m_min_angle = m_pPumpParams->meas_angles[1];
	m_max_power = m_pPumpParams->meas_powers[0];
	m_min_power = m_pPumpParams->meas_powers[1];
	UpdateData(FALSE);
}

void CPumpPower::updatePosition(int state) {
	saveConfigs();
	float angle = (m_pPumpParams->currPosition - m_pPumpParams->absPosition[0]) / m_pPumpParams->real_to_step;
	float pow = angleToPow(angle, m_pPumpParams->meas_powers[0], m_pPumpParams->meas_powers[1], m_pPumpParams->meas_angles[1]);
	CString str;
	if (state == 0) {
		str.Format(L"Current Power: %.3f mW (IDLE)", pow);
	}
	else {
		str.Format(L"Current Power: %.3f mW (Moving)", pow);
	}
	SetDlgItemText(IDC_STATIC_PUMPPOW, str);
}

double CPumpPower::powToAngle(double power, double maxpow, double minpow, double minangle) {
	double powRatio = (power - minpow) / (maxpow - minpow);
	if (powRatio > 1) {
		return 90 + minangle;
	}
	else if (powRatio < 0) {
		return minangle;
	}
	return std::asin(std::cbrt(powRatio)) * 180 / 3.14159265 + minangle;
}
double CPumpPower::angleToPow(double angle, double maxpow, double minpow, double minangle) {
	double angleRel = angle - minangle;
	angleRel = angleRel * 3.141592653 / 180;
	return fabs(std::sin(angleRel) * std::sin(angleRel) * std::sin(angleRel)) * (maxpow - minpow) + minpow;
}