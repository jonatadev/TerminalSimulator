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

/**
 * @brief Zero-allocation parser for Binance ticker JSON payload (e.g., {"symbol":"BTCUSDT","price":"89450.12"}).
 * @param payload Raw UTF-8 JSON response body.
 * @return Parsed BTC/USD spot price on success, or FeedError::ParseFailed / FeedError::InvalidPrice.
 * @thread_safety Pure function; safe to call concurrently from any thread.
 */
[[nodiscard]] std::expected<double, FeedError> ParseBinanceTickerPrice(
    std::string_view payload) noexcept;

/**
 * @brief Dependency-inversion interface for fetching live external spot quotes.
 */
class IMarketFeedClient {
public:
    virtual ~IMarketFeedClient() = default;

    /**
     * @brief Fetches the latest BTC/USD spot price from the upstream provider.
     * @return Spot price in USD on success, or a typed FeedError on failure.
     * @thread_safety Implementations must be safe to call from the simulator background worker thread.
     */
    [[nodiscard]] virtual std::expected<double, FeedError> FetchBtcUsdSpot() noexcept = 0;
};

/**
 * @brief Factory returning the platform-appropriate default market feed client.
 */
[[nodiscard]] std::unique_ptr<IMarketFeedClient> CreateDefaultFeedClient();

} // namespace bbg::feed
