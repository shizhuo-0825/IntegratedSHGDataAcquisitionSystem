// ============================================================
// 在 CbeamStabilizerDlg.h 中添加以下声明
// ============================================================

#pragma once

#include "BeamStabilizerModule.h"

class CbeamStabilizerDlg : public CDialogEx
{
    // ... 其他成员 ...

public:
    // 按钮点击事件处理函数
    afx_msg void OnBnClickedProcessButton();
    afx_msg void OnBnClickedCalibrateButton();  // 标定按钮：弹出 OpenCV 窗口选择 ROI
    
    // 如果需要亚像素版本：
    // afx_msg void OnBnClickedProcessButton_Subpixel();

    // 成员变量（如果还没有的话）：
    CString m_file_path;  // .asc 文件路径
    
    // ROI 坐标（可选，如果从配置文件读取则不需要）
    // int m_roi_x1, m_roi_y1, m_roi_x2, m_roi_y2;

protected:
    DECLARE_MESSAGE_MAP()
};

// ============================================================
// 在 CbeamStabilizerDlg.cpp 的消息映射中添加：
// ============================================================
/*
BEGIN_MESSAGE_MAP(CbeamStabilizerDlg, CDialogEx)
    // ... 其他消息映射 ...
    ON_BN_CLICKED(IDC_BUTTON_PROCESS, &CbeamStabilizerDlg::OnBnClickedProcessButton)
    ON_BN_CLICKED(IDC_BUTTON_CALIBRATE, &CbeamStabilizerDlg::OnBnClickedCalibrateButton)
END_MESSAGE_MAP()
*/
