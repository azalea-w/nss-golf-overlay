#pragma once
#include <tesla.hpp>
#include <string>
#include <vector>

namespace nss::ui {

    class StatusGui : public tsl::Gui {
    public:
        tsl::elm::Element *createUI() override;
        void update() override;

    private:
        struct Row {
            std::string label;
            std::vector<std::string> cells;
            int highlightCell = -1;
        };

        void refresh();
        std::vector<Row> m_rows;
        u32 m_frame = 0;
    };

}
