#include "camera_worker.h"

#include <opencv2/core.hpp>
#include <opencv2/dnn.hpp>
#include <opencv2/imgproc.hpp>
#include <opencv2/videoio.hpp>

#include <algorithm>
#include <cmath>
#include <vector>

namespace {

struct LetterBoxInfo {
    float scale = 1.0f;
    int padX = 0;
    int padY = 0;
};

static LetterBoxInfo letterbox(const cv::Mat &src, cv::Mat &dst, int targetSize)
{
    const int srcW = src.cols;
    const int srcH = src.rows;
    const float r = std::min(static_cast<float>(targetSize) / static_cast<float>(srcW),
                             static_cast<float>(targetSize) / static_cast<float>(srcH));

    const int newW = static_cast<int>(std::round(srcW * r));
    const int newH = static_cast<int>(std::round(srcH * r));

    cv::Mat resized;
    cv::resize(src, resized, cv::Size(newW, newH));

    const int padW = targetSize - newW;
    const int padH = targetSize - newH;

    const int padLeft = padW / 2;
    const int padRight = padW - padLeft;
    const int padTop = padH / 2;
    const int padBottom = padH - padTop;

    cv::copyMakeBorder(resized, dst, padTop, padBottom, padLeft, padRight,
                       cv::BORDER_CONSTANT, cv::Scalar(114, 114, 114));

    LetterBoxInfo info;
    info.scale = r;
    info.padX = padLeft;
    info.padY = padTop;
    return info;
}

struct Detection {
    cv::Rect box;
    float score = 0.0f;
    int classId = 0;
    std::vector<cv::Point2f> kpts;
    std::vector<float> kptsScore;
};

// 计算手指弯曲度 (0.0=完全弯曲, 1.0=完全伸直)
struct FingerBendingAngles {
    float thumb = 0.5f;   // 拇指
    float index = 0.5f;   // 食指
    float middle = 0.5f;  // 中指
    float ring = 0.5f;    // 无名指
    float pinky = 0.5f;   // 小指
};

static float calculateDistance(const cv::Point2f &a, const cv::Point2f &b)
{
    const float dx = b.x - a.x;
    const float dy = b.y - a.y;
    return std::sqrt(dx * dx + dy * dy);
}

static float calculateFingerOpenness(
    const cv::Point2f &wrist,      // 0
    const cv::Point2f &mcp,        // 关节1
    const cv::Point2f &pip,        // 关节2
    const cv::Point2f &tip,        // 指尖
    const std::vector<float> &scores)
{
    // 检查关键点置信度
    if (scores.size() < 4) return 0.5f;
    const float minScore = 0.3f;
    for (float s : scores) {
        if (s < minScore) return 0.5f;
    }
    
    // 方法1: 计算手腕到指尖的距离，归一化
    const float fingerLength = calculateDistance(mcp, tip);
    const float wristToTip = calculateDistance(wrist, tip);
    
    // 当手指伸直时，wristToTip会更大
    // 归一化到0-1范围
    if (fingerLength < 1.0f) return 0.5f;
    
    float openness = wristToTip / (fingerLength * 2.5f);
    openness = std::max(0.0f, std::min(1.0f, openness));
    
    return openness;
}

static FingerBendingAngles calculateHandBending(const Detection &det)
{
    FingerBendingAngles angles;
    
    if (det.kpts.size() < 21 || det.kptsScore.size() < 21) {
        return angles; // 返回默认值
    }
    
    // 手部关键点索引 (MediaPipe/YOLO pose 21点标准)
    // 0: 手腕
    // 拇指: 1, 2, 3, 4
    // 食指: 5, 6, 7, 8
    // 中指: 9, 10, 11, 12
    // 无名指: 13, 14, 15, 16
    // 小指: 17, 18, 19, 20
    
    const cv::Point2f &wrist = det.kpts[0];
    
    // 拇指 (1-4)
    if (det.kptsScore[1] > 0.3f && det.kptsScore[4] > 0.3f) {
        std::vector<float> thumbScores = {det.kptsScore[1], det.kptsScore[2], 
                                          det.kptsScore[3], det.kptsScore[4]};
        angles.thumb = calculateFingerOpenness(wrist, det.kpts[1], det.kpts[2], 
                                               det.kpts[4], thumbScores);
    }
    
    // 食指 (5-8)
    if (det.kptsScore[5] > 0.3f && det.kptsScore[8] > 0.3f) {
        std::vector<float> indexScores = {det.kptsScore[5], det.kptsScore[6], 
                                          det.kptsScore[7], det.kptsScore[8]};
        angles.index = calculateFingerOpenness(wrist, det.kpts[5], det.kpts[6], 
                                               det.kpts[8], indexScores);
    }
    
    // 中指 (9-12)
    if (det.kptsScore[9] > 0.3f && det.kptsScore[12] > 0.3f) {
        std::vector<float> middleScores = {det.kptsScore[9], det.kptsScore[10], 
                                           det.kptsScore[11], det.kptsScore[12]};
        angles.middle = calculateFingerOpenness(wrist, det.kpts[9], det.kpts[10], 
                                                det.kpts[12], middleScores);
    }
    
    // 无名指 (13-16)
    if (det.kptsScore[13] > 0.3f && det.kptsScore[16] > 0.3f) {
        std::vector<float> ringScores = {det.kptsScore[13], det.kptsScore[14], 
                                         det.kptsScore[15], det.kptsScore[16]};
        angles.ring = calculateFingerOpenness(wrist, det.kpts[13], det.kpts[14], 
                                              det.kpts[16], ringScores);
    }
    
    // 小指 (17-20)
    if (det.kptsScore[17] > 0.3f && det.kptsScore[20] > 0.3f) {
        std::vector<float> pinkyScores = {det.kptsScore[17], det.kptsScore[18], 
                                          det.kptsScore[19], det.kptsScore[20]};
        angles.pinky = calculateFingerOpenness(wrist, det.kpts[17], det.kpts[18], 
                                               det.kpts[20], pinkyScores);
    }
    
    return angles;
}

static std::vector<std::pair<int, int>> defaultHandSkeleton()
{
    return {
        {0, 1}, {1, 2}, {2, 3}, {3, 4},
        {0, 5}, {5, 6}, {6, 7}, {7, 8},
        {0, 9}, {9, 10}, {10, 11}, {11, 12},
        {0, 13}, {13, 14}, {14, 15}, {15, 16},
        {0, 17}, {17, 18}, {18, 19}, {19, 20},
    };
}

static void drawDetections(cv::Mat &frame, const std::vector<Detection> &dets)
{
    const auto edges = defaultHandSkeleton();
    for (const auto &d : dets) {
        cv::rectangle(frame, d.box, cv::Scalar(0, 255, 0), 2);
        for (size_t i = 0; i < d.kpts.size(); i++) {
            const auto &p = d.kpts[i];
            const float s = (i < d.kptsScore.size()) ? d.kptsScore[i] : 1.0f;
            if (s <= 0.0f) continue;
            cv::circle(frame, p, 3, cv::Scalar(0, 0, 255), cv::FILLED);
        }

        if (d.kpts.size() >= 21) {
            for (const auto &e : edges) {
                const int a = e.first;
                const int b = e.second;
                if (a >= 0 && b >= 0 && a < (int)d.kpts.size() && b < (int)d.kpts.size()) {
                    cv::line(frame, d.kpts[a], d.kpts[b], cv::Scalar(255, 0, 0), 2);
                }
            }
        }
    }
}

static std::vector<Detection> postprocessUltralyticsPose(
    const cv::Mat &out,
    const LetterBoxInfo &lb,
    const cv::Size &origSize,
    float confThres,
    float iouThres,
    int numClasses)
{
    cv::Mat o = out;
    if (o.dims == 3) {
        if (o.size[0] != 1) return {};
        o = o.reshape(1, o.size[1]);
    } else if (o.dims != 2) {
        return {};
    }

    int rows = o.rows;
    int cols = o.cols;
    const bool layoutNC = (rows > cols);

    cv::Mat detMat = o;
    if (!layoutNC) {
        detMat = o.t();
        rows = detMat.rows;
        cols = detMat.cols;
    }

    const int start = 4;
    const int nc = std::max(1, numClasses);
    bool hasObj = false;
    int nkpt = -1;

    if ((cols - (start + nc)) % 3 == 0) {
        hasObj = false;
        nkpt = (cols - (start + nc)) / 3;
    } else if ((cols - (start + 1 + nc)) % 3 == 0) {
        hasObj = true;
        nkpt = (cols - (start + 1 + nc)) / 3;
    } else {
        return {};
    }

    const int objOffset = hasObj ? 1 : 0;
    const int clsOffset = start + objOffset;
    const int kptOffset = clsOffset + nc;

    auto unpad = [&](float x, float y) {
        float xx = (x - (float)lb.padX) / lb.scale;
        float yy = (y - (float)lb.padY) / lb.scale;
        xx = std::clamp(xx, 0.0f, (float)origSize.width - 1.0f);
        yy = std::clamp(yy, 0.0f, (float)origSize.height - 1.0f);
        return cv::Point2f(xx, yy);
    };

    std::vector<cv::Rect> boxes;
    std::vector<float> scores;
    std::vector<int> classIds;
    std::vector<std::vector<cv::Point2f>> allKpts;
    std::vector<std::vector<float>> allKptsScore;

    for (int i = 0; i < rows; i++) {
        const float *p = detMat.ptr<float>(i);

        const float cx = p[0];
        const float cy = p[1];
        const float w = p[2];
        const float h = p[3];

        float obj = 1.0f;
        if (hasObj) obj = p[4];

        int bestCls = 0;
        float bestClsScore = 0.0f;
        for (int c = 0; c < nc; c++) {
            const float s = p[clsOffset + c];
            if (s > bestClsScore) {
                bestClsScore = s;
                bestCls = c;
            }
        }

        const float conf = obj * bestClsScore;
        if (conf < confThres) continue;

        const float x1 = cx - w * 0.5f;
        const float y1 = cy - h * 0.5f;
        const float x2 = cx + w * 0.5f;
        const float y2 = cy + h * 0.5f;

        const cv::Point2f p1 = unpad(x1, y1);
        const cv::Point2f p2 = unpad(x2, y2);

        cv::Rect box;
        box.x = (int)std::round(p1.x);
        box.y = (int)std::round(p1.y);
        box.width = (int)std::round(p2.x - p1.x);
        box.height = (int)std::round(p2.y - p1.y);
        if (box.width <= 1 || box.height <= 1) continue;

        std::vector<cv::Point2f> kpts;
        std::vector<float> kptsScore;
        kpts.reserve(nkpt);
        kptsScore.reserve(nkpt);

        for (int k = 0; k < nkpt; k++) {
            const int base = kptOffset + k * 3;
            const float kx = p[base + 0];
            const float ky = p[base + 1];
            const float ks = p[base + 2];
            kpts.push_back(unpad(kx, ky));
            kptsScore.push_back(ks);
        }

        boxes.push_back(box);
        scores.push_back(conf);
        classIds.push_back(bestCls);
        allKpts.push_back(std::move(kpts));
        allKptsScore.push_back(std::move(kptsScore));
    }

    std::vector<int> indices;
    cv::dnn::NMSBoxes(boxes, scores, confThres, iouThres, indices);

    std::vector<Detection> dets;
    dets.reserve(indices.size());
    for (int idx : indices) {
        Detection d;
        d.box = boxes[idx];
        d.score = scores[idx];
        d.classId = classIds[idx];
        d.kpts = std::move(allKpts[idx]);
        d.kptsScore = std::move(allKptsScore[idx]);
        dets.push_back(std::move(d));
    }
    return dets;
}

static QImage matToQImageRgb(const cv::Mat &bgr)
{
    cv::Mat rgb;
    cv::cvtColor(bgr, rgb, cv::COLOR_BGR2RGB);
    QImage img(rgb.data, rgb.cols, rgb.rows, (int)rgb.step, QImage::Format_RGB888);
    return img.copy();
}

static QString describeMat(const cv::Mat &m)
{
    if (m.empty()) return QStringLiteral("empty");
    QString dims;
    dims.reserve(64);
    dims.append(QStringLiteral("["));
    for (int i = 0; i < m.dims; ++i) {
        if (i) dims.append(QStringLiteral("x"));
        dims.append(QString::number(m.size[i]));
    }
    dims.append(QStringLiteral("]"));
    dims.append(QStringLiteral(" type="));
    dims.append(QString::number(m.type()));
    dims.append(QStringLiteral(" channels="));
    dims.append(QString::number(m.channels()));
    return dims;
}

static std::vector<Detection> postprocessMediaPipe(
    const std::vector<cv::Mat> &outs,
    const LetterBoxInfo &lb,
    const cv::Size &origSize,
    int inputSize)
{
    const float* kptsRaw = nullptr;
    const float* scoreRaw = nullptr;
    
    for (const auto& out : outs) {
        size_t total = out.total();
        if (total == 63) { // 21 * 3
            kptsRaw = out.ptr<float>();
        } else if (total == 1) {
            if (!scoreRaw) scoreRaw = out.ptr<float>();
        }
    }

    if (!kptsRaw) return {};

    float score = (scoreRaw) ? *scoreRaw : 1.0f;
    if (score < 0.5f) return {}; 

    Detection det;
    det.score = score;
    det.classId = 0;
    
    auto unpad = [&](float x, float y) {
        float px = x * (float)inputSize;
        float py = y * (float)inputSize;
        float xx = (px - (float)lb.padX) / lb.scale;
        float yy = (py - (float)lb.padY) / lb.scale;
        xx = std::clamp(xx, 0.0f, (float)origSize.width - 1.0f);
        yy = std::clamp(yy, 0.0f, (float)origSize.height - 1.0f);
        return cv::Point2f(xx, yy);
    };

    for (int i = 0; i < 21; i++) {
        float x = kptsRaw[i * 3 + 0];
        float y = kptsRaw[i * 3 + 1];
        det.kpts.push_back(unpad(x, y));
        det.kptsScore.push_back(score);
    }
    
    float minX = 1e5, minY = 1e5, maxX = -1e5, maxY = -1e5;
    for (const auto& p : det.kpts) {
        if (p.x < minX) minX = p.x;
        if (p.y < minY) minY = p.y;
        if (p.x > maxX) maxX = p.x;
        if (p.y > maxY) maxY = p.y;
    }
    det.box = cv::Rect((int)minX, (int)minY, (int)(maxX - minX), (int)(maxY - minY));
    
    return {det};
}

} // namespace

CameraWorker::CameraWorker(QObject *parent) : QObject(parent) {}

void CameraWorker::run(QString modelPath, int camId, int modelType)
{
    m_stop.store(false);

    emit statusChanged(QStringLiteral("Loading model..."));
    cv::dnn::Net net;
    try {
        net = cv::dnn::readNetFromONNX(modelPath.toStdString());
    } catch (const cv::Exception &e) {
        emit statusChanged(QStringLiteral("Model load failed: %1").arg(QString::fromLocal8Bit(e.what())));
        emit finished();
        return;
    }

    // Prefer CUDA if available; fallback to CPU if not.
    bool usingCuda = false;
    try {
        // OpenCV DNN CUDA backend may hit fusion-related issues on some graphs.
        net.enableFusion(false);
        net.setPreferableBackend(cv::dnn::DNN_BACKEND_CUDA);
        net.setPreferableTarget(cv::dnn::DNN_TARGET_CUDA_FP16);
        usingCuda = true;
        emit statusChanged(QStringLiteral("Backend: CUDA (FP16)"));
    } catch (const cv::Exception &e) {
        try {
            net.enableFusion(true);
            net.setPreferableBackend(cv::dnn::DNN_BACKEND_OPENCV);
            net.setPreferableTarget(cv::dnn::DNN_TARGET_CPU);
        } catch (...) {
        }
        emit statusChanged(QStringLiteral("CUDA init failed, fallback CPU: %1").arg(QString::fromLocal8Bit(e.what())));
    } catch (...) {
        try {
            net.enableFusion(true);
            net.setPreferableBackend(cv::dnn::DNN_BACKEND_OPENCV);
            net.setPreferableTarget(cv::dnn::DNN_TARGET_CPU);
        } catch (...) {
        }
        emit statusChanged(QStringLiteral("CUDA init failed, fallback CPU"));
    }

    cv::VideoCapture cap(camId);
    if (!cap.isOpened()) {
        emit statusChanged(QStringLiteral("Camera open failed: %1").arg(camId));
        emit finished();
        return;
    }

    if (!usingCuda) {
        emit statusChanged(QStringLiteral("Backend: CPU"));
    }

    emit statusChanged(QStringLiteral("Running"));

    int imgsz = 640;
    if (modelType == 1) {
        imgsz = 224; // Default for MediaPipe Hand Landmark
        // Try to auto-detect input size from model
        try {
            std::vector<std::vector<int>> inShapes, outShapes;
            net.getLayerShapes(std::vector<int>(), 0, inShapes, outShapes);
            if (!inShapes.empty() && !inShapes[0].empty()) {
                // Look for spatial dimensions (usually > 3)
                std::vector<int> spatialDims;
                for (int d : inShapes[0]) {
                    if (d > 3) spatialDims.push_back(d);
                }
                if (!spatialDims.empty()) {
                    imgsz = spatialDims[0];
                    // Log detected size
                    emit statusChanged(QStringLiteral("Model input size: %1").arg(imgsz));
                }
            }
        } catch (...) {
            // Ignore errors, use default
        }
    }

    const float confThres = 0.25f;
    const float iouThres = 0.45f;
    const int numClasses = 1;

    while (!m_stop.load()) {
        cv::Mat frame;
        cap >> frame;
        if (frame.empty()) break;

        if (m_stop.load()) break;

        cv::Mat padded;
        const LetterBoxInfo lb = letterbox(frame, padded, imgsz);

        cv::Mat blob = cv::dnn::blobFromImage(padded, 1.0 / 255.0, cv::Size(imgsz, imgsz),
                                              cv::Scalar(), true, false);

        cv::Mat inputBlob = blob;
        if (modelType == 1) {
            // Convert NCHW -> NHWC manually (OpenCV 4.8 lacks layout param overload).
            int nhwcSize[4] = {1, imgsz, imgsz, 3};
            cv::Mat nhwc(4, nhwcSize, CV_32F);
            const float *src = blob.ptr<float>();
            float *dst = nhwc.ptr<float>();
            const int HW = imgsz * imgsz;
            for (int y = 0; y < imgsz; ++y) {
                for (int x = 0; x < imgsz; ++x) {
                    const int baseHW = y * imgsz + x;
                    dst[(baseHW * 3) + 0] = src[(0 * HW) + baseHW];
                    dst[(baseHW * 3) + 1] = src[(1 * HW) + baseHW];
                    dst[(baseHW * 3) + 2] = src[(2 * HW) + baseHW];
                }
            }
            inputBlob = nhwc;
        }

        net.setInput(inputBlob);

        std::vector<cv::Mat> outs;
        try {
            net.forward(outs, net.getUnconnectedOutLayersNames());
        } catch (const cv::Exception &e) {
            QString err = QString::fromLocal8Bit(e.what());
            QString blobInfo = describeMat(blob);
            emit statusChanged(QStringLiteral("Inference failed: %1 | blob=%2 | modelType=%3 | imgsz=%4")
                                   .arg(err)
                                   .arg(blobInfo)
                                   .arg(modelType)
                                   .arg(imgsz));
            break; // shape/layout errors will repeat; exit loop
        }

        if (m_stop.load()) break;

        if (!outs.empty()) {
            std::vector<Detection> dets;
            try {
                if (modelType == 1) {
                    dets = postprocessMediaPipe(outs, lb, frame.size(), imgsz);
                } else {
                    dets = postprocessUltralyticsPose(outs[0], lb, frame.size(), confThres, iouThres, numClasses);
                }
            } catch (const std::exception &e) {
                 emit statusChanged(QStringLiteral("Postprocess error: %1").arg(e.what()));
                 break;
            }

            drawDetections(frame, dets);
            
            // 如果检测到手部，计算弯曲度并发送
            if (!dets.empty()) {
                const auto &firstHand = dets[0];
                FingerBendingAngles angles = calculateHandBending(firstHand);
                
                // 将弯曲度数据转换为字符串格式发送
                QString bendingData = QString("%1,%2,%3,%4,%5")
                    .arg(angles.thumb, 0, 'f', 3)
                    .arg(angles.index, 0, 'f', 3)
                    .arg(angles.middle, 0, 'f', 3)
                    .arg(angles.ring, 0, 'f', 3)
                    .arg(angles.pinky, 0, 'f', 3);
                    
                emit handKeypoints(bendingData);
            }
        }

        emit frameReady(matToQImageRgb(frame));
    }

    cap.release();
    emit statusChanged(QStringLiteral("Stopped"));
    emit finished();
}

void CameraWorker::stop()
{
    m_stop.store(true);
}
