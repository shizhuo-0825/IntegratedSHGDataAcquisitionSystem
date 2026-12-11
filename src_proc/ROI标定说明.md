# ROI 标定说明（C++ OpenCV）

## 功能概述

使用 OpenCV 进行 ROI（感兴趣区域）交互式标定，通过双击选择两个角点作为 ROI。

## 使用方式

### 方式一：处理时标定

在 `OnBnClickedProcessButton()` 中，将 `doCalibration` 改为 `true`：

```cpp
const bool doCalibration = true;  // 改为 true 时弹出 OpenCV 窗口进行 ROI 标定修正
```

每次点击“处理”按钮时，会先弹出 OpenCV 窗口进行标定，然后再执行处理。

### 方式二：独立标定按钮

添加“标定”按钮，绑定 `OnBnClickedCalibrateButton()`：

- 选择 .asc 文件后，点击“标定”按钮
- 弹出 OpenCV 窗口显示预处理后的图像
- **双击**选择两个角点作为 ROI
- 选完两点后按任意键关闭窗口
- ROI 自动保存到 `config/andor_config.txt`

## 操作说明

1. **显示窗口**：`ROI Calibration - Double click TWO corners`
2. **选择点**：在图像上**双击**鼠标左键选择第一个角点
3. **选择第二点**：再次**双击**选择第二个角点
4. **完成**：选完两点后，按任意键关闭窗口；或继续等待自动完成
5. **保存**：ROI 自动保存到 `config/andor_config.txt`

## 配置文件格式

`config/andor_config.txt`：

```
x1,y1
x2,y2
```

例如：

```
100,100
200,200
```

## 依赖

- **OpenCV**：需链接 `opencv_core`, `opencv_highgui`, `opencv_imgproc`
- 在项目属性中添加 OpenCV 的 include 和 lib 路径

## 项目配置

### Visual Studio

1. **包含目录**：添加 `$(OPENCV_DIR)\include`
2. **库目录**：添加 `$(OPENCV_DIR)\lib` 或 `$(OPENCV_DIR)\x64\vc16\lib`
3. **附加依赖项**：`opencv_world4xx.lib` 或 `opencv_core.lib opencv_highgui.lib opencv_imgproc.lib`

### vcpkg 安装 OpenCV

```bash
vcpkg install opencv:x64-windows
```

然后在项目中启用 vcpkg 集成。

## 流程说明

- **doCalibration = false**：从 `config/andor_config.txt` 读取已有 ROI
- **doCalibration = true**：弹出 OpenCV 窗口，交互式选择 ROI 并保存

首次使用或需要修正 ROI 时，请将 `doCalibration` 改为 `true` 或点击“标定”按钮。
