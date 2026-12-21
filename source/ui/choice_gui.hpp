#pragma once
#include <tesla.hpp>
#include <functional>
#include <string>
#include <vector>

namespace nss::ui {

    struct Choice {
        std::string label;
        std::string note;
        int value;
    };

    using ApplyFn = std::function<bool(int value, std::string &msg)>;

    class ChoiceGui : public tsl::Gui {
    public:
        ChoiceGui(std::string title, std::string hint, std::vector<Choice> choices, int currentValue, ApplyFn apply);
        tsl::elm::Element *createUI() override;
        void update() override;

    private:
        std::string m_title, m_hint;
        std::vector<Choice> m_choices;
        int m_current;
        ApplyFn m_apply;
        tsl::elm::CategoryHeader *m_header = nullptr;
        bool m_closeRequested = false;
    };

    extern std::string g_lastMessage;

}
