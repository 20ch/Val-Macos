// What src/app/frame_clock.h is on Windows.
#pragma once
#include <mach/mach_time.h>
#include <cstdint>

inline double secondsOfTick() {
    static const double f = [] {
        mach_timebase_info_data_t b;
        mach_timebase_info(&b);
        return double(b.numer) / double(b.denom) * 1e-9;
    }();
    return f;
}
inline double now() { return double(mach_absolute_time()) * secondsOfTick(); }

// Waits on the clock of the system and completes the end with a short busy wait.
class Limiter {
public:
    void waitFor(float fps) {
        const double n = now();
        if (fps < 1) {
            next_ = n;
            return;
        }
        next_ += 1.0 / fps;
        if (next_ < n - 0.1 || next_ > n + 1.0) {
            next_ = n;
            return;
        }
        if (next_ - n > .0005) mach_wait_until(uint64_t((next_ - .0004) / secondsOfTick()));
        while (now() < next_) __builtin_arm_yield();
    }
private:
    double next_ = 0;
};
