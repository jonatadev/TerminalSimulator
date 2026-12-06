#pragma once

#include "market/market_simulator.h"
#include "ui/app_state.h"

namespace bbg::ui {

void RenderFAQuoteBanner(const MarketSimulator& sim);
void RenderFARedMenuBar(MarketSimulator& sim, AppState& state, const ExportReportFn& on_export);
void RenderFAMainTable(const MarketSimulator& sim, AppState& state);
void RenderScreenFA(MarketSimulator& sim, AppState& state, const ExportReportFn& on_export);

} // namespace bbg::ui
