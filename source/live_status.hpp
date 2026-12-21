#pragma once
#include <switch.h>

namespace nss {

    struct LiveStatus {
        bool fieldValid = false;
        u32 holeId = 0;
        u32 pinIdx = 0;
        u32 holeSeed = 0;

        bool windValid = false;
        float windAngle = 0;     // radians
        float windStrength = 0;  // m/s
        u32 windDir = 0;         // 0..7

        bool mgrValid = false;
        u32 masterSeed = 0;
        u32 holeSeeds[19] = {};

        static LiveStatus read();
    };

}
