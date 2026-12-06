#include "ui/screen_gp.h"

#include "imgui.h"
#include "implot.h"
#include "implot_internal.h"
#include "theme.h"
#include "ui/screen_fa.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace bbg::ui {

namespace {

using namespace BloombergTheme;

void PlotOHLCCandlesticks(const char* label_id, const double* xs, const double* opens,
                          const double* closes, const double* lows, const double* highs, int count) {
    ImDrawList* draw_list = ImPlot::GetPlotDrawList();
    constexpr double kHalfWidth = 0.34;
    if (!ImPlot::BeginItem(label_id)) {
        return;
    }
    ImPlot::GetCurrentItem()->Color = IM_COL32(46, 209, 89, 255);
    for (int i = 0; i < count; ++i) {
        const ImVec2 open_pos = ImPlot::PlotToPixels(xs[i] - kHalfWidth, opens[i]);
        const ImVec2 close_pos = ImPlot::PlotToPixels(xs[i] + kHalfWidth, closes[i]);
        const ImVec2 low_pos = ImPlot::PlotToPixels(xs[i], lows[i]);
        const ImVec2 high_pos = ImPlot::PlotToPixels(xs[i], highs[i]);

        const ImU32 color = (closes[i] >= opens[i]) ? ToU32(Colors::UpGreen) : ToU32(Colors::DownRed);
        draw_list->AddLine(low_pos, high_pos, color, 1.2f);
        const float y_min = std::min(open_pos.y, close_pos.y);
        float y_max = std::max(open_pos.y, close_pos.y);
        if (std::abs(y_max - y_min) < 1.5f) {
            y_max = y_min + 1.5f;
        }
        draw_list->AddRectFilled(ImVec2(open_pos.x, y_min), ImVec2(close_pos.x, y_max), color);
    }
    ImPlot::EndItem();
}

void RenderGPCandlestickPanel(const EquityProfile& eq, GPViewState& gp, float width, float height) {
    ImGui::BeginChild("##GPChartLeft", ImVec2(width, height), true);
    ImGui::TextColored(Colors::AmberBright, "%s %s - GP <GO> Techs:", eq.ticker.c_str(),
                       eq.exchange.c_str());
    ImGui::SameLine();
    ImGui::Checkbox("SMA(20/50)", &gp.show_sma);
    ImGui::SameLine();
    ImGui::Checkbox("Bollinger(20,2)", &gp.show_bollinger);
    ImGui::SameLine();
    ImGui::Checkbox("RSI(14)", &gp.show_rsi);
    ImGui::Separator();

    const int n = static_cast<int>(eq.price_history.size());
    if (std::cmp_not_equal(gp.x_axis_cache.size(), n)) {
        gp.x_axis_cache.resize(static_cast<std::size_t>(n));
        for (int i = 0; i < n; ++i) {
            gp.x_axis_cache[static_cast<std::size_t>(i)] = static_cast<double>(i + 1);
        }
    }
    const auto& xs = gp.x_axis_cache;
    const float plot_h = ImGui::GetContentRegionAvail().y;
    const float main_ratio = gp.show_rsi ? 0.54f : 0.72f;

    if (ImPlot::BeginPlot("##CandlestickPlot", ImVec2(-1, plot_h * main_ratio))) {
        ImPlot::SetupAxes("Trading Days (90D)", "Price (USD)");
        if (gp.show_bollinger) {
            ImPlot::SetNextFillStyle(ImVec4(0.30f, 0.55f, 0.90f, 0.14f));
            ImPlot::PlotShaded("BB Band", xs.data(), eq.bb_upper.data(), eq.bb_lower.data(), n);
            ImPlot::SetNextLineStyle(ImVec4(0.45f, 0.70f, 0.95f, 0.65f), 1.0f);
            ImPlot::PlotLine("BB Upper", xs.data(), eq.bb_upper.data(), n);
            ImPlot::SetNextLineStyle(ImVec4(0.45f, 0.70f, 0.95f, 0.65f), 1.0f);
            ImPlot::PlotLine("BB Lower", xs.data(), eq.bb_lower.data(), n);
        }

        PlotOHLCCandlesticks("OHLC Candles", xs.data(), eq.ohlc_open.data(), eq.ohlc_close.data(),
                             eq.ohlc_low.data(), eq.ohlc_high.data(), n);

        if (gp.show_sma) {
            ImPlot::SetNextLineStyle(Colors::AmberBright, 1.8f);
            ImPlot::PlotLine("SMA 20", xs.data(), eq.sma20.data(), n);
            ImPlot::SetNextLineStyle(Colors::CyanBlue, 1.8f);
            ImPlot::PlotLine("SMA 50", xs.data(), eq.sma50.data(), n);
        }

        if (ImPlot::IsPlotHovered() && n > 0) {
            const ImPlotPoint mouse = ImPlot::GetPlotMousePos();
            const int day_idx = std::clamp(static_cast<int>(std::round(mouse.x)) - 1, 0, n - 1);
            const auto d = static_cast<std::size_t>(day_idx);
            ImGui::BeginTooltip();
            ImGui::TextColored(Colors::AmberBright, "%s - Day %d OHLCV", eq.ticker.c_str(),
                               day_idx + 1);
            ImGui::Text("Open:  $%.2f   High:  $%.2f", eq.ohlc_open[d], eq.ohlc_high[d]);
            ImGui::Text("Low:   $%.2f   Close: $%.2f", eq.ohlc_low[d], eq.ohlc_close[d]);
            ImGui::TextColored(Colors::CyanBlue, "SMA20: $%.2f   RSI14: %.1f", eq.sma20[d],
                               eq.rsi14[d]);
            ImGui::EndTooltip();
        }
        ImPlot::EndPlot();
    }

    if (gp.show_rsi && ImPlot::BeginPlot("##RSIPlot", ImVec2(-1, plot_h * 0.22f))) {
        ImPlot::SetupAxes("", "RSI(14)");
        ImPlot::SetupAxisLimits(ImAxis_Y1, 0.0, 100.0);
        const std::array<double, 2> ob = {70.0, 70.0};
        const std::array<double, 2> os = {30.0, 30.0};
        const std::array<double, 2> x_lim = {1.0, static_cast<double>(n)};
        ImPlot::SetNextLineStyle(Colors::DownRed, 1.0f);
        ImPlot::PlotLine("Overbought 70", x_lim.data(), ob.data(), 2);
        ImPlot::SetNextLineStyle(Colors::UpGreen, 1.0f);
        ImPlot::PlotLine("Oversold 30", x_lim.data(), os.data(), 2);
        ImPlot::SetNextLineStyle(Colors::AmberBright, 1.8f);
        ImPlot::PlotLine("RSI(14)", xs.data(), eq.rsi14.data(), n);
        ImPlot::EndPlot();
    }

    if (ImPlot::BeginPlot("##VolumePlot", ImVec2(-1, -1))) {
        ImPlot::SetupAxes("Trading Days (90D)", "Volume");
        ImPlot::SetNextFillStyle(ImVec4(0.25f, 0.58f, 0.88f, 0.65f));
        ImPlot::PlotBars("Volume", xs.data(), eq.ohlc_volume.data(), n, 0.65);
        ImPlot::EndPlot();
    }
    ImGui::EndChild();
}

void RenderYieldCurvePanel(const MarketSimulator& sim, float height) {
    ImGui::BeginChild("##GCCurveRight", ImVec2(0, height), true);
    ImGui::TextColored(Colors::CyanBlue, "US Swaps & Treasury Yield Curve - GC / USSW <GO> Live Curve");
    ImGui::Separator();

    if (ImPlot::BeginPlot("##YieldCurvePlot", ImVec2(-1, -1))) {
        ImPlot::SetupAxes("Maturity Tenor (Years)", "Yield / Rate (%)");
        constexpr std::array<double, 7> kTenors = {2.0, 3.0, 4.0, 5.0, 7.0, 10.0, 30.0};
        std::array<double, 7> gv_y{};
        std::array<double, 7> swp_y{};
        const auto& rows = sim.GetUSSWRows();
        for (std::size_t i = 0; i < 7 && i < rows.size(); ++i) {
            gv_y[i] = rows[i].gv_ask_chg.value;
            swp_y[i] = rows[i].swap_mid.value;
        }
        ImPlot::SetNextLineStyle(Colors::UpGreen, 2.2f);
        ImPlot::PlotLine("US Govt Ask Yield", kTenors.data(), gv_y.data(), 7);
        ImPlot::SetNextMarkerStyle(ImPlotMarker_Circle, 5.0f, Colors::UpGreen, IMPLOT_AUTO,
                                   Colors::UpGreen);
        ImPlot::PlotScatter("US Govt Ask Yield", kTenors.data(), gv_y.data(), 7);

        ImPlot::SetNextLineStyle(Colors::AmberBright, 2.2f);
        ImPlot::PlotLine("US Swap Mid Rate", kTenors.data(), swp_y.data(), 7);
        ImPlot::SetNextMarkerStyle(ImPlotMarker_Square, 5.0f, Colors::AmberBright, IMPLOT_AUTO,
                                   Colors::AmberBright);
        ImPlot::PlotScatter("US Swap Mid Rate", kTenors.data(), swp_y.data(), 7);
        ImPlot::EndPlot();
    }
    ImGui::EndChild();
}

} // namespace

void RenderScreenGP(const MarketSimulator& sim, AppState& state) {
    const auto& eq = sim.GetActiveEquity();
    RenderFAQuoteBanner(sim);

    const float avail_w = ImGui::GetContentRegionAvail().x;
    const float avail_h = ImGui::GetContentRegionAvail().y;
    RenderGPCandlestickPanel(eq, state.gp, avail_w * 0.56f - 3.0f, avail_h);
    ImGui::SameLine(0, 6.0f);
    RenderYieldCurvePanel(sim, avail_h);
}

} // namespace bbg::ui
