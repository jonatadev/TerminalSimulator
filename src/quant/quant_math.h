#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <numbers>
#include <span>
#include <vector>

namespace bbg::quant {

struct BlackScholesResult {
    double call_price = 0.0;
    double put_price = 0.0;
    double call_delta = 0.0;
    double put_delta = 0.0;
    double gamma = 0.0;
    double vega = 0.0;        // per 1% volatility change
    double call_theta = 0.0;  // per calendar day
    double put_theta = 0.0;   // per calendar day
};

[[nodiscard]] inline double NormalCDF(double x) noexcept {
    return 0.5 * std::erfc(-x / std::numbers::sqrt2);
}

[[nodiscard]] inline double NormalPDF(double x) noexcept {
    constexpr double kInvSqrt2Pi = 0.39894228040143267794;
    return kInvSqrt2Pi * std::exp(-0.5 * x * x);
}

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

[[nodiscard]] inline TechnicalSeries ComputeTechnicals(std::span<const double> prices) {
    TechnicalSeries out;
    const int n = static_cast<int>(prices.size());
    const auto sz = static_cast<std::size_t>(n);
    out.sma20.resize(sz, 0.0);
    out.sma50.resize(sz, 0.0);
    out.bb_upper.resize(sz, 0.0);
    out.bb_lower.resize(sz, 0.0);
    out.rsi14.resize(sz, 50.0);

    for (int i = 0; i < n; ++i) {
        double s20 = 0.0;
        int c20 = 0;
        for (int j = std::max(0, i - 19); j <= i; ++j) {
            s20 += prices[static_cast<std::size_t>(j)];
            ++c20;
        }
        const double mean20 = s20 / c20;
        out.sma20[static_cast<std::size_t>(i)] = mean20;

        double var_sum = 0.0;
        for (int j = std::max(0, i - 19); j <= i; ++j) {
            const double d = prices[static_cast<std::size_t>(j)] - mean20;
            var_sum += d * d;
        }
        const double stdev = std::sqrt(var_sum / c20);
        out.bb_upper[static_cast<std::size_t>(i)] = mean20 + 2.0 * stdev;
        out.bb_lower[static_cast<std::size_t>(i)] = mean20 - 2.0 * stdev;

        double s50 = 0.0;
        int c50 = 0;
        for (int j = std::max(0, i - 49); j <= i; ++j) {
            s50 += prices[static_cast<std::size_t>(j)];
            ++c50;
        }
        out.sma50[static_cast<std::size_t>(i)] = s50 / c50;

        if (i >= 1) {
            double gains = 0.0;
            double losses = 0.0;
            const int start_k = std::max(1, i - 13);
            const int count_k = i - start_k + 1;
            for (int k = start_k; k <= i; ++k) {
                const double diff =
                    prices[static_cast<std::size_t>(k)] - prices[static_cast<std::size_t>(k - 1)];
                if (diff >= 0.0) {
                    gains += diff;
                } else {
                    losses -= diff;
                }
            }
            const double avg_g = gains / count_k;
            const double avg_l = losses / count_k;
            if (avg_l < 1e-9) {
                out.rsi14[static_cast<std::size_t>(i)] = (avg_g < 1e-9) ? 50.0 : 100.0;
            } else {
                const double rs = avg_g / avg_l;
                out.rsi14[static_cast<std::size_t>(i)] = 100.0 - (100.0 / (1.0 + rs));
            }
        }
    }
    return out;
}

} // namespace bbg::quant
