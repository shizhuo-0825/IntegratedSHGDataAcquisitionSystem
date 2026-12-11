# MFC 集成说明

## 文件说明

1. **process_asc_file.py** - Python 脚本，用于处理 .asc 文件并保存结果
2. **MFC_Integration_Example.cpp** - MFC 集成示例代码
3. **main.py** - 已修改，支持保存图片功能

## 功能说明

点击按钮后，程序会：
1. 检查 `m_file_path` 对应的 .asc 文件是否存在
2. 如果不存在，使用 `AfxMessageBox` 报错
3. 如果存在，调用 Python 脚本处理文件
4. 将结果保存到 `.asc` 文件同文件夹下的 `bs_output` 文件夹中
5. 保存三张图片：
   - `{文件名}_annotated.png` - 标注了峰值点和中心的图片
   - `{文件名}_band.png` - 标注了积分带（两个同心圆）的图片
   - `{文件名}_combined.png` - 原始图片和 pedal plot 上下排列的组合图

## MFC 集成步骤

### 1. 在 CbeamStabilizerDlg.h 中添加函数声明

```cpp
// 在类声明中添加：
afx_msg void OnBnClickedProcessButton();
```

### 2. 在 CbeamStabilizerDlg.cpp 中添加消息映射

```cpp
BEGIN_MESSAGE_MAP(CbeamStabilizerDlg, CDialogEx)
    // ... 其他消息映射 ...
    ON_BN_CLICKED(IDC_BUTTON_PROCESS, &CbeamStabilizerDlg::OnBnClickedProcessButton)
END_MESSAGE_MAP()
```

### 3. 实现按钮点击处理函数

参考 `MFC_Integration_Example.cpp` 中的 `OnBnClickedProcessButton()` 函数。

**推荐使用第一个版本**（使用 CreateProcess，可以隐藏控制台窗口并捕获退出代码）。

### 4. 配置 Python 路径

根据你的环境修改 Python 解释器路径：

```cpp
CString pythonExe = _T("python");  // 如果 Python 在 PATH 中
// 或者使用完整路径：
// CString pythonExe = _T("C:\\Python39\\python.exe");
```

### 5. 配置脚本路径

确保 `process_asc_file.py` 的路径正确：

```cpp
CString scriptPath = _T("process_asc_file.py");  // 相对路径
// 或者使用绝对路径：
// CString scriptPath = _T("C:\\YourProjectPath\\process_asc_file.py");
```

## 输出文件说明

处理完成后，在 `bs_output` 文件夹中会生成：

- **{文件名}_annotated.png** - 显示检测到的峰值点（红色点）和中心（青色十字）
- **{文件名}_band.png** - 显示积分带（黄色内圆、绿色外圆）和中心
- **{文件名}_combined.png** - 上下布局：
  - 上图：原始图像
  - 下图：Pedal Plot（极坐标能量分布图）

## 错误处理

- 如果文件不存在，会显示错误对话框
- 如果 Python 脚本执行失败，会显示退出代码和错误信息
- 所有错误都会通过 `AfxMessageBox` 显示给用户

## 测试建议

1. 确保 Python 环境已安装并配置正确
2. 确保 `process_asc_file.py` 和 `main.py` 在同一目录
3. 确保 `config/andor_config.txt` 文件存在（包含 ROI 坐标）
4. 测试时先用一个已知的 .asc 文件路径

## 注意事项

- Python 脚本需要 `numpy`, `matplotlib`, `scipy` 等库
- 确保 Python 脚本有写入权限（创建 `bs_output` 文件夹）
- 如果使用相对路径，确保工作目录正确
