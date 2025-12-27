#ifndef WIDGET_H
#define WIDGET_H

#include <QWidget>

#include <atomic>

class QButtonGroup;
class QGroupBox;
class QLabel;
class QPushButton;
class QThread;
class QImage;
class QString;
class QLineEdit;
class QButtonGroup;
class QComboBox;
class QTextEdit;

#if HAVE_QT_SERIALPORT
class QSerialPort;
#endif

class CameraWorker;

class Widget : public QWidget
{
    Q_OBJECT

public:
    Widget(QWidget *parent = nullptr);
    ~Widget();

private slots:
    void onToggleCamera();
    void onToggleSerial();
    void onFrameReady(const QImage &img);
    void onCameraStatus(const QString &status);
    void onRefreshSerialPorts();
    void onRefreshCameras();
    void onSendTestData();
    void onSendCustomData();
    void onHandKeypoints(const QString &data);

private:
    void rebuildSerialPortRadios();
    void rebuildCameraRadios();
    void detectAvailableCameras();
    void sendSerialData(const QByteArray &data);
    QByteArray buildHandProtocolFrame(const std::vector<uint16_t> &pwms, uint16_t time, uint8_t base);
    QString selectedPortName() const;
    int selectedBaudRate() const;
    QString resolveDefaultModelPath() const;
    int selectedCameraId() const;
    QString selectedModelPath() const;
    int selectedModelType() const;

    void startCameraWorker();
    void stopCameraWorker();

private:
    QLabel *m_videoLabel = nullptr;
    QPushButton *m_cameraButton = nullptr;
    QLabel *m_cameraStatus = nullptr;

    QComboBox *m_cameraComboBox = nullptr;
    QPushButton *m_refreshCameraButton = nullptr;
    QComboBox *m_modelTypeComboBox = nullptr;
    QLineEdit *m_modelPathEdit = nullptr;
    QPushButton *m_browseModelButton = nullptr;

    QGroupBox *m_serialGroup = nullptr;
    QComboBox *m_serialPortComboBox = nullptr;
    QComboBox *m_baudRateComboBox = nullptr;
    QPushButton *m_refreshSerialButton = nullptr;
    QPushButton *m_serialButton = nullptr;
    QLabel *m_serialStatus = nullptr;
    QPushButton *m_testDataButton = nullptr;
    QPushButton *m_customDataButton = nullptr;
    QTextEdit *m_serialLogText = nullptr;
    QTextEdit *m_debugLogText = nullptr;

    QThread *m_cameraThread = nullptr;
    CameraWorker *m_cameraWorker = nullptr;

    bool m_cameraRunning = false;
    bool m_serialConnected = false;

#if HAVE_QT_SERIALPORT
    QSerialPort *m_serial = nullptr;
#endif
};
#endif // WIDGET_H
