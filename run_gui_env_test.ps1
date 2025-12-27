param(
    [string]$Exe = "$PSScriptRoot\build\Release\qt_ai_arm.exe",

    # Bins to add into PATH (optional)
    [string]$QtBin = "",
    [string]$OpenCvBin = "C:\env\qt_gpu_msvc_opencv4.8\install\x64\vc16\bin",
    [string]$CudaBin = "",
    [string]$CudnnBin = "",

    [switch]$NoCuda,
    [switch]$PrintPath
)

function Add-ToPath([string]$p) {
    if ([string]::IsNullOrWhiteSpace($p)) { return }
    if (-not (Test-Path -LiteralPath $p)) {
        Write-Warning "Path not found: $p"
        return
    }
    $sep = ';'
    $parts = $env:Path -split ';' | Where-Object { $_ -ne '' }
    if ($parts -contains $p) {
        return
    }
    $env:Path = "$p$sep" + $env:Path
}

function Check-Dll([string]$binDir, [string[]]$names) {
    foreach ($n in $names) {
        $p = Join-Path $binDir $n
        if (-not (Test-Path -LiteralPath $p)) {
            Write-Warning "Missing DLL: $p"
        }
    }
}

Write-Host "=== qt_ai_arm runtime env test ==="
Write-Host "Exe: $Exe"

if (-not (Test-Path -LiteralPath $Exe)) {
    throw "Exe not found: $Exe (build Release first)"
}

# Try infer CUDA bin if not given
if ([string]::IsNullOrWhiteSpace($CudaBin) -and -not $NoCuda) {
    if ($env:CUDA_PATH -and (Test-Path -LiteralPath (Join-Path $env:CUDA_PATH 'bin'))) {
        $CudaBin = (Join-Path $env:CUDA_PATH 'bin')
    } else {
        $guess = 'C:\Program Files\NVIDIA GPU Computing Toolkit\CUDA\v12.2\bin'
        if (Test-Path -LiteralPath $guess) { $CudaBin = $guess }
    }
}

# Add paths (Qt first, then OpenCV, then CUDA/cuDNN)
Add-ToPath $QtBin
Add-ToPath $OpenCvBin
if (-not $NoCuda) {
    Add-ToPath $CudaBin
    Add-ToPath $CudnnBin
}

if ($PrintPath) {
    Write-Host "--- PATH (head) ---"
    ($env:Path -split ';' | Select-Object -First 12) | ForEach-Object { Write-Host $_ }
}

# Basic OpenCV DLL presence check
if (Test-Path -LiteralPath $OpenCvBin) {
    Write-Host "Checking OpenCV DLLs in: $OpenCvBin"
    Check-Dll $OpenCvBin @(
        'opencv_core480.dll',
        'opencv_imgproc480.dll',
        'opencv_videoio480.dll',
        'opencv_dnn480.dll',
        'opencv_imgcodecs480.dll'
    )
}

# CUDA DLL check (names for CUDA 12.x; may vary)
if (-not $NoCuda -and $CudaBin -and (Test-Path -LiteralPath $CudaBin)) {
    Write-Host "Checking CUDA DLLs in: $CudaBin"
    Check-Dll $CudaBin @(
        'cudart64_12.dll',
        'cublas64_12.dll',
        'cublasLt64_12.dll'
    )
}

if (-not $NoCuda -and $CudnnBin -and (Test-Path -LiteralPath $CudnnBin)) {
    Write-Host "Checking cuDNN DLLs in: $CudnnBin"
    # cuDNN name depends on version; try common ones
    $cudnn = Get-ChildItem -LiteralPath $CudnnBin -Filter 'cudnn64_*.dll' -ErrorAction SilentlyContinue | Select-Object -First 5
    if (-not $cudnn) {
        Write-Warning "No cudnn64_*.dll found in: $CudnnBin"
    } else {
        $cudnn | ForEach-Object { Write-Host "Found: $($_.Name)" }
    }
}

Write-Host "Starting GUI... (close window to end)"
Start-Process -FilePath $Exe
