#pragma once
#include "market/market_simulator.h"
#include <string>
#include <string_view>
#include <vector>

enum class ScreenMode {
    USSW_SWAPS = 0,       // F1: Swaps Markets: United States (USSW <GO>)
    FA_FINANCIALS = 1,    // F2: Financial Analysis (FA <GO>) + News Ticker
    GP_CHART_CURVE = 2,   // F3: Candlesticks OHLC + BB(20,2) + RSI(14) + Volume + Yield Curve (GP <GO>)
    ALLQ_ORDER_BOOK = 3,  // F4: Level 2 Order Book Depth & Time/Sales (ALLQ <GO>)
    WEI_WORLD_INDEX = 4,  // F5: World Equity Indices Monitor (WEI <GO>)
    TOP_NEWS_DESK = 5,    // F6: Real-time Bloomberg News & Intelligence Desk (TOP <GO>)
    OMON_OPTIONS = 6,     // F7: Options Monitor & Black-Scholes Greeks + Vol Smile (OMON <GO>)
    PORT_EMSX_TRADE = 7,  // F8: Portfolio Risk, P&L & EMSX Order Execution Ticket (PORT / EMSX <GO>)
    IMAP_HEATMAP = 8,     // F9: S&P 500 Sector Treemap Heatmap & FXC Cross-Currency Matrix (IMAP / FXC <GO>)
    QUAD_LAUNCHPAD = 9    // F10: 4-Panel (2x2) Institutional Launchpad + Instant Bloomberg Chat (QUAD / IB <GO>)
};

class TerminalApp {
public:
    TerminalApp();

    bool RenderUI(float dt);

private:
    // Shared Top Chrome, Yellow Sector Keys & Command Line with Autocomplete
    void RenderTopSecurityBar();
    void RenderBloombergKeyboardStrip();
    void RenderCommandBar();
    void RenderCommandAutocompletePopup();
    void ExecuteCommand(std::string_view raw_cmd);

    // Export Engine (Real CSV / Excel / HTML Report Generation)
    void ExportCurrentViewToFile(std::string_view format_type);

    // Screen 1: USSW (Swaps Markets: United States)
    void RenderScreenUSSW();
    void RenderUSSWRedHeaderBar();
    void RenderUSSWTopMatrix();
    void RenderUSSWIndexCards();
    void RenderUSSWBottomSection();

    // Screen 2: FA (Financial Analysis)
    void RenderScreenFA();
    void RenderFAQuoteBanner();
    void RenderFARedMenuBar();
    void RenderFASubFilterBar();
    void RenderFATabsBar();
    void RenderFAMainTable();
    void RenderFABottomNewsPanel();
    void RenderFASparklineModal();

    // Screen 3: GP / GC (True OHLC Candlesticks + Bollinger Bands + RSI + Volume + Yield Curve)
    void RenderScreenGP();

    // Screen 4: ALLQ (Level 2 Market Maker Depth + Time & Sales Tape)
    void RenderScreenALLQ();

    // Screen 5: WEI (World Equity Indices Regional Tables)
    void RenderScreenWEI();

    // Screen 6: TOP (Bloomberg Live News & Research Reader)
    void RenderScreenTOP();

    // Screen 7: OMON (Black-Scholes Options Chain, Greeks & Volatility Smile)
    void RenderScreenOMON();

    // Screen 8: PORT & EMSX (Portfolio Analytics, VaR, Sharpe & Live Order Ticket)
    void RenderScreenPORT();

    // Screen 9: IMAP & FXC (Visual Sector Heatmap + 8x8 Cross-Currency Matrix)
    void RenderScreenIMAP();

    // Screen 10: QUAD LAUNCHPAD (2x2 Multi-Panel Trading Desk + IB Chat Dock)
    void RenderScreenQUAD();
    void RenderIBChatDrawer();

    bbg::MarketSimulator sim_;
    ScreenMode current_screen_ = ScreenMode::USSW_SWAPS;

    // Command bar & Autocomplete state
    char command_buf_[256] = "";
    bool focus_command_bar_ = false;
    bool show_autocomplete_ = false;
    bool show_ib_chat_drawer_ = false;
    char ib_input_buf_[256] = "";
    std::string status_message_ = "Ready — Use F1..F10 or type OMON, PORT, EMSX, IMAP, FXC, QUAD, IB";

    // GP Technical Indicator toggles & reusable plot scratch buffer
    bool gp_show_sma_ = true;
    bool gp_show_bollinger_ = true;
    bool gp_show_rsi_ = true;
    std::vector<double> gp_x_axis_cache_;

    // OMON parameters & revision-invalidated option chain cache
    float omon_days_to_expiry_ = 30.0f;
    float omon_risk_free_pct_ = 1.85f;
    std::uint64_t omon_cached_revision_ = 0;
    int omon_cached_equity_idx_ = -1;
    float omon_cached_dte_ = -1.0f;
    float omon_cached_rfr_ = -1.0f;
    std::vector<double> omon_strikes_cache_;
    std::vector<double> omon_ivs_cache_;

    // EMSX Order Ticket state
    int emsx_qty_ = 100;
    int emsx_type_idx_ = 0; // 0 = MKT, 1 = LMT
    double emsx_limit_price_ = 113.50;

    // FA UI interactive states
    int fa_main_tab_ = 0;
    int fa_sub_tab_ = 0;
    int fa_periodicity_ = 0;
    int fa_currency_ = 0;
    float fa_zoom_pct_ = 100.0f;
    int selected_news_idx_ = -1;
    int selected_sparkline_row_ = -1;
    bool show_export_modal_ = false;
    std::string export_modal_title_;
    std::string export_file_path_;
};
