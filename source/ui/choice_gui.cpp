#include "choice_gui.hpp"

namespace nss::ui {

    std::string g_lastMessage;

    ChoiceGui::ChoiceGui(std::string title, std::string hint, std::vector<Choice> choices, int currentValue, ApplyFn apply)
        : m_title(std::move(title)), m_hint(std::move(hint)), m_choices(std::move(choices)),
          m_current(currentValue), m_apply(std::move(apply)) {}

    tsl::elm::Element *ChoiceGui::createUI() {
        auto *frame = new tsl::elm::OverlayFrame("NSS Golf Practice", m_title);
        auto *list = new tsl::elm::List();

        m_header = new tsl::elm::CategoryHeader(m_hint);
        list->addItem(m_header);

        for (const Choice &c : m_choices) {
            const bool isCurrent = c.value == m_current;
            auto *item = new tsl::elm::ListItem(c.label, isCurrent ? "\u2713 active" : c.note);
            if (!isCurrent) item->setValue(c.note, true);

            const int value = c.value;
            item->setClickListener([this, value](u64 keys) {
                if (!(keys & HidNpadButton_A)) return false;
                std::string msg;
                const bool ok = m_apply(value, msg);
                g_lastMessage = msg;
                if (ok) m_closeRequested = true;
                else m_header->setText(msg);
                return true;
            });
            list->addItem(item);
        }

        frame->setContent(list);
        return frame;
    }

    void ChoiceGui::update() {
        if (m_closeRequested) {
            m_closeRequested = false;
            tsl::goBack();
        }
    }

}
