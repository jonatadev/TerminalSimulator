#define DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN
#include <doctest.h>

#include "commands/command_parser.h"
#include "core/clock.h"
#include "core/crc32.h"
#include "core/format_utils.h"
#include "core/spsc_ring_buffer.h"
#include "core/time_utils.h"
#include "export/report_exporter.h"
#include "feed/market_feed_client.h"
#include "market/market_simulator.h"
#include "portfolio/portfolio_manager.h"
#include "quant/quant_math.h"

#include <atomic>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <limits>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

namespace {

class FakeFeedClient final : public bbg::feed::IMarketFeedClient {
public:
    explicit FakeFeedClient(double price = 91234.50) : price_(price) {}

    [[nodiscard]] std::expected<double, bbg::feed::FeedError> FetchBtcUsdSpot() noexcept override {
        if (price_ <= 0.0) {
            return std::unexpected(bbg::feed::FeedError::ConnectionFailed);
        }
        return price_;
    }

private:
    double price_;
};

class FakeClock final : public bbg::IClock {
public:
    explicit FakeClock(std::string fixed_time = "12:34:56")
        : fixed_time_(std::move(fixed_time)) {}

    [[nodiscard]] std::string FormatTimeHMS() const override { return fixed_time_; }

private:
    std::string fixed_time_;
};

class FakeTickGenerator final : public bbg::market::ITickGenerator {
public:
    [[nodiscard]] std::array<bbg::TickEvent, 4> NextBatch() noexcept override {
        return {
            bbg::UsswRateTick{0, 0.005},
            bbg::IndexPriceTick{0, 1.0},
            bbg::EquityQuoteTick{0, 0.50, 0.0},
            bbg::FxRateTick{1, 0.001},
        };
    }
};

} // namespace

TEST_SUITE("SPSCRingBuffer") {
    TEST_CASE("single-thread push, pop, full, and wrap-around") {
        bbg::SPSCRingBuffer<int, 8> ring;
        CHECK(ring.UsableCapacity() == 7U);

        int out = 0;
        CHECK_FALSE(ring.Pop(out));

        // Multiple full wrap-around cycles
        for (int round = 0; round < 4; ++round) {
            for (int i = 1; i <= 7; ++i) {
                CHECK(ring.Push(round * 100 + i));
            }
            CHECK_FALSE(ring.Push(999));

            for (int i = 1; i <= 7; ++i) {
                REQUIRE(ring.Pop(out));
                CHECK(out == round * 100 + i);
            }
            CHECK_FALSE(ring.Pop(out));
        }
    }

    TEST_CASE("multi-threaded producer-consumer stress (TSan safe)") {
        bbg::SPSCRingBuffer<int, 256> mt_ring;
        constexpr int kTotalItems = 50000;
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

        const long long expected = static_cast<long long>(kTotalItems) * (kTotalItems + 1) / 2;
        CHECK(sum_consumed == expected);
    }
}

TEST_SUITE("QuantMath") {
    TEST_CASE("Black-Scholes textbook pricing, put-call parity, and Greeks") {
        const double s = 100.0;
        const double k = 100.0;
        const double t = 1.0;
        const double sigma = 0.20;
        const double r = 0.05;

        const auto bs = bbg::quant::PriceEuropeanOption(s, k, t, sigma, r);

        CHECK(bs.call_price == doctest::Approx(10.45058).epsilon(1e-3));
        CHECK(bs.put_price == doctest::Approx(5.57353).epsilon(1e-3));

        // Put-Call Parity: C - P = S - K * exp(-r * T)
        CHECK((bs.call_price - bs.put_price) ==
              doctest::Approx(s - k * std::exp(-r * t)).epsilon(1e-9));
        CHECK((bs.call_delta - bs.put_delta) == doctest::Approx(1.0).epsilon(1e-9));
        CHECK(bs.call_delta > 0.5);
        CHECK(bs.call_delta < 0.75);
        CHECK(bs.gamma > 0.0);
        CHECK(bs.vega > 0.0);
        CHECK(bs.call_theta < 0.0);
    }

    TEST_CASE("Black-Scholes edge cases (deep ITM/OTM, near-zero T and vol)") {
        const auto deep_itm = bbg::quant::PriceEuropeanOption(200.0, 50.0, 0.5, 0.25, 0.03);
        CHECK(deep_itm.call_delta > 0.99);
        CHECK(deep_itm.put_price < 1e-4);

        const auto deep_otm = bbg::quant::PriceEuropeanOption(50.0, 200.0, 0.5, 0.25, 0.03);
        CHECK(deep_otm.call_delta < 0.01);
        CHECK(deep_otm.put_delta < -0.99);

        const auto clamped = bbg::quant::PriceEuropeanOption(0.0, 0.0, 0.0, 0.0, 0.0);
        CHECK(std::isfinite(clamped.call_price));
        CHECK(std::isfinite(clamped.put_price));
        CHECK(std::isfinite(clamped.gamma));
    }

    TEST_CASE("O(N) sliding-window technicals and buffer reuse") {
        SUBCASE("empty and short series") {
            const auto empty = bbg::quant::ComputeTechnicals({});
            CHECK(empty.sma20.empty());
            CHECK(empty.rsi14.empty());

            const std::vector<double> single = {42.0};
            const auto one = bbg::quant::ComputeTechnicals(single);
            REQUIRE(one.sma20.size() == 1U);
            CHECK(one.sma20[0] == doctest::Approx(42.0));
            CHECK(one.rsi14[0] == doctest::Approx(50.0));
        }

        SUBCASE("flat, rising, and falling series") {
            const std::vector<double> flat(60, 150.0);
            const auto flat_tech = bbg::quant::ComputeTechnicals(flat);
            CHECK(flat_tech.sma20.back() == doctest::Approx(150.0));
            CHECK(flat_tech.sma50.back() == doctest::Approx(150.0));
            CHECK(flat_tech.bb_upper.back() == doctest::Approx(150.0));
            CHECK(flat_tech.bb_lower.back() == doctest::Approx(150.0));
            CHECK(flat_tech.rsi14.back() == doctest::Approx(50.0));

            std::vector<double> rising(60);
            std::vector<double> falling(60);
            for (std::size_t i = 0; i < 60; ++i) {
                rising[i] = 100.0 + static_cast<double>(i) * 1.5;
                falling[i] = 200.0 - static_cast<double>(i) * 1.5;
            }
            const auto up = bbg::quant::ComputeTechnicals(rising);
            CHECK(up.bb_upper.back() > up.sma20.back());
            CHECK(up.sma20.back() > up.bb_lower.back());
            CHECK(up.sma20.back() > up.sma50.back());
            CHECK(up.rsi14.back() == doctest::Approx(100.0).epsilon(1e-6));

            const auto dn = bbg::quant::ComputeTechnicals(falling);
            CHECK(dn.rsi14.back() == doctest::Approx(0.0).epsilon(1e-6));
        }

        SUBCASE("numerical equivalence vs naive reference and zero-reallocation reuse") {
            std::vector<double> osc(120);
            for (std::size_t i = 0; i < osc.size(); ++i) {
                osc[i] = 89000.0 + std::sin(static_cast<double>(i) * 0.35) * 420.0 +
                         static_cast<double>(i) * 2.5;
            }

            bbg::quant::TechnicalSeries reused;
            bbg::quant::ComputeTechnicalsInto(osc, reused);
            const double* prev_ptr = reused.sma20.data();

            // Re-run into same buffer: must not reallocate
            bbg::quant::ComputeTechnicalsInto(osc, reused);
            CHECK(reused.sma20.data() == prev_ptr);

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
            CHECK(reused.sma20[idx] == doctest::Approx(ref_mean20).epsilon(1e-7));
            CHECK(reused.bb_upper[idx] == doctest::Approx(ref_mean20 + 2.0 * ref_std).epsilon(1e-7));
            CHECK(reused.bb_lower[idx] == doctest::Approx(ref_mean20 - 2.0 * ref_std).epsilon(1e-7));
        }
    }
}

TEST_SUITE("CoreUtils") {
    TEST_CASE("FormatFixed and FormatNumberWithCommas") {
        char buf[48]{};
        CHECK(bbg::FormatFixed(buf, sizeof(buf), 1.639, 3, false) == "1.639");
        CHECK(bbg::FormatFixed(buf, sizeof(buf), 0.125, 3, true) == "+0.125");
        CHECK(bbg::FormatFixed(buf, sizeof(buf), -0.125, 3, true) == "-0.125");
        CHECK(bbg::FormatFixed(buf, sizeof(buf), std::numeric_limits<double>::quiet_NaN(), 2).empty());
        CHECK(bbg::FormatFixed(buf, 1, 1.0, 2).empty());

        CHECK(bbg::FormatNumberWithCommas(buf, sizeof(buf), 102477.1, 1) == "102,477.1");
        CHECK(bbg::FormatNumberWithCommas(buf, sizeof(buf), -2729.8, 1) == "-2,729.8");
        CHECK(bbg::FormatNumberWithCommas(buf, sizeof(buf), 2450120.0, 1) == "2,450,120.0");
        CHECK(bbg::FormatNumberWithCommas(buf, sizeof(buf), 3279449.0, 0) == "3,279,449");
    }

    TEST_CASE("CRC32 IEEE 802.3 standard vector and bit sensitivity") {
        CHECK(bbg::Crc32("123456789") == 0xCBF43926U);
        CHECK(bbg::Crc32("") == 0x00000000U);
        CHECK(bbg::Crc32("123456788") != 0xCBF43926U);
    }

    TEST_CASE("FormatLocalTimeHMS thread-safety") {
        std::atomic<int> valid_count{0};
        std::vector<std::jthread> threads;
        for (int t = 0; t < 4; ++t) {
            threads.emplace_back([&]() {
                char tbuf[16]{};
                for (int i = 0; i < 200; ++i) {
                    const auto sv = bbg::FormatLocalTimeHMS(tbuf, sizeof(tbuf));
                    if (sv.size() == 8U && sv[2] == ':' && sv[5] == ':') {
                        valid_count.fetch_add(1, std::memory_order_relaxed);
                    }
                }
            });
        }
        threads.clear();
        CHECK(valid_count.load() == 800);
    }
}

TEST_SUITE("FeedAndExport") {
    TEST_CASE("ParseBinanceTickerPrice valid and error cases") {
        const auto ok = bbg::feed::ParseBinanceTickerPrice(R"({"symbol":"BTCUSDT","price":"89450.75"})");
        REQUIRE(ok.has_value());
        CHECK(*ok == doctest::Approx(89450.75));

        const auto missing = bbg::feed::ParseBinanceTickerPrice(R"({"symbol":"BTCUSDT"})");
        REQUIRE_FALSE(missing.has_value());
        CHECK(missing.error() == bbg::feed::FeedError::ParseFailed);

        const auto non_num = bbg::feed::ParseBinanceTickerPrice(R"({"price":"not-a-number"})");
        REQUIRE_FALSE(non_num.has_value());
        CHECK(non_num.error() == bbg::feed::FeedError::ParseFailed);

        const auto too_low = bbg::feed::ParseBinanceTickerPrice(R"({"price":"5.00"})");
        REQUIRE_FALSE(too_low.has_value());
        CHECK(too_low.error() == bbg::feed::FeedError::InvalidPrice);
    }

    TEST_CASE("ExportFinancialAnalysis CSV, HTML, CRC32 verification, and error path") {
        bbg::MarketSimulator sim(std::make_unique<FakeFeedClient>());
        sim.SetLiveTicksEnabled(false);
        sim.SetLiveWebApiEnabled(false);

        const auto tmp_dir = std::filesystem::temp_directory_path() / "bbg_doctest_exports";
        std::error_code ec;
        std::filesystem::remove_all(tmp_dir, ec);

        for (const auto fmt : {bbg::export_engine::ExportFormat::Csv,
                               bbg::export_engine::ExportFormat::Xltp,
                               bbg::export_engine::ExportFormat::Html}) {
            const auto res = bbg::export_engine::ExportFinancialAnalysis(sim.GetActiveEquity(), fmt,
                                                                         tmp_dir);
            REQUIRE(res.has_value());
            CHECK(res->bytes_written > 0U);

            std::ifstream in(res->file_path, std::ios::binary);
            REQUIRE(in.is_open());
            std::ostringstream ss;
            ss << in.rdbuf();
            const std::string content = ss.str();
            CHECK(content.size() == res->bytes_written);
            CHECK(bbg::Crc32(content) == res->crc32);
        }

        // Error case: pass a regular file path as output_dir so create_directories fails
        const auto blocking_file = tmp_dir / "not_a_dir.txt";
        {
            std::ofstream f(blocking_file);
            f << "block";
        }
        const auto bad_export = bbg::export_engine::ExportFinancialAnalysis(
            sim.GetActiveEquity(), bbg::export_engine::ExportFormat::Csv, blocking_file);
        REQUIRE_FALSE(bad_export.has_value());
        CHECK(bad_export.error() == bbg::export_engine::ExportError::DirectoryCreationFailed);

        std::filesystem::remove_all(tmp_dir, ec);
    }

    TEST_CASE("ExportWithFormatter accepts custom IReportFormatter strategy (OCP)") {
        class JsonSummaryFormatter final : public bbg::export_engine::IReportFormatter {
        public:
            [[nodiscard]] std::string BuildFilename(const bbg::EquityProfile& eq) const override {
                return eq.ticker + "_summary.json";
            }
            [[nodiscard]] std::string FormatPayload(const bbg::EquityProfile& eq) const override {
                return std::string(R"({"ticker":")") + eq.ticker + R"("})";
            }
        };

        bbg::MarketSimulator sim(std::make_unique<FakeFeedClient>());
        sim.SetLiveTicksEnabled(false);
        sim.SetLiveWebApiEnabled(false);

        const auto tmp_dir = std::filesystem::temp_directory_path() / "bbg_doctest_custom_export";
        std::error_code ec;
        std::filesystem::remove_all(tmp_dir, ec);

        const JsonSummaryFormatter formatter;
        const auto res =
            bbg::export_engine::ExportWithFormatter(sim.GetActiveEquity(), formatter, tmp_dir);
        REQUIRE(res.has_value());
        CHECK(res->file_path.filename().string() == sim.GetActiveEquity().ticker + "_summary.json");

        const std::string expected_payload =
            std::string(R"({"ticker":")") + sim.GetActiveEquity().ticker + R"("})";
        CHECK(res->bytes_written == expected_payload.size());
        CHECK(res->crc32 == bbg::Crc32(expected_payload));

        std::filesystem::remove_all(tmp_dir, ec);
    }
}

TEST_SUITE("CommandsAndSimulator") {
    TEST_CASE("CommandParser routing and case-insensitive matching") {
        CHECK(bbg::commands::ContainsCaseInsensitive("Apple Inc", "aPpLe"));
        CHECK_FALSE(bbg::commands::ContainsCaseInsensitive("MCD", "AAPL"));
        CHECK_FALSE(bbg::commands::GetCommandCatalog().empty());

        const auto empty = bbg::commands::ParseTerminalCommand("");
        CHECK_FALSE(empty.target_screen.has_value());
        CHECK_FALSE(empty.toggle_ib_chat);

        const auto omon = bbg::commands::ParseTerminalCommand("aapl us equity omon");
        REQUIRE(omon.target_screen.has_value());
        CHECK(*omon.target_screen == bbg::commands::ScreenId::OmonOptions);

        const auto quad = bbg::commands::ParseTerminalCommand("QUAD");
        REQUIRE(quad.target_screen.has_value());
        CHECK(*quad.target_screen == bbg::commands::ScreenId::QuadLaunchpad);

        const auto ib = bbg::commands::ParseTerminalCommand("ib");
        CHECK(ib.toggle_ib_chat);
    }

    TEST_CASE("MarketSimulator EMSX accounting, FX matrix, Revision, and live tick drain") {
        bbg::MarketSimulator sim(std::make_unique<FakeFeedClient>());
        sim.SetLiveTicksEnabled(false);
        sim.SetLiveWebApiEnabled(false);

        CHECK(sim.GetUSSWRows().size() == 7U);
        CHECK(sim.GetAllEquities().size() == 6U);
        CHECK(sim.GetActiveEquity().ticker == "MCD");

        const auto rev0 = sim.Revision();
        CHECK(sim.SelectEquityByTicker("AAPL US Equity"));
        CHECK(sim.GetActiveEquity().ticker == "AAPL");
        CHECK(sim.Revision() > rev0);

        // FX matrix invariants: diagonal == 1.0 and M[r][c] * M[c][r] == 1.0
        const auto& fx = sim.GetFXMatrix();
        for (std::size_t r = 0; r < 8; ++r) {
            CHECK(fx[r][r] == doctest::Approx(1.0).epsilon(1e-9));
            for (std::size_t c = 0; c < 8; ++c) {
                CHECK((fx[r][c] * fx[c][r]) == doctest::Approx(1.0).epsilon(1e-9));
            }
        }

        // EMSX error cases (std::unexpected)
        const auto bad_qty =
            sim.SubmitEMSXOrder(bbg::OrderSide::Buy, 0, bbg::OrderType::Market, 0.0);
        REQUIRE_FALSE(bad_qty.has_value());
        CHECK(bad_qty.error() == bbg::OrderError::InvalidQuantity);

        const auto bad_lmt =
            sim.SubmitEMSXOrder(bbg::OrderSide::Buy, 10, bbg::OrderType::Limit, -5.0);
        REQUIRE_FALSE(bad_lmt.has_value());
        CHECK(bad_lmt.error() == bbg::OrderError::InvalidLimitPrice);

        // EMSX BUY & SELL accounting
        const double initial_cash = sim.CashBalanceUsd();
        const std::size_t initial_orders = sim.GetOrders().size();

        const auto buy_res =
            sim.SubmitEMSXOrder(bbg::OrderSide::Buy, 100, bbg::OrderType::Limit, 200.00);
        REQUIRE(buy_res.has_value());
        CHECK(sim.GetOrders().size() == initial_orders + 1U);
        CHECK(sim.CashBalanceUsd() == doctest::Approx(initial_cash - 20000.0).epsilon(1e-4));

        const double cash_after_buy = sim.CashBalanceUsd();
        const double prev_realized = sim.RealizedPnlUsd();
        const auto sell_res =
            sim.SubmitEMSXOrder(bbg::OrderSide::Sell, 50, bbg::OrderType::Limit, 250.00);
        REQUIRE(sell_res.has_value());
        CHECK(sim.CashBalanceUsd() == doctest::Approx(cash_after_buy + 12500.0).epsilon(1e-4));
        CHECK(sim.RealizedPnlUsd() > prev_realized);

        // Enable live worker ticks briefly and drain on consumer thread (validates under TSan)
        sim.SetLiveTicksEnabled(true);
        sim.SetLiveWebApiEnabled(true);
        std::this_thread::sleep_for(std::chrono::milliseconds(400));
        (void)sim.UpdateUIState(0.016f);
        CHECK(sim.TotalTicksProcessed() > 0);
    }

    TEST_CASE("PortfolioManager SRP, deterministic FakeClock, risk snapshot, and Observer hook") {
        auto fake_clock = std::make_shared<FakeClock>("09:30:00");
        bbg::portfolio::PortfolioManager pm(
            {{"AAPL", "Apple Inc", 100, 150.0, 200.0, 5.0}}, {}, 100000.0, 1000.0, fake_clock);

        int callback_count = 0;
        int last_order_id = 0;
        pm.SetOrderExecutedCallback([&](const bbg::EMSXOrder& order) {
            ++callback_count;
            last_order_id = order.order_id;
        });

        const auto snap0 = pm.ComputeRiskSnapshot();
        CHECK(snap0.total_market_value == doctest::Approx(20000.0));
        CHECK(snap0.unrealized_pnl == doctest::Approx(5000.0));
        CHECK(snap0.intraday_pnl == doctest::Approx(500.0));
        CHECK(snap0.nav == doctest::Approx(120000.0));
        CHECK(snap0.var_95_1d == doctest::Approx(20000.0 * 0.0215));

        bbg::EquityProfile eq;
        eq.ticker = "AAPL";
        eq.short_name = "Apple Inc";
        eq.last_price = 200.0;
        eq.bid = 199.95;
        eq.ask = 200.05;

        const auto order = pm.SubmitOrder(eq, bbg::OrderSide::Buy, 50, bbg::OrderType::Limit, 200.0);
        REQUIRE(order.has_value());
        CHECK(order->time_str == "09:30:00");
        CHECK(callback_count == 1);
        CHECK(last_order_id == order->order_id);
        CHECK(pm.CashBalanceUsd() == doctest::Approx(90000.0));
    }

    TEST_CASE("C++20 LockFreePayload concept, std::variant TickEvent, and ITickGenerator Strategy") {
        static_assert(bbg::LockFreePayload<bbg::TickEvent>);
        static_assert(!bbg::LockFreePayload<std::string>);

        auto gen = std::make_unique<FakeTickGenerator>();
        const auto batch = gen->NextBatch();
        CHECK(std::holds_alternative<bbg::UsswRateTick>(batch[0]));
        CHECK(std::holds_alternative<bbg::IndexPriceTick>(batch[1]));
        CHECK(std::holds_alternative<bbg::EquityQuoteTick>(batch[2]));
        CHECK(std::holds_alternative<bbg::FxRateTick>(batch[3]));

        // Inject deterministic ITickGenerator + FakeClock into MarketSimulator
        bbg::MarketSimulator sim(std::make_unique<FakeFeedClient>(),
                                 std::make_shared<FakeClock>("10:00:00"),
                                 std::make_unique<FakeTickGenerator>());
        sim.SetLiveWebApiEnabled(false);
        const double mcd_before = sim.GetActiveEquity().last_price;
        std::this_thread::sleep_for(std::chrono::milliseconds(400));
        (void)sim.UpdateUIState(0.016f);
        CHECK(sim.GetActiveEquity().last_price > mcd_before);
    }
}
