import numpy as np
import matplotlib.pyplot as plt
from scipy.optimize import minimize

from main import (
    load_asc,
    preprocess,
    load_points,
    integrate_global_band,
    draw_points,
    draw_band_circles,
)


def _radius_var(center, pts):
    cx, cy = center
    dx = pts[:, 0] - cx
    dy = pts[:, 1] - cy
    rs = np.sqrt(dx * dx + dy * dy)
    return float(np.var(rs))


def _trim_outlier_peaks_by_radius(peak_points, center, frac=0.01):
    """
    以当前中心为参考，按半径从大到小剔除最外层 frac 比例的峰值点，
    用于鲁棒地去掉极端 outlier（例如 1% 的异常峰）。
    """
    if not peak_points or frac <= 0:
        return peak_points

    pts = np.array(peak_points, dtype=float)
    n = len(pts)
    if n <= 10:
        # 点太少就不做剔除，避免过拟合
        return peak_points

    cx, cy = center
    dx = pts[:, 0] - cx
    dy = pts[:, 1] - cy
    rs = np.sqrt(dx * dx + dy * dy)

    k = max(1, int(round(frac * n)))
    order = np.argsort(rs)[::-1]  # 从大到小
    keep_idx = order[k:]
    if len(keep_idx) < 3:
        # 剩下太少也不剔除
        return peak_points

    trimmed = [tuple(pts[i]) for i in keep_idx]
    print(f"Trimmed {n - len(trimmed)} outlier peaks (top {frac*100:.1f}% by radius).")
    return trimmed


def refine_center_subpixel(peak_points, c0):
    """
    使用连续优化（Nelder-Mead）在亚像素级别上寻找使得
    所有峰值点到中心距离方差最小的中心坐标。

    peak_points: [(x, y), ...]
    c0: 初始中心 (cx0, cy0)，可以是整数或浮点数
    """
    if not peak_points:
        raise ValueError("No peak points provided for subpixel refinement.")

    pts = np.array(peak_points, dtype=float)
    x0 = np.array(c0, dtype=float)

    res = minimize(lambda c: _radius_var(c, pts), x0=x0, method="Nelder-Mead")
    c_opt = res.x
    print("Subpixel center:", c_opt, "radius var:", res.fun)
    return c_opt[0], c_opt[1], res.fun


def run_subpixel_pipeline(
    asc_path,
    hot_n=3.0,
    blur_sigma=1.2,
    peak_ratio=0.5,
    dr=5,
    thr_n=1.0,
):
    """
    与 main.run_pipeline 类似，但在找到整数像素中心后，
    进一步进行亚像素级中心优化，并用亚像素中心重新积分和画图。
    """
    img_raw = load_asc(asc_path)
    img = preprocess(img_raw, hot_n, blur_sigma)

    roi = load_points()
    (x1, y1), (x2, y2) = roi

    # 1) 用 ROI 中心作为初始中心，先做一次寻峰，得到一批峰值点
    cx0 = 0.5 * (x1 + x2)
    cy0 = 0.5 * (y1 + y2)

    energy0, peak_points0, band_points0, band0 = integrate_global_band(
        img, cx0, cy0, roi,
        angle_bins=360,
        peak_ratio=peak_ratio,
        dr=dr,
        thr_n=thr_n,
    )

    # 2) 在整数像素附近做亚像素优化
    cx_sub, cy_sub, _ = refine_center_subpixel(peak_points0, (cx0, cy0))

    # 2b) 如果存在少量半径特别大的 outlier 峰值点（例如最外层 1%），
    #     则剔除它们并重新优化中心，使中心对 outlier 不敏感。
    peak_pts_refined = peak_points0
    for _ in range(2):  # 最多做两轮剔除+重新优化，避免死循环
        trimmed = _trim_outlier_peaks_by_radius(peak_pts_refined, (cx_sub, cy_sub), frac=0.01)
        if len(trimmed) == len(peak_pts_refined):
            break  # 没有真正剔除点，退出
        peak_pts_refined = trimmed
        cx_sub, cy_sub, _ = refine_center_subpixel(peak_pts_refined, (cx_sub, cy_sub))

    # 3) 用亚像素中心重新做统一径向带积分
    energy, peak_points, band_points, band = integrate_global_band(
        img, cx_sub, cy_sub, roi,
        angle_bins=360,
        peak_ratio=peak_ratio,
        dr=dr,
        thr_n=thr_n,
    )

    # 4) 画图：峰值点 + 亚像素中心 + 积分带
    draw_points(img, peak_points, cx_sub, cy_sub, "Detected peaks (subpixel center)", s=2)
    draw_band_circles(img, cx_sub, cy_sub, band, "Integration band (subpixel center)")

    theta = np.linspace(0, 2 * np.pi, len(energy))
    ax = plt.subplot(111, projection="polar")
    ax.plot(theta, energy)
    ax.set_title("Pedal Plot (global band integration, subpixel center)")
    plt.show()


if __name__ == "__main__":
    asc_path = r"20260212_CrNb3S6/20260213/spot2 4K/PS.asc"

    run_subpixel_pipeline(
        asc_path,
        hot_n=3.0,
        blur_sigma=1.2,
        peak_ratio=0.5,
        dr=5,
        thr_n=3.0,
    )

