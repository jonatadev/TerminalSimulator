#pragma once
#include <string>
#include <string_view>
#include <vector>
#include <array>
#include <atomic>
#include <thread>
#include <mutex>

// Lock-Free Single-Producer Single-Consumer (SPSC) Ring Buffer in C++20
template <typename T, size_t Capacity>
class SPSCRingBuffer {
public:
    bool Push(const T& item) noexcept {
        const size_t w = write_idx_.load(std::memory_order_relaxed);
        const size_t next_w = (w + 1) % Capacity;
        if (next_w == read_idx_.load(std::memory_order_acquire)) {
            return false; // Full
        }
        buffer_[w] = item;
        write_idx_.store(next_w, std::memory_order_release);
        return true;
    }

    bool Pop(T& item) noexcept {
        const size_t r = read_idx_.load(std::memory_order_relaxed);
        if (r == write_idx_.load(std::memory_order_acquire)) {
            return false; // Empty
        }
        item = buffer_[r];
        read_idx_.store((r + 1) % Capacity, std::memory_order_release);
        return true;
    }

private:
    std::array<T, Capacity> buffer_{};
    alignas(64) std::atomic<size_t> write_idx_{0};
    alignas(64) std::atomic<size_t> read_idx_{0};
};

struct TickEvent {
    enum class Type { USSW_RATE, INDEX_PRICE, EQUITY_QUOTE, FX_RATE } type;
    int index = 0;
    double delta = 0.0;
    double abs_price = 0.0;
};

struct RatePair {
    double value = 0.0;
    double change = 0.0;
    bool has_value = true;
    bool has_change = true;
    int flash_dir = 0;
    float flash_timer = 0.0f;
    char cached_val[24] = "";
    char cached_chg[24] = "";
    void RefreshCache(int val_dec, int chg_dec);
};

// Screen 1: USSW (Swaps Markets: United States)
struct USSWTenorRow {
    std::string tenor;       // 2Y, 3Y, 4Y, 5Y, 7Y, 10Y, 30Y
    RatePair gv_ask_chg;     // GV Ask/Chg
    RatePair swp_govt;       // Swp/Govt
    RatePair swap_mid;       // Swap Mid
    double fnma = 0.0;
    bool has_fnma = true;
    RatePair fn_gv;          // FN/GV
    RatePair fn_sw;          // FN/SW
    double fhlmc = 0.0;
    bool has_fhlmc = true;
    RatePair fh_gv;          // FH/GV
    RatePair fh_sw;          // FH/SW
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
    std::array<double, 6> tenors; // 1Y, 3Y, 5Y, 7Y, 10Y, Cap/Flr
};

// Screen 2: FA (Financial Analysis)
struct FinancialMetricRow {
    std::string name;
    bool is_sub_margin = false;
    bool is_amber_highlight = false;
    bool has_section_gap_above = false;
    std::array<double, 7> values;
    std::array<bool, 7> has_val;
};

// Level 2 Order Book Entry (ALLQ <GO>)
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

// Black-Scholes Option Chain Strike Row (OMON <GO>)
struct OptionChainRow {
    double strike = 0.0;
    double iv_pct = 24.0;
    // Call side
    double call_bid = 0.0;
    double call_ask = 0.0;
    double call_delta = 0.0;
    double call_gamma = 0.0;
    double call_vega = 0.0;
    double call_theta = 0.0;
    // Put side
    double put_bid = 0.0;
    double put_ask = 0.0;
    double put_delta = 0.0;
    double put_gamma = 0.0;
    double put_vega = 0.0;
    double put_theta = 0.0;
};

// Portfolio Position & EMSX Order (PORT / EMSX <GO>)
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
    std::string side;       // "BUY" or "SELL"
    std::string ticker;
    int quantity = 0;
    std::string order_type; // "MKT" or "LMT"
    double fill_price = 0.0;
    std::string status;     // "FILLED"
};

// Market Heatmap Tile (IMAP <GO>)
struct HeatmapTile {
    std::string ticker;
    std::string sector;
    double market_cap_b = 100.0;
    double pct_change = 0.0;
    double last_price = 100.0;
};

// Instant Bloomberg Chat Message (IB <GO>)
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
    std::vector<double> ohlc_open, ohlc_high, ohlc_low, ohlc_close, ohlc_volume;
    std::vector<double> sma20, sma50, bb_upper, bb_lower, rsi14;
    std::vector<OrderBookLevel> order_book;
    std::vector<TimeAndSalesTrade> trades;
    std::vector<OptionChainRow> option_chain;
};

struct NewsHeadline {
    int channel_id;
    std::string source;
    std::string time_str;
    std::string category;
    std::string headline;
    std::string body_detail;
};

class MarketSimulator {
public:
    MarketSimulator();
    ~MarketSimulator() = default;

    // C.21: Rule of Five — non-copyable & non-movable (owns active std::jthread & atomic ring buffer)
    MarketSimulator(const MarketSimulator&) = delete;
    MarketSimulator& operator=(const MarketSimulator&) = delete;
    MarketSimulator(MarketSimulator&&) = delete;
    MarketSimulator& operator=(MarketSimulator&&) = delete;

    bool UpdateUIState(float dt);

    [[nodiscard]] const EquityProfile& GetActiveEquity() const noexcept { return equities_[active_equity_idx_]; }
    [[nodiscard]] EquityProfile& GetActiveEquityMut() noexcept { return equities_[active_equity_idx_]; }
    bool SelectEquityByTicker(std::string_view ticker_cmd);

    [[nodiscard]] const std::vector<USSWTenorRow>& GetUSSWRows() const noexcept { return ussw_rows_; }
    [[nodiscard]] const std::vector<IndexBannerItem>& GetIndices() const noexcept { return indices_; }
    [[nodiscard]] const std::vector<IndexBannerItem>& GetWorldIndices() const noexcept { return world_indices_; }
    [[nodiscard]] const std::vector<CashMarketItem>& GetCashRates() const noexcept { return cash_rates_; }
    [[nodiscard]] const std::vector<ActiveFutureItem>& GetFutures() const noexcept { return futures_; }
    [[nodiscard]] const std::vector<SwaptionRow>& GetSwaptions() const noexcept { return swaptions_; }
    [[nodiscard]] const std::vector<NewsHeadline>& GetNews() const noexcept { return news_; }
    [[nodiscard]] const std::vector<EquityProfile>& GetAllEquities() const noexcept { return equities_; }
    [[nodiscard]] const std::vector<PortfolioPosition>& GetPortfolio() const noexcept { return portfolio_; }
    [[nodiscard]] const std::vector<EMSXOrder>& GetOrders() const noexcept { return orders_; }
    [[nodiscard]] const std::vector<HeatmapTile>& GetHeatmapTiles() const noexcept { return heatmap_tiles_; }
    [[nodiscard]] const std::vector<IBChatMessage>& GetIBMessages() const noexcept { return ib_messages_; }
    [[nodiscard]] const std::array<std::array<double, 8>, 8>& GetFXMatrix() const noexcept { return fx_matrix_; }
    [[nodiscard]] const std::array<std::string, 8>& GetFXCurrencies() const noexcept { return fx_currencies_; }

    void SubmitEMSXOrder(std::string_view side, int qty, std::string_view type, double limit_px);
    void PostIBMessage(std::string_view sender, std::string_view text, bool is_alert = false);
    void RecomputeBlackScholesChain(EquityProfile& eq, double days_to_expiry, double risk_free_rate);

    [[nodiscard]] int GetActiveEquityIndex() const noexcept { return active_equity_idx_; }
    void SetActiveEquityIndex(int idx) noexcept;

    void RefreshAllCaches() noexcept;
    [[nodiscard]] std::string GetFeedStatus() const;

    std::atomic<bool> live_ticks_enabled{true};
    std::atomic<bool> live_web_api_enabled{true};
    std::atomic<long long> total_ticks_processed{0};

    double cash_balance_usd = 2500000.0;
    double realized_pnl_usd = 48250.0;

private:
    void InitUSSWData();
    void InitEquitiesData();
    void InitNewsData();
    void InitPortfolioAndFXData();
    void WorkerLoop(std::stop_token stoken);
    void PollLiveWebQuotes();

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

    SPSCRingBuffer<TickEvent, 1024> tick_queue_;
    std::jthread worker_thread_;
    mutable std::mutex status_mutex_;
    std::string last_web_feed_status_ = "SIM + LIVE REST READY";
};
