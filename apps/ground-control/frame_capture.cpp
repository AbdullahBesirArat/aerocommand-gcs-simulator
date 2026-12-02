#include "frame_capture.hpp"
#include <QImage>
#include <QQuickWindow>
#include <iostream>
#include <utility>

namespace aerocommand::presentation {
FrameCapture::FrameCapture(QQuickWindow &window, const QDir &directory, int intervalMs)
    : window_(window), directory_(directory), intervalMs_(intervalMs), writer_(directory) {
    wallTimer_.start();
    connect(&window_, &QQuickWindow::beforeSynchronizing, this, &FrameCapture::synchronizeRequests,
            Qt::DirectConnection);
    connect(&window_, &QQuickWindow::afterRendering, this, &FrameCapture::recordFrame,
            Qt::DirectConnection);
}

FrameCapture::~FrameCapture() = default;
void FrameCapture::setStamp(FrameStamp stamp) {
    const std::lock_guard lock(mutex_);
    stamp_ = std::move(stamp);
}

void FrameCapture::requestFrame() {
    {
        const std::lock_guard lock(mutex_);
        ++timerRequests_;
        dropped_ += frameDue_;
        frameDue_ = true;
    }
    window_.update();
}

void FrameCapture::snapshot(QString name) {
    {
        const std::lock_guard lock(mutex_);
        snapshots_.append(std::move(name));
    }
    window_.update();
}

void FrameCapture::setLive(bool live) {
    if (live && !liveTimer_.isValid()) {
        liveTimer_.start();
    } else if (!live && liveTimer_.isValid()) {
        liveMs_ += liveTimer_.elapsed();
        liveTimer_.invalidate();
        const std::lock_guard lock(mutex_);
        dropped_ += std::exchange(frameDue_, false);
    }
}

void FrameCapture::synchronizeRequests() {
    if (scheduled_)
        return;
    const std::lock_guard lock(mutex_);
    for (auto &slot : slots_) {
        if (slot.busy)
            continue;
        if (!frameDue_ && snapshots_.isEmpty())
            return;
        slot.busy = true;
        slot.snapshots.swap(snapshots_);
        if (std::exchange(frameDue_, false)) {
            slot.stamp = stamp_;
            slot.stamp->wallMs = wallTimer_.elapsed();
        }
        scheduled_ = &slot;
        return;
    }
}
void FrameCapture::recordFrame() {
    auto *slot = scheduled_;
    auto *rhi = window_.rhi();
    auto *swapChain = window_.swapChain();
    if (!slot || !rhi || !swapChain)
        return;
    scheduled_ = nullptr;
    slot->flip = rhi->isYUpInFramebuffer();
    slot->result.completed = [this, slot] { completeReadback(*slot); };
    auto *batch = rhi->nextResourceUpdateBatch();
    batch->readBackTexture(QRhiReadbackDescription{}, &slot->result);
    swapChain->currentFrameCommandBuffer()->resourceUpdate(batch);
}
void FrameCapture::completeReadback(Slot &slot) {
    // Keep the allocation alive through encoding without copying or converting pixels.
    auto *pixels = new QByteArray(std::move(slot.result.data));
    const auto size = slot.result.pixelSize;
    const auto format =
        slot.result.format == QRhiTexture::BGRA8 ? QImage::Format_RGB32 : QImage::Format_RGBX8888;
    QImage image(
        reinterpret_cast<const uchar *>(pixels->constData()), size.width(), size.height(),
        static_cast<qsizetype>(size.width()) * 4, format,
        [](void *data) { delete static_cast<QByteArray *>(data); }, pixels);
    writer_.submit({std::move(image), slot.flip, std::exchange(slot.snapshots, {}),
                    std::exchange(slot.stamp, std::nullopt)});
    slot.busy = false;
}
bool FrameCapture::finish() {
    // The window/render loop is destroyed before draining the encoders.
    setLive(false);
    writer_.finish();
    const auto stats = writer_.stats();
    const auto seconds = static_cast<double>(liveMs_) / 1000.0;
    bool pending = !snapshots_.isEmpty();
    for (const auto &slot : slots_) {
        dropped_ += slot.stamp.has_value();
        pending |= !slot.snapshots.isEmpty();
    }
    std::cout << "Capture summary: frames=" << stats.frames << " snapshots=" << stats.snapshots
              << " dropped=" << dropped_ + stats.drops << " queueDrops=" << stats.drops
              << " missedTimerTicks=" << qMax(qint64{0}, liveMs_ / intervalMs_ - timerRequests_)
              << " liveSeconds=" << seconds
              << " achievedFps=" << (seconds > 0 ? static_cast<double>(stats.frames) / seconds : 0)
              << " dir=" << directory_.path().toStdString() << '\n';
    return !stats.failed && !pending;
}
} // namespace aerocommand::presentation
