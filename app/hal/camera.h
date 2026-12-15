#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <mutex>
#include <utility>

namespace hal {

// The camera writes mirrored RGB565 directly into these buffers. Each session
// allocates two slots up front. Passing a frame needs no allocation.
using CameraBuffer = std::unique_ptr<uint16_t, void (*)(void*)>;

class CameraFrame {
public:
    CameraFrame()                              = default;
    CameraFrame(const CameraFrame&)            = delete;
    CameraFrame& operator=(const CameraFrame&) = delete;
    CameraFrame(CameraFrame&& other) noexcept  = default;
    CameraFrame& operator=(CameraFrame&& other) noexcept
    {
        if (this != &other) {
            release();
            slot_ = std::move(other.slot_);
        }
        return *this;
    }
    ~CameraFrame()
    {
        release();
    }

    explicit operator bool() const
    {
        return bool(slot_);
    }
    const uint16_t* pixels() const
    {
        return slot_ ? slot_->data.get() : nullptr;
    }
    uint32_t session() const
    {
        return slot_ ? slot_->session : 0;
    }
    uint32_t sequence() const
    {
        return slot_ ? slot_->sequence : 0;
    }
    static constexpr int width = 1280, height = 720, stride_bytes = width * sizeof(uint16_t);
    static constexpr size_t bytes = height * stride_bytes;

private:
    friend class CameraFrames;
    struct Slot {
        Slot(uint32_t id, CameraBuffer pixels) : session(id), data(std::move(pixels))
        {
        }
        const uint32_t session;
        CameraBuffer data;
        uint32_t sequence = 0;
        std::atomic<bool> reading{false};
    };
    explicit CameraFrame(std::shared_ptr<Slot> slot) : slot_(std::move(slot))
    {
        slot_->reading.store(true, std::memory_order_release);
    }
    void release()
    {
        if (slot_) slot_->reading.store(false, std::memory_order_release);
    }
    std::shared_ptr<Slot> slot_;
};

// Single producer. A session is never restarted. Stop revokes publication
// immediately, even if a blocking mirror operation still owns the write slot.
class CameraFrames {
public:
    CameraFrames(uint32_t id, CameraBuffer a, CameraBuffer b)
        : slots_{std::make_shared<Slot>(id, std::move(a)), std::make_shared<Slot>(id, std::move(b))}
    {
    }

    uint16_t* beginWrite()
    {
        std::lock_guard lock(mutex_);
        if (stopped_ || writing_) return nullptr;
        for (auto& slot : slots_) {
            if (slot == ready_ || slot->reading.load(std::memory_order_acquire)) continue;
            writing_ = slot;
            return slot->data.get();
        }
        return nullptr;
    }

    bool publish()
    {
        std::lock_guard lock(mutex_);
        auto completed = std::move(writing_);
        if (stopped_ || !completed) return false;
        completed->sequence = ++sequence_;
        ready_              = std::move(completed);
        return true;
    }

    CameraFrame take()
    {
        std::lock_guard lock(mutex_);
        if (!ready_) return {};
        return CameraFrame(std::move(ready_));
    }

    void stop()
    {
        std::lock_guard lock(mutex_);
        stopped_ = true;
        ready_   = nullptr;
    }

private:
    using Slot = CameraFrame::Slot;
    std::array<std::shared_ptr<Slot>, 2> slots_;
    std::mutex mutex_;
    std::shared_ptr<Slot> writing_, ready_;
    uint32_t sequence_ = 0;
    bool stopped_      = false;
};

}  // namespace hal
