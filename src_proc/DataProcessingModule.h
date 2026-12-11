#pragma once

#include <vector>
#include <cmath>
#include <string>
#include <fstream>
#include <sstream>
#include <limits>

// 简单二维点结构，方便在 MFC 中用 CPoint 转换
struct PointF
{
    double x;
    double y;
};

// 统一参数
struct BeamParams
{
    int    width;       // 图像宽
    int    height;      // 图像高
    double peakRatio;   // 相对强度阈值，例如 0.5
    int    dr;          // 径向带半宽（总宽度约为 2*dr）
    double thrN;        // 强度阈值：mean + thrN * std
    int    angleBins;   // 角度 bin 数，例如 360
    double noiseLevel;
};

// 统一径向带积分的结果
struct BandResult
{
    std::vector<double> energy;      // 每个角度 bin 的积分能量
    std::vector<PointF> peakPoints;  // 用来做中心优化的峰值位置（已剔除弱峰）
    std::vector<PointF> bandPoints;  // 积分带内采样过的点（可选）

    int    rLeft = 0;   // 积分半径左边界
    int    rRight = 0;  // 积分半径右边界
    PointF center{};    // 使用的中心（整数或亚像素）
};

// 只做整数像素中心的流程：
//  - 输入灰度图 img（width * height，按行存储）
//  - ROI 由 (x1, y1)-(x2, y2) 给出
//  - 输出整数中心 + 统一径向带 + 每角度能量
//
// 返回 false 说明失败（例如没有找到足够峰值）
bool ComputeIntegerCenterAndBand(
    const std::vector<double>& img,
    const BeamParams&          params,
    int                        x1,
    int                        y1,
    int                        x2,
    int                        y2,
    BandResult&                outResult);

// 含亚像素中心优化 + 1% outlier 剔除的流程：
//  - 先用 ROI 中心做一次寻峰
//  - 基于这些峰值做亚像素中心优化
//  - 剔除半径最大的约 1% 峰值，再优化一次中心
//  - 用最终亚像素中心重新做统一径向带积分
//
// 返回 false 同样表示失败（如峰值不足）
bool ComputeSubpixelCenterAndBand(
    const std::vector<double>& img,
    const BeamParams&          params,
    int                        x1,
    int                        y1,
    int                        x2,
    int                        y2,
    BandResult&                outResult);

// ========= 文件 I/O 和预处理 =========

// 读取 .asc 文件
// 返回 false 表示文件读取失败
bool LoadAscFile(const std::string& filePath, std::vector<double>& outImg, int& outWidth, int& outHeight);

// 图像预处理：修复 hot pixel + 高斯模糊
void PreprocessImage(const std::vector<double>& src,
                     std::vector<double>&       dst,
                     int                        width,
                     int                        height,
                     double                     hotN      = 3.0,
                     int                        hotWindow = 3,
                     double                     blurSigma = 1.2);

// ========= 图像保存（使用 matplotlib + scienceplots） =========

// 保存标注图片（带峰值点和中心）
// 使用 Python matplotlib 脚本绘制，支持 Nature 期刊风格
bool SaveAnnotatedImage(const std::vector<double>& img,
                        int                        width,
                        int                        height,
                        const std::vector<PointF>& peakPoints,
                        const PointF&              center,
                        const std::string&         filePath,
                        const std::string&         pythonExe = "python",
                        const std::string&         scriptPath = "plot_results.py");

// 保存带积分带的图片（两个同心圆）
bool SaveBandImage(const std::vector<double>& img,
                   int                        width,
                   int                        height,
                   const PointF&              center,
                   int                        rLeft,
                   int                        rRight,
                   const std::string&         filePath,
                   const std::string&         pythonExe = "python",
                   const std::string&         scriptPath = "plot_results.py");

// 保存组合图：原始图片和 pedal plot 上下排列
bool SaveCombinedPlot(const std::vector<double>& imgRaw,
                      int                        width,
                      int                        height,
                      const std::vector<double>& energy,
                      const std::string&         title,
                      const std::string&         filePath,
                      const std::string&         pythonExe = "python",
                      const std::string&         scriptPath = "plot_results.py");

// 保存 pedal plot 序列数据（角度和能量）
// 保存为 CSV 格式：angle_deg,energy
bool SavePedalPlotData(const std::vector<double>& energy,
                       const std::string&         filePath);

// ========= ROI 标定（使用 OpenCV 交互） =========

// ROI 标定：通过 OpenCV 显示图像，双击选择两个角点作为 ROI
//
// 参数：
//   img          - 图像数据（预处理后的灰度图，按行存储）
//   width, height - 图像尺寸
//   x1, y1, x2, y2 - 输出：ROI 两个角点坐标
//   doCalibration - 为 true 时弹出 OpenCV 窗口进行交互标定；为 false 时从配置文件加载
//   configPath   - ROI 配置文件路径（默认 config/andor_config.txt）
//
// 返回：true 表示成功获取 ROI，false 表示失败
//
// 使用方式：将 doCalibration 改为 true 可强制进行标定修正
bool CalibrateRoi(const std::vector<double>& img,
                  int                        width,
                  int                        height,
                  int&                       x1,
                  int&                       y1,
                  int&                       x2,
                  int&                       y2,
                  bool                       doCalibration = false,
                  const std::string&         configPath = "config/andor_config.txt");


//PSHG Functions
double ComputeMedian(std::vector<double>& data);

double EstimateBackgroundMAD(
    const std::vector<double>& src,
    int width,
    int height,
    int left,
    int right,
    int top,
    int bottom,
    int maxIter = 5,
    double k = 3.0);

double ComputeSignal(
    const std::vector<double>& src,
    int width,
    int height,
    int left,
    int right,
    int top,
    int bottom,
    double background);