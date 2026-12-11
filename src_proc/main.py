import os
import numpy as np
import matplotlib.pyplot as plt
from scipy.ndimage import gaussian_filter

CONFIG_PATH = os.path.join("config", "andor_config.txt")

# ========= 读取 asc =========
def load_asc(path):
    raw = np.loadtxt(path)
    if raw.ndim == 2 and raw.shape[1] > 1:
        return raw[:, 1:]
    return raw

# ========= 预处理 =========
def fix_hot_pixel(img, n=3.0):
    out = img.copy()
    h, w = img.shape
    for i in range(1, h-1):
        for j in range(1, w-1):
            block = img[i-1:i+2, j-1:j+2]
            c = block[1,1]
            b = np.delete(block.flatten(), 4)
            if c > b.mean() * n:
                out[i,j] = np.median(b)
    return out

def preprocess(img, hot_n=3.0, blur_sigma=1.2):
    img2 = fix_hot_pixel(img, hot_n)
    if blur_sigma and blur_sigma > 0:
        img2 = gaussian_filter(img2, blur_sigma)
    return img2

# ========= ROI =========
def ensure_config_dir():
    os.makedirs(os.path.dirname(CONFIG_PATH), exist_ok=True)

def save_points(p1, p2):
    ensure_config_dir()
    with open(CONFIG_PATH, "w") as f:
        f.write(f"{int(p1[0])},{int(p1[1])}\n")
        f.write(f"{int(p2[0])},{int(p2[1])}\n")

def load_points():
    with open(CONFIG_PATH, "r") as f:
        x1, y1 = map(int, f.readline().split(","))
        x2, y2 = map(int, f.readline().split(","))
    return (x1, y1), (x2, y2)

def pick_two_points_from_asc(asc_path, hot_n=3.0, blur_sigma=1.2):
    img = preprocess(load_asc(asc_path), hot_n, blur_sigma)
    fig, ax = plt.subplots()
    ax.imshow(img, cmap="gray")
    ax.set_title("Double click TWO ROI corners")
    pts = []
    def on_click(event):
        if event.dblclick and event.inaxes:
            x, y = int(event.xdata), int(event.ydata)
            pts.append((x, y))
            ax.plot(x, y, "ro")
            fig.canvas.draw()
            if len(pts) == 2:
                save_points(pts[0], pts[1])
                plt.close(fig)
    fig.canvas.mpl_connect("button_press_event", on_click)
    plt.show()

# ========= 稳定峰检测 =========
def find_first_radial_peak(vals, smooth_sigma=1.0):
    if len(vals) < 10:
        return None, None
    v = gaussian_filter(vals, smooth_sigma)
    dv = np.diff(v)
    for i in range(1, len(dv)):
        if dv[i-1] > 0 and dv[i] <= 0:
            return i, v[i]
    p = int(np.argmax(v))
    return p, v[p]

def radial_profile(img, cx, cy, theta, max_r):
    h, w = img.shape
    vals, coords = [], []
    for r in range(1, max_r):
        x = int(round(cx + r * np.cos(theta)))
        y = int(round(cy + r * np.sin(theta)))
        if x<0 or x>=w or y<0 or y>=h:
            break
        vals.append(img[y, x])
        coords.append((x, y, r))
    return np.array(vals), coords

# ========= 找中心 =========
def polar_std_for_center(img, cx, cy, angles=180):
    h, w = img.shape
    max_r = int(min(h, w) * 0.5)
    rs = []
    for theta in np.linspace(0, 2*np.pi, angles, endpoint=False):
        vals, _ = radial_profile(img, cx, cy, theta, max_r)
        p, _ = find_first_radial_peak(vals)
        if p is not None:
            rs.append(p)
    if len(rs) < angles * 0.3:
        return np.inf
    return np.std(rs)

def find_best_center(peak_points, roi, step=2):
    """
    在给定 ROI 内搜索一个中心点，使得到所有峰值点的距离方差最小。
    peak_points: [(x, y), ...]
    roi: ((x1, y1), (x2, y2))
    """
    if not peak_points:
        raise ValueError("No peak points provided for center finding.")

    pts = np.array(peak_points)
    (x1, y1), (x2, y2) = roi
    xs, ys = sorted([x1, x2]), sorted([y1, y2])

    best_var, best_c = np.inf, None
    for y in range(ys[0], ys[1], step):
        for x in range(xs[0], xs[1], step):
            dx = pts[:, 0] - x
            dy = pts[:, 1] - y
            rs = np.sqrt(dx * dx + dy * dy)
            v = float(np.var(rs))
            if v < best_var:
                best_var, best_c = v, (x, y)

    print("Best center (from peaks):", best_c, "radius var:", best_var)
    return best_c

# ========= 统一径向带 + 角度 binning =========
def integrate_global_band(img, cx, cy, roi, angle_bins=360, peak_ratio=0.5, dr=5, thr_n=1.0):
    h, w = img.shape
    max_r = int(min(h, w) * 0.5)

    # 基于已选 ROI 做强度过滤：低于 (mean + n * std) 的像素置为 0
    (x1, y1), (x2, y2) = roi
    xs, ys = sorted([x1, x2]), sorted([y1, y2])
    roi_img = img[ys[0]:ys[1]+1, xs[0]:xs[1]+1]
    mu = float(np.mean(roi_img))
    sigma = float(np.std(roi_img))
    thr = mu + thr_n * sigma
    print(f"Intensity filter threshold = mean({mu:.3f}) + {thr_n} * std({sigma:.3f}) = {thr:.3f}")
    img_f = img.copy()
    img_f[img_f < thr] = 0.0

    thetas = np.linspace(0, 2*np.pi, angle_bins, endpoint=False)
    peak_rs, peak_vs, peak_points = [], [], []

    # 1️⃣ 收集各角度峰
    for theta in thetas:
        vals, coords = radial_profile(img_f, cx, cy, theta, max_r)
        p, v = find_first_radial_peak(vals)
        if p is not None:
            peak_rs.append(coords[p][2])
            peak_vs.append(v)
            peak_points.append(coords[p][:2])

    if len(peak_vs) == 0:
        raise RuntimeError("No valid peaks found.")
    
    vmax = np.max(peak_vs)

    # 2️⃣ 剔除弱峰，只保留强峰用于统计和后续使用
    valid = [(r, v, pt) for r, v, pt in zip(peak_rs, peak_vs, peak_points) if v >= vmax * peak_ratio]
    if len(valid) == 0:
        raise RuntimeError("All peaks filtered by ratio threshold.")

    peak_rs, peak_vs, peak_points = zip(*valid)
    peak_rs = np.array(peak_rs)

    rs = np.array(peak_rs)
    r_mean = int(np.mean(rs))

    r_left = max(1, r_mean - dr)
    r_right = r_mean + dr

    print("Global band: r_mean =", r_mean, "band =", (r_left, r_right))

    # 3️⃣ 在统一径向带内做角度积分 + 反标
    energy = np.zeros(angle_bins)
    band_points = []

    for i, theta in enumerate(thetas):
        for r in range(r_left, r_right+1):
            x = int(round(cx + r * np.cos(theta)))
            y = int(round(cy + r * np.sin(theta)))
            if 0 <= x < w and 0 <= y < h:
                v = img_f[y, x]
                energy[i] += v
                band_points.append((x, y))

    return energy, peak_points, band_points, (r_left, r_right)

# ========= 可视化 =========
def draw_points(img, points, cx, cy, title, s=3):
    plt.figure(figsize=(6,6))
    plt.imshow(img, cmap="gray")
    if points:
        xs, ys = zip(*points)
        plt.scatter(xs, ys, s=s, c="red")
    plt.scatter([cx], [cy], c="cyan", s=60, marker="+")
    plt.title(title)
    plt.show()

def draw_band_circles(img, cx, cy, band, title):
    """
    在图像上画出用于积分的径向带：两个以中心为圆心、半径为 r_left / r_right 的同心圆。
    band: (r_left, r_right)
    """
    r_left, r_right = band
    fig, ax = plt.subplots(figsize=(6, 6))
    ax.imshow(img, cmap="gray")

    c_inner = plt.Circle((cx, cy), r_left, color="yellow", fill=False, linewidth=1.5)
    c_outer = plt.Circle((cx, cy), r_right, color="lime", fill=False, linewidth=1.5)
    ax.add_patch(c_inner)
    ax.add_patch(c_outer)

    ax.scatter([cx], [cy], c="cyan", s=60, marker="+")
    ax.set_title(title)
    plt.show()

# ========= 主流程 =========
def run_pipeline(asc_path, hot_n=3.0, blur_sigma=1.2, peak_ratio=0.5, dr=5, thr_n=1.0):
    img_raw = load_asc(asc_path)
    img = preprocess(img_raw, hot_n, blur_sigma)

    roi = load_points()

    # 先用 ROI 的中心作为初始中心，做一次寻峰和积分
    (x1, y1), (x2, y2) = roi
    cx0 = int(0.5 * (x1 + x2))
    cy0 = int(0.5 * (y1 + y2))

    energy0, peak_points0, band_points0, band0 = integrate_global_band(
        img, cx0, cy0, roi,
        angle_bins=360,
        peak_ratio=peak_ratio,
        dr=dr,
        thr_n=thr_n,
    )

    # 基于已得到的峰值点，重新优化中心：使得到各峰值的距离方差最小
    cx, cy = find_best_center(peak_points0, roi, step=2)

    # 用优化后的中心再做一次统一径向带积分（得到最终能量和带）
    energy, peak_points, band_points, band = integrate_global_band(
        img, cx, cy, roi,
        angle_bins=360,
        peak_ratio=peak_ratio,
        dr=dr,
        thr_n=thr_n,
    )

    draw_points(img, peak_points, cx, cy, "Detected peak positions (refined center)", s=2)
    # draw_points(img, band_points, cx, cy, "Integrated global band", s=2)
    draw_band_circles(img, cx, cy, band, "Integration band (refined center)")

    theta = np.linspace(0, 2*np.pi, len(energy))
    ax = plt.subplot(111, projection="polar")
    ax.plot(theta, energy)
    ax.set_title("Pedal Plot (global band integration, refined center)")
    plt.show()

# ========= 入口 =========
if __name__ == "__main__":
    asc_path = r"20260212_CrNb3S6/20260213/spot3 4K/SS.asc"

    # 第一次先标定
    # pick_two_points_from_asc(asc_path)

    run_pipeline(asc_path, hot_n=3.0, blur_sigma=1.2, peak_ratio=0.5, dr=5, thr_n=3.0)