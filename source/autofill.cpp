#include "autofill.hpp"
#include "game_memory.hpp"
#include "round.hpp"
#include <switch.h>
#include <atomic>
#include <string>

namespace nss::autofill {

    namespace {
        constexpr u64 PollNs = 250'000'000ULL;  // 250 ms
        constexpr size_t StackSize = 0x4000;

        Thread s_thread;
        bool s_started = false;
        std::atomic<bool> s_running{ false };
        std::atomic<bool> s_uiVisible{ true };
        Mutex s_passLock;

        void pass() {
            if (GameMemory::refresh() != AttachState::Ready) return;
            std::string msg;
            round::fillSkipped(msg);
        }

        void threadMain(void *) {
            while (s_running) {
                svcSleepThread(PollNs);
                if (s_uiVisible || !s_running) continue;
                mutexLock(&s_passLock);
                if (!s_uiVisible && s_running) pass();
                mutexUnlock(&s_passLock);
            }
        }
    }

    void start() {
        if (s_started) return;
        mutexInit(&s_passLock);
        s_running = true;
        if (R_FAILED(threadCreate(&s_thread, threadMain, nullptr, nullptr, StackSize, 0x3F, -2))) {
            s_running = false;
            return;
        }
        if (R_FAILED(threadStart(&s_thread))) {
            threadClose(&s_thread);
            s_running = false;
            return;
        }
        s_started = true;
    }

    void stop() {
        if (!s_started) return;
        s_running = false;
        threadWaitForExit(&s_thread);
        threadClose(&s_thread);
        s_started = false;
    }

    void setUiVisible(bool v) {
        s_uiVisible = v;
        if (v) {
            mutexLock(&s_passLock);
            mutexUnlock(&s_passLock);
        }
    }

}
