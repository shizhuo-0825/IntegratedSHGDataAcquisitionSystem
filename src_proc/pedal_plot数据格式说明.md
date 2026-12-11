# Pedal Plot 数据格式说明

## 文件格式

pedal plot 的序列数据保存为 **CSV 格式**，文件名为：`{文件名}_pedal_plot_data.csv`

## 文件结构

### 文件头
```
angle_deg,energy
```

### 数据行
每行包含两个值：
- `angle_deg`: 角度（度），从 0 到 360（不包含 360）
- `energy`: 该角度对应的积分能量值

## 示例

```csv
angle_deg,energy
0.000000,1234.5678901234
1.000000,1235.1234567890
2.000000,1236.2345678901
...
358.000000,1233.4567890123
359.000000,1234.1234567890
```

## 数据说明

### 角度范围
- **范围**: 0° 到 359°（360 个数据点）
- **步长**: 1°（360 个角度 bin）
- **单位**: 度（degrees）

### 能量值
- **含义**: 在统一径向带 `[r_left, r_right]` 内，该角度方向的积分能量
- **单位**: 与原始图像数据单位相同
- **精度**: 使用科学计数法，保留 10 位有效数字

## 使用场景

### 1. 数据分析
可以用 Excel、Python、MATLAB 等工具打开 CSV 文件进行进一步分析：
- 计算能量分布统计（均值、方差、最大值、最小值）
- 寻找能量峰值对应的角度
- 分析能量分布的对称性

### 2. 重新绘图
可以用其他工具重新绘制 pedal plot：
```python
import pandas as pd
import matplotlib.pyplot as plt
import numpy as np

# 读取数据
df = pd.read_csv('pedal_plot_data.csv')

# 转换为极坐标
theta = np.deg2rad(df['angle_deg'])
energy = df['energy']

# 绘制极坐标图
ax = plt.subplot(111, projection='polar')
ax.plot(theta, energy)
plt.show()
```

### 3. 数据导出
可以方便地导出到其他格式（如 Excel、JSON 等）用于报告或进一步处理。

## 文件位置

数据文件保存在与图片相同的输出目录中：
```
{asc文件目录}/bs_output/{文件名}_pedal_plot_data.csv
```

## 注意事项

1. **角度顺序**: 数据按角度从 0° 到 359° 顺序排列
2. **数据完整性**: 每个角度都有对应的能量值（共 360 个数据点）
3. **精度**: 角度保留 6 位小数，能量使用科学计数法保留 10 位有效数字
4. **编码**: 文件使用 UTF-8 编码

## 相关文件

处理完成后，在 `bs_output` 目录中会生成以下文件：
- `{文件名}_annotated.png` - 标注图片
- `{文件名}_band.png` - 积分带图片
- `{文件名}_combined.png` - 组合图（原始图 + pedal plot）
- `{文件名}_pedal_plot_data.csv` - **pedal plot 序列数据**（新增）
