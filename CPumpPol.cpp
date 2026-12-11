// CPumpPol.cpp : implementation file
//

#include "pch.h"
#include "beamStabilizer.h"
#include "afxdialogex.h"
#include "CPumpPol.h"
#include "pumpParams.h"

// CPumpPol dialog

IMPLEMENT_DYNAMIC(CPumpPol, CDialogEx)

CPumpPol::CPumpPol(CWnd* pParent /*=nullptr*/)
	: CDialogEx(IDD_CPUMP_POL, pParent)
	, m_target_pol(0)
	, m_start_pol(0)
	, m_end_pol(90)
	, m_angle_binning(10)
	, m_enable_full_round(FALSE)
{

}

CPumpPol::~CPumpPol()
{
}

void CPumpPol::DoDataExchange(CDataExchange* pDX)
{
	CDialogEx::DoDataExchange(pDX);
	DDX_Text(pDX, IDC_EDIT1, m_target_pol);
	DDX_Text(pDX, IDC_EDIT6, m_start_pol);
	DDX_Text(pDX, IDC_EDIT7, m_end_pol);
	DDX_Text(pDX, IDC_EDIT8, m_angle_binning);
	DDX_Check(pDX, IDC_CHECK1, m_enable_full_round);
}


BEGIN_MESSAGE_MAP(CPumpPol, CDialogEx)
	ON_EN_CHANGE(IDC_EDIT1, &CPumpPol::saveConfigs)
	ON_EN_CHANGE(IDC_EDIT7, &CPumpPol::saveConfigs)
	ON_EN_CHANGE(IDC_EDIT8, &CPumpPol::saveConfigs)
	ON_EN_CHANGE(IDC_EDIT6, &CPumpPol::saveConfigs)
	ON_BN_CLICKED(IDC_CHECK1, &CPumpPol::saveConfigs)
END_MESSAGE_MAP()


// CPumpPol message handlers
static CString GetExeDir()
{
	TCHAR path[MAX_PATH] = { 0 };
	GetModuleFileName(nullptr, path, MAX_PATH);

	PathRemoveFileSpec(path);
	return CString(path);
}


// CPSHGParams message handlers
void CPumpPol::saveConfigs()
{
	UpdateData(TRUE);
	m_pPumpParams->binning[1] = m_angle_binning;
	m_pPumpParams->starts[1] = m_start_pol;
	m_pPumpParams->ends[1] = m_end_pol;
	m_pPumpParams->targetPosition[1] = m_target_pol * m_pPumpParams->real_to_step + m_pPumpParams->absPosition[1];
	m_pPumpParams->enable_full_round = m_enable_full_round;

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


void CPumpPol::loadConfigs() {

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
	m_angle_binning = m_pPumpParams->binning[1];
	m_start_pol = m_pPumpParams->starts[1];
	m_end_pol = m_pPumpParams->ends[1];
	m_target_pol = (m_pPumpParams->targetPosition[1] - m_pPumpParams->absPosition[1]) / m_pPumpParams->real_to_step;
	UpdateData(FALSE);

}

void CPumpPol::updatePosition(int state) {
	float pol = (m_pPumpParams->currPosition - m_pPumpParams->absPosition[1]) / m_pPumpParams->real_to_step;
	CString str;
	str.Format(L"Current Pol. (deg): %.3f", pol);
	SetDlgItemText(IDC_STATIC_PUMPPOL, str);
	CString stateStr = (state == 0) ? L"IDLE" : L"Moving";
	SetDlgItemText(IDC_STATIC_PUMPPOL2, stateStr);
}