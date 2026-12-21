#include "patches.hpp"
#include "game_memory.hpp"
#include "arm64.hpp"
#include "start_routine.hpp"
#include <algorithm>
#include <cstdio>
#include <numeric>
#include <vector>

namespace nss::patches {

    namespace {

        bool readWords(const u32 *offsets, size_t count, u32 *out) {
            if (!GameMemory::ready() || count == 0) return false;
            constexpr u32 MaxWindow = 0x400;

            std::vector<size_t> order(count);
            std::iota(order.begin(), order.end(), 0);
            std::sort(order.begin(), order.end(), [&](size_t a, size_t b) { return offsets[a] < offsets[b]; });

            u32 window[MaxWindow / 4];
            for (size_t i = 0; i < count;) {
                const u32 lo = offsets[order[i]];
                size_t j = i;
                while (j + 1 < count && offsets[order[j + 1]] + 4 - lo <= MaxWindow) j++;
                const u32 hi = offsets[order[j]];
                if (R_FAILED(GameMemory::readMain(lo, window, hi - lo + 4))) return false;
                for (size_t k = i; k <= j; k++) out[order[k]] = window[(offsets[order[k]] - lo) / 4];
                i = j + 1;
            }
            return true;
        }

        bool readWord(u32 offset, u32 &out) { return readWords(&offset, 1, &out); }

        PatchState foreign(u32 offset, u32 word) {
            return PatchState{ PatchKind::Foreign, -1, offset, word };
        }

        const GameVersion &ver() { return *GameMemory::version(); }

        std::array<u32, startroutine::Words> routine(int hole) {
            const auto &v = ver();
            const auto &o = v.live;
            return startroutine::build(v.roundStart.caveOffset, v.roundStart.setIdx,
                                       { o.listCount, o.listHead, o.listCap, o.listIdsPtr }, hole);
        }

        u32 caveBranch() {
            const auto &r = ver().roundStart;
            return a64::b(r.branch.offset, r.caveOffset);
        }

        u32 caveWordOffset(size_t i) { return ver().roundStart.caveOffset + u32(i) * 4; }

        struct PlannedWrite {
            u32 offset;
            u32 desired;
            std::vector<u32> allowed;
        };

        using Plan = std::vector<PlannedWrite>;

        void addMovRange(std::vector<u32> &allowed, u32 reg, int lo, int hi) {
            for (int v = lo; v <= hi; v++) allowed.push_back(a64::movW(reg, v));
        }

        void addFmovs(std::vector<u32> &allowed) {
            allowed.insert(allowed.end(), std::begin(a64::FmovS0Int), std::end(a64::FmovS0Int));
        }

        bool applyPlan(const Plan &plan, std::string &msg) {
            if (GameMemory::refresh() != AttachState::Ready) {
                msg = GameMemory::stateText();
                return false;
            }

            std::vector<u32> offsets, current(plan.size());
            for (const auto &w : plan) offsets.push_back(w.offset);
            if (!readWords(offsets.data(), offsets.size(), current.data())) {
                msg = "Failed to read game code";
                return false;
            }

            char buf[128];
            for (size_t i = 0; i < plan.size(); i++) {
                const auto &allowed = plan[i].allowed;
                if (std::find(allowed.begin(), allowed.end(), current[i]) == allowed.end()) {
                    std::snprintf(buf, sizeof(buf), "Refused: main+0x%X holds unknown 0x%08X", plan[i].offset, current[i]);
                    msg = buf;
                    return false;
                }
            }

            for (size_t i = 0; i < plan.size(); i++) {
                if (current[i] == plan[i].desired) continue;
                if (R_FAILED(GameMemory::writeMainU32(plan[i].offset, plan[i].desired))) {
                    std::snprintf(buf, sizeof(buf), "Write failed at main+0x%X", plan[i].offset);
                    msg = buf;
                    return false;
                }
            }

            if (!readWords(offsets.data(), offsets.size(), current.data())) {
                msg = "Failed to read back game code";
                return false;
            }
            for (size_t i = 0; i < plan.size(); i++) {
                if (current[i] != plan[i].desired) {
                    std::snprintf(buf, sizeof(buf), "Verify failed at main+0x%X (0x%08X)", plan[i].offset, current[i]);
                    msg = buf;
                    return false;
                }
            }
            return true;
        }

        void planLegacyStrengthRestore(Plan &plan) {
            const auto &l = ver().legacyStrengthSites;
            PlannedWrite a{ l[0].offset, l[0].original, { l[0].original } };
            addFmovs(a.allowed);
            plan.push_back(std::move(a));
            plan.push_back({ l[1].offset, l[1].original, { l[1].original, a64::Nop } });
        }

        // LEGACY: remains for testing
        void planLegacyStartRestore(Plan &plan) {
            for (const auto &c : ver().legacyCourseStarts) {
                PlannedWrite s{ c.start.offset, c.start.original, { c.start.original } };
                addMovRange(s.allowed, c.startReg, c.firstHole, c.lastHole);
                plan.push_back(std::move(s));
                if (c.extra.offset != 0)
                    plan.push_back({ c.extra.offset, c.extra.original, { c.extra.original, c.extraPatched } });
            }
        }

        void planPin(Plan &plan, int cup) {
            const auto &v = ver();
            PlannedWrite w{ v.pin.offset, cup < 0 ? v.pin.original : a64::movW(v.pinReg, cup), { v.pin.original } };
            addMovRange(w.allowed, v.pinReg, 0, 5);
            plan.push_back(std::move(w));
        }

        void planStrength(Plan &plan, int s) {
            for (const auto &site : ver().strengthSites) {
                PlannedWrite w{ site.offset, s < 0 ? site.original : a64::FmovS0Int[s], { site.original } };
                addFmovs(w.allowed);
                plan.push_back(std::move(w));
            }
            planLegacyStrengthRestore(plan);
        }

        void planDirection(Plan &plan, int d) {
            const auto &v = ver();
            PlannedWrite w{ v.direction.offset, d < 0 ? v.direction.original : a64::movW(v.directionReg, d), { v.direction.original } };
            addMovRange(w.allowed, v.directionReg, 0, 7);
            plan.push_back(std::move(w));
        }

        void planStartAt(Plan &plan, int hole) {
            const auto &r = ver().roundStart;
            const auto words = routine(hole > 0 ? hole : 1);

            auto caveWrite = [&](size_t i, u32 desired) {
                PlannedWrite w{ caveWordOffset(i), desired, { 0, words[i] } };
                if (i == startroutine::HoleWord) addMovRange(w.allowed, startroutine::HoleReg, 1, NumHoles);
                plan.push_back(std::move(w));
            };
            PlannedWrite branch{ r.branch.offset, hole > 0 ? caveBranch() : r.branch.original, { r.branch.original, caveBranch() } };

            if (hole > 0) {
                for (size_t i = 0; i < words.size(); i++) caveWrite(i, words[i]);
                plan.push_back(std::move(branch));
            } else {
                plan.push_back(std::move(branch));
                for (size_t i = 0; i < words.size(); i++) caveWrite(i, 0);
            }
            planLegacyStartRestore(plan);
        }

        bool run(void (*planFn)(Plan &, int), int value, std::string &msg, const char *what) {
            if (GameMemory::refresh() != AttachState::Ready) {
                msg = GameMemory::stateText();
                return false;
            }
            Plan plan;
            planFn(plan, value);
            if (!applyPlan(plan, msg)) return false;
            msg = what;
            return true;
        }

    }

    PatchState readPin() {
        const auto &v = ver();
        u32 w;
        if (!readWord(v.pin.offset, w)) return {};
        if (w == v.pin.original) return { PatchKind::Off };
        u32 imm;
        if (a64::decodeMovW(w, v.pinReg, imm) && imm <= 5) return { PatchKind::Forced, int(imm) };
        return foreign(v.pin.offset, w);
    }

    PatchState readStrength() {
        const auto &sites = ver().strengthSites;
        u32 offs[NumStrengthSites], words[NumStrengthSites];
        for (size_t i = 0; i < NumStrengthSites; i++) offs[i] = sites[i].offset;
        if (!readWords(offs, NumStrengthSites, words)) return {};

        bool allOriginal = true;
        for (size_t i = 0; i < NumStrengthSites; i++) allOriginal &= words[i] == sites[i].original;
        if (allOriginal) return { PatchKind::Off };

        const int s = a64::decodeFmovS0Int(words[NumStrengthSites - 1]);
        for (size_t i = 0; i < NumStrengthSites; i++)
            if (s < 0 || words[i] != a64::FmovS0Int[s]) return foreign(offs[i], words[i]);
        return { PatchKind::Forced, s };
    }

    bool legacyStrengthActive() {
        const auto &l = ver().legacyStrengthSites;
        u32 offs[2] = { l[0].offset, l[1].offset }, w[2];
        if (!readWords(offs, 2, w)) return false;
        return w[0] != l[0].original || w[1] != l[1].original;
    }

    PatchState readDirection() {
        const auto &v = ver();
        u32 w;
        if (!readWord(v.direction.offset, w)) return {};
        if (w == v.direction.original) return { PatchKind::Off };
        u32 imm;
        if (a64::decodeMovW(w, v.directionReg, imm) && imm <= 7) return { PatchKind::Forced, int(imm) };
        return foreign(v.direction.offset, w);
    }

    PatchState readStartAt() {
        const auto &r = ver().roundStart;
        u32 branch;
        if (!readWord(r.branch.offset, branch)) return {};
        if (branch == r.branch.original) return { PatchKind::Off };
        if (branch != caveBranch()) return foreign(r.branch.offset, branch);

        u32 offs[startroutine::Words], words[startroutine::Words];
        for (size_t i = 0; i < startroutine::Words; i++) offs[i] = caveWordOffset(i);
        if (!readWords(offs, startroutine::Words, words)) return {};
        u32 hole;
        if (!a64::decodeMovW(words[startroutine::HoleWord], startroutine::HoleReg, hole) || hole < 1 || hole > NumHoles)
            return foreign(offs[startroutine::HoleWord], words[startroutine::HoleWord]);
        const auto expect = routine(hole);
        for (size_t i = 0; i < startroutine::Words; i++)
            if (words[i] != expect[i]) return foreign(offs[i], words[i]);
        return { PatchKind::Forced, int(hole) };
    }

    bool legacyStartActive() {
        for (const auto &c : ver().legacyCourseStarts) {
            u32 offs[2] = { c.start.offset, c.extra.offset ? c.extra.offset : c.start.offset }, w[2];
            if (!readWords(offs, 2, w)) return false;
            if (w[0] != c.start.original || (c.extra.offset && w[1] != c.extra.original)) return true;
        }
        return false;
    }

    bool caveIsClean(std::string &msg) {
        const auto &r = ver().roundStart;
        if (startroutine::Words * 4 > r.caveSize) {
            msg = "Code cave too small";
            return false;
        }
        const auto expect = routine(1);
        u32 offs[startroutine::Words], words[startroutine::Words];
        for (size_t i = 0; i < startroutine::Words; i++) offs[i] = caveWordOffset(i);
        if (!readWords(offs, startroutine::Words, words)) {
            msg = "Failed to read code cave";
            return false;
        }
        for (size_t i = 0; i < startroutine::Words; i++) {
            u32 imm;
            const bool ok = words[i] == 0 || words[i] == expect[i] ||
                            (i == startroutine::HoleWord && a64::decodeMovW(words[i], startroutine::HoleReg, imm));
            if (!ok) {
                char buf[96];
                std::snprintf(buf, sizeof(buf), "Code cave main+0x%X in use (0x%08X)", offs[i], words[i]);
                msg = buf;
                return false;
            }
        }
        return true;
    }

    bool setPin(int cup, std::string &msg) {
        if (cup > 5) cup = -1;
        return run(planPin, cup, msg, cup < 0 ? "Pin: random (restored)" : "Pin forced; applies on next hole load");
    }

    bool setStrength(int s, std::string &msg) {
        if (s > 15) s = -1;
        return run(planStrength, s, msg, s < 0 ? "Wind strength: random (restored)" : "Wind strength forced; next hole load");
    }

    bool setDirection(int d, std::string &msg) {
        if (d > 7) d = -1;
        return run(planDirection, d, msg, d < 0 ? "Wind direction: random (restored)" : "Wind direction forced; next hole load");
    }

    bool setStartAt(int hole, std::string &msg) {
        if (hole < 1 || hole > int(NumHoles)) hole = 0;
        if (GameMemory::refresh() != AttachState::Ready) {
            msg = GameMemory::stateText();
            return false;
        }
        if (hole > 0 && !caveIsClean(msg)) return false;
        return run(planStartAt, hole, msg, hole == 0 ? "Start hole: normal (restored)" : "Start hole set; applies when the next round starts");
    }

    bool restoreAll(std::string &msg) {
        if (GameMemory::refresh() != AttachState::Ready) {
            msg = GameMemory::stateText();
            return false;
        }
        void (*plans[])(Plan &, int) = { planPin, planStrength, planDirection, planStartAt };
        const int offValue[] = { -1, -1, -1, 0 };
        std::string failures;
        for (size_t i = 0; i < 4; i++) {
            Plan plan;
            plans[i](plan, offValue[i]);
            std::string err;
            if (!applyPlan(plan, err)) failures += (failures.empty() ? "" : "; ") + err;
        }
        if (!failures.empty()) {
            msg = failures;
            return false;
        }
        msg = "All patches restored";
        return true;
    }

    std::string describe(const PatchState &s, const char *forcedPrefix, int displayOffset, const char *forcedSuffix) {
        char buf[64];
        switch (s.kind) {
            case PatchKind::Off:        return "Random";
            case PatchKind::Unreadable: return "-";
            case PatchKind::Foreign:
                std::snprintf(buf, sizeof(buf), "Unknown @+0x%X", s.offset);
                return buf;
            case PatchKind::Forced:
                std::snprintf(buf, sizeof(buf), "%s%d%s", forcedPrefix, s.value + displayOffset, forcedSuffix);
                return buf;
        }
        return "?";
    }

}
