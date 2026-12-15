#pragma once

// Only the old widget views share a display task. The device service does not.
class LvglLockGuard {
public:
    LvglLockGuard();
    ~LvglLockGuard();
    LvglLockGuard(const LvglLockGuard&) = delete;
    LvglLockGuard& operator=(const LvglLockGuard&) = delete;
};
