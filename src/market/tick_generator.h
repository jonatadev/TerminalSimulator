#pragma once

#include "core/market_types.h"

#include <array>
#include <memory>
#include <random>

namespace bbg::market {

/**
 * @brief Strategy interface for generating batches of simulated market tick events.
 * @thread_safety Called exclusively from the market producer thread (or frame pump on WASM).
 */
class ITickGenerator {
public:
    virtual ~ITickGenerator() = default;

    [[nodiscard]] virtual std::array<TickEvent, 4> NextBatch() noexcept = 0;
};

/**
 * @brief Default stochastic tick generator using Mersenne Twister (std::mt19937).
 */
class StochasticTickGenerator final : public ITickGenerator {
public:
    explicit StochasticTickGenerator(std::uint32_t seed = 42U) noexcept : rng_(seed) {}

    [[nodiscard]] std::array<TickEvent, 4> NextBatch() noexcept override {
        std::uniform_int_distribution<int> row_dist(0, 6);
        std::uniform_int_distribution<int> idx_dist(0, 3);
        std::uniform_int_distribution<int> eq_dist(0, 5);
        std::uniform_int_distribution<int> fx_dist(1, 7);
        std::uniform_int_distribution<int> dir_dist(0, 1);

        const auto sign = [&]() noexcept { return (dir_dist(rng_) == 1) ? 1.0 : -1.0; };
        return {
            UsswRateTick{row_dist(rng_), sign() * 0.001},
            IndexPriceTick{idx_dist(rng_), sign() * 0.25},
            EquityQuoteTick{eq_dist(rng_), sign() * 0.01, 0.0},
            FxRateTick{fx_dist(rng_), sign() * 0.0003},
        };
    }

private:
    std::mt19937 rng_;
};

[[nodiscard]] inline std::unique_ptr<ITickGenerator> CreateDefaultTickGenerator() {
    return std::make_unique<StochasticTickGenerator>();
}

} // namespace bbg::market
