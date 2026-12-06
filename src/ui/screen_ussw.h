#pragma once

#include "market/market_simulator.h"

namespace bbg::ui {

void RenderUSSWRedHeaderBar(MarketSimulator& sim);
void RenderUSSWTopMatrix(const MarketSimulator& sim);
void RenderUSSWIndexCards(const MarketSimulator& sim);
void RenderUSSWBottomSection(const MarketSimulator& sim);
void RenderScreenUSSW(MarketSimulator& sim);

} // namespace bbg::ui
