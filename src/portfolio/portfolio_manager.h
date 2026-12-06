#pragma once

#include "core/clock.h"
#include "core/market_types.h"

#include <expected>
#include <functional>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

namespace bbg::portfolio {

/**
 * @brief Point-in-time institutional portfolio risk and valuation metrics.
 */
struct PortfolioRiskSnapshot {
    double total_market_value = 0.0;
    double total_cost = 0.0;
    double unrealized_pnl = 0.0;
    double intraday_pnl = 0.0;
    double nav = 0.0;
    double var_95_1d = 0.0;
    double cash_balance = 0.0;
    double realized_pnl = 0.0;
};

/**
 * @brief Single-responsibility manager for portfolio holdings, EMSX order accounting, and risk.
 * @thread_safety Owned and mutated exclusively on the UI/consumer thread.
 */
class PortfolioManager {
public:
    using OrderExecutedCallback = std::function<void(const EMSXOrder&)>;

    PortfolioManager(std::vector<PortfolioPosition> initial_positions,
                     std::vector<EMSXOrder> initial_orders, double initial_cash_usd,
                     double initial_realized_pnl_usd,
                     std::shared_ptr<const IClock> clock = CreateDefaultClock());

    void SetOrderExecutedCallback(OrderExecutedCallback callback);

    [[nodiscard]] std::expected<EMSXOrder, OrderError> SubmitOrder(const EquityProfile& eq,
                                                                   OrderSide side, int qty,
                                                                   OrderType type, double limit_px);

    void OnEquityPriceUpdated(std::string_view ticker, double last_price,
                              double day_change) noexcept;

    [[nodiscard]] PortfolioRiskSnapshot ComputeRiskSnapshot() const noexcept;

    [[nodiscard]] std::span<const PortfolioPosition> GetPositions() const noexcept {
        return positions_;
    }
    [[nodiscard]] std::span<const EMSXOrder> GetOrders() const noexcept { return orders_; }
    [[nodiscard]] double CashBalanceUsd() const noexcept { return cash_balance_usd_; }
    [[nodiscard]] double RealizedPnlUsd() const noexcept { return realized_pnl_usd_; }

private:
    std::vector<PortfolioPosition> positions_;
    std::vector<EMSXOrder> orders_;
    double cash_balance_usd_ = 0.0;
    double realized_pnl_usd_ = 0.0;
    std::shared_ptr<const IClock> clock_;
    OrderExecutedCallback on_order_executed_;
};

} // namespace bbg::portfolio
