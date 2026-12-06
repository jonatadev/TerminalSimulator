#include "feed/market_feed_client.h"

#include <array>
#include <charconv>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <string_view>

#if defined(_WIN32)
#include <windows.h>
#include <winhttp.h>
#endif

namespace bbg::feed {

std::expected<double, FeedError> ParseBinanceTickerPrice(std::string_view payload) noexcept {
    constexpr std::string_view kKey = R"("price":")";
    const std::size_t key_pos = payload.find(kKey);
    if (key_pos == std::string_view::npos) {
        return std::unexpected(FeedError::ParseFailed);
    }

    const std::size_t val_start = key_pos + kKey.size();
    const std::size_t val_end = payload.find('"', val_start);
    if (val_end == std::string_view::npos || val_end <= val_start) {
        return std::unexpected(FeedError::ParseFailed);
    }

    const std::string_view num_sv = payload.substr(val_start, val_end - val_start);
    double price = 0.0;
#if defined(_LIBCPP_VERSION)
    // LLVM libc++ (used by Emscripten) does not implement floating-point std::from_chars yet.
    if (num_sv.size() >= 64U) {
        return std::unexpected(FeedError::ParseFailed);
    }
    std::array<char, 64> tmp{};
    std::memcpy(tmp.data(), num_sv.data(), num_sv.size());
    tmp[num_sv.size()] = '\0';
    char* end_ptr = nullptr;
    price = std::strtod(tmp.data(), &end_ptr);
    if (end_ptr != tmp.data() + num_sv.size()) {
        return std::unexpected(FeedError::ParseFailed);
    }
#else
    const auto [ptr, ec] = std::from_chars(num_sv.data(), num_sv.data() + num_sv.size(), price);
    if (ec != std::errc{} || ptr != num_sv.data() + num_sv.size()) {
        return std::unexpected(FeedError::ParseFailed);
    }
#endif
    if (!std::isfinite(price) || price <= 100.0) {
        return std::unexpected(FeedError::InvalidPrice);
    }
    return price;
}

namespace {

#if defined(_WIN32)
class ScopedWinHttpHandle {
public:
    explicit ScopedWinHttpHandle(HINTERNET handle) noexcept : handle_(handle) {}
    ~ScopedWinHttpHandle() {
        if (handle_ != nullptr) {
            WinHttpCloseHandle(handle_);
        }
    }
    ScopedWinHttpHandle(const ScopedWinHttpHandle&) = delete;
    ScopedWinHttpHandle& operator=(const ScopedWinHttpHandle&) = delete;

    [[nodiscard]] HINTERNET Get() const noexcept { return handle_; }
    [[nodiscard]] explicit operator bool() const noexcept { return handle_ != nullptr; }

private:
    HINTERNET handle_ = nullptr;
};

class BinanceWinHttpClient final : public IMarketFeedClient {
public:
    [[nodiscard]] std::expected<double, FeedError> FetchBtcUsdSpot() noexcept override {
        ScopedWinHttpHandle session(WinHttpOpen(L"BloombergTerminalCpp/3.0",
                                                WINHTTP_ACCESS_TYPE_DEFAULT_PROXY,
                                                WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0));
        if (!session) {
            return std::unexpected(FeedError::ConnectionFailed);
        }

        WinHttpSetTimeouts(session.Get(), 1500, 1500, 1500, 1500);

        ScopedWinHttpHandle connect(
            WinHttpConnect(session.Get(), L"api.binance.com", INTERNET_DEFAULT_HTTPS_PORT, 0));
        if (!connect) {
            return std::unexpected(FeedError::ConnectionFailed);
        }

        ScopedWinHttpHandle request(WinHttpOpenRequest(
            connect.Get(), L"GET", L"/api/v3/ticker/price?symbol=BTCUSDT", nullptr,
            WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE));
        if (!request) {
            return std::unexpected(FeedError::RequestFailed);
        }

        if (!WinHttpSendRequest(request.Get(), WINHTTP_NO_ADDITIONAL_HEADERS, 0,
                                WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
            !WinHttpReceiveResponse(request.Get(), nullptr)) {
            return std::unexpected(FeedError::RequestFailed);
        }

        std::array<char, 256> buf{};
        DWORD bytes_read = 0;
        if (!WinHttpReadData(request.Get(), buf.data(), static_cast<DWORD>(buf.size() - 1),
                             &bytes_read) ||
            bytes_read == 0) {
            return std::unexpected(FeedError::RequestFailed);
        }

        return ParseBinanceTickerPrice(std::string_view{buf.data(), bytes_read});
    }
};
#else
class NullMarketFeedClient final : public IMarketFeedClient {
public:
    [[nodiscard]] std::expected<double, FeedError> FetchBtcUsdSpot() noexcept override {
        return std::unexpected(FeedError::UnsupportedPlatform);
    }
};
#endif

} // namespace

std::unique_ptr<IMarketFeedClient> CreateDefaultFeedClient() {
#if defined(_WIN32)
    return std::make_unique<BinanceWinHttpClient>();
#else
    return std::make_unique<NullMarketFeedClient>();
#endif
}

} // namespace bbg::feed
