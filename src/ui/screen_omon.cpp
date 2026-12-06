#include "ui/screen_omon.h"

#include "imgui.h"
#include "implot.h"
#include "theme.h"
#include "ui/screen_fa.h"

#include <cmath>

namespace bbg::ui {

namespace {

using namespace BloombergTheme;

void RefreshOmonCacheIfNeeded(MarketSimulator& sim, EquityProfile& eq, OMONViewState& omon) {
    const std::uint64_t rev = sim.Revision();
    const int eq_idx = sim.GetActiveEquityIndex();
    if (omon.cached_revision == rev && omon.cached_equity_idx == eq_idx &&
        omon.cached_dte == omon.days_to_expiry && omon.cached_rfr == omon.risk_free_pct) {
        return;
    }

    sim.RecomputeBlackScholesChain(eq, omon.days_to_expiry, omon.risk_free_pct * 0.01);
    omon.strikes_cache.clear();
    omon.ivs_cache.clear();
    omon.strikes_cache.reserve(eq.option_chain.size());
    omon.ivs_cache.reserve(eq.option_chain.size());
    for (const auto& r : eq.option_chain) {
        omon.strikes_cache.push_back(r.strike);
        omon.ivs_cache.push_back(r.iv_pct);
    }
    omon.cached_revision = rev;
    omon.cached_equity_idx = eq_idx;
    omon.cached_dte = omon.days_to_expiry;
    omon.cached_rfr = omon.risk_free_pct;
}

void RenderOmonChainTable(const EquityProfile& eq, float width, float height) {
    ImGui::BeginChild("##OMONChainLeft", ImVec2(width, height), true);
    const ImGuiTableFlags flags =
        ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp;
    if (ImGui::BeginTable("##OMONTable", 12, flags)) {
        ImGui::TableSetupColumn("C Bid");
        ImGui::TableSetupColumn("C Ask");
        ImGui::TableSetupColumn("C Delta");
        ImGui::TableSetupColumn("Gamma");
        ImGui::TableSetupColumn("Vega");
        ImGui::TableSetupColumn("STRIKE", ImGuiTableColumnFlags_WidthStretch, 1.25f);
        ImGui::TableSetupColumn("IV %");
        ImGui::TableSetupColumn("P Bid");
        ImGui::TableSetupColumn("P Ask");
        ImGui::TableSetupColumn("P Delta");
        ImGui::TableSetupColumn("C Theta");
        ImGui::TableSetupColumn("P Theta");
        ImGui::TableHeadersRow();

        for (const auto& row : eq.option_chain) {
            const bool is_atm = (std::abs(row.strike - eq.last_price) < (eq.last_price * 0.012));
            ImGui::TableNextRow(ImGuiTableRowFlags_None, 22.0f);
            if (is_atm) {
                ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0,
                                       ToU32(ImVec4(0.18f, 0.24f, 0.34f, 0.85f)));
            }
            ImGui::TableSetColumnIndex(0); ImGui::TextColored(Colors::UpGreen, "%.2f", row.call_bid);
            ImGui::TableSetColumnIndex(1); ImGui::TextColored(Colors::UpGreen, "%.2f", row.call_ask);
            ImGui::TableSetColumnIndex(2); ImGui::TextColored(Colors::TextWhite, "%+.3f", row.call_delta);
            ImGui::TableSetColumnIndex(3); ImGui::TextColored(Colors::TextMutedGrey, "%.4f", row.call_gamma);
            ImGui::TableSetColumnIndex(4); ImGui::TextColored(Colors::TextMutedGrey, "%.3f", row.call_vega);
            ImGui::TableSetColumnIndex(5); ImGui::TextColored(Colors::AmberBright, "%.2f", row.strike);
            ImGui::TableSetColumnIndex(6); ImGui::TextColored(Colors::CyanBlue, "%.1f%%", row.iv_pct);
            ImGui::TableSetColumnIndex(7); ImGui::TextColored(Colors::DownRed, "%.2f", row.put_bid);
            ImGui::TableSetColumnIndex(8); ImGui::TextColored(Colors::DownRed, "%.2f", row.put_ask);
            ImGui::TableSetColumnIndex(9); ImGui::TextColored(Colors::TextWhite, "%+.3f", row.put_delta);
            ImGui::TableSetColumnIndex(10); ImGui::TextColored(Colors::DownRed, "%.3f", row.call_theta);
            ImGui::TableSetColumnIndex(11); ImGui::TextColored(Colors::DownRed, "%.3f", row.put_theta);
        }
        ImGui::EndTable();
    }
    ImGui::EndChild();
}

void RenderOmonVolSmile(const OMONViewState& omon, float height) {
    ImGui::BeginChild("##OMONSmileRight", ImVec2(0, height), true);
    ImGui::TextColored(Colors::CyanBlue, "OVDV <GO> - Implied Volatility Smile");
    ImGui::Separator();
    if (ImPlot::BeginPlot("##VolSmilePlot", ImVec2(-1, -1))) {
        ImPlot::SetupAxes("Strike Price ($)", "Implied Volatility (%)");
        ImPlot::SetNextLineStyle(Colors::AmberBright, 2.4f);
        ImPlot::PlotLine("IV Smile", omon.strikes_cache.data(), omon.ivs_cache.data(),
                         static_cast<int>(omon.strikes_cache.size()));
        ImPlot::SetNextMarkerStyle(ImPlotMarker_Circle, 5.0f, Colors::CyanBlue, IMPLOT_AUTO,
                                   Colors::CyanBlue);
        ImPlot::PlotScatter("Strikes", omon.strikes_cache.data(), omon.ivs_cache.data(),
                            static_cast<int>(omon.strikes_cache.size()));
        ImPlot::EndPlot();
    }
    ImGui::EndChild();
}

} // namespace

void RenderScreenOMON(MarketSimulator& sim, AppState& state) {
    auto& eq = sim.GetActiveEquityMut();
    RenderFAQuoteBanner(sim);

    ImGui::PushStyleColor(ImGuiCol_ChildBg, Colors::RedBarBg);
    ImGui::BeginChild("##OMONRedBar", ImVec2(0, 25.0f), false, ImGuiWindowFlags_NoScrollbar);
    ImGui::SetCursorPos(ImVec2(8.0f, 3.0f));
    ImGui::TextColored(Colors::TextWhite,
                       "OMON <GO> - OPTIONS MONITOR & REAL-TIME BLACK-SCHOLES GREEKS (%s)",
                       eq.full_name.c_str());
    ImGui::SameLine(560.0f);
    ImGui::TextColored(Colors::AmberBright, "Days to Expiry:");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(100.0f);
    ImGui::SliderFloat("##OMONDTE", &state.omon.days_to_expiry, 7.0f, 180.0f, "%.0f DTE");
    ImGui::SameLine();
    ImGui::TextColored(Colors::AmberBright, "Risk-Free Rate:");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(80.0f);
    ImGui::SliderFloat("##OMONRFR", &state.omon.risk_free_pct, 0.5f, 6.0f, "%.2f%%");
    ImGui::EndChild();
    ImGui::PopStyleColor();

    RefreshOmonCacheIfNeeded(sim, eq, state.omon);

    const float avail_w = ImGui::GetContentRegionAvail().x;
    const float avail_h = ImGui::GetContentRegionAvail().y;
    RenderOmonChainTable(eq, avail_w * 0.68f, avail_h);
    ImGui::SameLine(0, 6.0f);
    RenderOmonVolSmile(state.omon, avail_h);
}

} // namespace bbg::ui
