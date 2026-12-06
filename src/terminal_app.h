#pragma once

#include "export/report_exporter.h"
#include "market/market_simulator.h"
#include "ui/app_state.h"

#include <string_view>

class TerminalApp {
public:
    TerminalApp() = default;

    [[nodiscard]] bool RenderUI(float dt);

private:
    void HandleGlobalShortcuts();
    void ExecuteCommand(std::string_view raw_cmd);
    void ExportCurrentViewToFile(bbg::export_engine::ExportFormat format);
    void RenderActiveScreen();
    void RenderStatusStripAndModals();

    bbg::MarketSimulator sim_;
    bbg::ui::AppState state_;
};
