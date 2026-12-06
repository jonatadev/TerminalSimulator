#include "ui/screen_imap_fxc.h"

#include "imgui.h"
#include "theme.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>

namespace bbg::ui {

namespace {

using namespace BloombergTheme;

void RenderImapHeatmapTiles(MarketSimulator& sim, AppState& state, float width, float height) {
    ImGui::BeginChild("##IMAPLeftTiles", ImVec2(width, height), true);
    ImGui::TextColored(Colors::AmberBright,
                       "IMAP <GO> - S&P 500 / GLOBAL SECTOR HEATMAP (Click any block to inspect)");
    ImGui::Separator();

    const auto& tiles = sim.GetHeatmapTiles();
    const float grid_w = ImGui::GetContentRegionAvail().x;
    constexpr int kCols = 4;
    const float tile_w = (grid_w - static_cast<float>(kCols - 1) * 6.0f) / static_cast<float>(kCols);
    constexpr float kTileH = 68.0f;

    std::array<char, 96> label{};
    for (std::size_t i = 0; i < tiles.size(); ++i) {
        if (i % static_cast<std::size_t>(kCols) != 0U) {
            ImGui::SameLine(0, 6.0f);
        }
        const auto& t = tiles[i];
        const float intensity = std::clamp(static_cast<float>(std::abs(t.pct_change) / 4.0), 0.20f, 0.90f);
        const ImVec4 bg_col = (t.pct_change >= 0.0)
                                  ? ImVec4(0.06f, 0.22f + intensity * 0.45f, 0.12f, 1.0f)
                                  : ImVec4(0.28f + intensity * 0.50f, 0.07f, 0.08f, 1.0f);

        ImGui::PushID(static_cast<int>(i));
        ImGui::PushStyleColor(ImGuiCol_Button, bg_col);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, Colors::AmberHeaderBg);
        std::snprintf(label.data(), label.size(), "%s (%s)\n$%.2f\n%+0.2f%%", t.ticker.c_str(),
                      t.sector.c_str(), t.last_price, t.pct_change);
        if (ImGui::Button(label.data(), ImVec2(tile_w, kTileH))) {
            if (sim.SelectEquityByTicker(t.ticker)) {
                state.current_screen = commands::ScreenId::FaFinancials;
            }
        }
        ImGui::PopStyleColor(2);
        ImGui::PopID();
    }
    ImGui::EndChild();
}

void RenderFxcCrossMatrix(const MarketSimulator& sim, float height) {
    ImGui::BeginChild("##FXCRightMatrix", ImVec2(0, height), true);
    ImGui::TextColored(Colors::CyanBlue, "FXC <GO> - LIVE CROSS-CURRENCY SPOT MATRIX");
    ImGui::Separator();

    const auto& currs = sim.GetFXCurrencies();
    const auto& mat = sim.GetFXMatrix();
    const ImGuiTableFlags flags =
        ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp;
    if (ImGui::BeginTable("##FXCTable", 9, flags)) {
        ImGui::TableSetupColumn("BASE \\ QUOTE");
        for (std::size_t c = 0; c < 8; ++c) {
            ImGui::TableSetupColumn(currs[c].c_str());
        }
        ImGui::TableHeadersRow();

        for (std::size_t r = 0; r < 8; ++r) {
            ImGui::TableNextRow(ImGuiTableRowFlags_None, 28.0f);
            ImGui::TableSetColumnIndex(0);
            ImGui::TextColored(Colors::AmberBright, "%s", currs[r].c_str());
            for (std::size_t c = 0; c < 8; ++c) {
                ImGui::TableSetColumnIndex(static_cast<int>(c + 1));
                if (r == c) {
                    ImGui::TextColored(Colors::TextMutedGrey, "1.0000");
                } else {
                    const double v = mat[r][c];
                    ImGui::TextColored(Colors::Amber, (v > 20.0) ? "%.2f" : "%.4f", v);
                }
            }
        }
        ImGui::EndTable();
    }
    ImGui::EndChild();
}

} // namespace

void RenderScreenIMAP(MarketSimulator& sim, AppState& state) {
    ImGui::PushStyleColor(ImGuiCol_ChildBg, Colors::RedBarBg);
    ImGui::BeginChild("##IMAPRedBar", ImVec2(0, 23.0f), false, ImGuiWindowFlags_NoScrollbar);
    ImGui::SetCursorPos(ImVec2(8.0f, 3.0f));
    ImGui::TextColored(Colors::TextWhite,
                       "IMAP / FXC <GO> - S&P 500 EQUITY SECTOR HEATMAP & CROSS-CURRENCY RATES MATRIX");
    ImGui::EndChild();
    ImGui::PopStyleColor();

    const float avail_w = ImGui::GetContentRegionAvail().x;
    const float avail_h = ImGui::GetContentRegionAvail().y;
    RenderImapHeatmapTiles(sim, state, avail_w * 0.54f, avail_h);
    ImGui::SameLine(0, 6.0f);
    RenderFxcCrossMatrix(sim, avail_h);
}

} // namespace bbg::ui
