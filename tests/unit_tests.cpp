#include "commands/command_parser.h"
#include "core/crc32.h"
#include "core/format_utils.h"
#include "core/spsc_ring_buffer.h"
#include "export/report_exporter.h"
#include "feed/market_feed_client.h"
#include "market/market_simulator.h"
#include "quant/quant_math.h"

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <thread>
#include <vector>

namespace {

int g_DynamicTestsPassed = 0;
int g_DynamicTestsFailed = 0;

void ExpectTrue(bool cond, const char* expr, int line) {
    if (cond) {
        ++g_DynamicTestsPassed;
    } else {
        ++g_DynamicTestsFailed;
        std::fprintf(stderr, "[FAIL] Line %d: %s\n", line, expr);
    }
}

void ExpectNear(double actual, double expected, double tol, const char* expr, int line) {
    if (std::abs(actual - expected) <= tol) {
        ++g_DynamicTestsPassed;
    } else {
        ++g_DynamicTestsFailed;
        std::fprintf(stderr, "[FAIL] Line %d: %s (actual=%.6f, expected=%.6f, tol=%.6f)\n", line,
                     expr, actual, expected, tol);
    }
}

#define EXPECT_TRUE(c) ExpectTrue((c), #c, __LINE__)
#define EXPECT_NEAR(a, b, tol) ExpectNear((a), (b), (tol), #a " ~= " #b, __LINE__)

class FakeFeedClient final : public bbg::feed::IMarketFeedClient {
public:
    [[nodiscard]] std::expected<double, bbg::feed::FeedError> FetchBtcUsdSpot() noexcept override {
        return 91234.50;
    }
};

void TestLockFreeSPSCRingBuffer() {
    bbg::SPSCRingBuffer<int, 8> ring; // Usable capacity = 7 slots
    int out = 0;
    EXPECT_TRUE(!ring.Pop(out));

    for (int i = 1; i <= 7; ++i) {
        EXPECT_TRUE(ring.Push(i * 10));
    }
    EXPECT_TRUE(!ring.Push(999));

    for (int i = 1; i <= 7; ++i) {
        EXPECT_TRUE(ring.Pop(out));
        EXPECT_TRUE(out == i * 10);
    }
    EXPECT_TRUE(!ring.Pop(out));

    bbg::SPSCRingBuffer<int, 256> mt_ring;
    constexpr int kTotalItems = 10000;
    long long sum_consumed = 0;

    std::jthread producer([&]() {
        for (int i = 1; i <= kTotalItems; ++i) {
            while (!mt_ring.Push(i)) {
                std::this_thread::yield();
            }
        }
    });

    std::jthread consumer([&]() {
        int val = 0;
        for (int i = 1; i <= kTotalItems; ++i) {
            while (!mt_ring.Pop(val)) {
                std::this_thread::yield();
            }
            sum_consumed += val;
        }
    });

    producer.join();
    consumer.join();

    const long long expected_sum = static_cast<long long>(kTotalItems) * (kTotalItems + 1) / 2;
    EXPECT_TRUE(sum_consumed == expected_sum);
}

void TestBlackScholesAndPutCallParity() {
    const double s = 100.0;
    const double k = 100.0;
    const double t = 1.0;
    const double sigma = 0.20;
    const double r = 0.05;

    const auto bs = bbg::quant::PriceEuropeanOption(s, k, t, sigma, r);

    EXPECT_NEAR(bs.call_price, 10.45058, 1e-3);
    EXPECT_NEAR(bs.put_price, 5.57353, 1e-3);

    const double lhs = bs.call_price - bs.put_price;
    const double rhs = s - k * std::exp(-r * t);
    EXPECT_NEAR(lhs, rhs, 1e-9);

    EXPECT_NEAR(bs.call_delta - bs.put_delta, 1.0, 1e-9);
    EXPECT_TRUE(bs.call_delta > 0.5 && bs.call_delta < 0.75);
    EXPECT_TRUE(bs.gamma > 0.0);
    EXPECT_TRUE(bs.vega > 0.0);
    EXPECT_TRUE(bs.call_theta < 0.0);
}

void TestTechnicalIndicators() {
    std::vector<double> flat(60, 150.0);
    const auto flat_tech = bbg::quant::ComputeTechnicals(flat);
    EXPECT_NEAR(flat_tech.sma20.back(), 150.0, 1e-9);
    EXPECT_NEAR(flat_tech.sma50.back(), 150.0, 1e-9);
    EXPECT_NEAR(flat_tech.bb_upper.back(), 150.0, 1e-9);
    EXPECT_NEAR(flat_tech.bb_lower.back(), 150.0, 1e-9);
    EXPECT_NEAR(flat_tech.rsi14.back(), 50.0, 1e-9);

    std::vector<double> rising(60);
    for (int i = 0; i < 60; ++i) {
        rising[static_cast<std::size_t>(i)] = 100.0 + i * 1.5;
    }
    const auto up_tech = bbg::quant::ComputeTechnicals(rising);
    EXPECT_TRUE(up_tech.bb_upper.back() > up_tech.sma20.back());
    EXPECT_TRUE(up_tech.sma20.back() > up_tech.bb_lower.back());
    EXPECT_TRUE(up_tech.sma20.back() > up_tech.sma50.back());
    EXPECT_NEAR(up_tech.rsi14.back(), 100.0, 1e-6);

    // Numerical equivalence: O(N) sliding window vs naive reference on oscillating large prices
    std::vector<double> osc(120);
    for (int i = 0; i < 120; ++i) {
        osc[static_cast<std::size_t>(i)] = 89000.0 + std::sin(i * 0.35) * 420.0 + i * 2.5;
    }
    bbg::quant::TechnicalSeries reused;
    bbg::quant::ComputeTechnicalsInto(osc, reused);
    const std::size_t idx = 119;
    double ref_s20 = 0.0;
    for (std::size_t j = idx - 19; j <= idx; ++j) ref_s20 += osc[j];
    const double ref_mean20 = ref_s20 / 20.0;
    double ref_var = 0.0;
    for (std::size_t j = idx - 19; j <= idx; ++j) {
        const double d = osc[j] - ref_mean20;
        ref_var += d * d;
    }
    const double ref_std = std::sqrt(ref_var / 20.0);
    EXPECT_NEAR(reused.sma20[idx], ref_mean20, 1e-7);
    EXPECT_NEAR(reused.bb_upper[idx], ref_mean20 + 2.0 * ref_std, 1e-7);
    EXPECT_NEAR(reused.bb_lower[idx], ref_mean20 - 2.0 * ref_std, 1e-7);

    // Zero-allocation formatters
    char fbuf[32]{};
    EXPECT_TRUE(bbg::FormatFixed(fbuf, sizeof(fbuf), 1.639, 3, false) == "1.639");
    EXPECT_TRUE(bbg::FormatFixed(fbuf, sizeof(fbuf), 0.125, 3, true) == "+0.125");
    EXPECT_TRUE(bbg::FormatFixed(fbuf, sizeof(fbuf), -0.125, 3, true) == "-0.125");
    EXPECT_TRUE(bbg::FormatNumberWithCommas(fbuf, sizeof(fbuf), 102477.1, 1) == "102,477.1");
    EXPECT_TRUE(bbg::FormatNumberWithCommas(fbuf, sizeof(fbuf), -2729.8, 1) == "-2,729.8");
    EXPECT_TRUE(bbg::FormatNumberWithCommas(fbuf, sizeof(fbuf), 2450120.0, 1) == "2,450,120.0");
}

void TestMarketSimulatorAndEMSXPortfolio() {
    bbg::MarketSimulator sim(std::make_unique<FakeFeedClient>());
    sim.SetLiveTicksEnabled(false);
    sim.SetLiveWebApiEnabled(false);

    EXPECT_TRUE(sim.GetUSSWRows().size() == 7);
    EXPECT_TRUE(sim.GetAllEquities().size() == 6);
    EXPECT_TRUE(sim.GetActiveEquity().ticker == "MCD");

    EXPECT_TRUE(sim.SelectEquityByTicker("AAPL US Equity"));
    EXPECT_TRUE(sim.GetActiveEquity().ticker == "AAPL");

    const double initial_cash = sim.CashBalanceUsd();
    const std::size_t initial_orders = sim.GetOrders().size();

    // Error paths with std::expected
    const auto bad_qty =
        sim.SubmitEMSXOrder(bbg::OrderSide::Buy, 0, bbg::OrderType::Market, 0.0);
    EXPECT_TRUE(!bad_qty.has_value());
    EXPECT_TRUE(bad_qty.error() == bbg::OrderError::InvalidQuantity);

    const auto bad_lmt =
        sim.SubmitEMSXOrder(bbg::OrderSide::Buy, 10, bbg::OrderType::Limit, -5.0);
    EXPECT_TRUE(!bad_lmt.has_value());
    EXPECT_TRUE(bad_lmt.error() == bbg::OrderError::InvalidLimitPrice);

    const auto buy_res =
        sim.SubmitEMSXOrder(bbg::OrderSide::Buy, 100, bbg::OrderType::Limit, 200.00);
    EXPECT_TRUE(buy_res.has_value());
    EXPECT_TRUE(sim.GetOrders().size() == initial_orders + 1);
    EXPECT_NEAR(sim.CashBalanceUsd(), initial_cash - 20000.0, 1e-4);

    const double cash_after_buy = sim.CashBalanceUsd();
    const double prev_realized = sim.RealizedPnlUsd();
    const auto sell_res =
        sim.SubmitEMSXOrder(bbg::OrderSide::Sell, 50, bbg::OrderType::Limit, 250.00);
    EXPECT_TRUE(sell_res.has_value());
    EXPECT_NEAR(sim.CashBalanceUsd(), cash_after_buy + 12500.0, 1e-4);
    EXPECT_TRUE(sim.RealizedPnlUsd() > prev_realized);
}

void TestFeedParserAndExportCrc32() {
    const auto ok_px = bbg::feed::ParseBinanceTickerPrice(R"({"symbol":"BTCUSDT","price":"89450.75"})");
    EXPECT_TRUE(ok_px.has_value());
    EXPECT_NEAR(*ok_px, 89450.75, 1e-6);

    const auto bad_json = bbg::feed::ParseBinanceTickerPrice(R"({"symbol":"BTCUSDT"})");
    EXPECT_TRUE(!bad_json.has_value());
    EXPECT_TRUE(bad_json.error() == bbg::feed::FeedError::ParseFailed);

    const auto low_px = bbg::feed::ParseBinanceTickerPrice(R"({"price":"5.00"})");
    EXPECT_TRUE(!low_px.has_value());
    EXPECT_TRUE(low_px.error() == bbg::feed::FeedError::InvalidPrice);

    // IEEE 802.3 CRC32 standard test vector ("123456789" -> 0xCBF43926)
    EXPECT_TRUE(bbg::Crc32("123456789") == 0xCBF43926U);

    // Export CSV and verify CRC32 integrity on disk
    bbg::MarketSimulator sim(std::make_unique<FakeFeedClient>());
    sim.SetLiveTicksEnabled(false);
    sim.SetLiveWebApiEnabled(false);
    const auto tmp_dir = std::filesystem::temp_directory_path() / "bbg_test_exports";
    const auto exp = bbg::export_engine::ExportFinancialAnalysis(
        sim.GetActiveEquity(), bbg::export_engine::ExportFormat::Csv, tmp_dir);
    EXPECT_TRUE(exp.has_value());
    if (exp.has_value()) {
        std::ifstream in(exp->file_path, std::ios::binary);
        std::ostringstream ss;
        ss << in.rdbuf();
        const std::string content = ss.str();
        EXPECT_TRUE(content.size() == exp->bytes_written);
        EXPECT_TRUE(bbg::Crc32(content) == exp->crc32);
        std::error_code ec;
        std::filesystem::remove_all(tmp_dir, ec);
    }

    // Command parser zero-alloc checks
    const auto cmd_omon = bbg::commands::ParseTerminalCommand("aapl us equity omon");
    EXPECT_TRUE(cmd_omon.target_screen.has_value());
    EXPECT_TRUE(*cmd_omon.target_screen == bbg::commands::ScreenId::OmonOptions);
    const auto cmd_ib = bbg::commands::ParseTerminalCommand("ib");
    EXPECT_TRUE(cmd_ib.toggle_ib_chat);
}

} // namespace

int main() {
    std::printf("=== Running Bloomberg Terminal C++23 Unit & Concurrency Tests ===\n");
    TestLockFreeSPSCRingBuffer();
    TestBlackScholesAndPutCallParity();
    TestTechnicalIndicators();
    TestMarketSimulatorAndEMSXPortfolio();
    TestFeedParserAndExportCrc32();

    std::printf("=== Test Summary: %d PASSED, %d FAILED ===\n", g_DynamicTestsPassed,
                g_DynamicTestsFailed);
    return (g_DynamicTestsFailed == 0) ? 0 : 1;
}
