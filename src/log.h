// Non-blocking serial diagnostic log (FR-60). Contract: contracts/serial-log.md.
//
// FR-60: the log MUST NOT block the input path. Producers (input, hid, NimBLE host task,
// setup) format into a fixed ring buffer and return; only the low-priority `log` task touches
// the UART. A full buffer drops the line and counts it; a producer never waits.
#pragma once

#include <cstdint>

namespace dk {

enum class Lvl : uint8_t { E = 0, W = 1, I = 2, D = 3 };  // compared against LOG_LEVEL

// Line: "[<ms padded to 9>] <L> <TAG> <message>\r\n". `ms` is millis() when the event
// happened, not when it is printed. Safe from any task; never blocks.
void logf(Lvl level, const char* tag, uint32_t ms, const char* fmt, ...)
    __attribute__((format(printf, 4, 5)));

// Starts Serial at 115200 and the `log` task (priority 1, core 1). Call once in setup().
void logBegin();

}  // namespace dk
