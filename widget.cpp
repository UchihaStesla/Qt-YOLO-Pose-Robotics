#include "widget.h"

#include <QButtonGroup>
#include <QComboBox>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QGroupBox>
#include <QHBoxLayout>
#include "camera_worker.h"
#include <QImage>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QRadioButton>
#include <QScrollArea>
#include <QTextEdit>
#include <QThread>
#include <QVBoxLayout>

#if HAVE_QT_SERIALPORT
#include <QSerialPort>
#include <QSerialPortInfo>
#endif

#include <opencv2/opencv.hpp>

Widget::Widget(QWidget *parent)
    : QWidget(parent)
{
    setWindowTitle(QStringLiteral("手部21点检测系统"));
    setMinimumSize(1200, 750);

    // ===== 视频显示区域 =====
    m_videoLabel = new QLabel(this);
    m_videoLabel->setObjectName("videoLabel");
    m_videoLabel->setMinimumSize(640, 480);
    m_videoLabel->setAlignment(Qt::AlignCenter);
    m_videoLabel->setText(QStringLiteral("未启动摄像头"));
    m_videoLabel->setScaledContents(false);

    // ===== 摄像头控制区域 =====
    auto *cameraGroup = new QGroupBox(QStringLiteral("摄像头设置"), this);
    auto *cameraLayout = new QVBoxLayout(cameraGroup);
    
    // 摄像头选择行
    auto *camSelectLayout = new QHBoxLayout();
    camSelectLayout->addWidget(new QLabel(QStringLiteral("摄像头:"), this));
    m_cameraComboBox = new QComboBox(this);
    m_cameraComboBox->setMinimumWidth(150);
    camSelectLayout->addWidget(m_cameraComboBox, 1);
    
    m_refreshCameraButton = new QPushButton(QStringLiteral("🔄 刷新"), this);
    m_refreshCameraButton->setObjectName("refreshButton");
    m_refreshCameraButton->setToolTip(QStringLiteral("刷新可用摄像头列表"));
    connect(m_refreshCameraButton, &QPushButton::clicked, this, &Widget::onRefreshCameras);
    camSelectLayout->addWidget(m_refreshCameraButton);
    
    cameraLayout->addLayout(camSelectLayout);
    
    // 模型类型选择
    auto *modelTypeLayout = new QHBoxLayout();
    modelTypeLayout->addWidget(new QLabel(QStringLiteral("模型类型:"), this));
    m_modelTypeComboBox = new QComboBox(this);
    m_modelTypeComboBox->addItem(QStringLiteral("YOLO Pose"), 0);
    m_modelTypeComboBox->addItem(QStringLiteral("MediaPipe Hand"), 1);
    modelTypeLayout->addWidget(m_modelTypeComboBox, 1);
    cameraLayout->addLayout(modelTypeLayout);

    // 模型路径行
    auto *modelLayout = new QHBoxLayout();
    modelLayout->addWidget(new QLabel(QStringLiteral("模型路径:"), this));
    m_modelPathEdit = new QLineEdit(this);
    m_modelPathEdit->setText(resolveDefaultModelPath());
    m_modelPathEdit->setPlaceholderText(QStringLiteral("选择ONNX模型文件..."));
    modelLayout->addWidget(m_modelPathEdit, 1);
    
    m_browseModelButton = new QPushButton(QStringLiteral("📁 浏览"), this);
    m_browseModelButton->setToolTip(QStringLiteral("选择ONNX模型文件"));
    connect(m_browseModelButton, &QPushButton::clicked, this, [this]() {
        const QString startDir = QFileInfo(selectedModelPath()).absolutePath();
        const QString file = QFileDialog::getOpenFileName(this,
                                                          QStringLiteral("选择模型"),
                                                          startDir,
                                                          QStringLiteral("ONNX (*.onnx);;All Files (*.*)"));
        if (!file.isEmpty()) {
            m_modelPathEdit->setText(file);
        }
    });
    modelLayout->addWidget(m_browseModelButton);
    cameraLayout->addLayout(modelLayout);
    
    // 控制按钮行
    auto *cameraControlLayout = new QHBoxLayout();
    m_cameraButton = new QPushButton(QStringLiteral("▶ 打开摄像头检测"), this);
    m_cameraButton->setMinimumHeight(40);
    connect(m_cameraButton, &QPushButton::clicked, this, &Widget::onToggleCamera);
    cameraControlLayout->addWidget(m_cameraButton);
    
    m_cameraStatus = new QLabel(QStringLiteral("状态：未启动"), this);
    m_cameraStatus->setObjectName("statusLabel");
    cameraControlLayout->addWidget(m_cameraStatus, 1);
    cameraLayout->addLayout(cameraControlLayout);

    // ===== 串口控制区域 =====
    m_serialGroup = new QGroupBox(QStringLiteral("串口通信设置"), this);
    auto *serialLayout = new QVBoxLayout(m_serialGroup);
    
    // 串口选择行
    auto *serialSelectLayout = new QHBoxLayout();
    serialSelectLayout->addWidget(new QLabel(QStringLiteral("串口:"), this));
    m_serialPortComboBox = new QComboBox(this);
    m_serialPortComboBox->setMinimumWidth(120);
    serialSelectLayout->addWidget(m_serialPortComboBox);
    
    m_refreshSerialButton = new QPushButton(QStringLiteral("🔄 刷新"), this);
    m_refreshSerialButton->setObjectName("refreshButton");
    m_refreshSerialButton->setToolTip(QStringLiteral("刷新可用串口列表"));
    connect(m_refreshSerialButton, &QPushButton::clicked, this, &Widget::onRefreshSerialPorts);
    serialSelectLayout->addWidget(m_refreshSerialButton);
    
    serialSelectLayout->addSpacing(20);
    serialSelectLayout->addWidget(new QLabel(QStringLiteral("波特率:"), this));
    m_baudRateComboBox = new QComboBox(this);
    m_baudRateComboBox->addItems({QStringLiteral("9600"), 
                                   QStringLiteral("115200"), 
                                   QStringLiteral("921600")});
    m_baudRateComboBox->setCurrentText(QStringLiteral("115200"));
    serialSelectLayout->addWidget(m_baudRateComboBox);
    serialSelectLayout->addStretch(1);
    serialLayout->addLayout(serialSelectLayout);
    
    // 串口控制按钮行
    auto *serialControlLayout = new QHBoxLayout();
    m_serialButton = new QPushButton(QStringLiteral("🔌 连接"), this);
    m_serialButton->setMinimumHeight(36);
    connect(m_serialButton, &QPushButton::clicked, this, &Widget::onToggleSerial);
    serialControlLayout->addWidget(m_serialButton);
    
    m_testDataButton = new QPushButton(QStringLiteral("🧪 发送测试数据"), this);
    m_testDataButton->setObjectName("testButton");
    m_testDataButton->setMinimumHeight(36);
    m_testDataButton->setToolTip(QStringLiteral("发送已知可用的测试数据:\nAA 55 03 84 08 34 08 34 08 34 08 34 00 96 80 8D"));
    m_testDataButton->setEnabled(false);
    connect(m_testDataButton, &QPushButton::clicked, this, &Widget::onSendTestData);
    serialControlLayout->addWidget(m_testDataButton);
    
    m_customDataButton = new QPushButton(QStringLiteral("⚙️ 自定义测试"), this);
    m_customDataButton->setMinimumHeight(36);
    m_customDataButton->setToolTip(QStringLiteral("发送自定义脉宽测试数据"));
    m_customDataButton->setEnabled(false);
    connect(m_customDataButton, &QPushButton::clicked, this, &Widget::onSendCustomData);
    serialControlLayout->addWidget(m_customDataButton);
    
    m_serialStatus = new QLabel(QStringLiteral("状态：未连接"), this);
    m_serialStatus->setObjectName("statusLabel");
    serialControlLayout->addWidget(m_serialStatus, 1);
    serialLayout->addLayout(serialControlLayout);
    
    // 串口日志显示
    m_serialLogText = new QTextEdit(this);
    m_serialLogText->setMaximumHeight(100);
    m_serialLogText->setReadOnly(true);
    m_serialLogText->setPlaceholderText(QStringLiteral("串口发送日志..."));
    serialLayout->addWidget(new QLabel(QStringLiteral("发送日志:"), this));
    serialLayout->addWidget(m_serialLogText);

    // ===== 主布局 =====
    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->setSpacing(10);
    mainLayout->setContentsMargins(15, 15, 15, 15);
    
    // 上方控制区域
    auto *topLayout = new QHBoxLayout();
    topLayout->addWidget(cameraGroup, 2);
    topLayout->addWidget(m_serialGroup, 1);
    mainLayout->addLayout(topLayout);
    
    // 视频显示区域
    mainLayout->addWidget(m_videoLabel, 1);

    // 调试日志区域
    auto *debugGroup = new QGroupBox(QStringLiteral("调试日志"), this);
    auto *debugLayout = new QVBoxLayout(debugGroup);
    m_debugLogText = new QTextEdit(this);
    m_debugLogText->setReadOnly(true);
    m_debugLogText->setMaximumHeight(160);
    m_debugLogText->setPlaceholderText(QStringLiteral("显示模型加载/推理等调试信息"));
    debugLayout->addWidget(m_debugLogText);
    mainLayout->addWidget(debugGroup);
    
    setLayout(mainLayout);

    // 初始化串口和摄像头检测
#if HAVE_QT_SERIALPORT
    m_serial = new QSerialPort(this);
    rebuildSerialPortRadios();
#else
    m_serialButton->setEnabled(false);
    m_serialStatus->setText(QStringLiteral("状态：Qt SerialPort未找到"));
    m_serialPortComboBox->setEnabled(false);
    m_refreshSerialButton->setEnabled(false);
#endif

    // 检测可用摄像头
    detectAvailableCameras();
}

Widget::~Widget()
{
    stopCameraWorker();

#if HAVE_QT_SERIALPORT
    if (m_serial) {
        if (m_serial->isOpen()) m_serial->close();
    }
#endif
}

void Widget::rebuildSerialPortRadios()
{
#if HAVE_QT_SERIALPORT
    if (!m_serialPortComboBox) return;
    
    m_serialPortComboBox->clear();
    const auto ports = QSerialPortInfo::availablePorts();
    
    if (ports.isEmpty()) {
        m_serialPortComboBox->addItem(QStringLiteral("无可用串口"));
        m_serialPortComboBox->setEnabled(false);
        m_serialButton->setEnabled(false);
    } else {
        m_serialPortComboBox->setEnabled(true);
        m_serialButton->setEnabled(true);
        for (const auto &port : ports) {
            const QString desc = port.description().isEmpty() 
                ? port.portName() 
                : QString("%1 (%2)").arg(port.portName(), port.description());
            m_serialPortComboBox->addItem(desc, port.portName());
        }
    }
#endif
}

void Widget::rebuildCameraRadios()
{
    // 由detectAvailableCameras()调用
}

void Widget::detectAvailableCameras()
{
    if (!m_cameraComboBox) return;
    
    m_cameraComboBox->clear();
    
    // 尝试检测最多10个摄像头
    std::vector<int> availableCameras;
    for (int i = 0; i < 10; i++) {
        cv::VideoCapture cap(i);
        if (cap.isOpened()) {
            availableCameras.push_back(i);
            cap.release();
        }
    }
    
    if (availableCameras.empty()) {
        m_cameraComboBox->addItem(QStringLiteral("未检测到摄像头"), -1);
        m_cameraComboBox->setEnabled(false);
        m_cameraButton->setEnabled(false);
    } else {
        m_cameraComboBox->setEnabled(true);
        m_cameraButton->setEnabled(true);
        for (int camId : availableCameras) {
            m_cameraComboBox->addItem(QStringLiteral("摄像头 %1").arg(camId), camId);
        }
    }
}

void Widget::sendSerialData(const QByteArray &data)
{
#if HAVE_QT_SERIALPORT
    if (!m_serial || !m_serial->isOpen()) {
        if (m_serialLogText) {
            m_serialLogText->append(QStringLiteral("[错误] 串口未打开"));
        }
        return;
    }
    
    qint64 written = m_serial->write(data);
    m_serial->flush();
    
    if (m_serialLogText) {
        QString hex;
        for (int i = 0; i < data.size(); i++) {
            hex += QString("%1 ").arg((uint8_t)data[i], 2, 16, QChar('0')).toUpper();
        }
        QString log = QString("[%1] 发送 %2 字节: %3")
            .arg(QDateTime::currentDateTime().toString("HH:mm:ss"))
            .arg(written)
            .arg(hex);
        m_serialLogText->append(log);
    }
#endif
}

QByteArray Widget::buildHandProtocolFrame(const std::vector<uint16_t> &pwms, uint16_t time, uint8_t base)
{
    QByteArray frame;
    frame.reserve(16);
    
    // 帧头
    frame.append((char)0xAA);
    frame.append((char)0x55);
    
    // 5个手指的脉宽 (高低字节)
    for (size_t i = 0; i < 5 && i < pwms.size(); i++) {
        uint16_t pwm = qBound<uint16_t>(500, pwms[i], 2500);
        frame.append((char)((pwm >> 8) & 0xFF));  // 高字节
        frame.append((char)(pwm & 0xFF));         // 低字节
    }
    
    // 如果pwms不足5个，补充默认值1500
    for (size_t i = pwms.size(); i < 5; i++) {
        frame.append((char)0x05);  // 1500的高字节
        frame.append((char)0xDC);  // 1500的低字节
    }
    
    // 动作时间
    frame.append((char)((time >> 8) & 0xFF));
    frame.append((char)(time & 0xFF));
    
    // 底座位置
    frame.append((char)base);
    
    // 校验和 (从索引2到14的累加和的低8位)
    uint8_t checksum = 0;
    for (int i = 2; i < 15; i++) {
        checksum += (uint8_t)frame[i];
    }
    frame.append((char)checksum);
    
    return frame;
}

QString Widget::selectedPortName() const
{
#if HAVE_QT_SERIALPORT
    if (!m_serialPortComboBox || m_serialPortComboBox->currentIndex() < 0) {
        return {};
    }
    return m_serialPortComboBox->currentData().toString();
#else
    return {};
#endif
}

int Widget::selectedBaudRate() const
{
    if (!m_baudRateComboBox) return 115200;
    bool ok = false;
    const int v = m_baudRateComboBox->currentText().toInt(&ok);
    return ok ? v : 115200;
}

QString Widget::resolveDefaultModelPath() const
{
    const QString appDir = QCoreApplication::applicationDirPath();

    const QStringList candidates = {
        QDir(appDir).filePath("../best.onnx"),
        QDir(appDir).filePath("../../best.onnx"),
        QDir(appDir).filePath("../../../best.onnx"),
    };

    for (const auto &p : candidates) {
        if (QFileInfo::exists(p)) return QFileInfo(p).absoluteFilePath();
    }
    return candidates.first();
}

int Widget::selectedCameraId() const
{
    if (!m_cameraComboBox || m_cameraComboBox->currentIndex() < 0) return 0;
    bool ok = false;
    const int id = m_cameraComboBox->currentData().toInt(&ok);
    return ok ? id : 0;
}

QString Widget::selectedModelPath() const
{
    if (!m_modelPathEdit) return resolveDefaultModelPath();
    const QString p = m_modelPathEdit->text().trimmed();
    return p.isEmpty() ? resolveDefaultModelPath() : p;
}

int Widget::selectedModelType() const
{
    return m_modelTypeComboBox->currentData().toInt();
}

void Widget::startCameraWorker()
{
    if (m_cameraRunning) return;

    m_cameraThread = new QThread(this);
    m_cameraWorker = new CameraWorker();
    m_cameraWorker->moveToThread(m_cameraThread);

    connect(m_cameraThread, &QThread::started, this, [this]() {
        const QString modelPath = selectedModelPath();
        const int camId = selectedCameraId();
        const int modelType = selectedModelType();
        QMetaObject::invokeMethod(m_cameraWorker, "run", Qt::QueuedConnection,
                                  Q_ARG(QString, modelPath),
                                  Q_ARG(int, camId),
                                  Q_ARG(int, modelType));
    });
    connect(m_cameraWorker, &CameraWorker::frameReady, this, &Widget::onFrameReady);
    connect(m_cameraWorker, &CameraWorker::statusChanged, this, &Widget::onCameraStatus);
    connect(m_cameraWorker, &CameraWorker::handKeypoints, this, &Widget::onHandKeypoints);
    connect(m_cameraWorker, &CameraWorker::finished, m_cameraThread, &QThread::quit);
    connect(m_cameraWorker, &CameraWorker::finished, m_cameraWorker, &QObject::deleteLater);
    connect(m_cameraThread, &QThread::finished, m_cameraThread, &QObject::deleteLater);
    connect(m_cameraThread, &QThread::finished, this, [this]() {
        m_cameraThread = nullptr;
        m_cameraWorker = nullptr;
        m_cameraRunning = false;
        m_cameraButton->setText(QStringLiteral("▶ 打开摄像头检测"));
        m_cameraButton->setEnabled(true);
    });

    m_cameraRunning = true;
    m_cameraButton->setText(QStringLiteral("⏹ 关闭摄像头检测"));
    m_cameraButton->setEnabled(true);
    m_cameraStatus->setText(QStringLiteral("状态：启动中"));
    m_cameraThread->start();
}

void Widget::stopCameraWorker()
{
    if (!m_cameraRunning) return;

    if (m_cameraWorker) {
        m_cameraWorker->stop();
    }

    if (m_cameraButton) m_cameraButton->setEnabled(false);
    if (m_cameraStatus) m_cameraStatus->setText(QStringLiteral("状态：停止中"));
}

void Widget::onToggleCamera()
{
    if (m_cameraRunning) {
        stopCameraWorker();
    } else {
        startCameraWorker();
    }
}

void Widget::onFrameReady(const QImage &img)
{
    if (!m_videoLabel) return;
    const QPixmap px = QPixmap::fromImage(img);
    m_videoLabel->setPixmap(px.scaled(m_videoLabel->size(), Qt::KeepAspectRatio, Qt::SmoothTransformation));
}

void Widget::onCameraStatus(const QString &status)
{
    if (m_cameraStatus) m_cameraStatus->setText(QStringLiteral("状态：%1").arg(status));
    if (m_debugLogText) {
        const QString ts = QDateTime::currentDateTime().toString("HH:mm:ss");
        m_debugLogText->append(QStringLiteral("[%1] %2").arg(ts, status));
    }
}

void Widget::onHandKeypoints(const QString &data)
{
    // 解析手部弯曲度数据: "thumb,index,middle,ring,pinky"
    QStringList parts = data.split(',');
    if (parts.size() != 5) {
        return;
    }
    
    bool ok = true;
    float thumb = parts[0].toFloat(&ok); if (!ok) return;
    float index = parts[1].toFloat(&ok); if (!ok) return;
    float middle = parts[2].toFloat(&ok); if (!ok) return;
    float ring = parts[3].toFloat(&ok); if (!ok) return;
    float pinky = parts[4].toFloat(&ok); if (!ok) return;
    
    // 根据通信协议转换为脉宽值
    // 拇指(ID 1): 反向映射 PWM = 2500 - (openness * 2000)
    // 其他手指(ID 2-5): 正向映射 PWM = 500 + (openness * 2000)
    
    uint16_t thumbPwm = static_cast<uint16_t>(2500 - (thumb * 2000));
    uint16_t indexPwm = static_cast<uint16_t>(500 + (index * 2000));
    uint16_t middlePwm = static_cast<uint16_t>(500 + (middle * 2000));
    uint16_t ringPwm = static_cast<uint16_t>(500 + (ring * 2000));
    uint16_t pinkyPwm = static_cast<uint16_t>(500 + (pinky * 2000));
    
    // 限制范围到500-2500 (解除限制)
    auto clamp = [](uint16_t val) -> uint16_t {
        return qBound<uint16_t>(500, val, 2500);
    };
    
    thumbPwm = clamp(thumbPwm);
    indexPwm = clamp(indexPwm);
    middlePwm = clamp(middlePwm);
    ringPwm = clamp(ringPwm);
    pinkyPwm = clamp(pinkyPwm);
    
    std::vector<uint16_t> pwms = {thumbPwm, indexPwm, middlePwm, ringPwm, pinkyPwm};
    
    // 构建协议帧
    uint16_t moveTime = 50; // 50ms动作时间，快速响应
    uint8_t base = 128; // 底座默认中间位置
    
    QByteArray frame = buildHandProtocolFrame(pwms, moveTime, base);
    
    // 发送到串口
    if (m_serialConnected) {
        sendSerialData(frame);
    }
    
    // 记录日志（限制频率，避免刷屏）
    static int logCounter = 0;
    if (m_serialLogText && (++logCounter % 10 == 0)) { // 每10帧记录一次
        QString pwmInfo = QString("PWM[拇:%1 食:%2 中:%3 无:%4 小:%5]")
            .arg(thumbPwm).arg(indexPwm).arg(middlePwm).arg(ringPwm).arg(pinkyPwm);
        m_serialLogText->append(QStringLiteral("[视觉] %1").arg(pwmInfo));
        
        // 限制日志行数
        if (m_serialLogText->document()->blockCount() > 100) {
            QTextCursor cursor = m_serialLogText->textCursor();
            cursor.movePosition(QTextCursor::Start);
            cursor.movePosition(QTextCursor::Down, QTextCursor::KeepAnchor, 20);
            cursor.removeSelectedText();
        }
    }
}

void Widget::onToggleSerial()
{
#if !HAVE_QT_SERIALPORT
    QMessageBox::information(this, QStringLiteral("提示"), QStringLiteral("当前 Qt 未找到 SerialPort 模块，仅做 UI 预留。"));
    return;
#else
    if (!m_serial) return;

    if (m_serialConnected) {
        m_serial->close();
        m_serialConnected = false;
        m_serialButton->setText(QStringLiteral("🔌 连接"));
        m_serialButton->setObjectName("");
        m_serialStatus->setText(QStringLiteral("状态：未连接"));
        m_testDataButton->setEnabled(false);
        m_customDataButton->setEnabled(false);
        return;
    }

    const QString port = selectedPortName();
    if (port.isEmpty()) {
        QMessageBox::warning(this, QStringLiteral("串口"), QStringLiteral("请先选择串口。"));
        return;
    }
    const int baud = selectedBaudRate();

    m_serial->setPortName(port);
    m_serial->setBaudRate(baud);
    m_serial->setDataBits(QSerialPort::Data8);
    m_serial->setParity(QSerialPort::NoParity);
    m_serial->setStopBits(QSerialPort::OneStop);
    m_serial->setFlowControl(QSerialPort::NoFlowControl);

    if (!m_serial->open(QIODevice::ReadWrite)) {
        QMessageBox::warning(this, QStringLiteral("串口"),
                             QStringLiteral("打开失败：%1").arg(m_serial->errorString()));
        m_serialConnected = false;
        m_serialStatus->setText(QStringLiteral("状态：连接失败"));
        return;
    }

    m_serialConnected = true;
    m_serialButton->setText(QStringLiteral("🔌 断开"));
    m_serialButton->setObjectName("disconnectButton");
    m_serialStatus->setText(QStringLiteral("状态：已连接 %1 @ %2").arg(port).arg(baud));
    m_testDataButton->setEnabled(true);
    m_customDataButton->setEnabled(true);
    
    if (m_serialLogText) {
        m_serialLogText->append(QStringLiteral("[%1] 串口已连接: %2 @ %3")
            .arg(QDateTime::currentDateTime().toString("HH:mm:ss"))
            .arg(port)
            .arg(baud));
    }
#endif
}

void Widget::onRefreshSerialPorts()
{
    rebuildSerialPortRadios();
    if (m_serialPortComboBox && m_serialPortComboBox->count() > 0 && 
        m_serialPortComboBox->itemText(0) != QStringLiteral("无可用串口")) {
        QMessageBox::information(this, QStringLiteral("刷新"), 
                                 QStringLiteral("检测到 %1 个串口").arg(m_serialPortComboBox->count()));
    } else {
        QMessageBox::warning(this, QStringLiteral("刷新"), QStringLiteral("未检测到可用串口"));
    }
}

void Widget::onRefreshCameras()
{
    detectAvailableCameras();
    if (m_cameraComboBox && m_cameraComboBox->count() > 0 && 
        m_cameraComboBox->itemData(0).toInt() >= 0) {
        QMessageBox::information(this, QStringLiteral("刷新"), 
                                 QStringLiteral("检测到 %1 个摄像头").arg(m_cameraComboBox->count()));
    } else {
        QMessageBox::warning(this, QStringLiteral("刷新"), QStringLiteral("未检测到可用摄像头"));
    }
}

void Widget::onSendTestData()
{
    // 发送测试数据: AA 55 03 84 08 34 08 34 08 34 08 34 00 96 80 8D
    QByteArray testData;
    testData.append((char)0xAA);
    testData.append((char)0x55);
    testData.append((char)0x03);
    testData.append((char)0x84);
    testData.append((char)0x08);
    testData.append((char)0x34);
    testData.append((char)0x08);
    testData.append((char)0x34);
    testData.append((char)0x08);
    testData.append((char)0x34);
    testData.append((char)0x08);
    testData.append((char)0x34);
    testData.append((char)0x00);
    testData.append((char)0x96);
    testData.append((char)0x80);
    testData.append((char)0x8D);
    
    sendSerialData(testData);
    
    if (m_serialLogText) {
        m_serialLogText->append(QStringLiteral("[测试] 已发送测试数据 (拇指:900 其他:2100)"));
    }
}

void Widget::onSendCustomData()
{
    // 使用对话框让用户输入自定义的5个脉宽值
    bool ok = false;
    QString input = QInputDialog::getText(this, 
        QStringLiteral("自定义脉宽测试"),
        QStringLiteral("请输入5个脉宽值（范围500-2500），用逗号分隔：\n格式：拇指,食指,中指,无名指,小指\n例如：1500,1500,1500,1500,1500"),
        QLineEdit::Normal,
        QStringLiteral("1500,1500,1500,1500,1500"),
        &ok);
    
    if (!ok || input.isEmpty()) return;
    
    QStringList parts = input.split(',');
    if (parts.size() != 5) {
        QMessageBox::warning(this, QStringLiteral("错误"), 
                           QStringLiteral("请输入5个数值，用逗号分隔"));
        return;
    }
    
    std::vector<uint16_t> pwms;
    for (int i = 0; i < 5; i++) {
        bool parseOk = false;
        int val = parts[i].trimmed().toInt(&parseOk);
        if (!parseOk || val < 500 || val > 2500) {
            QMessageBox::warning(this, QStringLiteral("错误"), 
                               QStringLiteral("第%1个值无效，范围应为500-2500").arg(i+1));
            return;
        }
        pwms.push_back(static_cast<uint16_t>(val));
    }
    
    // 构建并发送协议帧
    uint16_t moveTime = 100;
    uint8_t base = 128;
    QByteArray frame = buildHandProtocolFrame(pwms, moveTime, base);
    sendSerialData(frame);
    
    if (m_serialLogText) {
        QString pwmInfo = QString("PWM[%1,%2,%3,%4,%5]")
            .arg(pwms[0]).arg(pwms[1]).arg(pwms[2]).arg(pwms[3]).arg(pwms[4]);
        m_serialLogText->append(QStringLiteral("[自定义] %1").arg(pwmInfo));
    }
}

