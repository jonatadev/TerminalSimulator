#pragma once

#include "market/market_simulator.h"
#include "ui/app_state.h"

namespace bbg::ui {

void RenderScreenQUAD(MarketSimulator& sim, AppState& state, const ExportReportFn& on_export);
void RenderIBChatDrawer(MarketSimulator& sim, AppState& state);

} // namespace bbg::ui
