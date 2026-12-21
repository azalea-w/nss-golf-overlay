#pragma once
#include <switch.h>
#include "dmntcht.h"
#include "game_versions.hpp"

namespace nss {

    enum class AttachState {
        ServiceUnavailable,
        NoGame,
        WrongTitle,
        UnknownBuild,
        Ready,
    };

    class GameMemory {
    public:
        static void initService();
        static void exitService();

        static AttachState refresh();

        static AttachState state() { return s_state; }
        static bool ready() { return s_state == AttachState::Ready; }
        static const GameVersion *version() { return s_version; }
        static const DmntCheatProcessMetadata &metadata() { return s_meta; }

        static const char *stateText();

        static Result read(u64 address, void *out, size_t size);
        static Result write(u64 address, const void *in, size_t size);
        static Result readMain(u32 offset, void *out, size_t size);
        static Result writeMainU32(u32 offset, u32 value);

        template <typename T>
        static bool readValue(u64 address, T &out) {
            return R_SUCCEEDED(read(address, &out, sizeof(T)));
        }

        static u64 readMainPointer(u32 offset);

        static bool plausiblePointer(u64 ptr);

    private:
        static inline bool s_serviceOpen = false;
        static inline AttachState s_state = AttachState::NoGame;
        static inline const GameVersion *s_version = nullptr;
        static inline DmntCheatProcessMetadata s_meta = {};
        static inline RMutex s_lock = {};
    };

}
