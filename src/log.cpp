// Non-blocking serial diagnostic log (FR-60). Contract: contracts/serial-log.md.
#include "log.h"

#include <Arduino.h>

#include <atomic>
#include <cstdarg>
#include <cstdio>

#include "config.h"

namespace dk {
namespace {

// Ring buffer sizes, task parameters and drain poll period (T016).
constexpr size_t kLines = 64;
constexpr size_t kLineLen = 120;  // including "\r\n"; longer messages are truncated
constexpr uint32_t kLogTaskStack = 3072;
constexpr UBaseType_t kLogTaskPrio = 1;
constexpr BaseType_t kLogTaskCore = 1;
constexpr uint32_t kDrainIdleMs = 5;  // how long the log task sleeps when the buffer is empty

struct Slot {
    std::atomic<bool> ready{false};  // set by the producer after formatting, cleared by `log`
    uint16_t len = 0;
    char text[kLineLen];
};

Slot ring[kLines];
uint32_t head = 0;                // next slot to reserve; guarded by `mux`
std::atomic<uint32_t> tail{0};    // next slot to print; written only by the `log` task
std::atomic<uint32_t> dropped{0};  // FR-60: lines dropped on a full buffer
portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;

constexpr char kLevelChar[] = {'E', 'W', 'I', 'D'};

// Formats "[<ms>] <L> <TAG> <msg>" into buf and terminates it with "\r\n". Returns the length.
size_t format(char* buf, Lvl level, const char* tag, uint32_t ms, const char* fmt,
              va_list ap) {
    constexpr size_t room = kLineLen - 2;  // keep space for "\r\n"
    int n = snprintf(buf, room, "[%9lu] %c %s ", static_cast<unsigned long>(ms),
                     kLevelChar[static_cast<uint8_t>(level)], tag);
    // snprintf returns the untruncated length; clamp to what was actually written.
    size_t len = n < 0 ? 0 : static_cast<size_t>(n);
    if (len > room - 1) len = room - 1;
    if (len < room - 1) {
        n = vsnprintf(buf + len, room - len, fmt, ap);
        size_t add = n < 0 ? 0 : static_cast<size_t>(n);
        if (add > room - len - 1) add = room - len - 1;
        len += add;
    }
    buf[len++] = '\r';
    buf[len++] = '\n';
    return len;
}

void writeDropped(uint32_t count) {
    if (static_cast<uint8_t>(Lvl::W) > LOG_LEVEL) return;
    char line[48];
    int n = snprintf(line, sizeof line, "[%9lu] W SYS dropped=%lu\r\n",
                     static_cast<unsigned long>(millis()), static_cast<unsigned long>(count));
    if (n > 0) Serial.write(reinterpret_cast<const uint8_t*>(line), n);
}

// The only code that writes the UART after setup (FR-60).
void logTask(void*) {
    uint32_t reported = 0;
    for (;;) {
        const uint32_t t = tail.load(std::memory_order_relaxed);
        Slot& s = ring[t % kLines];
        if (s.ready.load(std::memory_order_acquire)) {
            Serial.write(reinterpret_cast<const uint8_t*>(s.text), s.len);
            s.ready.store(false, std::memory_order_relaxed);
            tail.store(t + 1, std::memory_order_release);
            continue;
        }
        // Buffer drained (or the next line is still being formatted): report drops now.
        const uint32_t d = dropped.load(std::memory_order_relaxed);
        if (d != reported) {
            writeDropped(d - reported);
            reported = d;
        }
        vTaskDelay(pdMS_TO_TICKS(kDrainIdleMs));
    }
}

}  // namespace

void logf(Lvl level, const char* tag, uint32_t ms, const char* fmt, ...) {
    if (static_cast<uint8_t>(level) > LOG_LEVEL) return;  // FR-60 compile-time level

    // FR-60: reserve a slot under the spinlock (index update only); never wait.
    uint32_t idx = 0;
    bool ok = false;
    portENTER_CRITICAL(&mux);
    if (head - tail.load(std::memory_order_acquire) < kLines) {
        idx = head++;
        ok = true;
    }
    portEXIT_CRITICAL(&mux);
    if (!ok) {
        dropped.fetch_add(1, std::memory_order_relaxed);  // drop the whole line
        return;
    }

    // Format outside the lock, then publish. Lines are complete or absent.
    Slot& s = ring[idx % kLines];
    va_list ap;
    va_start(ap, fmt);
    s.len = static_cast<uint16_t>(format(s.text, level, tag, ms, fmt, ap));
    va_end(ap);
    s.ready.store(true, std::memory_order_release);
}

void logBegin() {
    Serial.begin(115200);  // contracts/serial-log.md: 115200 8N1
    xTaskCreatePinnedToCore(logTask, "log", kLogTaskStack, nullptr, kLogTaskPrio, nullptr,
                            kLogTaskCore);
}

}  // namespace dk
