#include "market/market_simulator.h"

#include "commands/command_parser.h"
#include "market/market_data_seed.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <random>
#include <utility>

namespace bbg {

MarketSimulator::MarketSimulator(std::unique_ptr<feed::IMarketFeedClient> feed_client,
                                 std::shared_ptr<const IClock> clock,
                                 std::unique_ptr<market::ITickGenerator> tick_generator)
    : clock_(clock ? std::move(clock) : CreateDefaultClock()),
      portfolio_manager_({}, {}, 2500000.0, 48250.0, clock_),
      feed_client_(std::move(feed_client)),
      tick_generator_(tick_generator ? std::move(tick_generator)
                                     : market::CreateDefaultTickGenerator()) {
    auto seed = market::BuildInitialMarketSeed();
    ussw_rows_ = std::move(seed.ussw_rows);
    indices_ = std::move(seed.indices);
    world_indices_ = std::move(seed.world_indices);
    cash_rates_ = std::move(seed.cash_rates);
    futures_ = std::move(seed.futures);
    swaptions_ = std::move(seed.swaptions);
    equities_ = std::move(seed.equities);
    news_ = std::move(seed.news);
    heatmap_tiles_ = std::move(seed.heatmap_tiles);
    ib_messages_ = std::move(seed.ib_messages);
    fx_currencies_ = std::move(seed.fx_currencies);
    fx_matrix_ = seed.fx_matrix;
    portfolio_manager_ = portfolio::PortfolioManager(
        std::move(seed.portfolio), std::move(seed.orders), 2500000.0, 48250.0, clock_);

    // Observer Pattern: decouple EMSX order execution from IB Chat notifications
    portfolio_manager_.SetOrderExecutedCallback([this](const EMSXOrder& order) {
        const std::string_view side_sv = ToString(order.side);
        const std::string_view type_sv = ToString(order.order_type);
        std::array<char, 160> alert_msg{};
        std::snprintf(alert_msg.data(), alert_msg.size(),
                      "*EMSX EXECUTION: %.*s %d %s @ $%.2f (%.*s) - Order #%d FILLED",
                      static_cast<int>(side_sv.size()), side_sv.data(), order.quantity,
                      order.ticker.c_str(), order.fill_price, static_cast<int>(type_sv.size()),
                      type_sv.data(), order.order_id);
        PostIBMessage("EMSX ROUTER", alert_msg.data(), true);
    });

    active_equity_idx_ = 0;
    RefreshAllCaches();

#if defined(__EMSCRIPTEN__)
    last_web_feed_status_ = "WASM LIVE SIM (WEBGL2)";
#else
    worker_thread_ = std::jthread([this](const std::stop_token& stoken) { WorkerLoop(stoken); });
#endif
}

void MarketSimulator::RefreshAllCaches() noexcept {
    for (auto& r : ussw_rows_) {
        r.gv_ask_chg.RefreshCache(3, 3);
        r.swp_govt.RefreshCache(2, 2);
        r.swap_mid.RefreshCache(3, 3);
        r.fn_gv.RefreshCache(1, 1);
        r.fn_sw.RefreshCache(1, 1);
        r.fh_gv.RefreshCache(1, 1);
        r.fh_sw.RefreshCache(1, 1);
    }
}

std::string MarketSimulator::GetFeedStatus() const {
    std::scoped_lock lk(status_mutex_);
    return last_web_feed_status_;
}

void MarketSimulator::RecomputeBlackScholesChain(EquityProfile& eq, double days_to_expiry,
                                                 double risk_free_rate) {
    market::RecomputeBlackScholesChain(eq, days_to_expiry, risk_free_rate);
}

void MarketSimulator::SetActiveEquityIndex(int idx) noexcept {
    if (idx >= 0 && std::cmp_less(idx, equities_.size())) {
        if (active_equity_idx_ != idx) {
            active_equity_idx_ = idx;
            ++revision_;
        }
    }
}

bool MarketSimulator::SelectEquityByTicker(std::string_view cmd) noexcept {
    for (std::size_t i = 0; i < equities_.size(); ++i) {
        if (commands::ContainsCaseInsensitive(cmd, equities_[i].ticker)) {
            if (std::cmp_not_equal(active_equity_idx_, i)) {
                active_equity_idx_ = static_cast<int>(i);
                ++revision_;
            }
            return true;
        }
    }
    return false;
}

std::expected<EMSXOrder, OrderError> MarketSimulator::SubmitEMSXOrder(OrderSide side, int qty,
                                                                      OrderType type,
                                                                      double limit_px) {
    auto res = portfolio_manager_.SubmitOrder(GetActiveEquity(), side, qty, type, limit_px);
    if (res.has_value()) {
        ++revision_;
    }
    return res;
}

void MarketSimulator::PostIBMessage(std::string_view sender, std::string_view text, bool is_alert) {
    ib_messages_.push_back({clock_->FormatTimeHMS(), std::string(sender),
                            is_alert ? "EMSX / ALRT" : "TRADER DESK", std::string(text), is_alert});
    ++revision_;
}

void MarketSimulator::EmitSimulatedTickBatch() noexcept {
    if (!tick_generator_) {
        return;
    }
    for (const auto& ev : tick_generator_->NextBatch()) {
        (void)tick_queue_.Push(ev);
    }
}

#if !defined(__EMSCRIPTEN__)
void MarketSimulator::PollLiveWebQuotes() {
    if (!feed_client_) {
        return;
    }
    const auto result = feed_client_->FetchBtcUsdSpot();
    if (result.has_value()) {
        const double live_btc = result.value();
        (void)tick_queue_.Push(EquityQuoteTick{5, 0.0, live_btc});
        std::scoped_lock lk(status_mutex_);
        std::array<char, 64> sbuf{};
        std::snprintf(sbuf.data(), sbuf.size(), "LIVE HTTPS FEED (BTC $%.2f)", live_btc);
        last_web_feed_status_ = sbuf.data();
    }
}

void MarketSimulator::WorkerLoop(const std::stop_token& stoken) {
    int cycle = 0;
    std::unique_lock<std::mutex> sleep_lock(worker_sleep_mutex_);
    while (!stoken.stop_requested()) {
        worker_sleep_cv_.wait_for(sleep_lock, stoken, std::chrono::milliseconds(350),
                                  [] { return false; });
        if (stoken.stop_requested()) {
            break;
        }
        if (!live_ticks_enabled_.load(std::memory_order_relaxed)) {
            continue;
        }

        EmitSimulatedTickBatch();

        ++cycle;
        if (cycle % 10 == 1 && live_web_api_enabled_.load(std::memory_order_relaxed)) {
            sleep_lock.unlock();
            PollLiveWebQuotes();
            sleep_lock.lock();
        }
    }
}
#endif

bool MarketSimulator::UpdateUIState(float dt) {
    bool any_visual_change = false;

#if defined(__EMSCRIPTEN__)
    if (live_ticks_enabled_.load(std::memory_order_relaxed)) {
        wasm_tick_accum_s_ += dt;
        if (wasm_tick_accum_s_ >= 0.35f) {
            wasm_tick_accum_s_ = 0.0f;
            EmitSimulatedTickBatch();
        }
    }
#endif

    for (auto& row : ussw_rows_) {
        auto decay = [&](RatePair& rp) {
            if (rp.flash_timer > 0.0f) {
                rp.flash_timer = std::max(0.0f, rp.flash_timer - dt);
                if (rp.flash_timer == 0.0f) {
                    rp.flash_dir = 0;
                }
                any_visual_change = true;
            }
        };
        decay(row.gv_ask_chg);
        decay(row.swp_govt);
        decay(row.swap_mid);
        decay(row.fn_gv);
        decay(row.fn_sw);
        decay(row.fh_gv);
        decay(row.fh_sw);
    }
    for (auto& idx : indices_) {
        if (idx.flash_timer > 0.0f) {
            idx.flash_timer = std::max(0.0f, idx.flash_timer - dt);
            if (idx.flash_timer == 0.0f) {
                idx.flash_dir = 0;
            }
            any_visual_change = true;
        }
    }

    TickEvent ev{};
    while (tick_queue_.Pop(ev)) {
        any_visual_change = true;
        ++revision_;
        total_ticks_processed_.fetch_add(1, std::memory_order_relaxed);

        std::visit(
            Overloaded{
                [&](const UsswRateTick& tick) {
                    if (tick.row_index >= 0 && std::cmp_less(tick.row_index, ussw_rows_.size())) {
                        auto& rp = ussw_rows_[static_cast<std::size_t>(tick.row_index)].swap_mid;
                        rp.value += tick.delta;
                        rp.change += tick.delta;
                        rp.flash_dir = (tick.delta >= 0.0 ? 1 : -1);
                        rp.flash_timer = 0.50f;
                        rp.RefreshCache(3, 3);
                    }
                },
                [&](const IndexPriceTick& tick) {
                    if (tick.index >= 0 && std::cmp_less(tick.index, indices_.size())) {
                        const auto idx_u = static_cast<std::size_t>(tick.index);
                        auto& idx = indices_[idx_u];
                        idx.price += tick.delta;
                        idx.change += tick.delta;
                        idx.flash_dir = (tick.delta >= 0.0 ? 1 : -1);
                        idx.flash_timer = 0.50f;
                        if (idx_u < world_indices_.size()) {
                            world_indices_[idx_u].price = idx.price;
                            world_indices_[idx_u].change = idx.change;
                        }
                    }
                },
                [&](const EquityQuoteTick& tick) {
                    if (tick.equity_index < 0 || !std::cmp_less(tick.equity_index, equities_.size())) {
                        return;
                    }
                    auto& eq = equities_[static_cast<std::size_t>(tick.equity_index)];
                    double delta = tick.delta;
                    if (tick.abs_price > 0.0) {
                        delta = tick.abs_price - eq.last_price;
                        eq.last_price = tick.abs_price;
                    } else {
                        eq.last_price += delta;
                    }
                    eq.change += delta;
                    eq.bid = eq.last_price - 0.01;
                    eq.ask = eq.last_price + 0.01;
                    eq.volume += 100;
                    if (!eq.price_history.empty()) {
                        eq.price_history.back() = eq.last_price;
                        eq.ohlc_close.back() = eq.last_price;
                        eq.ohlc_high.back() = std::max(eq.ohlc_high.back(), eq.last_price);
                        eq.ohlc_low.back() = std::min(eq.ohlc_low.back(), eq.last_price);
                    }
                    for (std::size_t b = 0; b < eq.order_book.size(); ++b) {
                        const double step = static_cast<double>(b) * 0.01;
                        eq.order_book[b].bid_price = eq.bid - step;
                        eq.order_book[b].ask_price = eq.ask + step;
                    }
                    portfolio_manager_.OnEquityPriceUpdated(eq.ticker, eq.last_price, eq.change);
                    for (auto& tile : heatmap_tiles_) {
                        if (tile.ticker == eq.ticker) {
                            tile.last_price = eq.last_price;
                        }
                    }
                },
                [&](const FxRateTick& tick) {
                    if (tick.currency_index >= 1 && tick.currency_index < 8) {
                        const auto fx_u = static_cast<std::size_t>(tick.currency_index);
                        fx_matrix_[0][fx_u] *= (1.0 + tick.delta);
                        for (std::size_t r = 0; r < 8; ++r) {
                            for (std::size_t c = 0; c < 8; ++c) {
                                fx_matrix_[r][c] = fx_matrix_[0][c] / fx_matrix_[0][r];
                            }
                        }
                    }
                },
            },
            ev);
    }

    return any_visual_change;
}

} // namespace bbg
