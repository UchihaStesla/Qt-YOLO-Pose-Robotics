# qt_ai_arm 运行时 DLL 环境测试（Windows）

这个工程是 **Qt + OpenCV** 的原生程序，运行时需要能在 `PATH` 中找到 Qt/OpenCV（以及 CUDA/cuDNN，如果你要跑 DNN CUDA）的 DLL。

## 1) 一键环境检查 + 启动

在 `qt_detect/` 目录下运行：

```powershell
# 例：你本机 Qt 6.5.3 MSVC2019 路径
$qtBin = "C:/Qt/6.5.3/msvc2019_64/bin"

# OpenCV bin（与你现有工程一致）
$opencvBin = "C:/env/qt_gpu_msvc_opencv4.8/install/x64/vc16/bin"

# CUDA bin（按你安装版本调整）
$cudaBin = "C:/Program Files/NVIDIA GPU Computing Toolkit/CUDA/v12.2/bin"

# 可选：如果 cuDNN 不在 CUDA bin 里，单独给一个目录
#$cudnnBin = "C:/path/to/cudnn/bin"

powershell -ExecutionPolicy Bypass -File .\run_gui_env_test.ps1 -QtBin $qtBin -OpenCvBin $opencvBin -CudaBin $cudaBin -PrintPath
```

脚本会：
- 临时把这些目录追加进当前 PowerShell 会话的 `PATH`
- 检查常见 OpenCV/CUDA DLL 是否存在
- 启动 `build/Release/qt_ai_arm.exe`

如果你只想用 CPU 测试（不走 CUDA）：

```powershell
powershell -ExecutionPolicy Bypass -File .\run_gui_env_test.ps1 -QtBin $qtBin -OpenCvBin $opencvBin -NoCuda
```

## 2) 程序内 CUDA 是否生效

启动后看状态栏：
- `Backend: CUDA (FP16)` 表示 CUDA 初始化成功
- `CUDA init failed, fallback CPU: ...` 表示 CUDA 环境/DLL 不满足，已自动回退 CPU

## 3) 常见缺 DLL 症状

- 一启动就弹 “缺少 xxx.dll”：通常是 Qt 或 OpenCV 的 `bin` 没进 `PATH`
- 能启动但状态提示 CUDA init failed：通常是 CUDA/cuDNN 相关 DLL 不在 `PATH` 或版本不匹配
