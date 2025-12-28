# Qt-YOLO-Pose-Robotics

一个基于 Qt6 + YOLO + MediaPipe 的实时姿态检测和机器人控制系统。支持摄像头实时输入、多模型推理、串口通信和 GPU 加速（CUDA/cuDNN）。

## 项目概述

本项目是一个跨平台的 Qt GUI 应用，集成了：
- **YOLO 目标检测**：使用 ONNX 模型进行高性能推理
- **MediaPipe 姿态检测**：支持手部关键点检测
- **实时摄像头处理**：独立线程处理视频流，不阻塞 UI
- **串口通信**：与机器人/嵌入式设备通信
- **GPU 加速**：可选 CUDA/cuDNN 支持，自动 CPU 回退

## 项目结构

```
qt_detect/
├── widget.cpp/h                    # 主 Qt GUI 窗口
├── camera_worker.cpp/h             # 摄像头处理线程
├── main.cpp                         # 程序入口
├── CMakeLists.txt                  # CMake 构建配置
├── resource.qrc                    # Qt 资源文件
├── style.qss                       # UI 样式表
├── qt_ai_arm_zh_CN.ts             # 中文翻译文件
├── run_gui_env_test.ps1            # Windows 环境设置脚本
├── models/                         # 深度学习模型
│   ├── best.onnx                   # YOLO 模型 1
│   ├── best2.onnx                  # YOLO 模型 2
│   └── mediapipe_models_extracted/ # MediaPipe 模型（手部检测）
└── build/                          # 构建输出目录
```

## 功能特性

### 1. 实时摄像头处理
- 支持多摄像头选择
- 自动检测可用摄像头
- 后台线程处理，不阻塞 UI
- 实时显示处理结果

### 2. AI 推理引擎
- **支持模型类型**：
  - YOLO（使用 ONNX 格式）
  - MediaPipe（手部检测和关键点检测）
- **推理加速**：
  - CUDA GPU 加速（自动检测和初始化）
  - FP16 浮点精度支持
  - CPU 回退机制

### 3. 串口通信
- 支持多波特率配置
- 自定义数据协议（手部关键点数据）
- 实时数据发送
- 串口日志显示

### 4. 跨平台支持
- 支持 Windows（Visual Studio 2019+）
- Qt 6.5+ 兼容
- 自动构建脚本

## 系统需求

### 最低配置
- **操作系统**：Windows 10/11
- **编译器**：MSVC 2019 或更高版本
- **Qt**：Qt 6.5.3 或更高版本
- **OpenCV**：4.8.0 或更高版本（带 CUDA 支持可选）

### 推荐配置（GPU 加速）
- **NVIDIA GPU**：CUDA Compute Capability 3.5+
- **CUDA**：11.0 或更高版本
- **cuDNN**：8.0 或更高版本

### 依赖库
- Qt 6 (Widgets, SerialPort)
- OpenCV 4.8+
- CUDA/cuDNN（可选）

## 编译构建

### 1. 配置环境变量

在 `CMakeLists.txt` 中修改以下路径以匹配你的系统配置：

```cmake
set(OPENCV_ROOT "C:/env/qt_gpu_msvc_opencv4.8/install" CACHE PATH "OpenCV install prefix")
set(OPENCV_ARCH "x64/vc16" CACHE STRING "OpenCV arch/toolset subdir")
```

### 2. 使用 CMake 构建

```bash
cd qt_detect
mkdir -p build
cd build

cmake .. -G "Visual Studio 16 2019" -A x64
cmake --build . --config Release
```

### 3. 或使用 Qt Creator

1. 打开 Qt Creator
2. File → Open File → `CMakeLists.txt`
3. 选择 MSVC 2019 工具链
4. 点击 Build

## 运行程序

### 方式 1：一键环境测试（推荐）

在 `qt_detect/` 目录下运行 PowerShell 脚本：

```powershell
$qtBin = "C:/Qt/6.5.3/msvc2019_64/bin"
$opencvBin = "C:/env/qt_gpu_msvc_opencv4.8/install/x64/vc16/bin"
$cudaBin = "C:/Program Files/NVIDIA GPU Computing Toolkit/CUDA/v12.2/bin"

powershell -ExecutionPolicy Bypass -File .\run_gui_env_test.ps1 `
    -QtBin $qtBin `
    -OpenCvBin $opencvBin `
    -CudaBin $cudaBin `
    -PrintPath
```

脚本会自动：
- 检查依赖 DLL 的可用性
- 配置环境变量
- 启动程序 `build/Release/qt_ai_arm.exe`

### 方式 2：CPU 模式（无 CUDA）

```powershell
powershell -ExecutionPolicy Bypass -File .\run_gui_env_test.ps1 `
    -QtBin $qtBin `
    -OpenCvBin $opencvBin `
    -NoCuda
```

### 方式 3：手动运行

确保以下目录已添加到 `PATH`：
- Qt bin 目录（如 `C:/Qt/6.5.3/msvc2019_64/bin`）
- OpenCV bin 目录
- CUDA bin 目录（可选）

然后运行：
```bash
build/Release/qt_ai_arm.exe
```

## 使用说明

### 主界面

| 组件 | 功能 |
|------|------|
| 摄像头 | 选择输入摄像头，开启/关闭实时推理 |
| 模型选择 | 选择 YOLO 或 MediaPipe 模型 |
| 模型路径 | 设置模型文件路径 |
| 串口配置 | 选择串口和波特率 |
| 数据发送 | 发送预定义或自定义数据到串口 |

### GPU 加速状态

启动后查看状态栏：
- ✅ `Backend: CUDA (FP16)` - CUDA 初始化成功，GPU 加速启用
- ⚠️ `CUDA init failed, fallback CPU: ...` - CUDA 初始化失败，自动使用 CPU（性能会降低）

### 串口数据协议

支持自定义数据帧格式（以手部关键点为例）：
```
[frame_header] [keypoints_data] [checksum]
```

## 常见问题

### Q1: 启动提示"缺少 xxx.dll"
**原因**：Qt 或 OpenCV 的 DLL 不在 `PATH` 中

**解决**：
1. 使用提供的 PowerShell 脚本 `run_gui_env_test.ps1`
2. 或手动将相应 bin 目录添加到系统 PATH

### Q2: 显示 CUDA init failed，但我有 GPU
**可能原因**：
- CUDA/cuDNN 版本不匹配
- CUDA 环境变量未配置
- GPU 不支持（需要 CUDA Compute Capability 3.5+）

**解决**：
1. 检查 NVIDIA GPU 驱动是否最新
2. 验证 CUDA/cuDNN 安装路径
3. 使用 `-NoCuda` 选项运行，切换到 CPU 模式

### Q3: 摄像头无法识别
**解决**：
1. 确认摄像头在设备管理器中可见
2. 尝试点击"刷新摄像头"按钮
3. 关闭其他占用摄像头的应用

### Q4: 推理速度慢
**优化建议**：
1. 确保 CUDA 已正确启用（查看状态栏）
2. 减小输入图像分辨率
3. 使用 FP16 精度（如支持）
4. 检查 GPU 是否过热或被其他进程占用

## 开发和扩展

### 添加新模型

1. 将 ONNX 模型文件放到 `models/` 目录
2. 在 `widget.cpp` 中的模型选择列表添加新选项
3. 在 `CameraWorker` 中实现相应的推理代码

### 修改 UI 样式

编辑 `style.qss` 文件来自定义界面外观。

### 支持新的串口协议

修改 `widget.cpp` 中的 `buildHandProtocolFrame()` 函数以支持自定义数据格式。

## 国际化

项目支持中文界面。翻译文件在 `qt_ai_arm_zh_CN.ts`。

若要添加新语言，请使用 Qt Linguist 工具编辑相应的 `.ts` 文件。

## 性能指标

| 模型 | 输入大小 | CPU 时间 | GPU 时间 |
|------|---------|---------|---------|
| YOLO (best) | 640×640 | ~100ms | ~20ms |
| MediaPipe Hand | 256×256 | ~50ms | ~10ms |

*实际性能根据 GPU 型号和系统配置而异*

## 许可证

根据项目根目录的许可证文件。

## 贡献

欢迎提交 Issue 和 Pull Request！

## 联系方式

如有问题或建议，请提交 Issue 或联系项目维护者。

---

**最后更新**：2025年12月28日
