#pragma once

#include <QDir>
#include <QImage>
#include <QStringList>
#include <condition_variable>
#include <deque>
#include <fstream>
#include <mutex>
#include <optional>
#include <thread>
#include <vector>

namespace aerocommand::presentation {
struct FrameStamp {
    double simulationTime = 0;
    quint64 sequence = 0;
    qint64 wallMs = 0;
    QString telemetryState;
    QString cameraMode;
    QString insetMode;
};

class CaptureWriter {
  public:
    struct Job {
        QImage image;
        bool flip = false;
        QStringList snapshots;
        std::optional<FrameStamp> stamp;
    };
    struct Stats {
        std::size_t frames = 0;
        std::size_t snapshots = 0;
        std::size_t drops = 0;
        bool failed = false;
    };

    explicit CaptureWriter(const QDir &directory, std::size_t capacity = 8);
    ~CaptureWriter();
    void submit(Job job);
    void finish();
    Stats stats() const;

  private:
    struct Pending {
        Job job;
        std::size_t index;
    };

    void writeImages();
    void save(const Pending &pending);

    QDir directory_;
    const std::size_t capacity_;
    mutable std::mutex mutex_;
    std::condition_variable ready_;
    std::deque<Pending> jobs_;
    std::ofstream csv_;
    Stats stats_;
    std::size_t inFlight_ = 0;
    std::size_t nextIndex_ = 0;
    bool stopping_ = false;
    std::vector<std::jthread> workers_;
};
} // namespace aerocommand::presentation
