#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <span>
#include <vector>

namespace bbg::quant {

/**
 * @brief Closed-form European option pricing and first/second-order Greeks.
 */
struct BlackScholesResult {
    double call_price = 0.0;
    double put_price = 0.0;
    double call_delta = 0.0;
    double put_delta = 0.0;
    double gamma = 0.0;
    double vega = 0.0;       // per 1% volatility change
    double call_theta = 0.0; // per calendar day
    double put_theta = 0.0;  // per calendar day
};

/**
 * @brief Standard normal cumulative distribution function Phi(x).
 * @param x Standardized quantile.
 * @return Probability P(Z <= x) in [0, 1].
 */
[[nodiscard]] inline double NormalCDF(double x) noexcept {
    return 0.5 * std::erfc(-x / std::numbers::sqrt2);
}

/**
 * @brief Standard normal probability density function phi(x).
 * @param x Standardized quantile.
 * @return Density value at x.
 */
[[nodiscard]] inline double NormalPDF(double x) noexcept {
    constexpr double kInvSqrt2Pi = 0.39894228040143267794;
    return kInvSqrt2Pi * std::exp(-0.5 * x * x);
}

/**
 * @brief Computes European Call/Put prices and Greeks via Black-Scholes-Merton.
 * @param spot Underlying spot price (clamped to >= 1e-6).
 * @param strike Option strike price (clamped to >= 1e-6).
 * @param time_years Time to maturity in years (clamped to >= 1e-6).
 * @param volatility Annualized implied volatility (clamped to [1e-4, 5.0]).
 * @param risk_free_rate Continuously compounded risk-free rate.
 * @return Option prices and Greeks (vega per 1% vol, theta per calendar day).
 * @thread_safety Pure function; safe to call concurrently from any thread.
 */
[[nodiscard]] inline BlackScholesResult PriceEuropeanOption(double spot, double strike, double time_years,
                                                            double volatility,
                                                            double risk_free_rate) noexcept {
    BlackScholesResult res{};
    const double s = std::max(1e-6, spot);
    const double k = std::max(1e-6, strike);
    const double t = std::max(1e-6, time_years);
    const double sigma = std::clamp(volatility, 1e-4, 5.0);
    const double r = risk_free_rate;

    const double sqrt_t = std::sqrt(t);
    const double d1 = (std::log(s / k) + (r + 0.5 * sigma * sigma) * t) / (sigma * sqrt_t);
    const double d2 = d1 - sigma * sqrt_t;

    const double df = std::exp(-r * t);
    const double nd1 = NormalCDF(d1);
    const double nd2 = NormalCDF(d2);
    const double n_minus_d1 = NormalCDF(-d1);
    const double n_minus_d2 = NormalCDF(-d2);
    const double pdf_d1 = NormalPDF(d1);

    res.call_price = s * nd1 - k * df * nd2;
    res.put_price = k * df * n_minus_d2 - s * n_minus_d1;

    res.call_delta = nd1;
    res.put_delta = nd1 - 1.0;
    res.gamma = pdf_d1 / (s * sigma * sqrt_t);
    res.vega = s * pdf_d1 * sqrt_t * 0.01;
    res.call_theta = (-(s * pdf_d1 * sigma) / (2.0 * sqrt_t) - r * k * df * nd2) / 365.0;
    res.put_theta = (-(s * pdf_d1 * sigma) / (2.0 * sqrt_t) + r * k * df * n_minus_d2) / 365.0;
    return res;
}

struct TechnicalSeries {
    std::vector<double> sma20;
    std::vector<double> sma50;
    std::vector<double> bb_upper;
    std::vector<double> bb_lower;
    std::vector<double> rsi14;
};

/**
 * @brief Computes SMA(20), SMA(50), Bollinger Bands(20,2), and RSI(14) in O(N) time.
 * @param prices Contiguous span of historical closing prices.
 * @param out Caller-owned reusable output buffers (zero steady-state heap allocations).
 * @thread_safety Reentrant when callers supply distinct @p out instances.
 */
inline void ComputeTechnicalsInto(std::span<const double> prices, TechnicalSeries& out) {
    const std::size_t n = prices.size();
    out.sma20.resize(n);
    out.sma50.resize(n);
    out.bb_upper.resize(n);
    out.bb_lower.resize(n);
    out.rsi14.resize(n);

    if (n == 0) {
        return;
    }

    // Shift by prices[0] for numerically stable O(1) sliding variance (avoids catastrophic cancellation).
    const double base = prices[0];
    double sum20 = 0.0;
    double sum20_sq = 0.0;
    double sum50 = 0.0;
    double gains14 = 0.0;
    double losses14 = 0.0;

    out.rsi14[0] = 50.0;

    for (std::size_t i = 0; i < n; ++i) {
        const double p = prices[i];
        const double shifted = p - base;

        // 20-period sliding SMA + Bollinger Bands (20, 2)
        sum20 += shifted;
        sum20_sq += shifted * shifted;
        if (i >= 20U) {
            const double old_s = prices[i - 20U] - base;
            sum20 -= old_s;
            sum20_sq -= old_s * old_s;
        }
        const double c20 = static_cast<double>(std::min<std::size_t>(i + 1U, 20U));
        const double mean20_shifted = sum20 / c20;
        const double mean20 = base + mean20_shifted;
        const double variance = std::max(0.0, (sum20_sq / c20) - (mean20_shifted * mean20_shifted));
        const double stdev = std::sqrt(variance);

        out.sma20[i] = mean20;
        out.bb_upper[i] = mean20 + 2.0 * stdev;
        out.bb_lower[i] = mean20 - 2.0 * stdev;

        // 50-period sliding SMA
        sum50 += p;
        if (i >= 50U) {
            sum50 -= prices[i - 50U];
        }
        const double c50 = static_cast<double>(std::min<std::size_t>(i + 1U, 50U));
        out.sma50[i] = sum50 / c50;

        // 14-period sliding RSI
        if (i >= 1U) {
            const double diff = prices[i] - prices[i - 1U];
            if (diff >= 0.0) {
                gains14 += diff;
            } else {
                losses14 -= diff;
            }
            if (i >= 15U) {
                const double old_diff = prices[i - 14U] - prices[i - 15U];
                if (old_diff >= 0.0) {
                    gains14 -= old_diff;
                } else {
                    losses14 += old_diff;
                }
            }
            const double count_k = static_cast<double>(std::min<std::size_t>(i, 14U));
            const double avg_g = std::max(0.0, gains14) / count_k;
            const double avg_l = std::max(0.0, losses14) / count_k;
            if (avg_l < 1e-9) {
                out.rsi14[i] = (avg_g < 1e-9) ? 50.0 : 100.0;
            } else {
                const double rs = avg_g / avg_l;
                out.rsi14[i] = 100.0 - (100.0 / (1.0 + rs));
            }
        }
    }
}

[[nodiscard]] inline TechnicalSeries ComputeTechnicals(std::span<const double> prices) {
    TechnicalSeries out;
    ComputeTechnicalsInto(prices, out);
    return out;
}

} // namespace bbg::quant
