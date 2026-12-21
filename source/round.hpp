#pragma once
#include <switch.h>
#include <string>

namespace nss {

    constexpr u32 MaxRoundHoles = 19;
    constexpr u32 MaxRecords = 8;

    struct ScoreEntry {
        u8 strokes = 0;
        u32 holeId = 0;
        bool played = false;
    };

    struct RoundInfo {
        bool valid = false;
        u64 list = 0;
        u32 courseType = 0;
        s32 idx = -1;
        u32 count = 0;
        u32 ids[MaxRoundHoles] = {};

        bool scoresValid = false;
        u32 numRecords = 0;
        u64 entryAddr[MaxRecords][MaxRoundHoles] = {};
        ScoreEntry entries[MaxRecords][MaxRoundHoles] = {};

        int positionOf(u32 hole) const;
        bool currentHoleFinished() const;
        int totalStrokes(u32 record) const;
        int totalPar() const;
    };

    namespace round {
        RoundInfo read();
        int fillPar(const RoundInfo &r, int from, int to, std::string &msg);
        int fillSkipped(std::string &msg);
        std::string skipBlocker(const RoundInfo &r, u32 hole);
        bool skipTo(u32 hole, std::string &msg);
        u32 parOf(u32 holeId);
    }
}
