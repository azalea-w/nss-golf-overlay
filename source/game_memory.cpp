#include "game_memory.hpp"
#include <cstring>

namespace nss {

    void GameMemory::initService() {
        s_serviceOpen = R_SUCCEEDED(dmntchtInitialize());
        s_state = s_serviceOpen ? AttachState::NoGame : AttachState::ServiceUnavailable;
    }

    void GameMemory::exitService() {
        if (s_serviceOpen) dmntchtExit();
        s_serviceOpen = false;
    }

    namespace {
        struct Guard {
            RMutex &m;
            explicit Guard(RMutex &m) : m(m) { rmutexLock(&m); }
            ~Guard() { rmutexUnlock(&m); }
        };
    }

    AttachState GameMemory::refresh() {
        Guard g(s_lock);
        if (!s_serviceOpen) return s_state = AttachState::ServiceUnavailable;

        bool hasProcess = false;
        if (R_FAILED(dmntchtHasCheatProcess(&hasProcess)))
            return s_state = AttachState::NoGame;

        // dmnt only auto-attaches when a cheat file exists for the game, so
        // ask it to attach to whatever application is in the foreground.
        if (!hasProcess && R_FAILED(dmntchtForceOpenCheatProcess()))
            return s_state = AttachState::NoGame;

        DmntCheatProcessMetadata meta = {};
        if (R_FAILED(dmntchtGetCheatProcessMetadata(&meta)))
            return s_state = AttachState::NoGame;
        s_meta = meta;

        if (meta.title_id != TitleId)
            return s_state = AttachState::WrongTitle;

        for (const GameVersion *v : kVersions) {
            if (std::memcmp(meta.main_nso_build_id, v->buildId, BuildIdCompareLen) == 0) {
                s_version = v;
                return s_state = AttachState::Ready;
            }
        }
        return s_state = AttachState::UnknownBuild;
    }

    const char *GameMemory::stateText() {
        switch (s_state) {
            case AttachState::ServiceUnavailable: return "dmnt:cht unavailable (Atmosphère required)";
            case AttachState::NoGame:             return "No game running";
            case AttachState::WrongTitle:         return "Not Switch Sports; patches disabled";
            case AttachState::UnknownBuild:       return "Unknown Switch Sports version; patches disabled";
            case AttachState::Ready:              return s_version ? s_version->name : "Ready";
        }
        return "?";
    }

    Result GameMemory::read(u64 address, void *out, size_t size) {
        Guard g(s_lock);
        if (!s_serviceOpen) return MAKERESULT(Module_Libnx, LibnxError_NotInitialized);
        return dmntchtReadCheatProcessMemory(address, out, size);
    }

    Result GameMemory::write(u64 address, const void *in, size_t size) {
        Guard g(s_lock);
        if (!s_serviceOpen) return MAKERESULT(Module_Libnx, LibnxError_NotInitialized);
        return dmntchtWriteCheatProcessMemory(address, in, size);
    }

    Result GameMemory::readMain(u32 offset, void *out, size_t size) {
        Guard g(s_lock);
        return read(s_meta.main_nso_extents.base + offset, out, size);
    }

    Result GameMemory::writeMainU32(u32 offset, u32 value) {
        Guard g(s_lock);
        return write(s_meta.main_nso_extents.base + offset, &value, sizeof(value));
    }

    bool GameMemory::plausiblePointer(u64 ptr) {
        if (ptr == 0 || (ptr & 3)) return false;
        const auto &as = s_meta.address_space_extents;
        return as.size == 0 || (ptr >= as.base && ptr < as.base + as.size);
    }

    u64 GameMemory::readMainPointer(u32 offset) {
        u64 ptr = 0;
        if (R_FAILED(readMain(offset, &ptr, sizeof(ptr)))) return 0;
        return ptr;
    }

}
