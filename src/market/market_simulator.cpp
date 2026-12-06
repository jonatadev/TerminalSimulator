#include "market/market_simulator.h"

#include "commands/command_parser.h"
#include "core/time_utils.h"
#include "market/market_data_seed.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <random>

namespace bbg {

MarketSimulator::MarketSimulator(std::unique_ptr<feed::IMarketFeedClient> feed_client)
    : feed_client_(std::move(feed_client)) {
    auto seed = market::BuildInitialMarketSeed();
    ussw_rows_ = std::move(seed.ussw_rows);
    indices_ = std::move(seed.indices);
    world_indices_ = std::move(seed.world_indices);
    cash_rates_ = std::move(seed.cash_rates);
    futures_ = std::move(seed.futures);
    swaptions_ = std::move(seed.swaptions);
    equities_ = std::move(seed.equities);
    news_ = std::move(seed.news);
    portfolio_ = std::move(seed.portfolio);
    orders_ = std::move(seed.orders);
    heatmap_tiles_ = std::move(seed.heatmap_tiles);
    ib_messages_ = std::move(seed.ib_messages);
    fx_currencies_ = std::move(seed.fx_currencies);
    fx_matrix_ = seed.fx_matrix;
    active_equity_idx_ = 0;

    RefreshAllCaches();

#if defined(__EMSCRIPTEN__)
    last_web_feed_status_ = "WASM LIVE SIM (WEBGL2)";
#else
    worker_thread_ = std::jthread([this](std::stop_token stoken) { WorkerLoop(stoken); });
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
    std::lock_guard<std::mutex> lk(status_mutex_);
    return last_web_feed_status_;
}

void MarketSimulator::RecomputeBlackScholesChain(EquityProfile& eq, double days_to_expiry,
                                                 double risk_free_rate) {
    market::RecomputeBlackScholesChain(eq, days_to_expiry, risk_free_rate);
}

void MarketSimulator::SetActiveEquityIndex(int idx) noexcept {
    if (idx >= 0 && idx < static_cast<int>(equities_.size())) {
        if (active_equity_idx_ != idx) {
            active_equity_idx_ = idx;
            ++revision_;
        }
    }
}

bool MarketSimulator::SelectEquityByTicker(std::string_view cmd) noexcept {
    for (std::size_t i = 0; i < equities_.size(); ++i) {
        if (commands::ContainsCaseInsensitive(cmd, equities_[i].ticker)) {
            if (active_equity_idx_ != static_cast<int>(i)) {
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
    if (qty <= 0) {
        return std::unexpected(OrderError::InvalidQuantity);
    }
    if (type == OrderType::Limit && limit_px <= 0.0) {
        return std::unexpected(OrderError::InvalidLimitPrice);
    }

    const auto& eq = GetActiveEquity();
    const double fill_px =
        (type == OrderType::Limit) ? limit_px : (side == OrderSide::Buy ? eq.ask : eq.bid);

    char tbuf[16]{};
    const std::string_view time_sv = FormatLocalTimeHMS(tbuf, sizeof(tbuf));

    const int next_id = orders_.empty() ? 1001 : (orders_.back().order_id + 1);
    EMSXOrder order{next_id, std::string(time_sv), side, eq.ticker, qty, type, fill_px,
                    OrderStatus::Filled};
    orders_.push_back(order);

    const double notional = fill_px * static_cast<double>(qty);
    if (side == OrderSide::Buy) {
        cash_balance_usd_ -= notional;
    } else {
        cash_balance_usd_ += notional;
    }

    bool found = false;
    for (auto& pos : portfolio_) {
        if (pos.ticker == eq.ticker) {
            found = true;
            if (side == OrderSide::Buy) {
                const double total_cost =
                    pos.avg_cost * static_cast<double>(pos.quantity) + fill_px * qty;
                pos.quantity += qty;
                pos.avg_cost = (pos.quantity > 0) ? (total_cost / pos.quantity) : fill_px;
            } else {
                realized_pnl_usd_ += (fill_px - pos.avg_cost) * static_cast<double>(qty);
                pos.quantity -= qty;
            }
            pos.current_price = eq.last_price;
            break;
        }
    }
    if (!found && side == OrderSide::Buy) {
        portfolio_.push_back({eq.ticker, eq.short_name, qty, fill_px, eq.last_price, eq.change});
    }

    const std::string_view side_sv = ToString(side);
    const std::string_view type_sv = ToString(type);
    char alert_msg[160]{};
    std::snprintf(alert_msg, sizeof(alert_msg),
                  "*EMSX EXECUTION: %.*s %d %s @ $%.2f (%.*s) — Order #%d FILLED",
                  static_cast<int>(side_sv.size()), side_sv.data(), qty, eq.ticker.c_str(), fill_px,
                  static_cast<int>(type_sv.size()), type_sv.data(), next_id);
    PostIBMessage("EMSX ROUTER", alert_msg, true);
    ++revision_;
    return order;
}

void MarketSimulator::PostIBMessage(std::string_view sender, std::string_view text, bool is_alert) {
    char tbuf[16]{};
    const std::string_view time_sv = FormatLocalTimeHMS(tbuf, sizeof(tbuf));
    ib_messages_.push_back({std::string(time_sv), std::string(sender),
                            is_alert ? "EMSX / ALRT" : "TRADER DESK", std::string(text), is_alert});
    ++revision_;
}

void MarketSimulator::EmitSimulatedTickBatch(std::mt19937& rng) noexcept {
    std::uniform_int_distribution<int> row_dist(0, 6);
    std::uniform_int_distribution<int> idx_dist(0, 3);
    std::uniform_int_distribution<int> eq_dist(0, 5);
    std::uniform_int_distribution<int> fx_dist(1, 7);
    std::uniform_int_distribution<int> dir_dist(0, 1);

    const int r = row_dist(rng);
    const double delta = (dir_dist(rng) == 1) ? 0.001 : -0.001;
    (void)tick_queue_.Push({TickEvent::Type::UsswRate, r, delta, 0.0});

    const int i = idx_dist(rng);
    const double idx_delta = (dir_dist(rng) == 1) ? 0.25 : -0.25;
    (void)tick_queue_.Push({TickEvent::Type::IndexPrice, i, idx_delta, 0.0});

    const int e = eq_dist(rng);
    const double eq_delta = (dir_dist(rng) == 1) ? 0.01 : -0.01;
    (void)tick_queue_.Push({TickEvent::Type::EquityQuote, e, eq_delta, 0.0});

    const int fx_i = fx_dist(rng);
    const double fx_delta = (dir_dist(rng) == 1) ? 0.0003 : -0.0003;
    (void)tick_queue_.Push({TickEvent::Type::FxRate, fx_i, fx_delta, 0.0});
}

#if !defined(__EMSCRIPTEN__)
void MarketSimulator::PollLiveWebQuotes() {
    if (!feed_client_) {
        return;
    }
    const auto result = feed_client_->FetchBtcUsdSpot();
    if (result.has_value()) {
        const double live_btc = result.value();
        (void)tick_queue_.Push({TickEvent::Type::EquityQuote, 5, 0.0, live_btc});
        std::lock_guard<std::mutex> lk(status_mutex_);
        char sbuf[64]{};
        std::snprintf(sbuf, sizeof(sbuf), "LIVE HTTPS FEED (BTC $%.2f)", live_btc);
        last_web_feed_status_ = sbuf;
    }
}

void MarketSimulator::WorkerLoop(std::stop_token stoken) {
    std::mt19937 rng(42);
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

        EmitSimulatedTickBatch(rng);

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
            EmitSimulatedTickBatch(wasm_rng_);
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

        if (ev.type == TickEvent::Type::UsswRate && ev.index >= 0 &&
            ev.index < static_cast<int>(ussw_rows_.size())) {
            auto& rp = ussw_rows_[static_cast<std::size_t>(ev.index)].swap_mid;
            rp.value += ev.delta;
            rp.change += ev.delta;
            rp.flash_dir = (ev.delta >= 0.0 ? 1 : -1);
            rp.flash_timer = 0.50f;
            rp.RefreshCache(3, 3);
        } else if (ev.type == TickEvent::Type::IndexPrice && ev.index >= 0 &&
                   ev.index < static_cast<int>(indices_.size())) {
            const auto idx_u = static_cast<std::size_t>(ev.index);
            auto& idx = indices_[idx_u];
            idx.price += ev.delta;
            idx.change += ev.delta;
            idx.flash_dir = (ev.delta >= 0.0 ? 1 : -1);
            idx.flash_timer = 0.50f;
            if (idx_u < world_indices_.size()) {
                world_indices_[idx_u].price = idx.price;
                world_indices_[idx_u].change = idx.change;
            }
        } else if (ev.type == TickEvent::Type::EquityQuote && ev.index >= 0 &&
                   ev.index < static_cast<int>(equities_.size())) {
            auto& eq = equities_[static_cast<std::size_t>(ev.index)];
            double delta = ev.delta;
            if (ev.abs_price > 0.0) {
                delta = ev.abs_price - eq.last_price;
                eq.last_price = ev.abs_price;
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
            for (auto& pos : portfolio_) {
                if (pos.ticker == eq.ticker) {
                    pos.current_price = eq.last_price;
                    pos.day_change = eq.change;
                }
            }
            for (auto& tile : heatmap_tiles_) {
                if (tile.ticker == eq.ticker) {
                    tile.last_price = eq.last_price;
                }
            }
        } else if (ev.type == TickEvent::Type::FxRate && ev.index >= 1 && ev.index < 8) {
            const auto fx_u = static_cast<std::size_t>(ev.index);
            fx_matrix_[0][fx_u] *= (1.0 + ev.delta);
            for (std::size_t r = 0; r < 8; ++r) {
                for (std::size_t c = 0; c < 8; ++c) {
                    fx_matrix_[r][c] = fx_matrix_[0][c] / fx_matrix_[0][r];
                }
            }
        }
    }

    return any_visual_change;
}

} // namespace bbg
