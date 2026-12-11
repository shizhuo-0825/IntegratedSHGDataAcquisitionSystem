# C++ MFC 集成说明（纯 C++ 版本）

## 文件说明

1. **BeamStabilizerModule.h** - 核心算法模块头文件
2. **BeamStabilizerModule.cpp** - 核心算法模块实现
3. **CbeamStabilizerDlg_Integration.h** - MFC 对话框集成示例（头文件）
4. **CbeamStabilizerDlg_Integration.cpp** - MFC 对话框集成示例（实现）

## 功能说明

点击按钮后，程序会：
1. 检查 `m_file_path` 对应的 .asc 文件是否存在
2. 如果不存在，使用 `AfxMessageBox` 报错
3. 如果存在，读取并处理文件
4. 将结果保存到 `.asc` 文件同文件夹下的 `bs_output` 文件夹中
5. 保存三张图片：
   - `{文件名}_annotated.png` - 标注了峰值点和中心的图片
   - `{文件名}_band.png` - 标注了积分带（两个同心圆）的图片
   - `{文件名}_combined.png` - 原始图片和 pedal plot 上下排列的组合图

## 集成步骤

### 1. 添加文件到项目

将以下文件添加到你的 MFC 项目中：
- `BeamStabilizerModule.h`
- `BeamStabilizerModule.cpp`

### 2. 配置项目设置

#### 2.1 添加 GDI+ 库

在项目属性中：
- **C/C++ → 预处理器 → 预处理器定义**：确保包含 Windows SDK 相关定义
- **链接器 → 输入 → 附加依赖项**：添加 `gdiplus.lib`

或者使用 `#pragma comment(lib, "gdiplus.lib")`（已在 .cpp 文件中包含）

#### 2.2 初始化 GDI+

在应用程序初始化时（通常在 `CWinApp::InitInstance()` 中）初始化 GDI+：

```cpp
// 在 CYourApp::InitInstance() 中添加
ULONG_PTR gdiplusToken;
GdiplusStartupInput gdiplusStartupInput;
GdiplusStartup(&gdiplusToken, &gdiplusStartupInput, NULL);

// 在应用程序退出时清理（在析构函数或 ExitInstance 中）
// GdiplusShutdown(gdiplusToken);
```

### 3. 在 CbeamStabilizerDlg.h 中添加

```cpp
#include "BeamStabilizerModule.h"

class CbeamStabilizerDlg : public CDialogEx
{
    // ... 其他成员 ...

public:
    afx_msg void OnBnClickedProcessButton();
    
    CString m_file_path;  // .asc 文件路径

protected:
    DECLARE_MESSAGE_MAP()
};
```

### 4. 在 CbeamStabilizerDlg.cpp 中添加

#### 4.1 添加头文件

```cpp
#include "BeamStabilizerModule.h"
#include <shlwapi.h>  // PathFileExists, PathCombine
#include <io.h>       // _access
```

#### 4.2 添加消息映射

```cpp
BEGIN_MESSAGE_MAP(CbeamStabilizerDlg, CDialogEx)
    // ... 其他消息映射 ...
    ON_BN_CLICKED(IDC_BUTTON_PROCESS, &CbeamStabilizerDlg::OnBnClickedProcessButton)
END_MESSAGE_MAP()
```

#### 4.3 添加辅助函数（读取 ROI 配置）

```cpp
bool LoadRoiFromConfig(int& x1, int& y1, int& x2, int& y2)
{
    CString configPath = _T("config\\andor_config.txt");
    
    CStdioFile file;
    if (!file.Open(configPath, CFile::modeRead))
    {
        return false;
    }

    CString line;
    if (!file.ReadString(line))
    {
        file.Close();
        return false;
    }
    
    // 解析第一行：x1,y1
    int pos = line.Find(_T(','));
    if (pos < 0)
    {
        file.Close();
        return false;
    }
    x1 = _ttoi(line.Left(pos));
    y1 = _ttoi(line.Mid(pos + 1));

    if (!file.ReadString(line))
    {
        file.Close();
        return false;
    }
    
    // 解析第二行：x2,y2
    pos = line.Find(_T(','));
    if (pos < 0)
    {
        file.Close();
        return false;
    }
    x2 = _ttoi(line.Left(pos));
    y2 = _ttoi(line.Mid(pos + 1));

    file.Close();
    return true;
}
```

#### 4.4 添加按钮点击处理函数

参考 `CbeamStabilizerDlg_Integration.cpp` 中的 `OnBnClickedProcessButton()` 函数。

### 5. 配置文件格式

ROI 配置文件 `config/andor_config.txt` 格式：
```
x1,y1
x2,y2
```

例如：
```
100,100
200,200
```

## 输出文件说明

处理完成后，在 `bs_output` 文件夹中会生成：

- **{文件名}_annotated.png** - 显示检测到的峰值点（红色点）和中心（青色十字）
- **{文件名}_band.png** - 显示积分带（黄色内圆、绿色外圆）和中心
- **{文件名}_combined.png** - 上下布局：
  - 上图：原始图像
  - 下图：Pedal Plot（能量随角度变化的折线图）

## 错误处理

- 如果文件不存在，会显示错误对话框
- 如果 ROI 配置不存在，会提示用户先运行标定程序
- 如果处理失败（如未找到峰值点），会显示错误信息
- 所有错误都会通过 `AfxMessageBox` 显示给用户

## 注意事项

1. **GDI+ 初始化**：确保在应用程序启动时初始化 GDI+，退出时清理
2. **文件路径**：确保 `.asc` 文件路径正确，且文件可读
3. **ROI 配置**：确保 `config/andor_config.txt` 文件存在且格式正确
4. **输出目录权限**：确保程序有权限在 `.asc` 文件同目录下创建 `bs_output` 文件夹
5. **Unicode/ANSI**：代码使用 `CStringA` 和 `CString` 处理字符串转换，支持 Unicode 和 ANSI 编译

## 可选：使用亚像素中心优化

如果需要使用亚像素中心优化版本（带 1% outlier 剔除），将 `OnBnClickedProcessButton()` 中的：

```cpp
if (!ComputeIntegerCenterAndBand(imgProcessed, params, x1, y1, x2, y2, result))
```

改为：

```cpp
if (!ComputeSubpixelCenterAndBand(imgProcessed, params, x1, y1, x2, y2, result))
```

## 测试建议

1. 确保 `config/andor_config.txt` 文件存在（包含 ROI 坐标）
2. 测试时先用一个已知的 .asc 文件路径
3. 检查输出目录是否成功创建
4. 验证生成的图片文件是否正确

## 依赖项

- Windows SDK（GDI+）
- MFC
- STL（标准模板库）

无需外部库（如 OpenCV、Python 等）。
