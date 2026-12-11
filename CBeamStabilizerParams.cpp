// CBeamStabilizerParams.cpp : implementation file
//

#include "pch.h"
#include "beamStabilizer.h"
#include "afxdialogex.h"
#include "CBeamStabilizerParams.h"
#include "beamStabilizerParams.h"

// CBeamStabilizerParams dialog

IMPLEMENT_DYNAMIC(CBeamStabilizerParams, CDialogEx)

CBeamStabilizerParams::CBeamStabilizerParams(CWnd* pParent /*=nullptr*/)
	: CDialogEx(IDD_CBEAMSTABILIZERPARAMS, pParent)
	, m_camera_contrast(0)
	, m_exposure(0)
	, m_max_stabilization_range(0)
	, m_min_stabilization_range(0)
	, m_internal_iteration(0)
	, m_directive_time(0)
	, m_integration_time(0)
	, m_enable_perf_mode(FALSE)
	, m_axis_x_frequency(0)
	, m_axis_x_voltage(0)
	, m_axis_y_frequency(0)
	, m_axis_y_voltage(0)
{

}

CBeamStabilizerParams::~CBeamStabilizerParams()
{
}

void CBeamStabilizerParams::DoDataExchange(CDataExchange* pDX)
{
	CDialogEx::DoDataExchange(pDX);
	DDX_Control(pDX, IDC_COMBO1, m_camera_index);
	DDX_Control(pDX, IDC_COMBO22, m_axis_x_index);
	DDX_Control(pDX, IDC_COMBO23, m_axis_y_index);
	DDX_Text(pDX, IDC_EDIT1, m_camera_contrast);
	DDX_Text(pDX, IDC_EDIT22, m_exposure);
	DDX_Text(pDX, IDC_EDIT50, m_max_stabilization_range);
	DDX_Text(pDX, IDC_EDIT56, m_min_stabilization_range);
	DDX_Text(pDX, IDC_EDIT51, m_internal_iteration);
	DDX_Text(pDX, IDC_EDIT52, m_directive_time);
	DDX_Text(pDX, IDC_EDIT53, m_integration_time);
	DDX_Radio(pDX, IDC_RADIO1, m_enable_perf_mode);
	DDX_Text(pDX, IDC_EDIT54, m_axis_x_frequency);
	DDX_Text(pDX, IDC_EDIT55, m_axis_x_voltage);
	DDX_Text(pDX, IDC_EDIT57, m_axis_y_frequency);
	DDX_Text(pDX, IDC_EDIT59, m_axis_y_voltage);
}


BEGIN_MESSAGE_MAP(CBeamStabilizerParams, CDialogEx)
	ON_BN_CLICKED(IDOK2, &CBeamStabilizerParams::OnBnClickedOk2)
    ON_BN_CLICKED(IDOK, &CBeamStabilizerParams::OnBnClickedOk)
END_MESSAGE_MAP()


// CBeamStabilizerParams message handlers
static CString GetExeDir()
{
	TCHAR path[MAX_PATH] = { 0 };
	GetModuleFileName(nullptr, path, MAX_PATH);

	PathRemoveFileSpec(path);
	return CString(path);
}

void CBeamStabilizerParams::SaveParamsToFile() {
    UpdateData(TRUE);
    m_pBeamStabilizerParams->camera_series[m_pBeamStabilizerParams->page_selected] = m_camera_index.GetCurSel();
    m_pBeamStabilizerParams->camera_contrasts[m_pBeamStabilizerParams->page_selected] = m_camera_contrast;
    m_pBeamStabilizerParams->camera_exposures[m_pBeamStabilizerParams->page_selected] = m_exposure;
    m_pBeamStabilizerParams->max_position_range[m_pBeamStabilizerParams->page_selected] = m_max_stabilization_range;
    m_pBeamStabilizerParams->min_stabilization_range[m_pBeamStabilizerParams->page_selected] = m_min_stabilization_range;
    m_pBeamStabilizerParams->directive_time[m_pBeamStabilizerParams->page_selected] = m_directive_time;
    m_pBeamStabilizerParams->internal_iteration[(m_pBeamStabilizerParams->page_selected - m_pBeamStabilizerParams->page_selected % 2) / 2] = m_internal_iteration;
    m_pBeamStabilizerParams->enable_perf_mode[(m_pBeamStabilizerParams->page_selected - m_pBeamStabilizerParams->page_selected % 2) / 2] = !m_enable_perf_mode;

    m_pBeamStabilizerParams->axis_series[m_pBeamStabilizerParams->page_selected * 2] = m_axis_x_index.GetCurSel() + 1;
    m_pBeamStabilizerParams->axis_frequencies[m_pBeamStabilizerParams->page_selected * 2] = m_axis_x_frequency;
    m_pBeamStabilizerParams->axis_voltages[m_pBeamStabilizerParams->page_selected * 2] = m_axis_x_voltage;
    m_pBeamStabilizerParams->axis_series[m_pBeamStabilizerParams->page_selected * 2 + 1] = m_axis_y_index.GetCurSel() + 1;
    m_pBeamStabilizerParams->axis_frequencies[m_pBeamStabilizerParams->page_selected * 2 + 1] = m_axis_y_frequency;
    m_pBeamStabilizerParams->axis_voltages[m_pBeamStabilizerParams->page_selected * 2 + 1] = m_axis_y_voltage;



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
    WriteIntArray(m_pBeamStabilizerParams->camera_series, 4);
    WriteFloatArray(m_pBeamStabilizerParams->camera_contrasts, 4);
    WriteIntArray(m_pBeamStabilizerParams->camera_exposures, 4);
    WriteFloatArray(m_pBeamStabilizerParams->max_position_range, 4);
    WriteFloatArray(m_pBeamStabilizerParams->min_stabilization_range, 4);

    WriteIntArray(m_pBeamStabilizerParams->internal_iteration, 2);
    WriteFloatArray(m_pBeamStabilizerParams->directive_time, 4);
    WriteFloatArray(m_pBeamStabilizerParams->integration_time, 2);
    WriteBoolArray(m_pBeamStabilizerParams->enable_perf_mode, 2);

    WriteIntArray(m_pBeamStabilizerParams->axis_series, 8);
    WriteIntArray(m_pBeamStabilizerParams->axis_frequencies, 8);
    WriteIntArray(m_pBeamStabilizerParams->axis_voltages, 8);
    WriteFloatArray(m_pBeamStabilizerParams->centers, 8);
    WriteFloatArray(m_pBeamStabilizerParams->stp_to_px, 16);
    WriteFloatArray(m_pBeamStabilizerParams->angle_by_def, 8);

    file.Close();
}


void CBeamStabilizerParams::InitializeStabilizerParamsPage() {
    CString inner;
    int i01;
    for (i01 = 0; i01 < 4; i01++)
    {
        inner.Format(_T("%d"), i01);
        m_camera_index.AddString(inner);

        inner.Format(_T("%d"), i01 + 1);
        m_axis_x_index.AddString(inner);
        m_axis_y_index.AddString(inner);
    }
    
    m_camera_index.SetCurSel(m_pBeamStabilizerParams->camera_series[m_pBeamStabilizerParams->page_selected]);


    m_camera_contrast = m_pBeamStabilizerParams->camera_contrasts[m_pBeamStabilizerParams->page_selected];
    m_exposure = m_pBeamStabilizerParams->camera_exposures[m_pBeamStabilizerParams->page_selected];
    m_max_stabilization_range = m_pBeamStabilizerParams->max_position_range[m_pBeamStabilizerParams->page_selected];
    m_min_stabilization_range = m_pBeamStabilizerParams->min_stabilization_range[m_pBeamStabilizerParams->page_selected];
    m_directive_time = m_pBeamStabilizerParams->directive_time[m_pBeamStabilizerParams->page_selected];
    m_internal_iteration = m_pBeamStabilizerParams->internal_iteration[(m_pBeamStabilizerParams->page_selected - m_pBeamStabilizerParams->page_selected % 2) / 2];
    m_integration_time = m_pBeamStabilizerParams->integration_time[(m_pBeamStabilizerParams->page_selected - m_pBeamStabilizerParams->page_selected % 2) / 2];
    m_enable_perf_mode = !m_pBeamStabilizerParams->enable_perf_mode[(m_pBeamStabilizerParams->page_selected - m_pBeamStabilizerParams->page_selected % 2) / 2];


    m_axis_x_index.SetCurSel(m_pBeamStabilizerParams->axis_series[m_pBeamStabilizerParams->page_selected * 2] - 1);
    m_axis_y_index.SetCurSel(m_pBeamStabilizerParams->axis_series[m_pBeamStabilizerParams->page_selected * 2 + 1] - 1);
    m_axis_x_frequency = m_pBeamStabilizerParams->axis_frequencies[m_pBeamStabilizerParams->page_selected * 2];
    m_axis_x_voltage = m_pBeamStabilizerParams->axis_voltages[m_pBeamStabilizerParams->page_selected * 2];
    m_axis_y_frequency = m_pBeamStabilizerParams->axis_frequencies[m_pBeamStabilizerParams->page_selected * 2 + 1];
    m_axis_y_voltage = m_pBeamStabilizerParams->axis_voltages[m_pBeamStabilizerParams->page_selected * 2 + 1];

    CString str;
    str.Format(L"'Rotation' Angle: %.2f rad", m_pBeamStabilizerParams->angle_by_def[m_pBeamStabilizerParams->page_selected * 2]);
    SetDlgItemText(IDC_STATIC_PZX_ROTATION, str);

    str.Format(L"'Rotation' Angle: %.2f rad", m_pBeamStabilizerParams->angle_by_def[m_pBeamStabilizerParams->page_selected * 2 + 1]);
    SetDlgItemText(IDC_STATIC_PZY_ROTATION, str);

    str.Format(L"Step To Pixel (positive): %.2f", m_pBeamStabilizerParams->stp_to_px[m_pBeamStabilizerParams->page_selected * 4]);
    SetDlgItemText(IDC_STATIC_PZX_STPPOS, str);
    str.Format(L"Step To Pixel (negative): %.2f", m_pBeamStabilizerParams->stp_to_px[m_pBeamStabilizerParams->page_selected * 4 + 1]);
    SetDlgItemText(IDC_STATIC_PZX_STPNEG, str);

    str.Format(L"Step To Pixel (positive): %.2f", m_pBeamStabilizerParams->stp_to_px[m_pBeamStabilizerParams->page_selected * 4 + 2]);
    SetDlgItemText(IDC_STATIC_PZY_STPPOS, str);
    str.Format(L"Step To Pixel (negative): %.2f", m_pBeamStabilizerParams->stp_to_px[m_pBeamStabilizerParams->page_selected * 4 + 3]);
    SetDlgItemText(IDC_STATIC_PZY_STPNEG, str);

    UpdateData(FALSE);
}

void CBeamStabilizerParams::OnBnClickedOk2()
{
	// TODO: Add your control notification handler code here
    SaveParamsToFile();
}

void CBeamStabilizerParams::OnBnClickedOk()
{
    // TODO: Add your control notification handler code here
    SaveParamsToFile();
    CDialogEx::OnOK();
}
