#include <hal/camera.h>
#include <algorithm>
#include <atomic>
#include <thread>
#include <cstdio>

using namespace hal;
static std::atomic<int> allocated = 0;
static CameraBuffer buffer()
{
    ++allocated;
    return {new uint16_t[CameraFrame::bytes / 2], [](void* data) {
                delete[] static_cast<uint16_t*>(data);
                --allocated;
            }};
}

static bool write(CameraFrames& pool, uint16_t value)
{
    auto* data = pool.beginWrite();
    if (!data) return false;
    std::fill_n(data, CameraFrame::bytes / 2, value);
    return pool.publish();
}

static bool solid(const CameraFrame& frame)
{
    return std::all_of(frame.pixels(), frame.pixels() + CameraFrame::bytes / 2,
                       [&](auto v) { return v == frame.sequence(); });
}

int main()
{
    CameraFrame held;
    {
        CameraFrames first(1, buffer(), buffer());
        first.stop();
        first.stop();
        if (first.beginWrite() || first.take() || first.publish()) return 1;
    }
    if (allocated) return 2;
    {
        CameraFrames frames(2, buffer(), buffer());
        if (!write(frames, 1) || !write(frames, 2)) return 3;
        held = frames.take();
        if (!held || held.sequence() != 2 || held.session() != 2 || !solid(held) || frames.take()) return 4;
        auto* address = held.pixels();
        if (!write(frames, 3) || frames.beginWrite() || !solid(held)) return 5;
        auto next = frames.take();
        if (!next || frames.beginWrite() || !solid(next)) return 6;
        held = {};
        if (!write(frames, 4)) return 7;
        held = frames.take();
        if (!held || held.pixels() != address || !solid(held)) return 8;
        next = {};
        if (!frames.beginWrite()) return 9;
        frames.stop();
        if (frames.publish() || frames.take()) return 10;
    }
    if (allocated != 1 || !solid(held)) return 11;
    {
        CameraFrames frames(3, buffer(), buffer());
        if (frames.take() || held.session() != 2) return 12;
        held = {};
        std::atomic<bool> done{false};
        std::thread producer([&] {
            for (uint16_t i = 1; i <= 120; ++i) {
                while (!write(frames, i)) std::this_thread::yield();
            }
            done = true;
        });
        uint32_t last = 0;
        bool valid    = true;
        do {
            auto frame = frames.take();
            if (!frame) {
                std::this_thread::yield();
                continue;
            }
            valid &= frame.session() == 3 && frame.sequence() > last && solid(frame);
            last = frame.sequence();
        } while (!done.load() || last < 120);
        producer.join();
        if (!valid || last != 120) return 13;
    }
    return allocated ? 14 : 0;
}
