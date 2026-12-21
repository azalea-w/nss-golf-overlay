#include "status_gui.hpp"
#include "main_gui.hpp"
#include "game_memory.hpp"
#include "live_status.hpp"
#include "patches.hpp"
#include "round.hpp"
#include <algorithm>
#include <cstdio>

namespace nss::ui {

    namespace {
        constexpr u32 RefreshFrames = 30;
        constexpr s32 LineHeight = 21;
        constexpr s32 FontSize = 16;
        constexpr size_t MaxRows = 26;
        constexpr s32 CellX = 62;
        constexpr s32 CellWidth = 38;
        constexpr u32 CellsPerRow = 9;
    }

    tsl::elm::Element *StatusGui::createUI() {
        auto *frame = new tsl::elm::OverlayFrame("NSS Golf Practice", "Live status (read-only)");
        auto *list = new tsl::elm::List();
        list->addItem(new tsl::elm::CustomDrawer([this](tsl::gfx::Renderer *r, s32 x, s32 y, s32, s32) {
            s32 ly = y + LineHeight;
            for (const Row &row : m_rows) {
                r->drawString(row.label.c_str(), false, x + 6, ly, FontSize, r->a(tsl::style::color::ColorText));
                for (size_t i = 0; i < row.cells.size(); i++) {
                    const bool hl = int(i) == row.highlightCell;
                    r->drawString(row.cells[i].c_str(), false, x + CellX + s32(i) * CellWidth, ly, FontSize,
                                  r->a(hl ? tsl::style::color::ColorHighlight : tsl::style::color::ColorText));
                }
                ly += LineHeight;
            }
        }), LineHeight * (MaxRows + 1));
        frame->setContent(list);
        refresh();
        return frame;
    }

    void StatusGui::update() {
        if (++m_frame % RefreshFrames == 0) refresh();
    }

    void StatusGui::refresh() {
        m_rows.clear();
        char b[160];
        auto push = [&](Row row) { if (m_rows.size() < MaxRows) m_rows.push_back(std::move(row)); };
        auto add = [&](const char *s) { push({ s, {}, -1 }); };

        GameMemory::refresh();
        std::snprintf(b, sizeof(b), "Game: %s", GameMemory::stateText());
        add(b);
        if (GameMemory::state() == AttachState::WrongTitle || GameMemory::state() == AttachState::UnknownBuild) {
            const auto &m = GameMemory::metadata();
            std::snprintf(b, sizeof(b), "TID %016lX  BID %02X%02X%02X%02X%02X%02X%02X%02X", m.title_id,
                          m.main_nso_build_id[0], m.main_nso_build_id[1], m.main_nso_build_id[2], m.main_nso_build_id[3],
                          m.main_nso_build_id[4], m.main_nso_build_id[5], m.main_nso_build_id[6], m.main_nso_build_id[7]);
            add(b);
        }
        if (!GameMemory::ready()) return;

        std::string err;
        round::fillSkipped(err);

        const LiveStatus st = LiveStatus::read();
        if (st.fieldValid) {
            std::snprintf(b, sizeof(b), "Hole %u   pin idx %u (cup %u)   seed 0x%08X", st.holeId, st.pinIdx, st.pinIdx + 1, st.holeSeed);
            add(b);
        } else {
            add("GolfField: not loaded");
        }
        if (st.windValid) {
            std::snprintf(b, sizeof(b), "Wind %.1f m/s   dir idx %u (%.0f\u00B0)", double(st.windStrength), st.windDir,
                          double(st.windAngle) * 57.29577951308232);
            add(b);
        }
        if (st.mgrValid) {
            std::snprintf(b, sizeof(b), "Master seed 0x%08X", st.masterSeed);
            add(b);
        }

        const RoundInfo r = round::read();
        add("");
        if (!r.valid) {
            add("No golf round");
        } else {
            std::snprintf(b, sizeof(b), "Course type %u: %s", r.courseType, courseTypeLabel(r.courseType).c_str());
            add(b);
            const bool idxOk = r.idx >= 0 && u32(r.idx) < r.count;
            std::snprintf(b, sizeof(b), "Position %d/%u (hole %u)   slot seed 0x%08X", r.idx + 1, r.count,
                          idxOk ? r.ids[r.idx] : 0, (st.mgrValid && idxOk) ? st.holeSeeds[r.idx] : 0);
            add(b);

            for (u32 start = 0; start < r.count; start += CellsPerRow) {
                const u32 end = std::min(r.count, start + CellsPerRow);
                const int hl = (r.idx >= s32(start) && r.idx < s32(end)) ? r.idx - s32(start) : -1;
                Row hole{ "Hole", {}, hl }, par{ "Par", {}, hl };
                for (u32 k = start; k < end; k++) {
                    hole.cells.push_back(std::to_string(r.ids[k]));
                    par.cells.push_back(std::to_string(round::parOf(r.ids[k])));
                }
                push(std::move(hole));
                push(std::move(par));
                for (u32 i = 0; r.scoresValid && i < r.numRecords; i++) {
                    Row rec{ "P" + std::to_string(i + 1), {}, hl };
                    for (u32 k = start; k < end; k++)
                        rec.cells.push_back(r.entries[i][k].played ? std::to_string(r.entries[i][k].strokes) : "-");
                    push(std::move(rec));
                }
            }
            if (r.scoresValid) {
                std::string totals = "Total:";
                for (u32 i = 0; i < r.numRecords; i++) {
                    std::snprintf(b, sizeof(b), "  P%u %d (%+d)", i + 1, r.totalStrokes(i), r.totalStrokes(i) - r.totalPar());
                    totals += b;
                }
                add(totals.c_str());
            } else {
                add("Score cards: not found / not matching list");
            }
        }

        add("");
        std::snprintf(b, sizeof(b), "Patches: pin %s  str %s  dir %s",
                      patches::describe(patches::readPin()).c_str(),
                      patches::describe(patches::readStrength()).c_str(),
                      patches::describe(patches::readDirection()).c_str());
        add(b);
        const PatchState start = patches::readStartAt();
        std::snprintf(b, sizeof(b), "Start hole: %s%s%s",
                      start.kind == PatchKind::Off ? "normal" : patches::describe(start).c_str(),
                      patches::legacyStrengthActive() ? "  DRAFT CHEAT" : "",
                      patches::legacyStartActive() ? "  OLD LEGACY START PATCH" : "");
        add(b);
    }

}
