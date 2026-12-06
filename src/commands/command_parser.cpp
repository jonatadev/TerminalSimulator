#include "commands/command_parser.h"

#include <array>

namespace bbg::commands {

namespace {

[[nodiscard]] constexpr char ToUpperAscii(char ch) noexcept {
    if (ch >= 'a' && ch <= 'z') {
        return static_cast<char>(ch - ('a' - 'A'));
    }
    return ch;
}

inline constexpr std::array<CommandSuggestion, 17> kCommandCatalog = {{
    {"USSW", "FUNCTION", "Swaps Markets: United States (Rates, Spreads, Futures, Swaptions)"},
    {"FA", "FUNCTION", "Financial Analysis (Key Stats, I/S, B/S, C/F, Multiples)"},
    {"GP", "FUNCTION", "Price Candlesticks (OHLC + Bollinger Bands + RSI 14 + Yield Curve)"},
    {"ALLQ", "FUNCTION", "All Quotes — Level 2 Market Maker Depth & Time/Sales"},
    {"WEI", "FUNCTION", "World Equity Indices Monitor (Americas, EMEA, APAC)"},
    {"TOP", "FUNCTION", "Top Bloomberg News & Intelligence Research Desk"},
    {"OMON", "FUNCTION", "Options Monitor — Real-Time Black-Scholes Greeks & Vol Smile"},
    {"PORT", "FUNCTION", "Portfolio Risk Analytics (P&L, VaR 95%, Sharpe) & EMSX Order Ticket"},
    {"EMSX", "FUNCTION", "Execution Management System — Live Buy/Sell Order Entry"},
    {"IMAP", "FUNCTION", "Intraday S&P 500 Sector Heatmap & Cross-Currency FXC Matrix"},
    {"FXC", "FUNCTION", "Cross-Currency 8x8 Live Spot FX Rates Matrix"},
    {"QUAD", "FUNCTION", "4-Panel (2x2) Multi-Screen Trading Launchpad"},
    {"IB", "FUNCTION", "Instant Bloomberg Trader Chat & Block Trade Alerts"},
    {"MCD US Equity FA", "SECURITY", "McDonald's Corp — Financial Analysis & Live Quote"},
    {"AAPL US Equity OMON", "SECURITY", "Apple Inc — Black-Scholes Option Chain & Greeks"},
    {"NVDA US Equity GP", "SECURITY", "NVIDIA Corp — OHLC Candlesticks, Bollinger & RSI"},
    {"BTCUSD Curncy GP", "SECURITY", "Bitcoin / USD Spot — Live Binance HTTPS Feed & Candlesticks"},
}};

} // namespace

bool ContainsCaseInsensitive(std::string_view haystack, std::string_view needle) noexcept {
    if (needle.empty()) {
        return true;
    }
    if (needle.size() > haystack.size()) {
        return false;
    }
    const std::size_t max_start = haystack.size() - needle.size();
    for (std::size_t i = 0; i <= max_start; ++i) {
        bool match = true;
        for (std::size_t j = 0; j < needle.size(); ++j) {
            if (ToUpperAscii(haystack[i + j]) != ToUpperAscii(needle[j])) {
                match = false;
                break;
            }
        }
        if (match) {
            return true;
        }
    }
    return false;
}

ParsedCommand ParseTerminalCommand(std::string_view raw_cmd) noexcept {
    ParsedCommand res{};
    if (raw_cmd.empty()) {
        return res;
    }

    auto has = [raw_cmd](std::string_view token) noexcept {
        return ContainsCaseInsensitive(raw_cmd, token);
    };

    if (has("IB") || has("CHAT") || has("MSG")) {
        res.toggle_ib_chat = true;
        res.status_message = "Toggled IB <GO> — Instant Bloomberg Live Trader Chat Drawer";
    } else if (has("OMON") || has("OPT") || has("GREEK")) {
        res.target_screen = ScreenId::OmonOptions;
        res.status_message = "Loaded OMON <GO> — Black-Scholes Options Chain, Greeks & Volatility Smile";
    } else if (has("PORT") || has("EMSX") || has("TRADE")) {
        res.target_screen = ScreenId::PortEmsxTrade;
        res.status_message = "Loaded PORT / EMSX <GO> — Institutional Portfolio Risk, VaR & Order Execution";
    } else if (has("IMAP") || has("HEAT") || has("FXC")) {
        res.target_screen = ScreenId::ImapHeatmap;
        res.status_message = "Loaded IMAP / FXC <GO> — S&P 500 Sector Heatmap & Cross-Currency Matrix";
    } else if (has("QUAD") || has("DUAL") || has("LAUNCH")) {
        res.target_screen = ScreenId::QuadLaunchpad;
        res.status_message = "Loaded QUAD <GO> — 4-Panel (2x2) Institutional Trading Desk Launchpad";
    } else if (has("USSW") || has("SWAP") || has("GOVT")) {
        res.target_screen = ScreenId::UsswSwaps;
        res.status_message = "Loaded USSW <GO> — Swaps Markets: United States";
    } else if (has("FA") || has("FIN")) {
        res.target_screen = ScreenId::FaFinancials;
        res.status_message = "Loaded FA <GO> — Financial Analysis";
    } else if (has("GP") || has("CHART") || has("CURVE")) {
        res.target_screen = ScreenId::GpChartCurve;
        res.status_message = "Loaded GP / GC <GO> — Candlestick OHLC + Bollinger + RSI + Yield Curve";
    } else if (has("ALLQ") || has("BOOK") || has("DEPTH")) {
        res.target_screen = ScreenId::AllqOrderBook;
        res.status_message = "Loaded ALLQ <GO> — Level 2 Market Maker Order Book & Time/Sales";
    } else if (has("WEI") || has("INDEX")) {
        res.target_screen = ScreenId::WeiWorldIndex;
        res.status_message = "Loaded WEI <GO> — World Equity Indices Real-Time Monitor";
    } else if (has("TOP") || has("NEWS")) {
        res.target_screen = ScreenId::TopNewsDesk;
        res.status_message = "Loaded TOP <GO> — Bloomberg Live News & Intelligence Desk";
    } else {
        res.target_screen = ScreenId::FaFinancials;
        res.status_message = "Switched active security";
    }

    return res;
}

std::span<const CommandSuggestion> GetCommandCatalog() noexcept {
    return kCommandCatalog;
}

} // namespace bbg::commands
