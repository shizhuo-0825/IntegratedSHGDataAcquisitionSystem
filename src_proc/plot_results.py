#!/usr/bin/env python
# -*- coding: utf-8 -*-
"""
使用 matplotlib + scienceplots 绘制专业科学图表
需要安装: pip install matplotlib scienceplots
"""

import sys
import os
import numpy as np
import matplotlib.pyplot as plt
import matplotlib
matplotlib.use('Agg')  # 非交互式后端，用于保存图片

# # 尝试导入 scienceplots（如果未安装，使用默认样式）
# try:
#     import scienceplots
#     plt.style.use(['nature', 'science'])  # Nature 期刊风格
#     USE_SCIENCEPLOTS = True
# except ImportError:
#     print("Warning: scienceplots not installed, using default matplotlib style", file=sys.stderr)
#     USE_SCIENCEPLOTS = False
#     plt.style.use('default')
USE_SCIENCEPLOTS = False


def remove_small_outliers(img_2d, min_size=5, threshold_percentile=100):
    """
    简单去除亮点离群值：
    - 先根据分位数得到一个阈值（默认 99.5%），只在更亮的像素上做连通域分析
    - 对于由这些亮点组成的连通区域，如果像素数 < min_size，则认为是离群小团块，
      用该团块周围邻域像素的中值替换（若无邻域则置零）
    """
    img = np.asarray(img_2d, dtype=np.float32)
    if img.size == 0:
        return img

    thr = np.percentile(img, threshold_percentile)
    mask = img > thr
    if not np.any(mask):
        return img

    h, w = img.shape
    visited = np.zeros_like(mask, dtype=bool)

    # 8 邻接方向
    neighbors = [(-1, -1), (-1, 0), (-1, 1),
                 (0, -1),           (0, 1),
                 (1, -1),  (1, 0),  (1, 1)]

    for y in range(h):
        for x in range(w):
            if not mask[y, x] or visited[y, x]:
                continue

            # flood fill 找到一个连通块
            stack = [(y, x)]
            component = []
            visited[y, x] = True

            while stack:
                cy, cx = stack.pop()
                component.append((cy, cx))
                for dy, dx in neighbors:
                    ny, nx = cy + dy, cx + dx
                    if 0 <= ny < h and 0 <= nx < w:
                        if mask[ny, nx] and not visited[ny, nx]:
                            visited[ny, nx] = True
                            stack.append((ny, nx))

            # 小于 min_size 的连通块：用周围邻域像素的中值替换（而非置零）
            if len(component) < min_size:
                component_set = set(component)
                neighbor_vals = []
                for cy, cx in component:
                    for dy, dx in neighbors:
                        ny, nx = cy + dy, cx + dx
                        if 0 <= ny < h and 0 <= nx < w and (ny, nx) not in component_set:
                            neighbor_vals.append(img[ny, nx])
                if neighbor_vals:
                    med = float(np.median(neighbor_vals))
                    for cy, cx in component:
                        img[cy, cx] = med
                else:
                    for cy, cx in component:
                        img[cy, cx] = 0.0

    return img


def enhance_contrast(img_2d, low_percentile=5, high_percentile=99.99, gamma=1):
    """
    简单的自适应对比度增强：
    - 先去除小连通块的像素离群值
    - 使用给定分位数作为下/上阈值
    - 将像素强度线性拉伸到 [0, 1]
    """
    # 先清理少于 min_size 的像素离群值
    img_clean = remove_small_outliers(img_2d, min_size=10, threshold_percentile=99.5)

    img = np.asarray(img_clean, dtype=np.float32)
    vmin, vmax = np.percentile(img, [low_percentile, high_percentile])
    if vmax <= vmin:
        return np.zeros_like(img)
    # 线性拉伸到 [0, 1]
    img = (img - vmin) / (vmax - vmin)
    img = np.clip(img, 0.0, 1.0)
    # gamma > 1 稍微压暗高亮区域，减轻过曝
    if gamma is not None and gamma > 0:
        img = np.power(img, gamma)
    return img


def save_annotated_image(img, width, height, peak_points, center, file_path, dpi=300):
    """
    保存标注图片（带峰值点和中心）
    
    Args:
        img: 图像数据（一维数组，按行存储）
        width, height: 图像尺寸
        peak_points: [(x, y), ...] 峰值点列表
        center: (cx, cy) 中心坐标
        file_path: 保存路径
        dpi: 分辨率
    """
    # 重塑图像并增强对比度
    img_2d = np.array(img).reshape(height, width)
    img_2d = enhance_contrast(img_2d)
    
    fig, ax = plt.subplots(figsize=(6, 6), dpi=dpi)
    # 使用彩色 colormap 显示增强后的图像
    ax.imshow(img_2d, cmap='turbo', origin='upper')
    
    # 绘制峰值点（红色，带白色边框）
    if peak_points:
        peak_x = [p[0] for p in peak_points]
        peak_y = [p[1] for p in peak_points]
        ax.scatter(peak_x, peak_y, s=20, c='red', edgecolors='white', 
                  linewidths=0.5, zorder=10, label='Peaks')
    
    # 绘制中心（青色十字）
    ax.scatter([center[0]], [center[1]], s=200, c='cyan', marker='+', 
              linewidths=3, zorder=11, label='Center')
    
    ax.set_title('Detected Peak Positions (Refined Center)', fontsize=12)
    ax.axis('off')
    ax.legend(loc='upper right', frameon=True, fontsize=9)
    
    plt.tight_layout()
    plt.savefig(file_path, dpi=dpi, bbox_inches='tight', facecolor='white')
    plt.close(fig)


def save_band_image(img, width, height, center, r_left, r_right, file_path, dpi=300):
    """
    保存带积分带的图片（两个同心圆）
    
    Args:
        img: 图像数据
        width, height: 图像尺寸
        center: (cx, cy) 中心坐标
        r_left, r_right: 内外半径
        file_path: 保存路径
        dpi: 分辨率
    """
    img_2d = np.array(img).reshape(height, width)
    img_2d = enhance_contrast(img_2d)
    
    fig, ax = plt.subplots(figsize=(6, 6), dpi=dpi)
    ax.imshow(img_2d, cmap='turbo', origin='upper')
    
    cx, cy = center
    
    # 绘制两个同心圆
    circle_inner = plt.Circle((cx, cy), r_left, color='gold', fill=False, 
                              linewidth=2.5, linestyle='-')
    circle_outer = plt.Circle((cx, cy), r_right, color='lime', fill=False, 
                             linewidth=2.5, linestyle='-')
    ax.add_patch(circle_inner)
    ax.add_patch(circle_outer)
    
    # 绘制中心
    ax.scatter([cx], [cy], s=200, c='cyan', marker='+', linewidths=3, zorder=10)
    
    ax.set_title('Integration Band (Refined Center)', fontsize=12)
    ax.axis('off')
    ax.legend(loc='upper right', frameon=True, fontsize=9)
    
    plt.tight_layout()
    plt.savefig(file_path, dpi=dpi, bbox_inches='tight', facecolor='white')
    plt.close(fig)


def save_combined_plot(img_raw, width, height, energy, title, file_path, dpi=300):
    """
    保存组合图：原始图片和 pedal plot（极坐标图）上下排列
    
    Args:
        img_raw: 原始图像数据
        width, height: 图像尺寸
        energy: 每个角度的能量数组
        title: 标题
        file_path: 保存路径
        dpi: 分辨率
    """
    img_2d = np.array(img_raw).reshape(height, width)
    img_2d = enhance_contrast(img_2d)

    # ======================
    # 1) 组合图（原图 + pedal）
    # ======================
    fig = plt.figure(figsize=(8, 10), dpi=dpi)

    # 上图：原始图像
    ax1 = plt.subplot(2, 1, 1)
    ax1.imshow(img_2d, cmap='turbo', origin='upper')
    ax1.set_title('Original Image', fontsize=12, fontweight='bold')
    ax1.axis('off')

    # 下图：Pedal Plot（极坐标图）
    ax2 = plt.subplot(2, 1, 2, projection='polar')
    theta = np.linspace(0, 2 * np.pi, len(energy), endpoint=False)

    # 绘制极坐标图
    ax2.plot(theta, energy, 'r-', linewidth=2, label='Energy')
    ax2.fill(theta, energy, alpha=0.3, color='red')

    # 设置角度标签
    ax2.set_theta_zero_location('E')  # 0度在右侧
    ax2.set_theta_direction(1)  # 逆时针
    ax2.set_thetagrids(
        np.arange(0, 360, 30),
        labels=[
            '0°', '30°', '60°', '90°', '120°', '150°',
            '180°', '210°', '240°', '270°', '300°', '330°'
        ],
    )

    # 设置半径标签
    r_min = np.min(energy)
    r_max = np.max(energy)
    r_ticks = np.linspace(r_min, r_max, 5)
    ax2.set_rticks(r_ticks)
    ax2.set_yticklabels([f'{r:.2f}' for r in r_ticks], fontsize=8)

    ax2.set_title('Pedal Plot (Global Band Integration)', fontsize=12, fontweight='bold', pad=20)
    ax2.grid(True, linestyle='--', alpha=0.5)
    ax2.legend(loc='upper right', frameon=True, fontsize=9)

    # 添加能量范围信息
    energy_range_text = f'Energy Range: {r_min:.2f} - {r_max:.2f}'
    fig.text(0.5, 0.02, energy_range_text, ha='center', fontsize=10, style='italic')

    plt.suptitle(title, fontsize=14, fontweight='bold', y=0.98)
    plt.tight_layout(rect=[0, 0.03, 1, 0.97])
    plt.savefig(file_path, dpi=dpi, bbox_inches='tight', facecolor='white')
    plt.close(fig)

    # ======================
    # 2) 额外保存：原图（无任何边缘留白）
    # ======================
    base, ext = os.path.splitext(file_path)
    img_only_path = base + '_img' + ext

    fig_img, ax_img = plt.subplots(figsize=(6, 6), dpi=dpi)
    ax_img.imshow(img_2d, cmap='turbo', origin='upper')
    ax_img.axis('off')
    # 去掉所有 margin / 空白
    plt.subplots_adjust(left=0, right=1, top=1, bottom=0)
    fig_img.savefig(img_only_path, dpi=dpi, bbox_inches='tight', pad_inches=0, facecolor='white')
    plt.close(fig_img)

    # ======================
    # 3) 额外保存：单独 pedal plot（无任何边缘留白）
    # ======================
    pedal_only_path = base + '_pedal' + ext

    fig_pedal = plt.figure(figsize=(6, 6), dpi=dpi)
    ax_pedal = fig_pedal.add_subplot(111, projection='polar')
    ax_pedal.plot(theta, energy, 'r-', linewidth=2, label='Energy')
    ax_pedal.fill(theta, energy, alpha=0.3, color='red')
    ax_pedal.set_theta_zero_location('E')
    ax_pedal.set_theta_direction(1)
    ax_pedal.set_thetagrids(
        np.arange(0, 360, 30),
        labels=[
            '0°', '30°', '60°', '90°', '120°', '150°',
            '180°', '210°', '240°', '270°', '300°', '330°'
        ],
    )
    ax_pedal.set_rticks(r_ticks)
    ax_pedal.set_yticklabels([f'{r:.2f}' for r in r_ticks], fontsize=8)
    # ax_pedal.set_title('Pedal Plot (Global Band Integration)', fontsize=12, fontweight='bold', pad=14)
    ax_pedal.grid(True, linestyle='--', alpha=0.5)
    # ax_pedal.legend(loc='upper right', frameon=True, fontsize=9)

    # 去掉所有 margin / 空白
    fig_pedal.savefig(pedal_only_path, dpi=dpi, bbox_inches='tight', pad_inches=0, facecolor='white')
    plt.close(fig_pedal)


def main():
    if len(sys.argv) < 2:
        print("Usage: python plot_results.py <command> [args...]", file=sys.stderr)
        sys.exit(1)
    
    command = sys.argv[1]
    
    try:
        if command == 'annotated':
            # python plot_results.py annotated <img_file> <width> <height> <peak_points_file> <center_x> <center_y> <output_file>
            if len(sys.argv) < 9:
                print("Error: insufficient arguments for 'annotated'", file=sys.stderr)
                sys.exit(1)
            
            img_file = sys.argv[2]
            width = int(sys.argv[3])
            height = int(sys.argv[4])
            peak_points_file = sys.argv[5]
            center_x = float(sys.argv[6])
            center_y = float(sys.argv[7])
            output_file = sys.argv[8]
            
            # 读取图像数据
            img = np.loadtxt(img_file)
            img = img.flatten()
            
            # 读取峰值点
            peak_points = []
            if os.path.exists(peak_points_file):
                with open(peak_points_file, 'r') as f:
                    for line in f:
                        x, y = map(float, line.strip().split(','))
                        peak_points.append((x, y))
            
            save_annotated_image(img, width, height, peak_points, (center_x, center_y), output_file)
            print(f"SUCCESS: Saved annotated image to {output_file}")
            
        elif command == 'band':
            # python plot_results.py band <img_file> <width> <height> <center_x> <center_y> <r_left> <r_right> <output_file>
            if len(sys.argv) < 10:
                print("Error: insufficient arguments for 'band'", file=sys.stderr)
                sys.exit(1)
            
            img_file = sys.argv[2]
            width = int(sys.argv[3])
            height = int(sys.argv[4])
            center_x = float(sys.argv[5])
            center_y = float(sys.argv[6])
            r_left = int(sys.argv[7])
            r_right = int(sys.argv[8])
            output_file = sys.argv[9]
            
            img = np.loadtxt(img_file)
            img = img.flatten()
            
            save_band_image(img, width, height, (center_x, center_y), r_left, r_right, output_file)
            print(f"SUCCESS: Saved band image to {output_file}")
            
        elif command == 'combined':
            # python plot_results.py combined <img_raw_file> <width> <height> <energy_file> <title> <output_file>
            if len(sys.argv) < 8:
                print("Error: insufficient arguments for 'combined'", file=sys.stderr)
                sys.exit(1)
            
            img_raw_file = sys.argv[2]
            width = int(sys.argv[3])
            height = int(sys.argv[4])
            energy_file = sys.argv[5]
            title = sys.argv[6]
            output_file = sys.argv[7]
            
            img_raw = np.loadtxt(img_raw_file)
            img_raw = img_raw.flatten()
            energy = np.loadtxt(energy_file)
            
            save_combined_plot(img_raw, width, height, energy, title, output_file)
            print(f"SUCCESS: Saved combined plot to {output_file}")
            
        else:
            print(f"Error: unknown command '{command}'", file=sys.stderr)
            sys.exit(1)
            
    except Exception as e:
        print(f"ERROR: {str(e)}", file=sys.stderr)
        import traceback
        traceback.print_exc(file=sys.stderr)
        sys.exit(1)


if __name__ == "__main__":
    main()
