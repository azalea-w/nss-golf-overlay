#include "round.hpp"
#include "game_memory.hpp"
#include <cstdio>

namespace nss {

    int RoundInfo::positionOf(u32 hole) const {
        for (u32 k = 0; k < count; k++)
            if (ids[k] == hole) return int(k);
        return -1;
    }

    bool RoundInfo::currentHoleFinished() const {
        if (!scoresValid || idx < 0 || u32(idx) >= count) return false;
        for (u32 r = 0; r < numRecords; r++)
            if (!entries[r][idx].played) return false;
        return true;
    }

    int RoundInfo::totalStrokes(u32 record) const {
        int sum = 0;
        for (u32 k = 0; k < count; k++)
            if (entries[record][k].played) sum += entries[record][k].strokes;
        return sum;
    }

    int RoundInfo::totalPar() const {
        int sum = 0;
        for (u32 k = 0; k < count; k++)
            if (numRecords && entries[0][k].played) sum += round::parOf(ids[k]);
        return sum;
    }

    namespace round {

        u32 parOf(u32 holeId) {
            if (!GameMemory::ready() || holeId < 1 || holeId > NumHoles) return 0;
            return GameMemory::version()->par[holeId - 1];
        }

        RoundInfo read() {
            RoundInfo r;
            if (!GameMemory::ready()) return r;
            const auto &o = GameMemory::version()->live;
            const auto &so = GameMemory::version()->score;

            const u64 mgr = GameMemory::readMainPointer(o.golfMgrPtr);
            if (!GameMemory::plausiblePointer(mgr)) return r;

            u64 list = 0;
            if (!GameMemory::readValue(mgr + o.mgrHoleListPtr, list) || !GameMemory::plausiblePointer(list)) return r;
            u64 idsPtr = 0;
            u32 cap = 0, head = 0, count = 0;
            if (!GameMemory::readValue(list + o.listCourseType, r.courseType) ||
                !GameMemory::readValue(list + o.listCurIdx, r.idx) ||
                !GameMemory::readValue(list + o.listIdsPtr, idsPtr) ||
                !GameMemory::readValue(list + o.listCap, cap) ||
                !GameMemory::readValue(list + o.listHead, head) ||
                !GameMemory::readValue(list + o.listCount, count))
                return r;

            if (!GameMemory::plausiblePointer(idsPtr) || cap == 0 || cap > 32 || head >= cap ||
                count > cap || count > MaxRoundHoles || r.idx < -1 || r.idx >= s32(count))
                return r;

            u32 raw[32];
            if (R_FAILED(GameMemory::read(idsPtr, raw, cap * sizeof(u32)))) return r;
            for (u32 k = 0; k < count; k++) r.ids[k] = raw[(head + k) % cap];
            r.list = list;
            r.count = count;
            r.valid = true;

            u64 set = 0, records = 0;
            if (!GameMemory::readValue(mgr + so.mgrScoreSetPtr, set) || !GameMemory::plausiblePointer(set)) return r;
            if (!GameMemory::readValue(set + so.setNumRecords, r.numRecords) ||
                !GameMemory::readValue(set + so.setRecordsPtr, records) || !GameMemory::plausiblePointer(records) ||
                r.numRecords == 0 || r.numRecords > MaxRecords) {
                r.numRecords = 0;
                return r;
            }
            for (u32 i = 0; i < r.numRecords; i++) {
                const u64 rec = records + u64(i) * so.recordStride;
                u64 entries = 0;
                u32 rcap = 0, rhead = 0, rcount = 0;
                if (!GameMemory::readValue(rec + so.recEntriesPtr, entries) ||
                    !GameMemory::readValue(rec + so.recCap, rcap) ||
                    !GameMemory::readValue(rec + so.recHead, rhead) ||
                    !GameMemory::readValue(rec + so.recCount, rcount))
                    return r;

                if (!GameMemory::plausiblePointer(entries) || rcap == 0 || rcap > 32 || rhead >= rcap || rcount != count)
                    return r;

                u8 buf[32 * 12];
                if (so.entrySize > 12 || R_FAILED(GameMemory::read(entries, buf, rcap * so.entrySize))) return r;

                for (u32 k = 0; k < count; k++) {
                    const u32 slot = (rhead + k) % rcap;
                    const u8 *e = buf + slot * so.entrySize;
                    ScoreEntry &se = r.entries[i][k];
                    se.strokes = e[so.entStrokes];
                    se.holeId = u32(e[so.entHoleId]) | u32(e[so.entHoleId + 1]) << 8 | u32(e[so.entHoleId + 2]) << 16 | u32(e[so.entHoleId + 3]) << 24;
                    se.played = e[so.entFlags] != 0;
                    if (se.holeId != r.ids[k]) return r;  // card/list mismatch
                    r.entryAddr[i][k] = entries + u64(slot) * so.entrySize;
                }
            }

            r.scoresValid = true;
            return r;
        }

        int fillPar(const RoundInfo &r, int from, int to, std::string &msg) {
            if (!r.valid || !r.scoresValid) {
                msg = "No golf round / score cards found";
                return -1;
            }

            if (from < 0) from = 0;
            if (to > r.idx) to = r.idx;
            const auto &so = GameMemory::version()->score;
            int written = 0;
            for (int k = from; k < to; k++) {
                const u32 par = parOf(r.ids[k]);
                if (par == 0) continue;
                for (u32 i = 0; i < r.numRecords; i++) {
                    const ScoreEntry &e = r.entries[i][k];
                    if (e.played || e.holeId != r.ids[k]) continue;
                    const u64 addr = r.entryAddr[i][k];
                    const u32 strokes = par;     // u8 strokes + zero padding
                    const u32 flags = 0x00000001;  // played=1, maxedOut=0, rank=0, pad
                    if (R_FAILED(GameMemory::write(addr + so.entStrokes, &strokes, 4)) ||
                        R_FAILED(GameMemory::write(addr + so.entFlags, &flags, 4))) {
                        msg = "Score write failed";
                        return -1;
                    }
                    written++;
                }
            }
            return written;
        }

        int fillSkipped(std::string &msg) {
            const RoundInfo r = read();
            if (!r.valid || !r.scoresValid || r.idx <= 0) return 0;
            return fillPar(r, 0, r.idx, msg);
        }

        std::string skipBlocker(const RoundInfo &r, u32 hole) {
            if (!r.valid) return "No golf round running";
            if (!r.scoresValid) return "Score cards not found";
            const int pos = r.positionOf(hole);
            if (pos < 0) return "Hole not in this round";
            if (pos <= r.idx) return "Already played / current";
            if (pos == r.idx + 1) return "Already next";
            if (!r.currentHoleFinished()) return "Finish the current hole first";
            return {};
        }

        bool skipTo(u32 hole, std::string &msg) {
            if (GameMemory::refresh() != AttachState::Ready) {
                msg = GameMemory::stateText();
                return false;
            }
            RoundInfo r = read();
            if (std::string why = skipBlocker(r, hole); !why.empty()) {
                msg = why;
                return false;
            }
            const int pos = r.positionOf(hole);
            const auto &o = GameMemory::version()->live;

            RoundInfo bounded = r;
            bounded.idx = pos - 1;
            if (fillPar(bounded, r.idx + 1, pos - 1, msg) < 0) return false;

            const s32 newIdx = pos - 1;
            if (R_FAILED(GameMemory::write(r.list + o.listCurIdx, &newIdx, sizeof(newIdx)))) {
                msg = "Failed to write round position";
                return false;
            }
            char buf[96];
            std::snprintf(buf, sizeof(buf), "Next hole: %u (%d skipped hole(s) scored as par)", hole, pos - 1 - r.idx);
            msg = buf;
            return true;
        }

    }

}
