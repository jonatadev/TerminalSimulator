#include "portfolio/portfolio_manager.h"

#include <utility>

namespace bbg::portfolio {

PortfolioManager::PortfolioManager(std::vector<PortfolioPosition> initial_positions,
                                   std::vector<EMSXOrder> initial_orders, double initial_cash_usd,
                                   double initial_realized_pnl_usd,
                                   std::shared_ptr<const IClock> clock)
    : positions_(std::move(initial_positions)),
      orders_(std::move(initial_orders)),
      cash_balance_usd_(initial_cash_usd),
      realized_pnl_usd_(initial_realized_pnl_usd),
      clock_(clock ? std::move(clock) : CreateDefaultClock()) {}

void PortfolioManager::SetOrderExecutedCallback(OrderExecutedCallback callback) {
    on_order_executed_ = std::move(callback);
}

std::expected<EMSXOrder, OrderError> PortfolioManager::SubmitOrder(const EquityProfile& eq,
                                                                   OrderSide side, int qty,
                                                                   OrderType type,
                                                                   double limit_px) {
    if (qty <= 0) {
        return std::unexpected(OrderError::InvalidQuantity);
    }
    if (type == OrderType::Limit && limit_px <= 0.0) {
        return std::unexpected(OrderError::InvalidLimitPrice);
    }

    const double fill_px =
        (type == OrderType::Limit) ? limit_px : (side == OrderSide::Buy ? eq.ask : eq.bid);

    const int next_id = orders_.empty() ? 1001 : (orders_.back().order_id + 1);
    EMSXOrder order{next_id, clock_->FormatTimeHMS(), side, eq.ticker, qty, type, fill_px,
                    OrderStatus::Filled};
    orders_.push_back(order);

    const double notional = fill_px * static_cast<double>(qty);
    if (side == OrderSide::Buy) {
        cash_balance_usd_ -= notional;
    } else {
        cash_balance_usd_ += notional;
    }

    bool found = false;
    for (auto& pos : positions_) {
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
        positions_.push_back({eq.ticker, eq.short_name, qty, fill_px, eq.last_price, eq.change});
    }

    if (on_order_executed_) {
        on_order_executed_(order);
    }
    return order;
}

void PortfolioManager::OnEquityPriceUpdated(std::string_view ticker, double last_price,
                                            double day_change) noexcept {
    for (auto& pos : positions_) {
        if (pos.ticker == ticker) {
            pos.current_price = last_price;
            pos.day_change = day_change;
        }
    }
}

PortfolioRiskSnapshot PortfolioManager::ComputeRiskSnapshot() const noexcept {
    PortfolioRiskSnapshot snap{};
    snap.cash_balance = cash_balance_usd_;
    snap.realized_pnl = realized_pnl_usd_;
    for (const auto& pos : positions_) {
        const auto qty = static_cast<double>(pos.quantity);
        snap.total_market_value += pos.current_price * qty;
        snap.total_cost += pos.avg_cost * qty;
        snap.intraday_pnl += pos.day_change * qty;
    }
    snap.unrealized_pnl = snap.total_market_value - snap.total_cost;
    snap.nav = snap.total_market_value + snap.cash_balance;
    snap.var_95_1d = snap.total_market_value * 0.0215; // Parametric 1-Day 95% VaR
    return snap;
}

} // namespace bbg::portfolio
