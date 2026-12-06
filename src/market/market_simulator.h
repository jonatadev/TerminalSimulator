#pragma once

#include "core/market_types.h"
#include "core/spsc_ring_buffer.h"
#include "feed/market_feed_client.h"

#include <array>
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <expected>
#include <memory>
#include <mutex>
#include <random>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace bbg {

class MarketSimulator {
public:
    explicit MarketSimulator(
        std::unique_ptr<feed::IMarketFeedClient> feed_client = feed::CreateDefaultFeedClient());
    ~MarketSimulator() = default;

    MarketSimulator(const MarketSimulator&) = delete;
    MarketSimulator& operator=(const MarketSimulator&) = delete;
    MarketSimulator(MarketSimulator&&) = delete;
    MarketSimulator& operator=(MarketSimulator&&) = delete;

    [[nodiscard]] bool UpdateUIState(float dt);

    [[nodiscard]] const EquityProfile& GetActiveEquity() const noexcept {
        return equities_[static_cast<std::size_t>(active_equity_idx_)];
    }
    [[nodiscard]] EquityProfile& GetActiveEquityMut() noexcept {
        return equities_[static_cast<std::size_t>(active_equity_idx_)];
    }
    [[nodiscard]] bool SelectEquityByTicker(std::string_view ticker_cmd) noexcept;

    [[nodiscard]] const std::vector<USSWTenorRow>& GetUSSWRows() const noexcept { return ussw_rows_; }
    [[nodiscard]] const std::vector<IndexBannerItem>& GetIndices() const noexcept { return indices_; }
    [[nodiscard]] const std::vector<IndexBannerItem>& GetWorldIndices() const noexcept {
        return world_indices_;
    }
    [[nodiscard]] const std::vector<CashMarketItem>& GetCashRates() const noexcept {
        return cash_rates_;
    }
    [[nodiscard]] const std::vector<ActiveFutureItem>& GetFutures() const noexcept { return futures_; }
    [[nodiscard]] const std::vector<SwaptionRow>& GetSwaptions() const noexcept { return swaptions_; }
    [[nodiscard]] const std::vector<NewsHeadline>& GetNews() const noexcept { return news_; }
    [[nodiscard]] const std::vector<EquityProfile>& GetAllEquities() const noexcept { return equities_; }
    [[nodiscard]] const std::vector<PortfolioPosition>& GetPortfolio() const noexcept {
        return portfolio_;
    }
    [[nodiscard]] const std::vector<EMSXOrder>& GetOrders() const noexcept { return orders_; }
    [[nodiscard]] const std::vector<HeatmapTile>& GetHeatmapTiles() const noexcept {
        return heatmap_tiles_;
    }
    [[nodiscard]] const std::vector<IBChatMessage>& GetIBMessages() const noexcept {
        return ib_messages_;
    }
    [[nodiscard]] const std::array<std::array<double, 8>, 8>& GetFXMatrix() const noexcept {
        return fx_matrix_;
    }
    [[nodiscard]] const std::array<std::string, 8>& GetFXCurrencies() const noexcept {
        return fx_currencies_;
    }

    [[nodiscard]] std::expected<EMSXOrder, OrderError> SubmitEMSXOrder(OrderSide side, int qty,
                                                                       OrderType type,
                                                                       double limit_px);

    void PostIBMessage(std::string_view sender, std::string_view text, bool is_alert = false);
    void RecomputeBlackScholesChain(EquityProfile& eq, double days_to_expiry, double risk_free_rate);

    [[nodiscard]] int GetActiveEquityIndex() const noexcept { return active_equity_idx_; }
    void SetActiveEquityIndex(int idx) noexcept;

    void RefreshAllCaches() noexcept;
    [[nodiscard]] std::string GetFeedStatus() const;

    [[nodiscard]] std::uint64_t Revision() const noexcept { return revision_; }

    [[nodiscard]] bool IsLiveTicksEnabled() const noexcept {
        return live_ticks_enabled_.load(std::memory_order_relaxed);
    }
    void SetLiveTicksEnabled(bool enabled) noexcept {
        live_ticks_enabled_.store(enabled, std::memory_order_relaxed);
    }

    [[nodiscard]] bool IsLiveWebApiEnabled() const noexcept {
        return live_web_api_enabled_.load(std::memory_order_relaxed);
    }
    void SetLiveWebApiEnabled(bool enabled) noexcept {
        live_web_api_enabled_.store(enabled, std::memory_order_relaxed);
    }

    [[nodiscard]] long long TotalTicksProcessed() const noexcept {
        return total_ticks_processed_.load(std::memory_order_relaxed);
    }

    [[nodiscard]] double CashBalanceUsd() const noexcept { return cash_balance_usd_; }
    [[nodiscard]] double RealizedPnlUsd() const noexcept { return realized_pnl_usd_; }

private:
    void EmitSimulatedTickBatch(std::mt19937& rng) noexcept;
#if !defined(__EMSCRIPTEN__)
    void WorkerLoop(const std::stop_token& stoken);
    void PollLiveWebQuotes();
#endif

    std::vector<USSWTenorRow> ussw_rows_;
    std::vector<IndexBannerItem> indices_;
    std::vector<IndexBannerItem> world_indices_;
    std::vector<CashMarketItem> cash_rates_;
    std::vector<ActiveFutureItem> futures_;
    std::vector<SwaptionRow> swaptions_;
    std::vector<EquityProfile> equities_;
    std::vector<NewsHeadline> news_;
    std::vector<PortfolioPosition> portfolio_;
    std::vector<EMSXOrder> orders_;
    std::vector<HeatmapTile> heatmap_tiles_;
    std::vector<IBChatMessage> ib_messages_;
    std::array<std::string, 8> fx_currencies_;
    std::array<std::array<double, 8>, 8> fx_matrix_{};

    int active_equity_idx_ = 0;
    std::uint64_t revision_ = 1;
    double cash_balance_usd_ = 2500000.0;
    double realized_pnl_usd_ = 48250.0;

    std::atomic<bool> live_ticks_enabled_{true};
    std::atomic<bool> live_web_api_enabled_{true};
    std::atomic<long long> total_ticks_processed_{0};

    std::unique_ptr<feed::IMarketFeedClient> feed_client_;
    SPSCRingBuffer<TickEvent, 1024> tick_queue_;
    mutable std::mutex status_mutex_;
    std::string last_web_feed_status_ = "SIM + LIVE REST READY";
#if defined(__EMSCRIPTEN__)
    std::mt19937 wasm_rng_{42};
    float wasm_tick_accum_s_ = 0.0f;
#else
    std::mutex worker_sleep_mutex_;
    std::condition_variable_any worker_sleep_cv_;
    std::jthread worker_thread_;
#endif
};

} // namespace bbg
