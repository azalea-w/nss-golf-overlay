#pragma once
#include <tesla.hpp>
#include <string>
#include "patches.hpp"

namespace nss::ui {

    class MainGui : public tsl::Gui {
    public:
        tsl::elm::Element *createUI() override;
        void update() override;

    private:
        void refresh();
        void openPin();
        void openStrength();
        void openDirection();
        void openStartHole();
        void openSkip();
        void fillSkippedNow(bool manual);

        tsl::elm::CategoryHeader *m_gameHeader = nullptr;
        tsl::elm::CategoryHeader *m_messageHeader = nullptr;
        tsl::elm::ListItem *m_pin = nullptr;
        tsl::elm::ListItem *m_strength = nullptr;
        tsl::elm::ListItem *m_direction = nullptr;
        tsl::elm::ListItem *m_startHole = nullptr;
        tsl::elm::ListItem *m_skip = nullptr;
        std::string m_skipText;

        PatchState m_pinState, m_strengthState, m_directionState, m_startState;
        std::string m_shownMessage;
        u32 m_frame = 0;
    };

    std::string directionLabel(int dirIndex);
    std::string courseTypeLabel(u32 courseType);

}
