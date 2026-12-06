#pragma once

#include "core/market_types.h"

#include <array>
#include <string>
#include <vector>

namespace bbg::market {

struct MarketSeedData {
    std::vector<USSWTenorRow> ussw_rows;
    std::vector<IndexBannerItem> indices;
    std::vector<IndexBannerItem> world_indices;
    std::vector<CashMarketItem> cash_rates;
    std::vector<ActiveFutureItem> futures;
    std::vector<SwaptionRow> swaptions;
    std::vector<EquityProfile> equities;
    std::vector<NewsHeadline> news;
    std::vector<PortfolioPosition> portfolio;
    std::vector<EMSXOrder> orders;
    std::vector<HeatmapTile> heatmap_tiles;
    std::vector<IBChatMessage> ib_messages;
    std::array<std::string, 8> fx_currencies;
    std::array<std::array<double, 8>, 8> fx_matrix{};
};

void RecomputeBlackScholesChain(EquityProfile& eq, double days_to_expiry, double risk_free_rate);

[[nodiscard]] MarketSeedData BuildInitialMarketSeed();

} // namespace bbg::market
