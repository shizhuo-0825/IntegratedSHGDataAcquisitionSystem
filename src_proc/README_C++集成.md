# C++ 纯 C++ 版本集成快速参考

## 已创建的文件

1. **BeamStabilizerModule.h** - 核心算法模块头文件
2. **BeamStabilizerModule.cpp** - 核心算法模块实现（包含所有算法和图像保存功能）
3. **CbeamStabilizerDlg_Integration.h** - MFC 集成示例（头文件）
4. **CbeamStabilizerDlg_Integration.cpp** - MFC 集成示例（实现文件）
5. **C++集成说明.md** - 详细集成说明文档

## 核心功能

✅ 读取 .asc 文件  
✅ 图像预处理（hot pixel 修复 + 高斯模糊）  
✅ 峰值检测和中心优化（整数像素 + 亚像素）  
✅ 统一径向带积分  
✅ 1% outlier 剔除  
✅ 图像保存（使用 GDI+）：
   - 标注图片（峰值点 + 中心）
   - 积分带图片（两个同心圆）
   - 组合图（原始图 + pedal plot）

## 快速集成步骤

1. **添加文件到项目**
   - 将 `BeamStabilizerModule.h` 和 `BeamStabilizerModule.cpp` 添加到项目

2. **配置项目**
   - 确保链接 `gdiplus.lib`（已在 .cpp 中用 #pragma 包含）
   - 在应用程序初始化时调用 `GdiplusStartup()`

3. **复制集成代码**
   - 从 `CbeamStabilizerDlg_Integration.cpp` 复制 `OnBnClickedProcessButton()` 函数
   - 从 `CbeamStabilizerDlg_Integration.h` 复制必要的声明

4. **配置消息映射**
   ```cpp
   ON_BN_CLICKED(IDC_BUTTON_PROCESS, &CbeamStabilizerDlg::OnBnClickedProcessButton)
   ```

5. **确保配置文件存在**
   - `config/andor_config.txt` 包含 ROI 坐标（两行：x1,y1 和 x2,y2）

## 使用示例

```cpp
// 在按钮点击事件中：
void CbeamStabilizerDlg::OnBnClickedProcessButton()
{
    // 1. 检查文件
    if (m_file_path.IsEmpty() || _access(CT2A(m_file_path), 0) != 0)
    {
        AfxMessageBox(_T("文件不存在！"), MB_OK | MB_ICONERROR);
        return;
    }

    // 2. 读取 ROI
    int x1, y1, x2, y2;
    if (!LoadRoiFromConfig(x1, y1, x2, y2))
    {
        AfxMessageBox(_T("无法读取 ROI 配置！"), MB_OK | MB_ICONERROR);
        return;
    }

    // 3. 读取和处理图像
    std::vector<double> imgRaw;
    int width, height;
    CStringA ascPathA(m_file_path);
    if (!LoadAscFile(std::string(ascPathA), imgRaw, width, height))
    {
        AfxMessageBox(_T("无法读取 .asc 文件！"), MB_OK | MB_ICONERROR);
        return;
    }

    // 4. 预处理
    std::vector<double> imgProcessed;
    PreprocessImage(imgRaw, imgProcessed, width, height, 3.0, 1.2);

    // 5. 设置参数并处理
    BeamParams params;
    params.width = width;
    params.height = height;
    params.peakRatio = 0.5;
    params.dr = 5;
    params.thrN = 3.0;
    params.angleBins = 360;

    BandResult result;
    if (!ComputeIntegerCenterAndBand(imgProcessed, params, x1, y1, x2, y2, result))
    {
        AfxMessageBox(_T("处理失败！"), MB_OK | MB_ICONERROR);
        return;
    }

    // 6. 保存结果
    // ... 参考 CbeamStabilizerDlg_Integration.cpp ...
}
```

## 输出

处理完成后，在 `.asc` 文件同目录下的 `bs_output` 文件夹中生成：
- `{文件名}_annotated.png` - 标注图片
- `{文件名}_band.png` - 积分带图片
- `{文件名}_combined.png` - 组合图

## 注意事项

- 无需 Python，纯 C++ 实现
- 使用 Windows GDI+ 进行图像保存
- 需要 Windows SDK 和 MFC
- 确保 GDI+ 已正确初始化

详细说明请参考 `C++集成说明.md`。
