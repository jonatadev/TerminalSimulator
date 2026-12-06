#pragma once

#include <cstdint>
#include <expected>
#include <memory>
#include <string_view>

namespace bbg::feed {

enum class FeedError : std::uint8_t {
    UnsupportedPlatform = 0,
    ConnectionFailed = 1,
    RequestFailed = 2,
    ParseFailed = 3,
    InvalidPrice = 4,
};

[[nodiscard]] constexpr std::string_view ToString(FeedError err) noexcept {
    switch (err) {
    case FeedError::UnsupportedPlatform:
        return "Live HTTP feed unavailable on this platform";
    case FeedError::ConnectionFailed:
        return "Failed to connect to market data host";
    case FeedError::RequestFailed:
        return "HTTP request failed or timed out";
    case FeedError::ParseFailed:
        return "Failed to parse JSON price payload";
    case FeedError::InvalidPrice:
        return "Parsed price is out of valid bounds";
    }
    return "Unknown feed error";
}

// Zero-allocation parser for Binance ticker JSON payload: {"symbol":"BTCUSDT","price":"89450.12"}
[[nodiscard]] std::expected<double, FeedError> ParseBinanceTickerPrice(
    std::string_view payload) noexcept;

class IMarketFeedClient {
public:
    virtual ~IMarketFeedClient() = default;

    [[nodiscard]] virtual std::expected<double, FeedError> FetchBtcUsdSpot() noexcept = 0;
};

[[nodiscard]] std::unique_ptr<IMarketFeedClient> CreateDefaultFeedClient();

} // namespace bbg::feed
