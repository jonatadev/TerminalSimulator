#pragma once
#include <span>
#include <vector>
#include <cmath>
#include <algorithm>
#include <numbers>

namespace QuantMath {

struct BlackScholesResult {
    double call_price = 0.0;
    double put_price  = 0.0;
    double call_delta = 0.0;
    double put_delta  = 0.0;
    double gamma      = 0.0;
    double vega       = 0.0; // per 1% vol change
    double call_theta = 0.0; // per calendar day
    double put_theta  = 0.0; // per calendar day
};

[[nodiscard]] inline double NormalCDF(double x) noexcept {
    return 0.5 * std::erfc(-x / std::numbers::sqrt2);
}

[[nodiscard]] inline double NormalPDF(double x) noexcept {
    constexpr double kInvSqrt2Pi = 0.39894228040143267794;
    return kInvSqrt2Pi * std::exp(-0.5 * x * x);
}

[[nodiscard]] inline BlackScholesResult PriceEuropeanOption(
    double spot, double strike, double time_years, double volatility, double risk_free_rate) noexcept {
    BlackScholesResult res{};
    const double S = std::max(1e-6, spot);
    const double K = std::max(1e-6, strike);
    const double T = std::max(1e-6, time_years);
    const double sigma = std::clamp(volatility, 1e-4, 5.0);
    const double r = risk_free_rate;

    const double sqrtT = std::sqrt(T);
    const double d1 = (std::log(S / K) + (r + 0.5 * sigma * sigma) * T) / (sigma * sqrtT);
    const double d2 = d1 - sigma * sqrtT;

    const double df = std::exp(-r * T);
    const double nd1 = NormalCDF(d1);
    const double nd2 = NormalCDF(d2);
    const double n_minus_d1 = NormalCDF(-d1);
    const double n_minus_d2 = NormalCDF(-d2);
    const double pdf_d1 = NormalPDF(d1);

    res.call_price = S * nd1 - K * df * nd2;
    res.put_price  = K * df * n_minus_d2 - S * n_minus_d1;

    res.call_delta = nd1;
    res.put_delta  = nd1 - 1.0;
    res.gamma      = pdf_d1 / (S * sigma * sqrtT);
    res.vega       = S * pdf_d1 * sqrtT * 0.01;
    res.call_theta = (-(S * pdf_d1 * sigma) / (2.0 * sqrtT) - r * K * df * nd2) / 365.0;
    res.put_theta  = (-(S * pdf_d1 * sigma) / (2.0 * sqrtT) + r * K * df * n_minus_d2) / 365.0;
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
    out.sma20.resize(static_cast<size_t>(n), 0.0);
    out.sma50.resize(static_cast<size_t>(n), 0.0);
    out.bb_upper.resize(static_cast<size_t>(n), 0.0);
    out.bb_lower.resize(static_cast<size_t>(n), 0.0);
    out.rsi14.resize(static_cast<size_t>(n), 50.0);

    for (int i = 0; i < n; ++i) {
        double s20 = 0.0;
        int c20 = 0;
        for (int j = std::max(0, i - 19); j <= i; ++j) {
            s20 += prices[static_cast<size_t>(j)];
            ++c20;
        }
        const double mean20 = s20 / c20;
        out.sma20[static_cast<size_t>(i)] = mean20;

        double var_sum = 0.0;
        for (int j = std::max(0, i - 19); j <= i; ++j) {
            const double d = prices[static_cast<size_t>(j)] - mean20;
            var_sum += d * d;
        }
        const double stdev = std::sqrt(var_sum / c20);
        out.bb_upper[static_cast<size_t>(i)] = mean20 + 2.0 * stdev;
        out.bb_lower[static_cast<size_t>(i)] = mean20 - 2.0 * stdev;

        double s50 = 0.0;
        int c50 = 0;
        for (int j = std::max(0, i - 49); j <= i; ++j) {
            s50 += prices[static_cast<size_t>(j)];
            ++c50;
        }
        out.sma50[static_cast<size_t>(i)] = s50 / c50;

        if (i >= 1) {
            double gains = 0.0;
            double losses = 0.0;
            const int start_k = std::max(1, i - 13);
            const int count_k = i - start_k + 1;
            for (int k = start_k; k <= i; ++k) {
                const double diff = prices[static_cast<size_t>(k)] - prices[static_cast<size_t>(k - 1)];
                if (diff >= 0.0) gains += diff;
                else losses -= diff;
            }
            const double avg_g = gains / count_k;
            const double avg_l = losses / count_k;
            if (avg_l < 1e-9) {
                out.rsi14[static_cast<size_t>(i)] = (avg_g < 1e-9) ? 50.0 : 100.0;
            } else {
                const double rs = avg_g / avg_l;
                out.rsi14[static_cast<size_t>(i)] = 100.0 - (100.0 / (1.0 + rs));
            }
        }
    }
    return out;
}

} // namespace QuantMath
