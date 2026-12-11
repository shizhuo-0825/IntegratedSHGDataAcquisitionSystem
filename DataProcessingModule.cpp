#include "pch.h"
#include "DataProcessingModule.h"

#include <algorithm>
#include <numeric>
#include <fstream>
#include <sstream>
#include <limits>
#include <iomanip>
#include <windows.h>
#include <opencv2/opencv.hpp>
#include <opencv2/highgui.hpp>

namespace
{

inline int idx(int x, int y, int w)
{
    return y * w + x;
}

// 从 ROI 计算强度阈值 mean + n * std
double ComputeIntensityThreshold(const std::vector<double>& img,
                                 const BeamParams&          p,
                                 int                        x1,
                                 int                        y1,
                                 int                        x2,
                                 int                        y2)
{
    int xa = std::max(0, std::min(x1, x2));
    int xb = std::min(p.width - 1, std::max(x1, x2));
    int ya = std::max(0, std::min(y1, y2));
    int yb = std::min(p.height - 1, std::max(y1, y2));

    std::vector<double> vals;
    vals.reserve((xb - xa + 1) * (yb - ya + 1));

    for (int y = ya; y <= yb; ++y)
    {
        for (int x = xa; x <= xb; ++x)
        {
            vals.push_back(img[idx(x, y, p.width)]);
        }
    }

    if (vals.empty())
        return 0.0;

    double sum = std::accumulate(vals.begin(), vals.end(), 0.0);
    double mu  = sum / vals.size();

    double sq = 0.0;
    for (double v : vals)
    {
        double d = v - mu;
        sq += d * d;
    }
    double sigma = std::sqrt(sq / vals.size());
    return mu + p.thrN * sigma;
}

// 从 ROI 计算强度阈值 mean + n * std
double ComputeNoiseLevel(const std::vector<double>& img,
    const BeamParams& p,
    int                        x1,
    int                        y1,
    int                        x2,
    int                        y2)
{
    int xa = std::max(0, std::min(x1, x2));
    int xb = std::min(p.width - 1, std::max(x1, x2));
    int ya = std::max(0, std::min(y1, y2));
    int yb = std::min(p.height - 1, std::max(y1, y2));

    std::vector<double> vals;
    vals.reserve((xb - xa + 1) * (yb - ya + 1));

    for (int y = ya; y <= yb; ++y)
    {
        for (int x = xa; x <= xb; ++x)
        {
            vals.push_back(img[idx(x, y, p.width)]);
        }
    }

    if (vals.empty())
        return 0.0;

    double sum = std::accumulate(vals.begin(), vals.end(), 0.0);
    double mu = sum / vals.size();
    return mu * p.noiseLevel;
}


// 对整个图像做一次二值化：低于阈值的设为 0，其它保持
void ApplyIntensityFilter(const std::vector<double>& src,
                          std::vector<double>&       dst,
                          const BeamParams&          p,
                          double                     thr)
{
    dst.resize(src.size());
    for (size_t i = 0; i < src.size(); ++i)
    {
        dst[i] = (src[i] >= thr) ? src[i] : 0.0;
    }
}

// 简单一维高斯平滑，用于径向强度序列
void GaussianSmooth1D(std::vector<double>& v, double sigma)
{
    if (sigma <= 0.0 || v.size() < 3)
        return;

    int radius = std::max(1, int(std::ceil(3.0 * sigma)));
    std::vector<double> kernel(2 * radius + 1);
    double              sum = 0.0;
    for (int i = -radius; i <= radius; ++i)
    {
        double x   = i;
        double val = std::exp(-0.5 * (x * x) / (sigma * sigma));
        kernel[i + radius] = val;
        sum += val;
    }
    for (double& k : kernel)
        k /= sum;

    std::vector<double> out(v.size(), 0.0);
    const int           n = int(v.size());
    for (int i = 0; i < n; ++i)
    {
        double acc = 0.0;
        for (int k = -radius; k <= radius; ++k)
        {
            int j = i + k;
            if (j < 0)
                j = 0;
            else if (j >= n)
                j = n - 1;
            acc += v[j] * kernel[k + radius];
        }
        out[i] = acc;
    }
    v.swap(out);
}

// 在给定中心和角度方向上，采样半径 1..maxR-1 的强度
void RadialProfile(const std::vector<double>& img,
                   const BeamParams&          p,
                   double                     cx,
                   double                     cy,
                   double                     theta,
                   int                        maxR,
                   std::vector<double>&       outVals,
                   std::vector<PointF>&       outCoords)
{
    outVals.clear();
    outCoords.clear();

    for (int r = 1; r < maxR; ++r)
    {
        double fx = cx + r * std::cos(theta);
        double fy = cy + r * std::sin(theta);
        int    x  = int(std::round(fx));
        int    y  = int(std::round(fy));
        if (x < 0 || x >= p.width || y < 0 || y >= p.height)
            break;
        outVals.push_back(img[idx(x, y, p.width)]);
        outCoords.push_back(PointF{ double(x), double(y) });
    }
}

// 寻找第一个径向峰值：dv 从正到非正的第一个索引
bool FindFirstRadialPeak(const std::vector<double>& vals,
                         int&                       outIndex,
                         double&                    outValue)
{
    const int n = int(vals.size());
    if (n < 10)
        return false;

    std::vector<double> v = vals;
    GaussianSmooth1D(v, 1.0);

    std::vector<double> dv(n - 1);
    for (int i = 0; i < n - 1; ++i)
        dv[i] = v[i + 1] - v[i];

    for (int i = 1; i < n - 1; ++i)
    {
        if (dv[i - 1] > 0.0 && dv[i] <= 0.0)
        {
            outIndex = i;
            outValue = v[i];
            return true;
        }
    }

    // 如果没有找到拐点，就取全局最大值
    int    p = int(std::max_element(v.begin(), v.end()) - v.begin());
    outIndex = p;
    outValue = v[p];
    return true;
}

// 收集所有角度上的峰值，返回强峰的峰半径和坐标
bool CollectStrongPeaks(const std::vector<double>& img,
                        const BeamParams&          p,
                        double                     cx,
                        double                     cy,
                        std::vector<double>&       outPeakR,
                        std::vector<double>&       outPeakV,
                        std::vector<PointF>&       outPeakPoints)
{
    outPeakR.clear();
    outPeakV.clear();
    outPeakPoints.clear();

    const int maxR = int(std::min(p.width, p.height) * 0.5);

    const double twoPi = 3.14159265358979323846 * 2.0;
    std::vector<double> vals;
    std::vector<PointF> coords;

    for (int i = 0; i < p.angleBins; ++i)
    {
        double theta = twoPi * double(i) / double(p.angleBins);
        RadialProfile(img, p, cx, cy, theta, maxR, vals, coords);

        int    peakIdx   = -1;
        double peakValue = 0.0;
        if (!FindFirstRadialPeak(vals, peakIdx, peakValue))
            continue;

        if (peakIdx >= 0 && peakIdx < int(coords.size()))
        {
            const PointF& pt = coords[peakIdx];
            double        dx = pt.x - cx;
            double        dy = pt.y - cy;
            double        r  = std::sqrt(dx * dx + dy * dy);

            outPeakR.push_back(r);
            outPeakV.push_back(peakValue);
            outPeakPoints.push_back(pt);
        }
    }

    if (outPeakV.empty())
        return false;

    // 剔除弱峰：只保留 v >= vmax * peakRatio
    double vmax = *std::max_element(outPeakV.begin(), outPeakV.end());
    if (vmax <= 0.0)
        return false;

    std::vector<double>       strongR;
    std::vector<double>       strongV;
    std::vector<PointF>       strongP;
    const size_t              n = outPeakR.size();
    for (size_t i = 0; i < n; ++i)
    {
        if (outPeakV[i] >= vmax * p.peakRatio)
        {
            strongR.push_back(outPeakR[i]);
            strongV.push_back(outPeakV[i]);
            strongP.push_back(outPeakPoints[i]);
        }
    }

    if (strongR.empty())
        return false;

    outPeakR.swap(strongR);
    outPeakV.swap(strongV);
    outPeakPoints.swap(strongP);
    return true;
}

// 根据峰半径确定统一径向带 [rLeft, rRight]
bool ComputeBandFromPeaks(const std::vector<double>& peakR,
                          const BeamParams&          p,
                          int&                       rLeft,
                          int&                       rRight)
{
    if (peakR.empty())
        return false;

    double sum = std::accumulate(peakR.begin(), peakR.end(), 0.0);
    double mu  = sum / peakR.size();
    int    rMean = int(std::round(mu));

    rLeft  = std::max(1, rMean - p.dr);
    rRight = rMean + p.dr;
    return true;
}

void IntegrateBand(const std::vector<double>& img,
    const BeamParams& p,
    double                     cx,
    double                     cy,
    double                     noise,
    double                     threshold,
    int                        rLeft,
    int                        rRight,
    std::vector<double>& outEnergy,
    std::vector<PointF>& outBandPoints)
{
    // 先做阈值滤波
    //std::vector<double> filteredImg;
    //ApplyIntensityFilter(img, filteredImg, p, threshold);

    double bgvalue = noise * p.noiseLevel;

    outEnergy.assign(p.angleBins, 0.0);
    outBandPoints.clear();

    const double twoPi = 3.14159265358979323846 * 2.0;
    for (int i = 0; i < p.angleBins; ++i)
    {
        double theta = twoPi * double(i) / double(p.angleBins);
        for (int r = rLeft; r <= rRight; ++r)
        {
            double fx = cx + r * std::cos(theta);
            double fy = cy + r * std::sin(theta);
            int    x = int(std::round(fx));
            int    y = int(std::round(fy));
            if (x < 0 || x >= p.width || y < 0 || y >= p.height)
                continue;

            double v = img[idx(x, y, p.width)];

            // 每个像素减去背景常数
            v -= bgvalue;

            // 如果你不希望出现负数，可以截断：
            if (v < 0.0)
                v = 0.0;

            outEnergy[i] += v;
            outBandPoints.push_back(PointF{ double(x), double(y) });
        }
    }
}

// 给定一批峰值点，计算以 center 为圆心的半径方差
double RadiusVariance(const std::vector<PointF>& pts, const PointF& center)
{
    if (pts.size() < 2)
        return 0.0;

    std::vector<double> rs;
    rs.reserve(pts.size());
    for (const auto& p : pts)
    {
        double dx = p.x - center.x;
        double dy = p.y - center.y;
        rs.push_back(std::sqrt(dx * dx + dy * dy));
    }

    double sum = std::accumulate(rs.begin(), rs.end(), 0.0);
    double mu  = sum / rs.size();
    double sq  = 0.0;
    for (double r : rs)
    {
        double d = r - mu;
        sq += d * d;
    }
    return sq / rs.size();
}

// 在整数网格上，搜索 ROI 内使半径方差最小的整数中心
bool FindBestIntegerCenter(const std::vector<PointF>& pts,
                           int                        x1,
                           int                        y1,
                           int                        x2,
                           int                        y2,
                           PointF&                    outCenter)
{
    if (pts.empty())
        return false;

    int xa = std::min(x1, x2);
    int xb = std::max(x1, x2);
    int ya = std::min(y1, y2);
    int yb = std::max(y1, y2);

    double bestVar = std::numeric_limits<double>::infinity();
    PointF bestC{ double(xa), double(ya) };

    const int step = 2; // 和 Python 一致，步长 2 像素
    for (int y = ya; y <= yb; y += step)
    {
        for (int x = xa; x <= xb; x += step)
        {
            PointF c{ double(x), double(y) };
            double v = RadiusVariance(pts, c);
            if (v < bestVar)
            {
                bestVar = v;
                bestC   = c;
            }
        }
    }

    outCenter = bestC;
    return true;
}

// 简单的亚像素局部搜索（“爬山+缩步长”），在当前位置附近寻找更小的半径方差
PointF RefineCenterSubpixel(const std::vector<PointF>& pts, const PointF& start)
{
    if (pts.empty())
        return start;

    PointF c = start;
    double step = 1.0;
    double bestVar = RadiusVariance(pts, c);

    const double minStep = 0.05;
    const int    maxIter = 200;

    for (int iter = 0; iter < maxIter && step > minStep; ++iter)
    {
        bool improved = false;
        PointF bestCandidate = c;

        // 8 邻域 + 原点
        const int dxs[9] = { -1, 0, 1, -1, 0, 1, -1, 0, 1 };
        const int dys[9] = { -1, -1, -1, 0, 0, 0, 1, 1, 1 };

        for (int k = 0; k < 9; ++k)
        {
            PointF cand{ c.x + dxs[k] * step, c.y + dys[k] * step };
            double v = RadiusVariance(pts, cand);
            if (v < bestVar)
            {
                bestVar       = v;
                bestCandidate = cand;
                improved      = true;
            }
        }

        if (improved)
        {
            c = bestCandidate;
        }
        else
        {
            step *= 0.5; // 缩小步长继续搜索
        }
    }

    return c;
}

// 按半径从大到小剔除最外层约 frac 比例的峰值点，避免极端 outlier 干扰中心
std::vector<PointF> TrimOutlierPeaksByRadius(const std::vector<PointF>& pts,
                                             const PointF&              center,
                                             double                     frac)
{
    if (pts.empty() || frac <= 0.0)
        return pts;

    const size_t n = pts.size();
    if (n <= 10)
        return pts; // 点太少就不剔除

    std::vector<double> rs(n);
    for (size_t i = 0; i < n; ++i)
    {
        double dx = pts[i].x - center.x;
        double dy = pts[i].y - center.y;
        rs[i]     = std::sqrt(dx * dx + dy * dy);
    }

    std::vector<size_t> idxs(n);
    std::iota(idxs.begin(), idxs.end(), 0);
    std::sort(idxs.begin(), idxs.end(), [&](size_t a, size_t b) { return rs[a] > rs[b]; });

    size_t k = std::max<size_t>(1, size_t(std::round(frac * double(n))));
    if (k >= n || n - k < 3)
        return pts;

    std::vector<PointF> kept;
    kept.reserve(n - k);
    for (size_t i = k; i < n; ++i)
        kept.push_back(pts[idxs[i]]);

    return kept;
}

} // namespace


bool ComputeIntegerCenterAndBand(
    const std::vector<double>& img,
    const BeamParams&          params,
    int                        x1,
    int                        y1,
    int                        x2,
    int                        y2,
    BandResult&                outResult)
{
    if (int(img.size()) != params.width * params.height)
        return false;

    // 1) 先做强度阈值过滤
    double thr = ComputeIntensityThreshold(img, params, x1, y1, x2, y2);
    double noise = ComputeNoiseLevel(img, params, x1, y1, x2, y2);
    std::vector<double> imgF;
    ApplyIntensityFilter(img, imgF, params, thr);

    // 2) 用 ROI 几何中心作为初始中心，收集所有强峰
    PointF c0{ 0.5 * (x1 + x2), 0.5 * (y1 + y2) };

    std::vector<double> peakR;
    std::vector<double> peakV;
    std::vector<PointF> peakPts;
    if (!CollectStrongPeaks(imgF, params, c0.x, c0.y, peakR, peakV, peakPts))
        return false;

    // 3) 在 ROI 内搜索整数中心，使半径方差最小
    PointF cInt;
    if (!FindBestIntegerCenter(peakPts, x1, y1, x2, y2, cInt))
        return false;

    // 4) 用整数中心重新计算强峰（可选，这里直接用已有 peakR 近似）
    int rLeft = 0, rRight = 0;
    if (!ComputeBandFromPeaks(peakR, params, rLeft, rRight))
        return false;

    // 5) 在统一径向带上积分
    std::vector<double> energy;
    std::vector<PointF> bandPts;
    IntegrateBand(img, params, cInt.x, cInt.y, noise, thr, rLeft, rRight, energy, bandPts);

    outResult.energy      = std::move(energy);
    outResult.peakPoints  = std::move(peakPts);
    outResult.bandPoints  = std::move(bandPts);
    outResult.rLeft       = rLeft;
    outResult.rRight      = rRight;
    outResult.center      = cInt;
    return true;
}


bool ComputeSubpixelCenterAndBand(
    const std::vector<double>& img,
    const BeamParams&          params,
    int                        x1,
    int                        y1,
    int                        x2,
    int                        y2,
    BandResult&                outResult)
{
    if (int(img.size()) != params.width * params.height)
        return false;

    // 1) 强度阈值过滤
    double thr = ComputeIntensityThreshold(img, params, x1, y1, x2, y2);
    double noise = ComputeNoiseLevel(img, params, x1, y1, x2, y2);
    std::vector<double> imgF;
    ApplyIntensityFilter(img, imgF, params, thr);

    // 2) 用 ROI 几何中心作为初始中心，收集强峰
    PointF c0{ 0.5 * (x1 + x2), 0.5 * (y1 + y2) };

    std::vector<double> peakR0;
    std::vector<double> peakV0;
    std::vector<PointF> peakPts0;
    if (!CollectStrongPeaks(imgF, params, c0.x, c0.y, peakR0, peakV0, peakPts0))
        return false;

    // 3) 先做一次亚像素优化
    PointF cSub = RefineCenterSubpixel(peakPts0, c0);

    // 4) 剔除最外层约 1% 的 outlier，再优化一次
    std::vector<PointF> ptsRefined = peakPts0;
    for (int iter = 0; iter < 2; ++iter)
    {
        auto trimmed = TrimOutlierPeaksByRadius(ptsRefined, cSub, 0.01);
        if (trimmed.size() == ptsRefined.size())
            break; // 没有真正剔除

        ptsRefined = std::move(trimmed);
        cSub       = RefineCenterSubpixel(ptsRefined, cSub);
    }

    // 5) 用最终亚像素中心收集强峰，并计算统一径向带
    std::vector<double> peakR;
    std::vector<double> peakV;
    std::vector<PointF> peakPts;
    if (!CollectStrongPeaks(imgF, params, cSub.x, cSub.y, peakR, peakV, peakPts))
        return false;

    int rLeft = 0, rRight = 0;
    if (!ComputeBandFromPeaks(peakR, params, rLeft, rRight))
        return false;

    // 6) 在统一径向带上积分
    std::vector<double> energy;
    std::vector<PointF> bandPts;
    IntegrateBand(img, params, cSub.x, cSub.y, noise, thr, rLeft, rRight, energy, bandPts);

    outResult.energy      = std::move(energy);
    outResult.peakPoints  = std::move(peakPts);
    outResult.bandPoints  = std::move(bandPts);
    outResult.rLeft       = rLeft;
    outResult.rRight      = rRight;
    outResult.center      = cSub;
    return true;
}

// ========= 文件 I/O 和预处理 =========

bool LoadAscFile(const std::string& filePath, std::vector<double>& outImg, int& outWidth, int& outHeight)
{
    std::ifstream file(filePath);
    if (!file.is_open())
        return false;

    std::vector<std::vector<double>> rows;
    std::string                      line;

    while (std::getline(file, line))
    {
        if (line.empty())
            continue;

        std::istringstream iss(line);
        std::vector<double> row;
        double              val;

        // 跳过第一列（如果是索引列）
        iss >> val;
        if (iss.fail())
            continue;

        // 读取剩余列
        while (iss >> val)
        {
            row.push_back(val);
        }

        if (!row.empty())
            rows.push_back(std::move(row));
    }

    if (rows.empty())
        return false;

    // 确定宽度（取所有行的最大宽度）
    size_t maxWidth = 0;
    for (const auto& row : rows)
    {
        if (row.size() > maxWidth)
            maxWidth = row.size();
    }

    if (maxWidth == 0)
        return false;

    outHeight = int(rows.size());
    outWidth  = int(maxWidth);
    outImg.resize(outWidth * outHeight, 0.0);

    // 按行存储
    for (int y = 0; y < outHeight; ++y)
    {
        const auto& row = rows[y];
        for (size_t x = 0; x < row.size() && x < size_t(outWidth); ++x)
        {
            outImg[y * outWidth + x] = row[x];
        }
    }

    return true;
}

void PreprocessImage(const std::vector<double>& src,
    std::vector<double>& dst,
    int                        width,
    int                        height,
    double                     hotN,
    int                        hotWindow,   // 新增：热点检测窗口大小 (n×n)
    double                     blurSigma)
{
    dst = src;

    // 1. 修复 hot pixel
    if (hotN > 0.0 && hotWindow > 1 && width > hotWindow && height > hotWindow)
    {
        std::vector<double> temp = dst;
        int half = hotWindow / 2;

        for (int y = half; y < height - half; ++y)
        {
            for (int x = half; x < width - half; ++x)
            {
                double center = temp[y * width + x];
                double sum = 0.0;
                int    count = 0;

                for (int dy = -half; dy <= half; ++dy)
                {
                    for (int dx = -half; dx <= half; ++dx)
                    {
                        if (dx == 0 && dy == 0)
                            continue;

                        sum += temp[(y + dy) * width + (x + dx)];
                        count++;
                    }
                }

                double mean = sum / count;

                if (center > mean * hotN)
                {
                    // 替换为邻域均值（可换成中位数）
                    dst[y * width + x] = mean;
                }
            }
        }
    }

    // 2. 高斯模糊（简化：3x3 均值滤波）
    if (blurSigma > 0.0 && width > 2 && height > 2)
    {
        std::vector<double> temp = dst;

        for (int y = 1; y < height - 1; ++y)
        {
            for (int x = 1; x < width - 1; ++x)
            {
                double sum = 0.0;

                for (int dy = -1; dy <= 1; ++dy)
                {
                    for (int dx = -1; dx <= 1; ++dx)
                    {
                        sum += temp[(y + dy) * width + (x + dx)];
                    }
                }

                dst[y * width + x] = sum / 9.0;
            }
        }
    }
}

bool SaveAnnotatedImage(const std::vector<double>& img,
                        int                        width,
                        int                        height,
                        const std::vector<PointF>& peakPoints,
                        const PointF&              center,
                        const std::string&         filePath,
                        const std::string&         pythonExe,
                        const std::string&         scriptPath)
{
    // 创建临时文件保存数据
    char tempPath[MAX_PATH];
    char tempImgFile[MAX_PATH];
    char tempPeakFile[MAX_PATH];
    GetTempPathA(MAX_PATH, tempPath);
    GetTempFileNameA(tempPath, "img", 0, tempImgFile);
    GetTempFileNameA(tempPath, "peak", 0, tempPeakFile);

    // 保存图像数据
    std::ofstream imgFile(tempImgFile);
    if (!imgFile.is_open())
        return false;
    for (size_t i = 0; i < img.size(); ++i)
    {
        imgFile << img[i];
        if ((i + 1) % width == 0)
            imgFile << "\n";
        else
            imgFile << " ";
    }
    imgFile.close();

    // 保存峰值点
    std::ofstream peakFile(tempPeakFile);
    if (!peakFile.is_open())
    {
        DeleteFileA(tempImgFile);
        return false;
    }
    for (const auto& pt : peakPoints)
    {
        peakFile << pt.x << "," << pt.y << "\n";
    }
    peakFile.close();

    // 构建命令行
    std::string cmd = "\"" + pythonExe + "\" \"" + scriptPath + "\" annotated \"" + 
                      std::string(tempImgFile) + "\" " + std::to_string(width) + " " + 
                      std::to_string(height) + " \"" + std::string(tempPeakFile) + "\" " +
                      std::to_string(center.x) + " " + std::to_string(center.y) + " \"" + 
                      filePath + "\"";
    
    // 执行 Python 脚本
    STARTUPINFOA si = { sizeof(si) };
    PROCESS_INFORMATION pi = { 0 };
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;

    BOOL success = CreateProcessA(NULL, const_cast<char*>(cmd.c_str()), NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi);
    if (success)
    {
        WaitForSingleObject(pi.hProcess, INFINITE);
        DWORD exitCode;
        GetExitCodeProcess(pi.hProcess, &exitCode);
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
        success = (exitCode == 0);
    }

    // 清理临时文件
    DeleteFileA(tempImgFile);
    DeleteFileA(tempPeakFile);

    return success != FALSE;
}

bool SaveBandImage(const std::vector<double>& img,
                   int                        width,
                   int                        height,
                   const PointF&              center,
                   int                        rLeft,
                   int                        rRight,
                   const std::string&         filePath,
                   const std::string&         pythonExe,
                   const std::string&         scriptPath)
{
    // 创建临时文件保存图像数据
    char tempImgFile[MAX_PATH];
    GetTempPathA(MAX_PATH, tempImgFile);
    GetTempFileNameA(tempImgFile, "img", 0, tempImgFile);

    // 保存图像数据
    std::ofstream imgFile(tempImgFile);
    if (!imgFile.is_open())
        return false;
    for (size_t i = 0; i < img.size(); ++i)
    {
        imgFile << img[i];
        if ((i + 1) % width == 0)
            imgFile << "\n";
        else
            imgFile << " ";
    }
    imgFile.close();

    // 构建命令行
    std::string cmd = "\"" + pythonExe + "\" \"" + scriptPath + "\" band \"" + 
                      std::string(tempImgFile) + "\" " + std::to_string(width) + " " + 
                      std::to_string(height) + " " + std::to_string(center.x) + " " + 
                      std::to_string(center.y) + " " + std::to_string(rLeft) + " " + 
                      std::to_string(rRight) + " \"" + filePath + "\"";

    // 执行 Python 脚本
    STARTUPINFOA si = { sizeof(si) };
    PROCESS_INFORMATION pi = { 0 };
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;

    BOOL success = CreateProcessA(NULL, const_cast<char*>(cmd.c_str()), NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi);
    if (success)
    {
        WaitForSingleObject(pi.hProcess, INFINITE);
        DWORD exitCode;
        GetExitCodeProcess(pi.hProcess, &exitCode);
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
        success = (exitCode == 0);
    }

    // 清理临时文件
    DeleteFileA(tempImgFile);

    return success != FALSE;
}

bool SaveCombinedPlot(const std::vector<double>& imgRaw,
    int                        width,
    int                        height,
    const std::vector<double>& energy,
    const std::string& title,
    const std::string& filePath,
    const std::string& pythonExe,
    const std::string& scriptPath)
{
    if (energy.empty())
        return false;

    // 创建临时文件保存数据
    char temppath[MAX_PATH];
    char tempImgFile[MAX_PATH];
    char tempEnergyFile[MAX_PATH];
    GetTempPathA(MAX_PATH, temppath);
    GetTempFileNameA(temppath, "img", 0, tempImgFile);
    GetTempFileNameA(temppath, "energy", 0, tempEnergyFile);

    // 保存原始图像数据
    std::ofstream imgFile(tempImgFile);
    if (!imgFile.is_open())
        return false;
    for (size_t i = 0; i < imgRaw.size(); ++i)
    {
        imgFile << imgRaw[i];
        if ((i + 1) % width == 0)
            imgFile << "\n";
        else
            imgFile << " ";
    }
    imgFile.close();

    // 保存能量数据
    std::ofstream energyFile(tempEnergyFile);
    if (!energyFile.is_open())
    {
        DeleteFileA(tempImgFile);
        return false;
    }
    for (double e : energy)
    {
        energyFile << e << "\n";
    }
    energyFile.close();

    // 构建命令行（转义标题中的特殊字符）
    std::string escapedTitle = title;
    // 简单的转义：将空格替换为下划线（或者用引号包裹）
    std::string cmd = "\"" + pythonExe + "\" \"" + scriptPath + "\" combined \"" +
        std::string(tempImgFile) + "\" " + std::to_string(width) + " " +
        std::to_string(height) + " \"" + std::string(tempEnergyFile) + "\" \"" +
        escapedTitle + "\" \"" + filePath + "\"";

    // 执行 Python 脚本
    STARTUPINFOA si = { sizeof(si) };
    PROCESS_INFORMATION pi = { 0 };
    si.dwFlags = STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;

    BOOL success = CreateProcessA(NULL, const_cast<char*>(cmd.c_str()), NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi);
    if (success)
    {
        WaitForSingleObject(pi.hProcess, INFINITE);
        DWORD exitCode;
        GetExitCodeProcess(pi.hProcess, &exitCode);
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
        success = (exitCode == 0);
    }

    // 清理临时文件
    DeleteFileA(tempImgFile);
    DeleteFileA(tempEnergyFile);

    return success != FALSE;
}
// ========= 保存 pedal plot 数据 =========

bool SavePedalPlotData(const std::vector<double>& energy, const std::string& filePath)
{
    if (energy.empty())
        return false;

    std::ofstream file(filePath);
    if (!file.is_open())
        return false;

    // 写入 CSV 头
    file << "angle_deg,energy\n";

    // 计算角度步长（假设是 360 个 bin）
    const double twoPi = 3.14159265358979323846 * 2.0;
    const int    n     = int(energy.size());
    const double angleStep = 360.0 / double(n);

    // 写入数据：角度（度）和能量
    for (int i = 0; i < n; ++i)
    {
        double angleDeg = angleStep * double(i);
        file << std::fixed << std::setprecision(6) << angleDeg << "," 
             << std::scientific << std::setprecision(10) << energy[i] << "\n";
    }

    file.close();
    return true;
}

// ========= ROI 标定（OpenCV 交互） =========

static void EnsureConfigDir(const std::string& configPath)
{
    size_t pos = configPath.find_last_of("/\\");
    if (pos == std::string::npos)
        return;
    std::string dir = configPath.substr(0, pos);
    if (dir.empty())
        return;
    CreateDirectoryA(dir.c_str(), NULL);
}

static bool LoadRoiFromFile(const std::string& configPath, int& x1, int& y1, int& x2, int& y2)
{
    std::ifstream file(configPath);
    if (!file.is_open())
        return false;
    std::string line;
    if (!std::getline(file, line))
    {
        file.close();
        return false;
    }
    size_t pos = line.find(',');
    if (pos == std::string::npos)
    {
        file.close();
        return false;
    }
    x1 = std::stoi(line.substr(0, pos));
    y1 = std::stoi(line.substr(pos + 1));

    if (!std::getline(file, line))
    {
        file.close();
        return false;
    }
    pos = line.find(',');
    if (pos == std::string::npos)
    {
        file.close();
        return false;
    }
    x2 = std::stoi(line.substr(0, pos));
    y2 = std::stoi(line.substr(pos + 1));
    file.close();
    return true;
}

static bool SaveRoiToFile(const std::string& configPath, int x1, int y1, int x2, int y2)
{
    EnsureConfigDir(configPath);
    std::ofstream file(configPath);
    if (!file.is_open())
        return false;
    file << x1 << "," << y1 << "\n" << x2 << "," << y2 << "\n";
    file.close();
    return true;
}

struct CalibrateRoiState
{
    cv::Mat displayImg;
    std::vector<cv::Point> pts;
    bool done = false;
};

static void OnCalibrateMouse(int event, int x, int y, int /*flags*/, void* userdata)
{
    CalibrateRoiState* state = static_cast<CalibrateRoiState*>(userdata);
    if (!state || state->done)
        return;
    if (event == cv::EVENT_LBUTTONDBLCLK)
    {
        if (x >= 0 && x < state->displayImg.cols && y >= 0 && y < state->displayImg.rows)
        {
            state->pts.push_back(cv::Point(x, y));
            cv::circle(state->displayImg, cv::Point(x, y), 5, cv::Scalar(0, 0, 255), 2);
            cv::imshow("ROI Calibration - Double click TWO corners", state->displayImg);
            if (state->pts.size() >= 2)
            {
                state->done = true;
            }
        }
    }
}

bool CalibrateRoi(const std::vector<double>& img,
                  int                        width,
                  int                        height,
                  int&                       x1,
                  int&                       y1,
                  int&                       x2,
                  int&                       y2,
                  bool                       doCalibration,
                  const std::string&         configPath)
{
    if (!doCalibration)
    {
        return LoadRoiFromFile(configPath, x1, y1, x2, y2);
    }

    if (img.size() != size_t(width * height) || width <= 0 || height <= 0)
        return false;

    // 归一化图像用于显示
    double minVal = *std::min_element(img.begin(), img.end());
    double maxVal = *std::max_element(img.begin(), img.end());
    double range = maxVal - minVal;
    if (range < 1e-10)
        range = 1.0;

    cv::Mat mat(height, width, CV_8UC1);
    for (int y = 0; y < height; ++y)
    {
        for (int x = 0; x < width; ++x)
        {
            double v = (img[y * width + x] - minVal) / range;
            mat.at<uchar>(y, x) = static_cast<uchar>(std::max(0, std::min(255, int(v * 255))));
        }
    }

    cv::Mat colorImg;
    cv::cvtColor(mat, colorImg, cv::COLOR_GRAY2BGR);

    CalibrateRoiState state;
    state.displayImg = colorImg.clone();

    const char* winName = "ROI Calibration - Double click TWO corners";
    cv::namedWindow(winName, cv::WINDOW_NORMAL | cv::WINDOW_KEEPRATIO);
    cv::setMouseCallback(winName, OnCalibrateMouse, &state);

    //cv::putText(state.displayImg, "Double-click TWO ROI corners",
    //            cv::Point(10, 25), cv::FONT_HERSHEY_SIMPLEX, 0.6, cv::Scalar(0, 255, 0), 2);
    cv::imshow(winName, state.displayImg);

    while (!state.done)
    {
        if (cv::waitKey(30) >= 0)
            break;
    }

    cv::destroyWindow(winName);

    if (state.pts.size() < 2)
        return false;

    x1 = state.pts[0].x;
    y1 = state.pts[0].y;
    x2 = state.pts[1].x;
    y2 = state.pts[1].y;

    return SaveRoiToFile(configPath, x1, y1, x2, y2);
}

double ComputeMedian(std::vector<double>& data)
{
    size_t n = data.size();
    size_t mid = n / 2;

    std::nth_element(data.begin(), data.begin() + mid, data.end());
    double med = data[mid];

    if (n % 2 == 0)
    {
        std::nth_element(data.begin(), data.begin() + mid - 1, data.end());
        med = 0.5 * (med + data[mid - 1]);
    }

    return med;
}

double EstimateBackgroundMAD(
    const std::vector<double>& src,
    int width,
    int height,
    int left,
    int right,
    int top,
    int bottom,
    int maxIter,
    double k)
{
    std::vector<double> values;

    // 1️ 收集 ROI 外像素
    for (int y = 0; y < height; ++y)
    {
        for (int x = 0; x < width; ++x)
        {
            if (x < left || x > right || y < bottom || y > top)
            {
                values.push_back(src[y * width + x]);
            }
        }
    }

    if (values.empty())
        return 0.0;

    // 2️ MAD 迭代筛选
    for (int iter = 0; iter < maxIter; ++iter)
    {
        std::vector<double> temp = values;

        // median
        double median = ComputeMedian(temp);

        // 计算 |x - median|
        std::vector<double> absDev(values.size());
        for (size_t i = 0; i < values.size(); ++i)
            absDev[i] = std::abs(values[i] - median);

        // MAD
        double mad = ComputeMedian(absDev);

        // 转 sigma
        double sigma = 1.4826 * mad;

        if (sigma <= 0.0)
            break;

        // 只剔除高值
        std::vector<double> filtered;
        for (double v : values)
        {
            if (v <= median + k * sigma)
                filtered.push_back(v);
        }

        if (filtered.size() == values.size())
            break;

        values.swap(filtered);
    }

    // 3️⃣ 最终用 median（更稳）
    std::vector<double> temp = values;
    return ComputeMedian(temp);
}

double ComputeSignal(
    const std::vector<double>& src,
    int width,
    int height,
    int left,
    int right,
    int top,
    int bottom,
    double background)
{
    double sum = 0.0;
    int count = 0;

    for (int y = bottom; y <= top; ++y)
    {
        for (int x = left; x <= right; ++x)
        {
            sum += src[y * width + x];
            count++;
        }
    }
    if (sum - background * count > 0) {
        return sum - background * count;
    }
    else {
        return 0;
    }
    
}