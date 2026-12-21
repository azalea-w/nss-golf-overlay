#include "main_gui.hpp"
#include "choice_gui.hpp"
#include "status_gui.hpp"
#include "game_memory.hpp"
#include "round.hpp"
#include <cstdio>

namespace nss::ui {

    namespace {
        constexpr u32 RefreshFrames = 30;

        std::string fmt(const char *f, int a) {
            char buf[64];
            std::snprintf(buf, sizeof(buf), f, a);
            return buf;
        }

        void show(tsl::elm::ListItem *item, const PatchState &s, const std::string &forcedText) {
            const bool forced = s.kind == PatchKind::Forced;
            item->setValue(forced ? forcedText : patches::describe(s), !forced && s.kind != PatchKind::Foreign);
        }

        bool sameState(const PatchState &a, const PatchState &b) {
            return a.kind == b.kind && a.value == b.value && a.offset == b.offset && a.word == b.word;
        }
    }

    std::string directionLabel(int d) {
        static const char *const kArrow[8] = {"down",      "down-right", "right",     "up-right",
                                              "up",        "up-left",    "left",      "down-left"};
        char buf[48];
        std::snprintf(buf, sizeof(buf), "Arrow %s (index %d)", kArrow[d & 7], d);
        return buf;
    }

    std::string holeLabel(int hole) {
        if (hole > 18) return fmt("Special hole %d", hole - 18);
        return fmt("Hole %d", hole);
    }

    std::string courseTypeLabel(u32 type) {
        if (GameMemory::ready())
            for (const auto &c : GameMemory::version()->legacyCourseStarts)
                if (c.courseType == type) return c.label;
        if (type == 10 || type == 11) return "random selection";
        return "?";
    }

    tsl::elm::Element *MainGui::createUI() {
        auto *frame = new tsl::elm::OverlayFrame("NSS Golf Practice", "v" APP_VERSION " - practice tool 4 da PROs");
        auto *list = new tsl::elm::List();

        m_gameHeader = new tsl::elm::CategoryHeader("...");
        list->addItem(m_gameHeader);

        m_pin = new tsl::elm::ListItem("Pin position");
        m_pin->setClickListener([this](u64 k) { if (k & HidNpadButton_A) { openPin(); return true; } return false; });
        list->addItem(m_pin);

        m_strength = new tsl::elm::ListItem("Wind strength");
        m_strength->setClickListener([this](u64 k) { if (k & HidNpadButton_A) { openStrength(); return true; } return false; });
        list->addItem(m_strength);

        m_direction = new tsl::elm::ListItem("Wind direction");
        m_direction->setClickListener([this](u64 k) { if (k & HidNpadButton_A) { openDirection(); return true; } return false; });
        list->addItem(m_direction);

        list->addItem(new tsl::elm::CategoryHeader("Holes (skipped holes score par)"));
        m_startHole = new tsl::elm::ListItem("Start round at hole");
        m_startHole->setClickListener([this](u64 k) { if (k & HidNpadButton_A) { openStartHole(); return true; } return false; });
        list->addItem(m_startHole);

        m_skip = new tsl::elm::ListItem("Skip to hole now");
        m_skip->setClickListener([this](u64 k) { if (k & HidNpadButton_A) { openSkip(); return true; } return false; });
        list->addItem(m_skip);

        auto *fill = new tsl::elm::ListItem("Fill skipped holes as par");
        fill->setClickListener([this](u64 k) {
            if (!(k & HidNpadButton_A)) return false;
            fillSkippedNow(true);
            return true;
        });
        list->addItem(fill);

        list->addItem(new tsl::elm::CategoryHeader("Tools"));
        auto *status = new tsl::elm::ListItem("Live status");
        status->setClickListener([](u64 k) { if (k & HidNpadButton_A) { tsl::changeTo<StatusGui>(); return true; } return false; });
        list->addItem(status);

        auto *restore = new tsl::elm::ListItem("Restore all");
        restore->setClickListener([this](u64 k) {
            if (!(k & HidNpadButton_A)) return false;
            patches::restoreAll(g_lastMessage);
            m_frame = 0;
            return true;
        });
        list->addItem(restore);

        m_messageHeader = new tsl::elm::CategoryHeader("Patches apply on the next hole load.");
        list->addItem(m_messageHeader);

        frame->setContent(list);
        refresh();
        return frame;
    }

    void MainGui::update() {
        if (m_shownMessage != g_lastMessage) {
            m_shownMessage = g_lastMessage;
            m_messageHeader->setText(m_shownMessage);
        }
        if (m_frame++ % RefreshFrames == 0) refresh();
    }

    void MainGui::refresh() {
        GameMemory::refresh();
        m_gameHeader->setText(std::string("Game: ") + GameMemory::stateText());

        PatchState pin, str, dir, start;
        bool legacy = false, legacyStart = false;
        if (GameMemory::ready()) {
            pin = patches::readPin();
            str = patches::readStrength();
            dir = patches::readDirection();
            start = patches::readStartAt();
            legacy = patches::legacyStrengthActive();
            legacyStart = patches::legacyStartActive();
            fillSkippedNow(false);
        }

        if (!sameState(pin, m_pinState))
            show(m_pin, m_pinState = pin, fmt("Cup %d", pin.value + 1) + fmt(" (idx %d)", pin.value));
        if (!sameState(str, m_strengthState) || legacy) {
            m_strengthState = str;
            if (legacy) m_strength->setValue("Draft cheat active!", false);
            else show(m_strength, str, fmt("%d m/s", str.value));
        }
        if (!sameState(dir, m_directionState))
            show(m_direction, m_directionState = dir, directionLabel(dir.value));
        if (!sameState(start, m_startState) || legacyStart) {
            show(m_startHole, m_startState = start, holeLabel(start.value));
            if (legacyStart) m_startHole->setValue("Legacy: Restore all!", false);
            else if (start.kind == PatchKind::Off) m_startHole->setValue("Normal", true);
        }

        std::string skipText = "-";
        if (GameMemory::ready()) {
            const RoundInfo r = round::read();
            if (!r.valid) skipText = "No round";
            else if (!r.scoresValid) skipText = "No score cards";
            else if (r.idx >= 0 && !r.currentHoleFinished()) skipText = "Finish hole first";
            else if (r.idx + 1 >= s32(r.count)) skipText = "Last hole";
            else skipText = "Next: " + holeLabel(int(r.ids[r.idx + 1]));
        }
        if (skipText != m_skipText) m_skip->setValue(m_skipText = skipText, true);
    }

    void MainGui::fillSkippedNow(bool manual) {
        std::string err;
        const int n = round::fillSkipped(err);
        if (n < 0) {
            if (manual) g_lastMessage = err;
        } else if (n > 0 || manual) {
            g_lastMessage = fmt("%d skipped score entr", n) + (n == 1 ? "y set to par" : "ies set to par");
        }
    }

    void MainGui::openPin() {
        std::vector<Choice> c{ { "Random", "game default", -1 } };
        for (int i = 0; i < 6; i++) c.push_back({ fmt("Cup %d", i + 1), fmt("pin index %d", i), i });
        const int cur = m_pinState.kind == PatchKind::Forced ? m_pinState.value : -1;
        tsl::changeTo<ChoiceGui>("Pin position", "Cup numbering = game's internal pin index + 1", std::move(c), cur,
                                 [](int v, std::string &m) { return patches::setPin(v, m); });
    }

    void MainGui::openStrength() {
        std::vector<Choice> c{ { "Random", "game default", -1 } };
        for (int i = 0; i <= 15; i++) c.push_back({ fmt("%d m/s", i), "", i });
        const int cur = m_strengthState.kind == PatchKind::Forced ? m_strengthState.value : -1;
        tsl::changeTo<ChoiceGui>("Wind strength", "Independent of direction", std::move(c), cur,
                                 [](int v, std::string &m) { return patches::setStrength(v, m); });
    }

    void MainGui::openDirection() {
        std::vector<Choice> c{ { "Random", "game default", -1 } };
        for (int i = 0; i < 8; i++) c.push_back({ directionLabel(i), "", i });
        const int cur = m_directionState.kind == PatchKind::Forced ? m_directionState.value : -1;
        tsl::changeTo<ChoiceGui>("Wind direction", "Direction of the wind, duh", std::move(c), cur,
                                 [](int v, std::string &m) { return patches::setDirection(v, m); });
    }

    void MainGui::openStartHole() {
        std::vector<Choice> c{ { "Normal", "course's first hole", 0 } };
        for (int hole = 1; hole <= int(NumHoles); hole++)
            c.push_back({ holeLabel(hole), fmt(hole > 18 ? "par %d, Special course only" : "par %d", round::parOf(hole)), hole });
        const int cur = m_startState.kind == PatchKind::Forced ? m_startState.value : 0;
        tsl::changeTo<ChoiceGui>("Start round at hole", "Set before a round starts; ignored if the hole isn't in it", std::move(c), cur,
                                 [](int v, std::string &m) { return patches::setStartAt(v, m); });
    }

    void MainGui::openSkip() {
        if (!GameMemory::ready()) return;
        const RoundInfo r = round::read();
        std::vector<Choice> c;
        std::string hint = "Only between holes (score sheet)";
        if (!r.valid) hint = "No golf round running";
        for (u32 k = 0; r.valid && k < r.count; k++) {
            if (s32(k) <= r.idx + 1) continue;
            const std::string why = round::skipBlocker(r, r.ids[k]);
            c.push_back({ holeLabel(int(r.ids[k])), why.empty() ? fmt("%d hole(s) as par", int(k) - r.idx - 1) : why, int(r.ids[k]) });
        }
        if (r.valid && c.empty()) hint = "No later holes to skip to";
        tsl::changeTo<ChoiceGui>("Skip to hole now", hint, std::move(c), -1,
                                 [](int v, std::string &m) { return round::skipTo(u32(v), m); });
    }

}
