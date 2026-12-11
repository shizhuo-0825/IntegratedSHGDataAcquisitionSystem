// ============================================================
// CbeamStabilizerDlg 集成代码
// 在 CbeamStabilizerDlg.cpp 中添加以下代码
// ============================================================

#include "stdafx.h"
#include "BeamStabilizerModule.h"
#include <shlwapi.h>  // PathFileExists, PathCombine
#include <io.h>       // _access

// 假设你的对话框类中有成员变量：
// CString m_file_path;  // .asc 文件路径
// 还需要一个成员变量存储 ROI 坐标：
// int m_roi_x1, m_roi_y1, m_roi_x2, m_roi_y2;

// 从配置文件读取 ROI（与 Python 版本一致，已由 CalibrateRoi 内部实现，此处保留作备用）
bool LoadRoiFromConfig(int& x1, int& y1, int& x2, int& y2)
{
    return CalibrateRoi(std::vector<double>(), 0, 0, x1, y1, x2, y2, false, "config\\andor_config.txt");
}

// 按钮点击事件处理函数
void CbeamStabilizerDlg::OnBnClickedProcessButton()
{
    // 1. 检查文件路径是否有效
    if (m_file_path.IsEmpty())
    {
        AfxMessageBox(_T("请先选择 .asc 文件！"), MB_OK | MB_ICONWARNING);
        return;
    }

    // 检查文件是否存在
    if (_access(CT2A(m_file_path), 0) != 0)
    {
        CString msg;
        msg.Format(_T("文件不存在：\n%s"), m_file_path);
        AfxMessageBox(msg, MB_OK | MB_ICONERROR);
        return;
    }

    // 检查文件扩展名
    CString ext = PathFindExtension(m_file_path);
    if (ext.CompareNoCase(_T(".asc")) != 0)
    {
        CString msg;
        msg.Format(_T("文件不是 .asc 格式：\n%s"), m_file_path);
        AfxMessageBox(msg, MB_OK | MB_ICONERROR);
        return;
    }

    // 2. 读取 .asc 文件
    std::vector<double> imgRaw;
    int width = 0, height = 0;
    
    CStringA ascPathA(m_file_path);
    if (!LoadAscFile(std::string(ascPathA), imgRaw, width, height))
    {
        CString msg;
        msg.Format(_T("无法读取 .asc 文件：\n%s"), m_file_path);
        AfxMessageBox(msg, MB_OK | MB_ICONERROR);
        return;
    }

    if (imgRaw.empty() || width <= 0 || height <= 0)
    {
        AfxMessageBox(_T("图像数据无效！"), MB_OK | MB_ICONERROR);
        return;
    }

    // 4. 预处理图像
    std::vector<double> imgProcessed;
    PreprocessImage(imgRaw, imgProcessed, width, height, 3.0, 1.2);

    // 5. 读取或标定 ROI
    int x1, y1, x2, y2;
    const bool doCalibration = false;  // 改为 true 时弹出 OpenCV 窗口进行 ROI 标定修正

    if (doCalibration)
    {
        // 标定模式：用 OpenCV 显示图像，双击选择两个角点
        if (!CalibrateRoi(imgProcessed, width, height, x1, y1, x2, y2, true, "config\\andor_config.txt"))
        {
            AfxMessageBox(_T("标定失败或已取消！"), MB_OK | MB_ICONERROR);
            return;
        }
    }
    else
    {
        // 从配置文件加载
        if (!CalibrateRoi(imgProcessed, width, height, x1, y1, x2, y2, false, "config\\andor_config.txt"))
        {
            AfxMessageBox(_T("无法读取 ROI 配置！\n请将 doCalibration 改为 true 进行标定，或点击标定按钮。"), MB_OK | MB_ICONERROR);
            return;
        }
    }

    // 6. 设置处理参数
    BeamParams params;
    params.width     = width;
    params.height    = height;
    params.peakRatio = 0.5;
    params.dr        = 5;
    params.thrN      = 3.0;
    params.angleBins = 360;

    // 7. 执行处理（使用整数中心版本，如果需要亚像素版本，改用 ComputeSubpixelCenterAndBand）
    BandResult result;
    if (!ComputeIntegerCenterAndBand(imgProcessed, params, x1, y1, x2, y2, result))
    {
        AfxMessageBox(_T("处理失败！\n可能原因：未找到足够的峰值点。"), MB_OK | MB_ICONERROR);
        return;
    }

    // 8. 确定输出目录
    TCHAR drive[_MAX_DRIVE];
    TCHAR dir[_MAX_DIR];
    TCHAR fname[_MAX_FNAME];
    TCHAR ext[_MAX_EXT];
    _tsplitpath_s(m_file_path, drive, _MAX_DRIVE, dir, _MAX_DIR, fname, _MAX_FNAME, ext, _MAX_EXT);

    CString outputDir;
    outputDir.Format(_T("%s%sbs_output"), drive, dir);
    
    // 创建输出目录（如果不存在）
    if (!PathFileExists(outputDir))
    {
        if (!CreateDirectory(outputDir, NULL))
        {
            CString msg;
            msg.Format(_T("无法创建输出目录：\n%s"), outputDir);
            AfxMessageBox(msg, MB_OK | MB_ICONERROR);
            return;
        }
    }

    // 9. 配置 Python 路径
    CString pythonExe = _T("python");  // 如果在 PATH 中，或使用完整路径如 _T("C:\\Python39\\python.exe")
    CString scriptPath = _T("plot_results.py");  // Python 脚本路径（相对或绝对路径）

    // 10. 保存结果图片
    CString baseName(fname);
    
    // 10.1 保存标注图片
    CString annotatedPath;
    annotatedPath.Format(_T("%s\\%s_annotated.png"), outputDir, baseName);
    CStringA annotatedPathA(annotatedPath);
    CStringA pythonExeA(pythonExe);
    CStringA scriptPathA(scriptPath);
    if (!SaveAnnotatedImage(imgProcessed, width, height, result.peakPoints, result.center, 
                           std::string(annotatedPathA), std::string(pythonExeA), std::string(scriptPathA)))
    {
        AfxMessageBox(_T("保存标注图片失败！\n请检查 Python 环境和脚本路径。"), MB_OK | MB_ICONWARNING);
    }

    // 10.2 保存带积分带的图片
    CString bandPath;
    bandPath.Format(_T("%s\\%s_band.png"), outputDir, baseName);
    CStringA bandPathA(bandPath);
    if (!SaveBandImage(imgProcessed, width, height, result.center, result.rLeft, result.rRight, 
                      std::string(bandPathA), std::string(pythonExeA), std::string(scriptPathA)))
    {
        AfxMessageBox(_T("保存积分带图片失败！\n请检查 Python 环境和脚本路径。"), MB_OK | MB_ICONWARNING);
    }

    // 10.3 保存组合图（原始图片和 pedal plot）
    CString combinedPath;
    combinedPath.Format(_T("%s\\%s_combined.png"), outputDir, baseName);
    CStringA combinedPathA(combinedPath);
    CString title;
    title.Format(_T("%s - Original & Pedal Plot"), baseName);
    CStringA titleA(title);
    if (!SaveCombinedPlot(imgRaw, width, height, result.energy, std::string(titleA), 
                         std::string(combinedPathA), std::string(pythonExeA), std::string(scriptPathA)))
    {
        AfxMessageBox(_T("保存组合图失败！\n请检查 Python 环境和脚本路径。"), MB_OK | MB_ICONWARNING);
    }

    // 10.4 保存 pedal plot 序列数据（CSV 格式）
    CString dataPath;
    dataPath.Format(_T("%s\\%s_pedal_plot_data.csv"), outputDir, baseName);
    CStringA dataPathA(dataPath);
    if (!SavePedalPlotData(result.energy, std::string(dataPathA)))
    {
        AfxMessageBox(_T("保存 pedal plot 数据失败！"), MB_OK | MB_ICONWARNING);
    }

    // 11. 显示成功消息
    CString msg;
    msg.Format(_T("处理完成！\n\n结果已保存到：\n%s\n\n生成的文件：\n- %s_annotated.png\n- %s_band.png\n- %s_combined.png\n- %s_pedal_plot_data.csv\n\n中心坐标：(%.2f, %.2f)\n积分半径：[%d, %d]"),
               outputDir,
               baseName, baseName, baseName, baseName,
               result.center.x, result.center.y,
               result.rLeft, result.rRight);
    AfxMessageBox(msg, MB_OK | MB_ICONINFORMATION);

    // 可选：打开输出文件夹
    // ShellExecute(NULL, _T("open"), outputDir, NULL, NULL, SW_SHOWNORMAL);
}

// ============================================================
// 标定按钮：弹出 OpenCV 窗口，双击选择 ROI 两个角点
// ============================================================

void CbeamStabilizerDlg::OnBnClickedCalibrateButton()
{
    if (m_file_path.IsEmpty())
    {
        AfxMessageBox(_T("请先选择 .asc 文件！"), MB_OK | MB_ICONWARNING);
        return;
    }

    if (_access(CT2A(m_file_path), 0) != 0)
    {
        CString msg;
        msg.Format(_T("文件不存在：\n%s"), m_file_path);
        AfxMessageBox(msg, MB_OK | MB_ICONERROR);
        return;
    }

    std::vector<double> imgRaw;
    int width = 0, height = 0;
    CStringA ascPathA(m_file_path);
    if (!LoadAscFile(std::string(ascPathA), imgRaw, width, height))
    {
        AfxMessageBox(_T("无法读取 .asc 文件！"), MB_OK | MB_ICONERROR);
        return;
    }

    std::vector<double> imgProcessed;
    PreprocessImage(imgRaw, imgProcessed, width, height, 3.0, 1.2);

    int x1, y1, x2, y2;
    if (!CalibrateRoi(imgProcessed, width, height, x1, y1, x2, y2, true, "config\\andor_config.txt"))
    {
        AfxMessageBox(_T("标定失败或已取消！"), MB_OK | MB_ICONERROR);
        return;
    }

    CString msg;
    msg.Format(_T("标定完成！\n\nROI: (%d, %d) - (%d, %d)\n已保存到 config/andor_config.txt"), x1, y1, x2, y2);
    AfxMessageBox(msg, MB_OK | MB_ICONINFORMATION);
}

// ============================================================
// 如果需要使用亚像素中心优化版本，使用以下函数：
// ============================================================

void CbeamStabilizerDlg::OnBnClickedProcessButton_Subpixel()
{
    // ... 前面的代码相同，直到步骤 6 ...

    // 6. 执行处理（使用亚像素中心版本）
    BandResult result;
    if (!ComputeSubpixelCenterAndBand(imgProcessed, params, x1, y1, x2, y2, result))
    {
        AfxMessageBox(_T("处理失败！\n可能原因：未找到足够的峰值点。"), MB_OK | MB_ICONERROR);
        return;
    }

    // ... 后续保存代码相同 ...
}
