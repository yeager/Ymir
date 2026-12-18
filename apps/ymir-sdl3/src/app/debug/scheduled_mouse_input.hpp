#pragma once

#include <cstdint>

namespace app {

// Capture runs synchronously on the emulation thread. Keep its input separate
// from the frontend's periodically updated physical mouse state.
struct ScheduledMouseCapture {
    unsigned port = 0; // One-based, zero when inactive.
    int x = 0;
    int y = 0;
    std::uint8_t buttons = 0;
};

inline thread_local ScheduledMouseCapture scheduledMouseCapture{};

} // namespace app
