#pragma once
#include <switch.h>
#include <array>
#include "arm64.hpp"

namespace nss {

    constexpr u64 TitleId = 0x0100D2F00D5C0000;

    struct CodeSite {
        u32 offset;
        u32 original;
    };

    // LEGACY: will remove later mayb
    struct CourseStartPatch {
        u32 courseType;
        u8 firstHole;
        u8 lastHole;
        const char *label;
        CodeSite start;
        u8 startReg;
        CodeSite extra;
        u32 extraPatched;
    };

    // Pointer chains for the read-only status page
    struct LiveOffsets {
        u32 golfFieldPtr;     // main+X -> GolfField*
        u32 fieldHoleId;      // u32 1..21
        u32 fieldPinIdx;      // u32 0..5
        u32 fieldHoleSeed;    // u32
        u32 fieldWindPtr;     // -> Wind*
        u32 windAngle;        // f32 radians
        u32 windStrength;     // f32 m/s
        u32 windDirIdx;       // u32 0..7

        u32 golfMgrPtr;       // main+X -> GolfMgr*
        u32 mgrMasterSeed;    // u32
        u32 mgrHoleSeeds;     // u32[19]
        u32 mgrHoleListPtr;   // -> HoleList*
        u32 listCourseType;   // u32
        u32 listCurIdx;       // s32
        u32 listIdsPtr;       // -> u32[cap]
        u32 listCap;          // u32
        u32 listHead;         // u32
        u32 listCount;        // u32
    };

    struct RoundStartPatch {
        CodeSite branch;
        u32 setIdx;
        u32 caveOffset;
        u32 caveSize;
    };

    // Score cards
    struct ScoreOffsets {
        u32 mgrScoreSetPtr;   // GolfMgr+X -> ScoreSet*
        u32 setNumRecords;    // u32
        u32 setRecordsPtr;    // -> records[]
        u32 recordStride;     // bytes per record
        u32 recEntriesPtr;    // -> entries (ring buffer)
        u32 recCap;           // u32
        u32 recHead;          // u32
        u32 recCount;         // u32
        u32 entrySize;        // bytes per entry
        u32 entStrokes;       // u8 strokes
        u32 entHoleId;        // u32
        u32 entFlags;         // u8 played, u8 maxedOut, u8 rank (0xff = unplayed), u8 pad
    };

    constexpr size_t NumHoles = 21;
    constexpr size_t NumStrengthSites = 15;
    constexpr size_t NumCourseStarts = 10;
    constexpr size_t BuildIdCompareLen = 0x14;

    struct GameVersion {
        const char *name;
        u8 buildId[BuildIdCompareLen];

        // Pin: "ldr w8,[x8]" that loads the shuffled cup index -> "mov w8,#P".
        CodeSite pin;
        u8 pinReg;

        std::array<CodeSite, NumStrengthSites> strengthSites;

        // Wind direction: "lsr w8,w8,#29" -> "mov w8,#D".
        CodeSite direction;
        u8 directionReg;

        std::array<CodeSite, 2> legacyStrengthSites;

        std::array<CourseStartPatch, NumCourseStarts> legacyCourseStarts;

        RoundStartPatch roundStart;
        ScoreOffsets score;
        std::array<u8, NumHoles> par;  // par of hole id 1..21

        LiveOffsets live;
    };

    // v589824, build id 2F6883E890A578CE..
    constexpr GameVersion V589824 = {
        .name = "v589824",
        .buildId = { 0x2f, 0x68, 0x83, 0xe8, 0x90, 0xa5, 0x78, 0xce, 0x34, 0x1b,
                     0xf3, 0x65, 0x30, 0xf0, 0x88, 0x3b, 0x70, 0x5c, 0x48, 0x34 },

        .pin = { 0xD55E38, 0xB9400108 },  // ldr w8,[x8]
        .pinReg = 8,

        .strengthSites = {{
            { 0xD5D058, 0x1E2703E0 },  // fmov s0, wzr     (0 m/s)
            { 0xD5D080, 0x1E2E1000 },  // fmov s0, #1.0
            { 0xD5D090, 0x1E201000 },  // #2
            { 0xD5D0A0, 0x1E211000 },  // #3
            { 0xD5D0B0, 0x1E221000 },  // #4
            { 0xD5D0C0, 0x1E229000 },  // #5
            { 0xD5D0D0, 0x1E231000 },  // #6
            { 0xD5D0E0, 0x1E239000 },  // #7
            { 0xD5D0F0, 0x1E241000 },  // #8
            { 0xD5D100, 0x1E245000 },  // #9
            { 0xD5D110, 0x1E249000 },  // #10
            { 0xD5D120, 0x1E24D000 },  // #11
            { 0xD5D130, 0x1E251000 },  // #12
            { 0xD5D140, 0x1E255000 },  // #13
            { 0xD5D154, 0x1E20BC20 },  // fcsel s0, s1, s0, lt  (14/15 fall-through)
        }},

        .direction = { 0xD5D160, 0x531D7D08 },  // lsr w8, w8, #29
        .directionReg = 8,

        .legacyStrengthSites = {{
            { 0xD5D158, 0x4A0600A8 },  // eor w8, w5, w6
            { 0xD5D15C, 0x4A052D08 },  // eor w8, w8, w5, lsl #11
        }},

        // LEGACY: feel free to ignor
        .legacyCourseStarts = {{
            { 9,  1, 18, "18 holes (1-18)",   { 0xE9A770, 0x52800028 },  8, { 0, 0 }, 0 },
            { 8,  1,  9, "9 holes (1-9)",     { 0xE9A6A0, 0x52800028 },  8, { 0, 0 }, 0 },
            { 7, 10, 18, "9 holes (10-18)",   { 0xE9A82C, 0x52800249 },  8, { 0xE9A830, 0x17FFFFBE }, a64::b(0xE9A830, 0xE9A774) },
            { 3,  1,  3, "3 holes (1-3)",     { 0xE9A6C4, 0x52800028 },  8, { 0, 0 }, 0 },
            { 4,  4,  6, "3 holes (4-6)",     { 0xE9A740, 0x2A0103EA }, 10, { 0, 0 }, 0 },
            { 5,  7,  9, "3 holes (7-9)",     { 0xE9A6AC, 0x528000EE }, 14, { 0, 0 }, 0 },
            { 0, 10, 12, "3 holes (10-12)",   { 0xE9A6B8, 0x5280014F }, 15, { 0, 0 }, 0 },
            { 1, 13, 15, "3 holes (13-15)",   { 0xE9A6B4, 0x528001AA }, 10, { 0, 0 }, 0 },
            { 2, 16, 18, "3 holes (16-18)",   { 0xE9A6B0, 0x5280020D }, 13, { 0, 0 }, 0 },
            { 6, 19, 21, "3 holes (19-21)",   { 0xE9A6A8, 0x5280026C }, 12, { 0, 0 }, 0 },
        }},

        .roundStart = {
            .branch = { 0xE9A820, 0x14000349 },  // b 0xe9b544
            .setIdx = 0xE9B544,
            .caveOffset = 0x2860EB0,             // .text ends at 0x2860eb0, rodata starts at 0x2861000
            .caveSize = 0x150,
        },

        .score = {
            .mgrScoreSetPtr = 0x360,
            .setNumRecords = 0x0,
            .setRecordsPtr = 0x8,
            .recordStride = 0x170,
            .recEntriesPtr = 0x0,
            .recCap = 0x8,
            .recHead = 0xC,
            .recCount = 0x10,
            .entrySize = 12,
            .entStrokes = 0x0,
            .entHoleId = 0x4,
            .entFlags = 0x8,
        },

        // romfs GolfFieldMgrParam HoleParams.Par (read by the game via 0xd5ab84)
        .par = {{ 4, 3, 5, 3, 5, 4, 4, 3, 5,     // Resort 1-9
                  4, 3, 5, 3, 5, 4, 4, 3, 5,     // Classic 10-18
                  4, 4, 4 }},                    // Special 19-21

        .live = {
            .golfFieldPtr = 0x36918B0,
            .fieldHoleId = 0xB0,
            .fieldPinIdx = 0x310,
            .fieldHoleSeed = 0x19D8,
            .fieldWindPtr = 0x1748,
            .windAngle = 0x8,
            .windStrength = 0xC,
            .windDirIdx = 0x10,

            .golfMgrPtr = 0x36811F0,
            .mgrMasterSeed = 0x390,
            .mgrHoleSeeds = 0x398,
            .mgrHoleListPtr = 0x358,
            .listCourseType = 0x0,
            .listCurIdx = 0x4,
            .listIdsPtr = 0x8,
            .listCap = 0x10,
            .listHead = 0x14,
            .listCount = 0x18,
        },
    };

    // sanity check
    static_assert(V589824.legacyCourseStarts[2].extraPatched == 0x17FFFFD1);

    constexpr const GameVersion *kVersions[] = {
        &V589824,
    };

}
