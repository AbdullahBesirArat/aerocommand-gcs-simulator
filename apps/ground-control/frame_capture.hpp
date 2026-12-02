#pragma once

#include "capture_writer.hpp"
#include <QDir>
#include <QElapsedTimer>
#include <QObject>
#include <array>
#include <mutex>
#include <rhi/qrhi.h>

class QQuickWindow;

namespace aerocommand::presentation {
class FrameCapture : public QObject {
  public:
    FrameCapture(QQuickWindow &window, const QDir &directory, int intervalMs);
    ~FrameCapture() override;
    void requestFrame();
    void snapshot(QString name);
    void setLive(bool live);
    bool finish();
    void setStamp(FrameStamp stamp);

  private:
    struct Slot {
        QRhiReadbackResult result;
        QStringList snapshots;
        std::optional<FrameStamp> stamp;
        bool busy = false;
        bool flip = false;
    };
    void synchronizeRequests();
    void recordFrame();
    void completeReadback(Slot &slot);
    QQuickWindow &window_;
    QDir directory_;
    const int intervalMs_;
    QElapsedTimer liveTimer_;
    QElapsedTimer wallTimer_;
    qint64 liveMs_ = 0;
    std::mutex mutex_;
    CaptureWriter writer_;
    FrameStamp stamp_;
    QStringList snapshots_;
    std::array<Slot, 3> slots_;
    Slot *scheduled_ = nullptr;
    bool frameDue_ = false;
    qint64 timerRequests_ = 0;
    std::size_t dropped_ = 0;
};
} // namespace aerocommand::presentation
