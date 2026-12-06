#pragma once

#include "core/format_utils.h"

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <type_traits>
#include <variant>
#include <vector>

namespace bbg {

enum class OrderSide : std::uint8_t {
    Buy = 0,
    Sell = 1,
};

enum class OrderType : std::uint8_t {
    Market = 0,
    Limit = 1,
};

enum class OrderStatus : std::uint8_t {
    Filled = 0,
    Rejected = 1,
};

enum class OrderError : std::uint8_t {
    InvalidQuantity = 0,
    InvalidLimitPrice = 1,
    InsufficientPosition = 2,
};

[[nodiscard]] constexpr std::string_view ToString(OrderSide side) noexcept {
    return (side == OrderSide::Buy) ? "BUY" : "SELL";
}

[[nodiscard]] constexpr std::string_view ToString(OrderType type) noexcept {
    return (type == OrderType::Market) ? "MKT" : "LMT";
}

[[nodiscard]] constexpr std::string_view ToString(OrderStatus status) noexcept {
    return (status == OrderStatus::Filled) ? "FILLED" : "REJECTED";
}

[[nodiscard]] constexpr std::string_view ToString(OrderError err) noexcept {
    switch (err) {
    case OrderError::InvalidQuantity:
        return "Order quantity must be positive";
    case OrderError::InvalidLimitPrice:
        return "Limit order requires a positive limit price";
    case OrderError::InsufficientPosition:
        return "Insufficient position for sell order";
    }
    return "Unknown order error";
}

// Overloaded visitor helper for exhaustive std::visit pattern matching.
template <class... Ts>
struct Overloaded : Ts... {
    using Ts::operator()...;
};

struct UsswRateTick {
    int row_index = 0;
    double delta = 0.0;
};

struct IndexPriceTick {
    int index = 0;
    double delta = 0.0;
};

struct EquityQuoteTick {
    int equity_index = 0;
    double delta = 0.0;
    double abs_price = 0.0;
};

struct FxRateTick {
    int currency_index = 1;
    double delta = 0.0;
};

using TickEvent = std::variant<UsswRateTick, IndexPriceTick, EquityQuoteTick, FxRateTick>;
static_assert(std::is_trivially_copyable_v<TickEvent>, "TickEvent must be trivially copyable");

struct RatePair {
    double value = 0.0;
    double change = 0.0;
    bool has_value = true;
    bool has_change = true;
    int flash_dir = 0;
    float flash_timer = 0.0f;
    std::array<char, 24> cached_val{};
    std::array<char, 24> cached_chg{};

    void RefreshCache(int val_dec, int chg_dec) noexcept {
        if (has_value) {
            (void)FormatFixed(cached_val.data(), cached_val.size(), value, val_dec, false);
        } else {
            cached_val[0] = '\0';
        }
        if (has_change) {
            (void)FormatFixed(cached_chg.data(), cached_chg.size(), change, chg_dec, true);
        } else {
            cached_chg[0] = '\0';
        }
    }
};

// Screen 1: USSW (Swaps Markets: United States)
struct USSWTenorRow {
    std::string tenor;
    RatePair gv_ask_chg;
    RatePair swp_govt;
    RatePair swap_mid;
    double fnma = 0.0;
    bool has_fnma = true;
    RatePair fn_gv;
    RatePair fn_sw;
    double fhlmc = 0.0;
    bool has_fhlmc = true;
    RatePair fh_gv;
    RatePair fh_sw;
};

struct IndexBannerItem {
    std::string title;
    std::string symbol;
    std::string region;
    double price = 0.0;
    double change = 0.0;
    double pct_change = 0.0;
    double ytd_pct = 0.0;
    int flash_dir = 0;
    float flash_timer = 0.0f;
};

struct CashMarketItem {
    std::string name;
    double rate = 0.0;
};

struct ActiveFutureItem {
    std::string name;
    std::string quote_str;
    std::string chg_str;
    bool is_positive = true;
};

struct SwaptionRow {
    std::string expiry;
    std::array<double, 6> tenors{};
};

// Screen 2: FA (Financial Analysis)
struct FinancialMetricRow {
    std::string name;
    bool is_sub_margin = false;
    bool is_amber_highlight = false;
    bool has_section_gap_above = false;
    std::array<double, 7> values{};
    std::array<bool, 7> has_val{};
};

// Screen 4: ALLQ (Level 2 Order Book)
struct OrderBookLevel {
    std::string mmid;
    double bid_price = 0.0;
    int bid_size = 0;
    double ask_price = 0.0;
    int ask_size = 0;
};

struct TimeAndSalesTrade {
    std::string time_str;
    double price = 0.0;
    int size = 0;
    std::string venue;
    bool is_up = true;
};

// Screen 7: OMON (Black-Scholes Option Chain)
struct OptionChainRow {
    double strike = 0.0;
    double iv_pct = 24.0;
    double call_bid = 0.0;
    double call_ask = 0.0;
    double call_delta = 0.0;
    double call_gamma = 0.0;
    double call_vega = 0.0;
    double call_theta = 0.0;
    double put_bid = 0.0;
    double put_ask = 0.0;
    double put_delta = 0.0;
    double put_gamma = 0.0;
    double put_vega = 0.0;
    double put_theta = 0.0;
};

// Screen 8: PORT / EMSX
struct PortfolioPosition {
    std::string ticker;
    std::string full_name;
    int quantity = 0;
    double avg_cost = 0.0;
    double current_price = 0.0;
    double day_change = 0.0;
};

struct EMSXOrder {
    int order_id = 0;
    std::string time_str;
    OrderSide side = OrderSide::Buy;
    std::string ticker;
    int quantity = 0;
    OrderType order_type = OrderType::Market;
    double fill_price = 0.0;
    OrderStatus status = OrderStatus::Filled;
};

// Screen 9: IMAP
struct HeatmapTile {
    std::string ticker;
    std::string sector;
    double market_cap_b = 100.0;
    double pct_change = 0.0;
    double last_price = 100.0;
};

// Screen 10: IB Chat
struct IBChatMessage {
    std::string timestamp;
    std::string sender;
    std::string desk;
    std::string text;
    bool is_system_alert = false;
};

struct EquityProfile {
    std::string ticker;
    std::string exchange;
    std::string yellow_key;
    std::string full_name;
    std::string short_name;
    double last_price = 113.56;
    double change = -1.08;
    double bid = 113.55;
    double ask = 113.56;
    std::string bid_ask_size = "3x1";
    std::string last_time = "15:29 d";
    long long volume = 3279449;
    double open_price = 114.99;
    double high_price = 115.51;
    double low_price = 113.42;
    std::string val_traded = "374.721M";
    std::vector<FinancialMetricRow> fa_rows;
    std::vector<double> price_history;
    std::vector<double> ohlc_open;
    std::vector<double> ohlc_high;
    std::vector<double> ohlc_low;
    std::vector<double> ohlc_close;
    std::vector<double> ohlc_volume;
    std::vector<double> sma20;
    std::vector<double> sma50;
    std::vector<double> bb_upper;
    std::vector<double> bb_lower;
    std::vector<double> rsi14;
    std::vector<OrderBookLevel> order_book;
    std::vector<TimeAndSalesTrade> trades;
    std::vector<OptionChainRow> option_chain;
};

struct NewsHeadline {
    int channel_id = 0;
    std::string source;
    std::string time_str;
    std::string category;
    std::string headline;
    std::string body_detail;
};

} // namespace bbg
