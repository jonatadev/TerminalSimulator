#pragma once

#include <cstdint>
#include <optional>
#include <span>
#include <string_view>

namespace bbg::commands {

enum class ScreenId : std::uint8_t {
    UsswSwaps = 0,     // F1: Swaps Markets: United States (USSW <GO>)
    FaFinancials = 1,  // F2: Financial Analysis (FA <GO>) + News Ticker
    GpChartCurve = 2,  // F3: Candlesticks OHLC + BB(20,2) + RSI(14) + Volume + Yield Curve
    AllqOrderBook = 3, // F4: Level 2 Order Book Depth & Time/Sales (ALLQ <GO>)
    WeiWorldIndex = 4, // F5: World Equity Indices Monitor (WEI <GO>)
    TopNewsDesk = 5,   // F6: Real-Time Bloomberg News & Intelligence Desk (TOP <GO>)
    OmonOptions = 6,   // F7: Options Monitor & Black-Scholes Greeks + Vol Smile (OMON <GO>)
    PortEmsxTrade = 7, // F8: Portfolio Risk, P&L & EMSX Order Execution Ticket (PORT / EMSX <GO>)
    ImapHeatmap = 8,   // F9: S&P 500 Sector Treemap Heatmap & FXC Matrix (IMAP / FXC <GO>)
    QuadLaunchpad = 9, // F10: 4-Panel (2x2) Institutional Launchpad + IB Chat (QUAD / IB <GO>)
};

inline constexpr int kScreenCount = 10;

struct CommandSuggestion {
    std::string_view cmd;
    std::string_view category;
    std::string_view desc;
};

struct ParsedCommand {
    std::optional<ScreenId> target_screen;
    bool toggle_ib_chat = false;
    std::string_view status_message;
};

/**
 * @brief Case-insensitive ASCII substring search with zero heap allocations.
 * @param haystack Text to search within.
 * @param needle Substring to match.
 * @return True if @p needle occurs within @p haystack ignoring ASCII case.
 */
[[nodiscard]] bool ContainsCaseInsensitive(std::string_view haystack,
                                           std::string_view needle) noexcept;

/**
 * @brief Parses a Bloomberg-style terminal command (e.g., "AAPL US Equity FA") into a navigation action.
 * @param raw_cmd Raw command text entered by the user.
 * @return Parsed target screen, IB chat toggle flag, and status banner message.
 */
[[nodiscard]] ParsedCommand ParseTerminalCommand(std::string_view raw_cmd) noexcept;

/**
 * @brief Returns the static autocomplete command catalog.
 * @return Non-owning read-only span of command suggestions.
 */
[[nodiscard]] std::span<const CommandSuggestion> GetCommandCatalog() noexcept;

} // namespace bbg::commands
