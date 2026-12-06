#pragma once

#include "core/market_types.h"
#include "imgui.h"
#include "theme.h"

namespace bbg::ui {

inline void DrawColoredCellTextRight(const char* text, const ImVec4& color) {
    const float text_w = ImGui::CalcTextSize(text).x;
    const float avail_w = ImGui::GetContentRegionAvail().x;
    if (avail_w > text_w) {
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + avail_w - text_w);
    }
    ImGui::TextColored(color, "%s", text);
}

[[nodiscard]] inline bool DrawClickableMiniBarChartIcon(ImDrawList* dl, ImVec2 pos, float h,
                                                        int row_id) {
    using namespace BloombergTheme;
    ImGui::PushID(row_id);
    const ImVec2 sz_vec(h - 1.0f, h - 1.0f);
    const bool clicked = ImGui::InvisibleButton("##SparkBtn", sz_vec);
    const bool hovered = ImGui::IsItemHovered();
    if (hovered) {
        ImGui::SetTooltip("Click to inspect historical multi-year chart & trendline");
    }
    const ImU32 border_col =
        hovered ? ToU32(Colors::AmberBright) : ToU32(ImVec4(0.25f, 0.55f, 0.85f, 1.0f));
    const ImU32 fill_col =
        hovered ? ToU32(Colors::Amber) : ToU32(ImVec4(0.15f, 0.68f, 0.98f, 1.0f));
    const float sz = h - 3.0f;
    const ImVec2 p0(pos.x + 1.0f, pos.y + 1.5f);
    const ImVec2 p1(p0.x + sz, p0.y + sz);
    dl->AddRect(p0, p1, border_col);
    const float bw = (sz - 4.0f) / 3.0f;
    dl->AddRectFilled(ImVec2(p0.x + 2.0f, p1.y - sz * 0.45f),
                      ImVec2(p0.x + 2.0f + bw - 1.0f, p1.y - 1.5f), fill_col);
    dl->AddRectFilled(ImVec2(p0.x + 2.0f + bw, p1.y - sz * 0.78f),
                      ImVec2(p0.x + 2.0f + bw * 2.0f - 1.0f, p1.y - 1.5f), fill_col);
    dl->AddRectFilled(ImVec2(p0.x + 2.0f + bw * 2.0f, p1.y - sz * 0.60f),
                      ImVec2(p0.x + 2.0f + bw * 3.0f - 1.0f, p1.y - 1.5f), fill_col);
    ImGui::PopID();
    return clicked;
}

inline void RenderRateChangePairCellCached(const RatePair& rp) {
    using namespace BloombergTheme;
    if (rp.flash_dir != 0) {
        const ImU32 flash_bg = (rp.flash_dir > 0)
                                   ? ToU32(ImVec4(0.08f, 0.38f, 0.16f, 0.70f))
                                   : ToU32(ImVec4(0.42f, 0.10f, 0.10f, 0.70f));
        ImGui::TableSetBgColor(ImGuiTableBgTarget_CellBg, flash_bg);
    }

    if (rp.has_value) {
        ImGui::TextColored(Colors::Amber, "%6s", rp.cached_val.data());
    } else {
        ImGui::Text("      ");
    }

    if (rp.has_change) {
        ImGui::SameLine();
        const ImVec4 chg_col = (rp.change >= 0.0) ? Colors::UpGreen : Colors::DownRed;
        DrawColoredCellTextRight(rp.cached_chg.data(), chg_col);
    }
}

} // namespace bbg::ui
