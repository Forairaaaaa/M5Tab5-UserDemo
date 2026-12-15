#pragma once

#include "camera.h"

namespace hal {

// Exactly one producer owns setup, streaming and teardown. Stopping revokes
// publication immediately. Only the matching producer can complete teardown.
class CameraSession {
public:
    uint32_t start()
    {
        std::lock_guard lock(mutex_);
        if (busy()) return 0;
        state_ = State::Starting;
        if (++id_ == 0) ++id_;
        return id_;
    }

    // The producer may keep this pointer until finish(id), even across stop().
    CameraFrames* stream(uint32_t id, CameraBuffer first, CameraBuffer second)
    {
        std::lock_guard lock(mutex_);
        if (id != id_ || state_ != State::Starting || !first || !second) return nullptr;
        frames_ = std::make_unique<CameraFrames>(id, std::move(first), std::move(second));
        state_  = State::Streaming;
        return frames_.get();
    }

    CameraFrame take()
    {
        std::lock_guard lock(mutex_);
        return state_ == State::Streaming ? frames_->take() : CameraFrame{};
    }

    bool stop(uint32_t id = 0)
    {
        std::lock_guard lock(mutex_);
        if ((id && id != id_) || !running()) return false;
        state_ = State::Stopping;
        if (frames_) frames_->stop();
        return true;
    }

    bool stopping(uint32_t id) const
    {
        std::lock_guard lock(mutex_);
        return id != id_ || !running();
    }

    bool finish(uint32_t id, bool success)
    {
        std::lock_guard lock(mutex_);
        if (id != id_ || !busy()) return false;
        if (frames_) frames_->stop();
        frames_.reset();
        state_ = success ? State::Closed : State::Failed;
        return true;
    }

    bool active() const
    {
        std::lock_guard lock(mutex_);
        return busy();
    }

    bool failed() const
    {
        std::lock_guard lock(mutex_);
        return state_ == State::Failed;
    }

private:
    bool running() const
    {
        return state_ == State::Starting || state_ == State::Streaming;
    }

    bool busy() const
    {
        return running() || state_ == State::Stopping;
    }

    enum class State { Closed, Starting, Streaming, Stopping, Failed };
    mutable std::mutex mutex_;
    State state_ = State::Closed;
    uint32_t id_ = 0;
    std::unique_ptr<CameraFrames> frames_;
};
}  // namespace hal
