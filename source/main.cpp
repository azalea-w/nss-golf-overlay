#define TESLA_INIT_IMPL
#include <tesla.hpp>
#include "autofill.hpp"
#include "game_memory.hpp"
#include "ui/main_gui.hpp"

class GolfOverlay : public tsl::Overlay {
public:
    void initServices() override {
        nss::GameMemory::initService();
        nss::autofill::start();
    }
    void exitServices() override {
        nss::autofill::stop();
        nss::GameMemory::exitService();
    }

    void onShow() override {
        nss::autofill::setUiVisible(true);
        nss::GameMemory::refresh();
    }
    void onHide() override { nss::autofill::setUiVisible(false); }

    std::unique_ptr<tsl::Gui> loadInitialGui() override {
        return initially<nss::ui::MainGui>();
    }
};

int main(int argc, char **argv) {
    return tsl::loop<GolfOverlay>(argc, argv);
}
