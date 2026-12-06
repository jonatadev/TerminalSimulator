#include "ui/screen_ussw.h"

#include "core/format_utils.h"
#include "core/time_utils.h"
#include "imgui.h"
#include "theme.h"
#include "ui/ui_widgets.h"

#include <array>

namespace bbg::ui {

using namespace BloombergTheme;

void RenderUSSWRedHeaderBar(MarketSimulator& sim) {
    ImGui::PushStyleColor(ImGuiCol_ChildBg, Colors::RedBarBg);
    ImGui::BeginChild("##USSWRedBar", ImVec2(0, 23.0f), false, ImGuiWindowFlags_NoScrollbar);

    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 p = ImGui::GetWindowPos();
    const ImVec2 s = ImGui::GetWindowSize();
    dl->AddLine(ImVec2(p.x, p.y), ImVec2(p.x + s.x, p.y),
                ToU32(ImVec4(0.85f, 0.25f, 0.28f, 1.0f)));

    ImGui::SetCursorPosY(2.0f);
    ImGui::PushStyleColor(ImGuiCol_Button, Colors::RedBarBg);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, Colors::RedBarHover);
    ImGui::PushStyleColor(ImGuiCol_Text, Colors::TextWhite);
    if (ImGui::Button("  97) Regions  v  ", ImVec2(145.0f, 19.0f))) {
        ImGui::OpenPopup("USSWRegionsPopup");
    }
    ImGui::SameLine(0, 4);
    if (ImGui::Button("  98) Settings  v ", ImVec2(145.0f, 19.0f))) {
        ImGui::OpenPopup("USSWSettingsPopup");
    }
    ImGui::PopStyleColor(3);

    if (ImGui::BeginPopup("USSWRegionsPopup")) {
        ImGui::MenuItem("1) United States (USSW)", nullptr, true);
        ImGui::MenuItem("2) Eurozone (EUSW)");
        ImGui::MenuItem("3) United Kingdom (BPSW)");
        ImGui::MenuItem("4) Japan (JYSW)");
        ImGui::MenuItem("5) Brazil DI Swaps (BZSW)");
        ImGui::EndPopup();
    }
    if (ImGui::BeginPopup("USSWSettingsPopup")) {
        bool lt = sim.IsLiveTicksEnabled();
        if (ImGui::Checkbox("Enable Real-Time Market Ticks", &lt)) {
            sim.SetLiveTicksEnabled(lt);
        }
        ImGui::MenuItem("Show Spread in bps", nullptr, true);
        ImGui::MenuItem("Highlight Flash Ticks", nullptr, true);
        ImGui::EndPopup();
    }

    std::array<char, 16> time_buf{};
    (void)FormatLocalTimeHMS(time_buf.data(), time_buf.size());
    ImGui::SameLine(375.0f);
    ImGui::TextColored(Colors::TextWhite, "%s", time_buf.data());

    const char* title = "Swaps Markets: United States";
    const float tw = ImGui::CalcTextSize(title).x;
    ImGui::SameLine(s.x - tw - 18.0f);
    ImGui::TextColored(Colors::TextWhite, "%s", title);

    ImGui::EndChild();
    ImGui::PopStyleColor();
}

void RenderUSSWTopMatrix(const MarketSimulator& sim) {
    const ImGuiTableFlags flags =
        ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp;
    if (!ImGui::BeginTable("##USSWTopMatrix", 9, flags, ImVec2(0, 192.0f))) {
        return;
    }

    ImGui::TableSetupColumn("GV Ask/Chg", ImGuiTableColumnFlags_WidthStretch, 1.35f);
    ImGui::TableSetupColumn("Swp/Govt", ImGuiTableColumnFlags_WidthStretch, 1.15f);
    ImGui::TableSetupColumn("Swap Mid", ImGuiTableColumnFlags_WidthStretch, 1.25f);
    ImGui::TableSetupColumn("FNMA", ImGuiTableColumnFlags_WidthStretch, 0.65f);
    ImGui::TableSetupColumn("FN/GV", ImGuiTableColumnFlags_WidthStretch, 1.05f);
    ImGui::TableSetupColumn("FN/SW", ImGuiTableColumnFlags_WidthStretch, 1.05f);
    ImGui::TableSetupColumn("FHLMC", ImGuiTableColumnFlags_WidthStretch, 0.65f);
    ImGui::TableSetupColumn("FH/GV", ImGuiTableColumnFlags_WidthStretch, 1.05f);
    ImGui::TableSetupColumn("FH/SW", ImGuiTableColumnFlags_WidthStretch, 1.05f);
    ImGui::TableHeadersRow();

    std::array<char, 24> buf{};
    for (const auto& row : sim.GetUSSWRows()) {
        ImGui::TableNextRow(ImGuiTableRowFlags_None, 22.0f);
        ImGui::TableSetColumnIndex(0);
        ImGui::TextColored(Colors::TextWhite, "%-3s", row.tenor.c_str());
        ImGui::SameLine(34.0f);
        RenderRateChangePairCellCached(row.gv_ask_chg);

        ImGui::TableSetColumnIndex(1);
        RenderRateChangePairCellCached(row.swp_govt);

        ImGui::TableSetColumnIndex(2);
        RenderRateChangePairCellCached(row.swap_mid);

        ImGui::TableSetColumnIndex(3);
        if (row.has_fnma) {
            (void)FormatFixed(buf.data(), buf.size(), row.fnma, 3);
            DrawColoredCellTextRight(buf.data(), Colors::Amber);
        }

        ImGui::TableSetColumnIndex(4);
        RenderRateChangePairCellCached(row.fn_gv);

        ImGui::TableSetColumnIndex(5);
        RenderRateChangePairCellCached(row.fn_sw);

        ImGui::TableSetColumnIndex(6);
        if (row.has_fhlmc) {
            (void)FormatFixed(buf.data(), buf.size(), row.fhlmc, 3);
            DrawColoredCellTextRight(buf.data(), Colors::Amber);
        }

        ImGui::TableSetColumnIndex(7);
        RenderRateChangePairCellCached(row.fh_gv);

        ImGui::TableSetColumnIndex(8);
        RenderRateChangePairCellCached(row.fh_sw);
    }
    ImGui::EndTable();
}

void RenderUSSWIndexCards(const MarketSimulator& sim) {
    ImGui::Dummy(ImVec2(0, 4.0f));
    const auto& indices = sim.GetIndices();
    const float total_w = ImGui::GetContentRegionAvail().x;
    const float gap = 6.0f;
    const float card_w = (total_w - gap * 3.0f) / 4.0f;

    std::array<char, 32> price_buf{};
    std::array<char, 32> chg_buf{};
    for (std::size_t i = 0; i < indices.size(); ++i) {
        if (i > 0) {
            ImGui::SameLine(0, gap);
        }
        ImGui::PushID(static_cast<int>(i));
        ImGui::BeginChild("##IdxCard", ImVec2(card_w, 50.0f), true, ImGuiWindowFlags_NoScrollbar);

        ImDrawList* dl = ImGui::GetWindowDrawList();
        const ImVec2 p = ImGui::GetWindowPos();
        const ImVec2 s = ImGui::GetWindowSize();
        dl->AddRectFilled(p, ImVec2(p.x + s.x, p.y + 22.0f), ToU32(Colors::BgHeaderGrey));
        dl->AddLine(ImVec2(p.x, p.y + 22.0f), ImVec2(p.x + s.x, p.y + 22.0f),
                    ToU32(Colors::GridBorder));

        ImGui::SetCursorPos(ImVec2(6.0f, 3.0f));
        ImGui::TextColored(Colors::TextWhite, "%s", indices[i].title.c_str());

        ImGui::SetCursorPos(ImVec2(6.0f, 26.0f));
        ImGui::TextColored(Colors::TextWhite, "%s", indices[i].symbol.c_str());

        (void)FormatFixed(price_buf.data(), price_buf.size(), indices[i].price, 2, false);
        (void)FormatFixed(chg_buf.data(), chg_buf.size(), indices[i].change, 2, true);

        ImGui::SameLine(card_w * 0.43f);
        ImGui::TextColored(Colors::Amber, "%s", price_buf.data());
        ImGui::SameLine();
        DrawColoredCellTextRight(chg_buf.data(),
                                 indices[i].change >= 0.0 ? Colors::UpGreen : Colors::DownRed);

        ImGui::EndChild();
        ImGui::PopID();
    }
    ImGui::Dummy(ImVec2(0, 4.0f));
}

void RenderUSSWBottomSection(const MarketSimulator& sim) {
    const float avail_w = ImGui::GetContentRegionAvail().x;
    const float avail_h = ImGui::GetContentRegionAvail().y;
    const float w_cash = avail_w * 0.195f;
    const float w_fut = avail_w * 0.270f;
    const float w_swp = avail_w - w_cash - w_fut - 8.0f;
    const ImGuiTableFlags tflags =
        ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp;

    std::array<char, 32> buf{};
    if (ImGui::BeginTable("##CashMarketTable", 1, tflags, ImVec2(w_cash, avail_h))) {
        ImGui::TableSetupColumn("Cash Market");
        ImGui::TableHeadersRow();
        for (const auto& item : sim.GetCashRates()) {
            ImGui::TableNextRow(ImGuiTableRowFlags_None, 22.0f);
            ImGui::TableSetColumnIndex(0);
            ImGui::TextColored(Colors::TextWhite, "%s", item.name.c_str());
            ImGui::SameLine();
            (void)FormatFixed(buf.data(), buf.size(), item.rate, 5);
            DrawColoredCellTextRight(buf.data(), Colors::Amber);
        }
        ImGui::EndTable();
    }

    ImGui::SameLine(0, 4.0f);
    if (ImGui::BeginTable("##ActiveFuturesTable", 1, tflags, ImVec2(w_fut, avail_h))) {
        ImGui::TableSetupColumn("Active Futures");
        ImGui::TableHeadersRow();
        for (const auto& fut : sim.GetFutures()) {
            ImGui::TableNextRow(ImGuiTableRowFlags_None, 22.0f);
            ImGui::TableSetColumnIndex(0);
            ImGui::TextColored(Colors::TextWhite, "%-11s", fut.name.c_str());
            ImGui::SameLine(w_fut * 0.45f);
            ImGui::TextColored(Colors::Amber, "%7s", fut.quote_str.c_str());
            ImGui::SameLine();
            DrawColoredCellTextRight(fut.chg_str.c_str(),
                                     fut.is_positive ? Colors::UpGreen : Colors::DownRed);
        }
        ImGui::EndTable();
    }

    ImGui::SameLine(0, 4.0f);
    if (ImGui::BeginTable("##SwaptionMatrix", 6, tflags, ImVec2(w_swp, avail_h))) {
        ImGui::TableSetupColumn("Swaption 1Y", ImGuiTableColumnFlags_WidthStretch, 1.35f);
        ImGui::TableSetupColumn("3Y", ImGuiTableColumnFlags_WidthStretch, 1.0f);
        ImGui::TableSetupColumn("5Y", ImGuiTableColumnFlags_WidthStretch, 1.0f);
        ImGui::TableSetupColumn("7Y", ImGuiTableColumnFlags_WidthStretch, 1.0f);
        ImGui::TableSetupColumn("10Y", ImGuiTableColumnFlags_WidthStretch, 1.0f);
        ImGui::TableSetupColumn("Cap/Flr", ImGuiTableColumnFlags_WidthStretch, 1.0f);
        ImGui::TableHeadersRow();
        for (const auto& srow : sim.GetSwaptions()) {
            ImGui::TableNextRow(ImGuiTableRowFlags_None, 22.0f);
            ImGui::TableSetColumnIndex(0);
            ImGui::TextColored(Colors::TextWhite, "%-3s", srow.expiry.c_str());
            ImGui::SameLine();
            (void)FormatFixed(buf.data(), buf.size(), srow.tenors[0], 3);
            DrawColoredCellTextRight(buf.data(), Colors::Amber);
            for (int c = 1; c < 6; ++c) {
                ImGui::TableSetColumnIndex(c);
                (void)FormatFixed(buf.data(), buf.size(),
                                  srow.tenors[static_cast<std::size_t>(c)], 3);
                DrawColoredCellTextRight(buf.data(), Colors::Amber);
            }
        }
        ImGui::EndTable();
    }
}

void RenderScreenUSSW(MarketSimulator& sim) {
    RenderUSSWRedHeaderBar(sim);
    RenderUSSWTopMatrix(sim);
    RenderUSSWIndexCards(sim);
    RenderUSSWBottomSection(sim);
}

} // namespace bbg::ui
