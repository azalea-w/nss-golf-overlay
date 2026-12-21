#include "live_status.hpp"
#include "game_memory.hpp"

namespace nss {

    namespace {
        bool plausible(u64 ptr) { return GameMemory::plausiblePointer(ptr); }
    }

    LiveStatus LiveStatus::read() {
        LiveStatus st;
        if (!GameMemory::ready()) return st;
        const LiveOffsets &o = GameMemory::version()->live;

        const u64 field = GameMemory::readMainPointer(o.golfFieldPtr);
        if (plausible(field)) {
            st.fieldValid = GameMemory::readValue(field + o.fieldHoleId, st.holeId) &&
                            GameMemory::readValue(field + o.fieldPinIdx, st.pinIdx) &&
                            GameMemory::readValue(field + o.fieldHoleSeed, st.holeSeed);

            u64 wind = 0;
            if (GameMemory::readValue(field + o.fieldWindPtr, wind) && plausible(wind)) {
                st.windValid = GameMemory::readValue(wind + o.windAngle, st.windAngle) &&
                               GameMemory::readValue(wind + o.windStrength, st.windStrength) &&
                               GameMemory::readValue(wind + o.windDirIdx, st.windDir);
            }
        }

        const u64 mgr = GameMemory::readMainPointer(o.golfMgrPtr);
        if (plausible(mgr)) {
            st.mgrValid = GameMemory::readValue(mgr + o.mgrMasterSeed, st.masterSeed) &&
                          R_SUCCEEDED(GameMemory::read(mgr + o.mgrHoleSeeds, st.holeSeeds, sizeof(st.holeSeeds)));
        }
        return st;
    }

}
