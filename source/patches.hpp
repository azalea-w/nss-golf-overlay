#pragma once
#include <switch.h>
#include <string>
#include "game_versions.hpp"

namespace nss {

    enum class PatchKind {
        Off,        // original game code (random)
        Forced,     // our patch is active; `value` holds the forced value
        Foreign,    // unexpected instruction(s); something else patched it; idk why or how
        Unreadable, // not attached / read failed
    };

    struct PatchState {
        PatchKind kind = PatchKind::Unreadable;
        int value = -1;
        u32 offset = 0;  // first offending site when kind == Foreign
        u32 word = 0;    // word found there
    };

    namespace patches {

        PatchState readPin();          // value = cup index 0..5
        PatchState readStrength();     // value = m/s 0..15
        PatchState readDirection();    // value = direction index 0..7
        PatchState readStartAt();      // value = hole number 1..21 the next round starts at
        bool legacyStrengthActive();
        bool legacyStartActive();
        bool caveIsClean(std::string &msg);

        bool setPin(int cupIndex, std::string &msg);
        bool setStrength(int metersPerSecond, std::string &msg);
        bool setDirection(int dirIndex, std::string &msg);
        bool setStartAt(int hole, std::string &msg);

        bool restoreAll(std::string &msg);

        std::string describe(const PatchState &s, const char *forcedPrefix = "", int displayOffset = 0, const char *forcedSuffix = "");
    }

}
