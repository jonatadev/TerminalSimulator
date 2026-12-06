#pragma once

#include "market/market_simulator.h"
#include "ui/app_state.h"

namespace bbg::ui {

void RenderTopSecurityBar(MarketSimulator& sim, AppState& state);
void RenderBloombergKeyboardStrip(MarketSimulator& sim, AppState& state,
                                  const ExportReportFn& on_export);
void RenderCommandBar(AppState& state, const ExecuteCommandFn& on_execute);

} // namespace bbg::ui
