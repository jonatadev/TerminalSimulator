#pragma once

#include "market/market_simulator.h"
#include "ui/app_state.h"

namespace bbg::ui {

void RenderScreenALLQ(const MarketSimulator& sim);
void RenderScreenWEI(const MarketSimulator& sim);
void RenderScreenTOP(const MarketSimulator& sim, AppState& state);

} // namespace bbg::ui
