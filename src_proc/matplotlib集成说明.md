# Matplotlib + Scienceplots 集成说明

## 概述

现在绘图功能已改为使用 **matplotlib + scienceplots**，可以生成 **Nature 期刊风格**的专业科学图表！

## 安装依赖

首先需要安装 Python 和必要的库：

```bash
pip install matplotlib scienceplots numpy
```

**注意**：如果 `scienceplots` 未安装，程序会自动降级使用默认的 matplotlib 样式，但建议安装以获得最佳效果。

## 文件说明

1. **plot_results.py** - Python 绘图脚本（使用 matplotlib + scienceplots）
2. **BeamStabilizerModule.cpp** - 已更新，调用 Python 脚本进行绘图

## 功能特点

### ✅ Nature 期刊风格
- 使用 `scienceplots` 库的 `nature` 样式
- 专业的科学图表外观
- 符合期刊发表标准

### ✅ 高质量输出
- 300 DPI 分辨率
- 抗锯齿渲染
- 清晰的标签和说明

### ✅ 三种图表类型

1. **标注图片** (`annotated`)：
   - 峰值点（红色，带白色边框）
   - 中心标记（青色十字）
   - 清晰的图例

2. **积分带图片** (`band`)：
   - 两个同心圆（金黄色内圆，绿色外圆）
   - 半径标签
   - 中心标记

3. **组合图** (`combined`)：
   - 上图：原始图像
   - 下图：**真正的极坐标图（Polar Plot）**
   - 网格、标签、填充区域

## 使用方法

### 在 C++ 代码中调用

函数签名已更新，可以指定 Python 解释器和脚本路径：

```cpp
// 使用默认路径（python 和 plot_results.py）
SaveAnnotatedImage(img, width, height, peakPoints, center, outputPath);

// 或指定自定义路径
SaveAnnotatedImage(img, width, height, peakPoints, center, outputPath,
                   "C:\\Python39\\python.exe", 
                   "C:\\YourProject\\plot_results.py");
```

### Python 脚本命令行用法

```bash
# 标注图片
python plot_results.py annotated <img_file> <width> <height> <peak_points_file> <center_x> <center_y> <output_file>

# 积分带图片
python plot_results.py band <img_file> <width> <height> <center_x> <center_y> <r_left> <r_right> <output_file>

# 组合图
python plot_results.py combined <img_raw_file> <width> <height> <energy_file> <title> <output_file>
```

## MFC 集成

在 `CbeamStabilizerDlg_Integration.cpp` 中，确保：

1. **Python 路径正确**：
   ```cpp
   CString pythonExe = _T("python");  // 如果在 PATH 中
   // 或使用完整路径：
   // CString pythonExe = _T("C:\\Python39\\python.exe");
   ```

2. **脚本路径正确**：
   ```cpp
   CString scriptPath = _T("plot_results.py");  // 相对路径
   // 或使用绝对路径：
   // CString scriptPath = _T("C:\\YourProject\\plot_results.py");
   ```

3. **调用保存函数时传递路径**：
   ```cpp
   SaveAnnotatedImage(imgProcessed, width, height, result.peakPoints, 
                      result.center, std::string(annotatedPathA),
                      std::string(CT2A(pythonExe)), 
                      std::string(CT2A(scriptPath)));
   ```

## 输出示例

生成的图片将具有：

- ✅ **Nature 期刊风格**的外观
- ✅ **专业的极坐标图**（真正的 polar plot，不是简单的折线图）
- ✅ **清晰的标签和说明**
- ✅ **高质量分辨率**（300 DPI）

## 优势对比

### 使用 matplotlib + scienceplots：
- ✅ Nature 期刊风格
- ✅ 专业的极坐标图
- ✅ 丰富的绘图选项
- ✅ 符合科学出版标准
- ✅ 易于自定义和扩展

### 之前的 GDI+ 版本：
- ⚠️ 需要手动实现所有绘图功能
- ⚠️ 样式相对简单
- ⚠️ 极坐标图实现复杂

## 故障排除

### 问题：Python 脚本执行失败

**解决方案**：
1. 检查 Python 是否在 PATH 中：`python --version`
2. 检查依赖库是否安装：`pip list | grep matplotlib`
3. 检查脚本路径是否正确
4. 查看临时文件是否成功创建（在 `%TEMP%` 目录）

### 问题：scienceplots 未安装

**解决方案**：
```bash
pip install scienceplots
```

如果未安装，程序会自动使用默认样式，但建议安装以获得最佳效果。

### 问题：图片未生成

**解决方案**：
1. 检查输出目录权限
2. 检查文件路径是否正确
3. 查看 Python 脚本的错误输出（如果启用）

## 注意事项

1. **临时文件**：程序会在 `%TEMP%` 目录创建临时文件，处理完成后自动删除
2. **Python 版本**：建议使用 Python 3.7+
3. **路径处理**：确保路径中的空格和特殊字符正确转义
4. **性能**：Python 脚本调用会有一定开销，但对于高质量图表输出是值得的

## 总结

使用 matplotlib + scienceplots 后，你的图表将：
- 🎨 **更美观**：Nature 期刊风格
- 📊 **更专业**：符合科学出版标准
- 🔧 **更灵活**：易于自定义和扩展
- 📈 **更准确**：真正的极坐标图

享受专业级的科学图表吧！
