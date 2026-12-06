#pragma once

#include "core/clock.h"
#include "core/market_types.h"
#include "core/spsc_ring_buffer.h"
#include "feed/market_feed_client.h"
#include "market/tick_generator.h"
#include "portfolio/portfolio_manager.h"

#include <array>
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <expected>
#include <memory>
#include <mutex>
#include <random>
#include <span>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

namespace bbg {

/**
 * @brief Real-time multi-asset market simulator and domain facade for the terminal UI.
 *
 * Composes PortfolioManager (SRP), IClock (DIP), IMarketFeedClient (DIP), and
 * ITickGenerator (Strategy), streaming ticks from a background producer thread (or
 * frame accumulator under WebAssembly) into the UI thread via a lock-free SPSCRingBuffer.
 *
 * @thread_safety Public query/mutation methods are designed to be called from the UI thread;
 *                atomic controls (SetLiveTicksEnabled, SetLiveWebApiEnabled, TotalTicksProcessed)
 *                and GetFeedStatus() are safe to call from any thread.
 */
class MarketSimulator {
public:
    /**
     * @brief Constructs the simulator with injectable feed, clock, and tick-generator strategies.
     */
    explicit MarketSimulator(
        std::unique_ptr<feed::IMarketFeedClient> feed_client = feed::CreateDefaultFeedClient(),
        std::shared_ptr<const IClock> clock = CreateDefaultClock(),
        std::unique_ptr<market::ITickGenerator> tick_generator =
            market::CreateDefaultTickGenerator());
    ~MarketSimulator() = default;

    MarketSimulator(const MarketSimulator&) = delete;
    MarketSimulator& operator=(const MarketSimulator&) = delete;
    MarketSimulator(MarketSimulator&&) = delete;
    MarketSimulator& operator=(MarketSimulator&&) = delete;

    /**
     * @brief Drains queued market ticks into UI state and advances flash timers.
     * @param dt Elapsed frame time in seconds.
     * @return True if any cell flash animation is still active.
     */
    [[nodiscard]] bool UpdateUIState(float dt);

    [[nodiscard]] const EquityProfile& GetActiveEquity() const noexcept {
        return equities_[static_cast<std::size_t>(active_equity_idx_)];
    }
    [[nodiscard]] EquityProfile& GetActiveEquityMut() noexcept {
        return equities_[static_cast<std::size_t>(active_equity_idx_)];
    }
    [[nodiscard]] bool SelectEquityByTicker(std::string_view ticker_cmd) noexcept;

    [[nodiscard]] std::span<const USSWTenorRow> GetUSSWRows() const noexcept { return ussw_rows_; }
    [[nodiscard]] std::span<const IndexBannerItem> GetIndices() const noexcept { return indices_; }
    [[nodiscard]] std::span<const IndexBannerItem> GetWorldIndices() const noexcept {
        return world_indices_;
    }
    [[nodiscard]] std::span<const CashMarketItem> GetCashRates() const noexcept {
        return cash_rates_;
    }
    [[nodiscard]] std::span<const ActiveFutureItem> GetFutures() const noexcept { return futures_; }
    [[nodiscard]] std::span<const SwaptionRow> GetSwaptions() const noexcept { return swaptions_; }
    [[nodiscard]] std::span<const NewsHeadline> GetNews() const noexcept { return news_; }
    [[nodiscard]] std::span<const EquityProfile> GetAllEquities() const noexcept {
        return equities_;
    }
    [[nodiscard]] std::span<const PortfolioPosition> GetPortfolio() const noexcept {
        return portfolio_manager_.GetPositions();
    }
    [[nodiscard]] std::span<const EMSXOrder> GetOrders() const noexcept {
        return portfolio_manager_.GetOrders();
    }
    [[nodiscard]] std::span<const HeatmapTile> GetHeatmapTiles() const noexcept {
        return heatmap_tiles_;
    }
    [[nodiscard]] std::span<const IBChatMessage> GetIBMessages() const noexcept {
        return ib_messages_;
    }
    [[nodiscard]] const std::array<std::array<double, 8>, 8>& GetFXMatrix() const noexcept {
        return fx_matrix_;
    }
    [[nodiscard]] const std::array<std::string, 8>& GetFXCurrencies() const noexcept {
        return fx_currencies_;
    }

    /**
     * @brief Validates and executes an EMSX order against the composed PortfolioManager.
     * @param side Buy or Sell direction.
     * @param qty Positive share quantity.
     * @param type Market or Limit order type.
     * @param limit_px Positive limit price (used when type == OrderType::Limit).
     * @return Executed EMSXOrder record on success, or typed OrderError on validation/cash failure.
     */
    [[nodiscard]] std::expected<EMSXOrder, OrderError> SubmitEMSXOrder(OrderSide side, int qty,
                                                                       OrderType type,
                                                                       double limit_px);

    /**
     * @brief Computes portfolio NAV, unrealized/realized P&L, and parametric 95% 1-day VaR.
     */
    [[nodiscard]] portfolio::PortfolioRiskSnapshot ComputePortfolioRisk() const noexcept {
        return portfolio_manager_.ComputeRiskSnapshot();
    }

    void PostIBMessage(std::string_view sender, std::string_view text, bool is_alert = false);
    void RecomputeBlackScholesChain(EquityProfile& eq, double days_to_expiry,
                                    double risk_free_rate);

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

    [[nodiscard]] double CashBalanceUsd() const noexcept {
        return portfolio_manager_.CashBalanceUsd();
    }
    [[nodiscard]] double RealizedPnlUsd() const noexcept {
        return portfolio_manager_.RealizedPnlUsd();
    }

private:
    void EmitSimulatedTickBatch() noexcept;
#if !defined(__EMSCRIPTEN__)
    void WorkerLoop(const std::stop_token& stoken);
    void PollLiveWebQuotes();
#endif

    std::shared_ptr<const IClock> clock_;
    std::vector<USSWTenorRow> ussw_rows_;
    std::vector<IndexBannerItem> indices_;
    std::vector<IndexBannerItem> world_indices_;
    std::vector<CashMarketItem> cash_rates_;
    std::vector<ActiveFutureItem> futures_;
    std::vector<SwaptionRow> swaptions_;
    std::vector<EquityProfile> equities_;
    std::vector<NewsHeadline> news_;
    std::vector<HeatmapTile> heatmap_tiles_;
    std::vector<IBChatMessage> ib_messages_;
    std::array<std::string, 8> fx_currencies_;
    std::array<std::array<double, 8>, 8> fx_matrix_{};
    portfolio::PortfolioManager portfolio_manager_;

    int active_equity_idx_ = 0;
    std::uint64_t revision_ = 1;

    std::atomic<bool> live_ticks_enabled_{true};
    std::atomic<bool> live_web_api_enabled_{true};
    std::atomic<long long> total_ticks_processed_{0};

    std::unique_ptr<feed::IMarketFeedClient> feed_client_;
    std::unique_ptr<market::ITickGenerator> tick_generator_;
    SPSCRingBuffer<TickEvent, 1024> tick_queue_;
    mutable std::mutex status_mutex_;
    std::string last_web_feed_status_ = "SIM + LIVE REST READY";
#if defined(__EMSCRIPTEN__)
    float wasm_tick_accum_s_ = 0.0f;
#else
    std::mutex worker_sleep_mutex_;
    std::condition_variable_any worker_sleep_cv_;
    std::jthread worker_thread_;
#endif
};

} // namespace bbg
