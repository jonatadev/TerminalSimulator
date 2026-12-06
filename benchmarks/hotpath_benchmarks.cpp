#include <benchmark/benchmark.h>

#include "commands/command_parser.h"
#include "core/crc32.h"
#include "core/format_utils.h"
#include "core/market_types.h"
#include "core/spsc_ring_buffer.h"
#include "feed/market_feed_client.h"
#include "market/market_data_seed.h"
#include "quant/quant_math.h"

#include <array>
#include <cmath>
#include <string>
#include <vector>

namespace {

void BM_SPSCRingBuffer_PushPop(benchmark::State& state) {
    bbg::SPSCRingBuffer<bbg::TickEvent, 1024> ring;
    const bbg::TickEvent in{bbg::TickEvent::Type::EquityQuote, 1, 0.01, 0.0};
    bbg::TickEvent out{};

    for (auto _ : state) {
        bool pushed = ring.Push(in);
        bool popped = ring.Pop(out);
        benchmark::DoNotOptimize(pushed);
        benchmark::DoNotOptimize(popped);
        benchmark::DoNotOptimize(out);
    }
    state.SetItemsProcessed(state.iterations());
}
BENCHMARK(BM_SPSCRingBuffer_PushPop);

void BM_BlackScholes_SingleOption(benchmark::State& state) {
    double spot = 113.56;
    for (auto _ : state) {
        auto res = bbg::quant::PriceEuropeanOption(spot, 115.0, 30.0 / 365.0, 0.24, 0.0185);
        benchmark::DoNotOptimize(res);
        spot += 1e-6;
    }
    state.SetItemsProcessed(state.iterations());
}
BENCHMARK(BM_BlackScholes_SingleOption);

void BM_BlackScholes_OptionChain13(benchmark::State& state) {
    bbg::EquityProfile eq;
    eq.ticker = "AAPL";
    eq.last_price = 228.45;
    eq.option_chain.reserve(13);

    for (auto _ : state) {
        bbg::market::RecomputeBlackScholesChain(eq, 30.0, 0.0185);
        auto* data = eq.option_chain.data();
        benchmark::DoNotOptimize(data);
    }
    state.SetItemsProcessed(state.iterations() * 13);
}
BENCHMARK(BM_BlackScholes_OptionChain13);

void BM_Technicals_SlidingWindow(benchmark::State& state) {
    const auto n = static_cast<std::size_t>(state.range(0));
    std::vector<double> prices(n);
    for (std::size_t i = 0; i < n; ++i) {
        prices[i] = 150.0 + std::sin(static_cast<double>(i) * 0.25) * 12.0 +
                    static_cast<double>(i) * 0.1;
    }
    bbg::quant::TechnicalSeries out;
    bbg::quant::ComputeTechnicalsInto(prices, out);

    for (auto _ : state) {
        bbg::quant::ComputeTechnicalsInto(prices, out);
        auto* sma = out.sma20.data();
        auto* rsi = out.rsi14.data();
        benchmark::DoNotOptimize(sma);
        benchmark::DoNotOptimize(rsi);
    }
    state.SetItemsProcessed(state.iterations() * static_cast<std::int64_t>(n));
}
BENCHMARK(BM_Technicals_SlidingWindow)->Arg(90)->Arg(1000);

void BM_FormatFixed_ToChars(benchmark::State& state) {
    std::array<char, 24> buf{};
    double val = 1.639;
    for (auto _ : state) {
        auto sv = bbg::FormatFixed(buf.data(), buf.size(), val, 3, true);
        benchmark::DoNotOptimize(sv);
        val += 0.0001;
    }
    state.SetItemsProcessed(state.iterations());
}
BENCHMARK(BM_FormatFixed_ToChars);

void BM_FormatNumberWithCommas_ToChars(benchmark::State& state) {
    std::array<char, 48> buf{};
    double val = 2450120.5;
    for (auto _ : state) {
        auto sv = bbg::FormatNumberWithCommas(buf.data(), buf.size(), val, 1);
        benchmark::DoNotOptimize(sv);
        val += 0.1;
    }
    state.SetItemsProcessed(state.iterations());
}
BENCHMARK(BM_FormatNumberWithCommas_ToChars);

void BM_BinanceJsonParser_FromChars(benchmark::State& state) {
    constexpr std::string_view kPayload = R"({"symbol":"BTCUSDT","price":"89450.75"})";
    for (auto _ : state) {
        auto res = bbg::feed::ParseBinanceTickerPrice(kPayload);
        benchmark::DoNotOptimize(res);
    }
    state.SetItemsProcessed(state.iterations());
}
BENCHMARK(BM_BinanceJsonParser_FromChars);

void BM_CommandParser_Route(benchmark::State& state) {
    constexpr std::string_view kCmd = "aapl us equity omon";
    for (auto _ : state) {
        auto parsed = bbg::commands::ParseTerminalCommand(kCmd);
        benchmark::DoNotOptimize(parsed);
    }
    state.SetItemsProcessed(state.iterations());
}
BENCHMARK(BM_CommandParser_Route);

void BM_Crc32_4KB(benchmark::State& state) {
    const std::string payload(4096, 'B');
    for (auto _ : state) {
        auto crc = bbg::Crc32(payload);
        benchmark::DoNotOptimize(crc);
    }
    state.SetBytesProcessed(state.iterations() * static_cast<std::int64_t>(payload.size()));
}
BENCHMARK(BM_Crc32_4KB);

} // namespace
