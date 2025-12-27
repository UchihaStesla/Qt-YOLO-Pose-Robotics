#pragma once

#include <QObject>
#include <QImage>
#include <QString>

#include <atomic>

class CameraWorker : public QObject
{
    Q_OBJECT

public:
    explicit CameraWorker(QObject *parent = nullptr);

public slots:
    void run(QString modelPath, int camId, int modelType);
    void stop();

signals:
    void frameReady(const QImage &img);
    void statusChanged(const QString &status);
    void handKeypoints(const QString &data);
    void finished();

private:
    std::atomic_bool m_stop{false};
};
