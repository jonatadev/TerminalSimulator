#include "quant_math.h"
#include "market_data.h"
#include <cstdio>
#include <cmath>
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
        std::fprintf(stderr, "[FAIL] Line %d: %s (actual=%.6f, expected=%.6f, tol=%.6f)\n",
                     line, expr, actual, expected, tol);
    }
}

#define EXPECT_TRUE(c) ExpectTrue((c), #c, __LINE__)
#define EXPECT_NEAR(a, b, tol) ExpectNear((a), (b), (tol), #a " ~= " #b, __LINE__)

void TestLockFreeSPSCRingBuffer() {
    SPSCRingBuffer<int, 8> ring; // Usable capacity = 7 slots
    int out = 0;
    EXPECT_TRUE(!ring.Pop(out)); // Initially empty

    for (int i = 1; i <= 7; ++i) {
        EXPECT_TRUE(ring.Push(i * 10));
    }
    // 8th push must return false (ring full)
    EXPECT_TRUE(!ring.Push(999));

    for (int i = 1; i <= 7; ++i) {
        EXPECT_TRUE(ring.Pop(out));
        EXPECT_TRUE(out == i * 10);
    }
    EXPECT_TRUE(!ring.Pop(out));

    // Multi-threaded producer-consumer stress test (10,000 items)
    SPSCRingBuffer<int, 256> mt_ring;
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
    // Standard textbook European option: S=100, K=100, T=1.0 yr, sigma=20%, r=5%
    const double S = 100.0;
    const double K = 100.0;
    const double T = 1.0;
    const double sigma = 0.20;
    const double r = 0.05;

    const auto bs = QuantMath::PriceEuropeanOption(S, K, T, sigma, r);

    // Textbook Black-Scholes Call ~= 10.45058, Put ~= 5.57353
    EXPECT_NEAR(bs.call_price, 10.45058, 1e-3);
    EXPECT_NEAR(bs.put_price,  5.57353,  1e-3);

    // Put-Call Parity: C - P = S - K * exp(-r*T)
    const double lhs = bs.call_price - bs.put_price;
    const double rhs = S - K * std::exp(-r * T);
    EXPECT_NEAR(lhs, rhs, 1e-9);

    // Delta identity: Call Delta - Put Delta == 1.0
    EXPECT_NEAR(bs.call_delta - bs.put_delta, 1.0, 1e-9);
    EXPECT_TRUE(bs.call_delta > 0.5 && bs.call_delta < 0.75);
    EXPECT_TRUE(bs.gamma > 0.0);
    EXPECT_TRUE(bs.vega > 0.0);
    EXPECT_TRUE(bs.call_theta < 0.0);
}

void TestTechnicalIndicators() {
    // Constant price series => SMA20 == SMA50 == price, Bollinger width == 0, RSI == 50
    std::vector<double> flat(60, 150.0);
    const auto flat_tech = QuantMath::ComputeTechnicals(flat);
    EXPECT_NEAR(flat_tech.sma20.back(), 150.0, 1e-9);
    EXPECT_NEAR(flat_tech.sma50.back(), 150.0, 1e-9);
    EXPECT_NEAR(flat_tech.bb_upper.back(), 150.0, 1e-9);
    EXPECT_NEAR(flat_tech.bb_lower.back(), 150.0, 1e-9);
    EXPECT_NEAR(flat_tech.rsi14.back(), 50.0, 1e-9);

    // Strictly rising series => BB Upper > SMA20 > BB Lower, RSI == 100
    std::vector<double> rising(60);
    for (int i = 0; i < 60; ++i) rising[static_cast<size_t>(i)] = 100.0 + i * 1.5;
    const auto up_tech = QuantMath::ComputeTechnicals(rising);
    EXPECT_TRUE(up_tech.bb_upper.back() > up_tech.sma20.back());
    EXPECT_TRUE(up_tech.sma20.back() > up_tech.bb_lower.back());
    EXPECT_TRUE(up_tech.sma20.back() > up_tech.sma50.back());
    EXPECT_NEAR(up_tech.rsi14.back(), 100.0, 1e-6);
}

void TestMarketSimulatorAndEMSXPortfolio() {
    MarketSimulator sim;
    sim.live_ticks_enabled.store(false);
    sim.live_web_api_enabled.store(false);

    // Verify initial securities & USSW rows loaded
    EXPECT_TRUE(sim.GetUSSWRows().size() == 7);
    EXPECT_TRUE(sim.GetAllEquities().size() == 6);
    EXPECT_TRUE(sim.GetActiveEquity().ticker == "MCD");

    // Switch ticker via command string
    EXPECT_TRUE(sim.SelectEquityByTicker("AAPL US Equity"));
    EXPECT_TRUE(sim.GetActiveEquity().ticker == "AAPL");

    // Test EMSX Order execution and Portfolio accounting
    const double initial_cash = sim.cash_balance_usd;
    const size_t initial_orders = sim.GetOrders().size();

    sim.SubmitEMSXOrder("BUY", 100, "LMT", 200.00);
    EXPECT_TRUE(sim.GetOrders().size() == initial_orders + 1);
    EXPECT_NEAR(sim.cash_balance_usd, initial_cash - 20000.0, 1e-4);

    // Sell 50 shares at $250.00 -> cash increases by $12,500 and realized P&L increases
    const double cash_after_buy = sim.cash_balance_usd;
    const double prev_realized = sim.realized_pnl_usd;
    sim.SubmitEMSXOrder("SELL", 50, "LMT", 250.00);
    EXPECT_NEAR(sim.cash_balance_usd, cash_after_buy + 12500.0, 1e-4);
    EXPECT_TRUE(sim.realized_pnl_usd > prev_realized);
}

} // namespace

int main() {
    std::printf("=== Running Bloomberg Terminal C++20 Unit & Concurrency Tests ===\n");
    TestLockFreeSPSCRingBuffer();
    TestBlackScholesAndPutCallParity();
    TestTechnicalIndicators();
    TestMarketSimulatorAndEMSXPortfolio();

    std::printf("=== Test Summary: %d PASSED, %d FAILED ===\n",
                g_DynamicTestsPassed, g_DynamicTestsFailed);
    return (g_DynamicTestsFailed == 0) ? 0 : 1;
}
