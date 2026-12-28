#pragma once

#include <chrono>
#include <memory>

namespace urban {

class FramePacer {
public:
    static constexpr int frames_per_second = 60;

    FramePacer();
    ~FramePacer();
    FramePacer(const FramePacer&) = delete;
    FramePacer& operator=(const FramePacer&) = delete;
    void wait();

private:
    using Clock = std::chrono::steady_clock;
    struct NativeTimer;
    std::unique_ptr<NativeTimer> timer;
    Clock::time_point next;
};

}
