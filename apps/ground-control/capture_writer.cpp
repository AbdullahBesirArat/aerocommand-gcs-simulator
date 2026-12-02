#include "capture_writer.hpp"

#include <filesystem>
#include <iomanip>
#include <iostream>
#include <limits>
#include <locale>
#include <stdexcept>
#include <utility>

namespace aerocommand::presentation {
namespace {
constexpr int encoderCount = 2;
constexpr int jpegQuality = 90;
} // namespace

CaptureWriter::CaptureWriter(const QDir &directory, std::size_t capacity)
    : directory_(directory), capacity_(capacity),
      csv_(std::filesystem::path(
          directory_.filePath(QStringLiteral("frames.csv")).toStdU16String())) {
    csv_.imbue(std::locale::classic());
    csv_ << "index,file,sim_time_s,sequence,wall_ms,telemetry_state,camera_mode,inset_mode\n";
    if (!csv_)
        throw std::runtime_error{"Cannot open capture manifest"};
    try {
        workers_.reserve(encoderCount);
        for (int i = 0; i < encoderCount; ++i)
            workers_.emplace_back([this] { writeImages(); });
    } catch (...) {
        finish();
        throw;
    }
}

CaptureWriter::~CaptureWriter() {
    finish();
}

void CaptureWriter::submit(Job job) {
    {
        const std::lock_guard lock(mutex_);
        if (stopping_) {
            ++stats_.drops;
            return;
        }
        // Reserve a finite allowance for the parser's 20 snapshots plus Waiting/Stale.
        if (jobs_.size() >= capacity_ + 22) {
            ++stats_.drops;
            stats_.failed |= !job.snapshots.isEmpty();
            return;
        }
        std::size_t index = 0;
        if (job.stamp && inFlight_ >= capacity_) {
            ++stats_.drops;
            job.stamp.reset();
        }
        if (job.stamp) {
            ++inFlight_;
            index = nextIndex_++;
        } else if (job.snapshots.isEmpty()) {
            return;
        }
        jobs_.push_back({std::move(job), index});
    }
    ready_.notify_one();
}

CaptureWriter::Stats CaptureWriter::stats() const {
    const std::lock_guard lock(mutex_);
    return stats_;
}

void CaptureWriter::finish() {
    {
        const std::lock_guard lock(mutex_);
        stopping_ = true;
    }
    ready_.notify_all();
    workers_.clear();
    if (csv_.is_open()) {
        csv_.close();
        const std::lock_guard lock(mutex_);
        stats_.failed |= !csv_;
    }
}

void CaptureWriter::writeImages() {
    for (;;) {
        Pending pending;
        {
            std::unique_lock lock(mutex_);
            ready_.wait(lock, [this] { return stopping_ || !jobs_.empty(); });
            if (jobs_.empty())
                return;
            pending = std::move(jobs_.front());
            jobs_.pop_front();
        }
        save(pending);
    }
}

void CaptureWriter::save(const Pending &pending) {
    const auto &job = pending.job;
    const auto image = job.flip ? job.image.mirrored(false, true) : job.image;
    const auto saveImage = [&](const QString &name, const char *format, int quality) {
        const auto path = directory_.filePath(name);
        if (image.save(path, format, quality))
            return true;
        std::cerr << "Failed to save capture: " << path.toStdString() << '\n';
        return false;
    };
    const auto name = QStringLiteral("frame-%1.jpg").arg(pending.index, 5, 10, QLatin1Char('0'));
    const bool saved = job.stamp && saveImage(name, "JPEG", jpegQuality);
    std::size_t snapshots = 0;
    for (const auto &snapshot : job.snapshots) {
        if (saveImage(snapshot, "PNG", -1))
            ++snapshots;
    }

    const std::lock_guard lock(mutex_);
    if (saved) {
        const auto &stamp = *job.stamp;
        csv_ << pending.index << ',' << name.toStdString() << ','
             << std::setprecision(std::numeric_limits<double>::max_digits10) << stamp.simulationTime
             << ',' << stamp.sequence << ',' << stamp.wallMs << ','
             << stamp.telemetryState.toStdString() << ',' << stamp.cameraMode.toStdString() << ','
             << stamp.insetMode.toStdString() << '\n';
        ++stats_.frames;
    }
    if (job.stamp)
        --inFlight_;
    stats_.snapshots += snapshots;
    stats_.failed |= (job.stamp && !saved) ||
                     snapshots != static_cast<std::size_t>(job.snapshots.size()) || !csv_;
}
} // namespace aerocommand::presentation
