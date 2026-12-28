#include "frame_pacer.h"

#include <Windows.h>
#include <stdexcept>
#include <system_error>

namespace urban {

struct FramePacer::NativeTimer {
    HANDLE handle;
    NativeTimer()
        : handle(CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION,
              TIMER_MODIFY_STATE | SYNCHRONIZE))
    {
        if (!handle) {
            throw std::system_error(GetLastError(), std::system_category(), "Cannot create the frame timer");
        }
    }
    ~NativeTimer() { CloseHandle(handle); }
};

FramePacer::FramePacer() : timer(std::make_unique<NativeTimer>()), next(Clock::now()) {}
FramePacer::~FramePacer() = default;

void FramePacer::wait()
{
    constexpr auto period = std::chrono::ceil<Clock::duration>(
        std::chrono::duration<int, std::ratio<1, frames_per_second>> { 1 });
    next += period;
    auto now = Clock::now();
    while (now < next) {
        using TimerDuration = std::chrono::duration<LONGLONG, std::ratio<1, 10'000'000>>;
        LARGE_INTEGER due;
        due.QuadPart = -std::chrono::ceil<TimerDuration>(next - now).count();
        if (!SetWaitableTimerEx(timer->handle, &due, 0, nullptr, nullptr, nullptr, 0)) {
            throw std::system_error(GetLastError(), std::system_category(), "Cannot schedule the frame timer");
        }
        const auto result = WaitForSingleObject(timer->handle, INFINITE);
        if (result == WAIT_FAILED) {
            throw std::system_error(GetLastError(), std::system_category(), "Cannot wait for the frame timer");
        }
        if (result != WAIT_OBJECT_0) {
            throw std::runtime_error("Unexpected frame timer wait result");
        }
        now = Clock::now();
    }
    // Discard long stalls (for example, debugger pauses) instead of fast-forwarding gameplay.
    if (now - next > period) {
        next = now;
    }
}

}
