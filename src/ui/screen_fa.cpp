#include "ui/screen_fa.h"

#include "core/format_utils.h"
#include "imgui.h"
#include "implot.h"
#include "theme.h"
#include "ui/ui_widgets.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <utility>

namespace bbg::ui {

namespace {

using namespace BloombergTheme;
using commands::ScreenId;

void RenderFASubFilterBar(const MarketSimulator& sim, AppState& state) {
    const auto& eq = sim.GetActiveEquity();
    ImGui::PushStyleColor(ImGuiCol_ChildBg, Colors::BgBlack);
    ImGui::BeginChild("##FASubFilterBar", ImVec2(0, 23.0f), false, ImGuiWindowFlags_NoScrollbar);

    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 p = ImGui::GetWindowPos();
    dl->AddRectFilled(ImVec2(p.x + 3.0f, p.y + 3.0f), ImVec2(p.x + 31.0f, p.y + 20.0f),
                      ToU32(Colors::BgDropdownLight));
    ImGui::SetCursorPos(ImVec2(5.0f, 3.0f));
    ImGui::TextColored(Colors::TextBlack, "ADJ");

    ImGui::SameLine(36.0f);
    ImGui::TextColored(Colors::CyanBlue, "%s", eq.short_name.c_str());
    ImGui::SameLine();
    ImGui::TextColored(Colors::TextMutedGrey,
                       "(Click any blue chart icon [||] to plot metric history)");

    const float right_start = ImGui::GetWindowWidth() - 320.0f;
    if (right_start > 200.0f) {
        ImGui::SameLine(right_start);
    } else {
        ImGui::SameLine();
    }
    ImGui::TextColored(Colors::Amber, "Periodicity");
    ImGui::SameLine();
    ImGui::PushStyleColor(ImGuiCol_FrameBg, Colors::AmberHeaderBg);
    ImGui::PushStyleColor(ImGuiCol_Text, Colors::TextBlack);
    ImGui::SetNextItemWidth(90.0f);
    constexpr std::array<const char*, 2> kPeriods = {"Annuals", "Quarterlies"};
    ImGui::Combo("##Periodicity", &state.fa.periodicity, kPeriods.data(),
                 static_cast<int>(kPeriods.size()));

    ImGui::SameLine(0, 12.0f);
    ImGui::PopStyleColor(2);
    ImGui::TextColored(Colors::Amber, "Currency");
    ImGui::SameLine();
    ImGui::PushStyleColor(ImGuiCol_FrameBg, Colors::AmberHeaderBg);
    ImGui::PushStyleColor(ImGuiCol_Text, Colors::TextBlack);
    ImGui::SetNextItemWidth(65.0f);
    constexpr std::array<const char*, 3> kCurrs = {"USD", "EUR", "BRL"};
    ImGui::Combo("##Currency", &state.fa.currency, kCurrs.data(), static_cast<int>(kCurrs.size()));
    ImGui::PopStyleColor(2);

    ImGui::EndChild();
    ImGui::PopStyleColor();
}

void RenderFATabsBar(AppState& state) {
    constexpr std::array<const char*, 9> kMainTabs = {"1) Key Stats", "2) I/S",      "3) B/S",
                                                       "4) C/F",      "5) Ratios",   "6) Segments",
                                                       "7) Addl",     "8) ESG",      "9) Custom"};
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(2.0f, 1.0f));
    for (int i = 0; std::cmp_less(i, kMainTabs.size()); ++i) {
        if (i > 0) ImGui::SameLine();
        const bool active = (state.fa.main_tab == i);
        ImGui::PushStyleColor(ImGuiCol_Button,
                              active ? ImVec4(0.55f, 0.57f, 0.60f, 1.0f) : Colors::TabInactiveGrey);
        ImGui::PushStyleColor(ImGuiCol_Text, active ? Colors::TextBlack : Colors::TextWhite);
        if (ImGui::Button(kMainTabs[static_cast<std::size_t>(i)], ImVec2(88.0f, 19.0f))) {
            state.fa.main_tab = i;
        }
        ImGui::PopStyleColor(2);
    }

    constexpr std::array<const char*, 7> kSubTabs = {
        "11) Adj Highlights", "12) GAAP Highlights", "13) Key Ratios", "14) Mkt & Valuation",
        "15) Ent Value",      "16) Per Share",       "17) Stock Value"};
    for (int i = 0; std::cmp_less(i, kSubTabs.size()); ++i) {
        if (i > 0) ImGui::SameLine();
        const bool active = (state.fa.sub_tab == i);
        ImGui::PushStyleColor(ImGuiCol_Button,
                              active ? Colors::TabActiveBlue : ImVec4(0.24f, 0.25f, 0.27f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_Text, active ? Colors::TextBlack : Colors::TextWhite);
        if (ImGui::Button(kSubTabs[static_cast<std::size_t>(i)], ImVec2(114.0f, 19.0f))) {
            state.fa.sub_tab = i;
        }
        ImGui::PopStyleColor(2);
    }
    ImGui::PopStyleVar();
}

void RenderFASparklineModal(const MarketSimulator& sim, AppState& state) {
    const auto& eq = sim.GetActiveEquity();
    if (state.fa.selected_sparkline_row >= 0 &&
        std::cmp_less(state.fa.selected_sparkline_row, eq.fa_rows.size())) {
        ImGui::OpenPopup("FA Metric Historical Trend (GP)");
    }
    if (!ImGui::BeginPopupModal("FA Metric Historical Trend (GP)", nullptr,
                                ImGuiWindowFlags_AlwaysAutoResize)) {
        return;
    }

    const auto& row = eq.fa_rows[static_cast<std::size_t>(state.fa.selected_sparkline_row)];
    ImGui::TextColored(Colors::AmberBright, "%s - %s (FY 2011 to FY 2016 Est)", eq.full_name.c_str(),
                       row.name.c_str());
    ImGui::Separator();

    constexpr std::array<double, 7> kXs = {2011, 2012, 2013, 2014, 2015, 2015.5, 2016};
    std::array<double, 7> x_valid{};
    std::array<double, 7> y_valid{};
    int count = 0;
    for (std::size_t i = 0; i < 7; ++i) {
        if (row.has_val[i]) {
            x_valid[static_cast<std::size_t>(count)] = kXs[i];
            y_valid[static_cast<std::size_t>(count)] = row.values[i];
            ++count;
        }
    }

    if (ImPlot::BeginPlot("##SparkModalPlot", ImVec2(540, 280))) {
        ImPlot::SetupAxes("Fiscal Year", row.name.c_str());
        ImPlot::SetNextFillStyle(Colors::CyanBlue, 0.35f);
        ImPlot::PlotBars(row.name.c_str(), x_valid.data(), y_valid.data(), count, 0.35);
        ImPlot::SetNextLineStyle(Colors::AmberBright, 2.5f);
        ImPlot::PlotLine("Trend", x_valid.data(), y_valid.data(), count);
        ImPlot::EndPlot();
    }

    if (ImGui::Button("Close Chart (ESC)", ImVec2(140, 24))) {
        state.fa.selected_sparkline_row = -1;
        ImGui::CloseCurrentPopup();
    }
    ImGui::EndPopup();
}

void RenderFAPagerAndZoomBar(AppState& state) {
    ImGui::BeginChild("##FAPagerZoomBar", ImVec2(0, 22.0f), false, ImGuiWindowFlags_NoScrollbar);
    ImGui::PushStyleColor(ImGuiCol_Button, Colors::TabInactiveGrey);
    ImGui::PushStyleColor(ImGuiCol_Text, Colors::TextWhite);
    ImGui::Button("<<", ImVec2(28, 18)); ImGui::SameLine(0, 2);
    ImGui::Button("<", ImVec2(28, 18));  ImGui::SameLine(0, 2);
    ImGui::Button(">", ImVec2(28, 18));  ImGui::SameLine(0, 2);
    ImGui::Button(">>", ImVec2(28, 18));
    ImGui::PopStyleColor(2);

    const float zoom_x = ImGui::GetWindowWidth() - 235.0f;
    if (zoom_x > 160.0f) {
        ImGui::SameLine(zoom_x);
    } else {
        ImGui::SameLine();
    }
    ImGui::TextColored(Colors::Amber, "Zoom -");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(100.0f);
    ImGui::SliderFloat("##FAZoom", &state.fa.zoom_pct, 75.0f, 140.0f, "");
    ImGui::SameLine();
    ImGui::TextColored(Colors::Amber, "+");
    ImGui::SameLine();
    ImGui::PushStyleColor(ImGuiCol_Button, Colors::AmberHeaderBg);
    ImGui::PushStyleColor(ImGuiCol_Text, Colors::TextBlack);
    std::array<char, 16> zbuf{};
    std::snprintf(zbuf.data(), zbuf.size(), "%.0f%%", state.fa.zoom_pct);
    if (ImGui::Button(zbuf.data(), ImVec2(45, 18))) {
        state.fa.zoom_pct = 100.0f;
    }
    ImGui::PopStyleColor(2);
    ImGui::EndChild();
}

void RenderFABottomNewsPanel(const MarketSimulator& sim, AppState& state) {
    ImGui::PushStyleColor(ImGuiCol_ChildBg, Colors::BgNewsHeader);
    ImGui::BeginChild("##NewsTopStrip", ImVec2(0, 22.0f), false, ImGuiWindowFlags_NoScrollbar);
    ImGui::SetCursorPos(ImVec2(ImGui::GetWindowWidth() - 340.0f, 2.0f));
    ImGui::TextColored(Colors::CyanBlue, "300)");
    ImGui::SameLine(0, 4);
    ImGui::TextColored(Colors::TextWhite, "Edit Panel");
    ImGui::SameLine(0, 18);
    ImGui::TextColored(Colors::CyanBlue, "301)");
    ImGui::SameLine(0, 4);
    if (ImGui::SmallButton("Expand Panel (TOP <GO>)")) {
        state.current_screen = ScreenId::TopNewsDesk;
    }
    ImGui::EndChild();
    ImGui::PopStyleColor();

    ImGui::PushStyleColor(ImGuiCol_ChildBg, Colors::BgBlack);
    ImGui::BeginChild("##NewsListArea", ImVec2(0, 68.0f), true, ImGuiWindowFlags_NoScrollbar);
    const auto& news = sim.GetNews();
    for (int i = 0; i < 3 && std::cmp_less(i, news.size()); ++i) {
        const auto idx = static_cast<std::size_t>(i);
        ImGui::PushID(i);
        if (i == 0 || i == 2) {
            ImGui::TextColored(Colors::Amber, "%3d", news[idx].channel_id);
        } else {
            ImGui::Text("   ");
        }
        ImGui::SameLine(44.0f);
        ImGui::TextColored(Colors::Amber, "%-3s", news[idx].source.c_str());
        ImGui::SameLine(92.0f);
        ImGui::TextColored(Colors::Amber, "%s", news[idx].time_str.c_str());
        ImGui::SameLine(155.0f);
        ImGui::PushStyleColor(ImGuiCol_Text, Colors::YellowNews);
        if (ImGui::Selectable(news[idx].headline.c_str(), state.fa.selected_news_idx == i)) {
            state.fa.selected_news_idx = i;
        }
        ImGui::PopStyleColor();
        ImGui::PopID();
    }
    ImGui::EndChild();
    ImGui::PopStyleColor();

    ImGui::PushStyleColor(ImGuiCol_ChildBg, Colors::BgNewsFooter);
    ImGui::BeginChild("##BIPBanner", ImVec2(0, 28.0f), false, ImGuiWindowFlags_NoScrollbar);
    ImGui::SetCursorPos(ImVec2(8.0f, 4.0f));
    ImGui::TextColored(Colors::TextWhite, "BLOOMBERG INTELLIGENCE");
    ImGui::SameLine(225.0f);
    ImGui::TextColored(Colors::AmberBright, "Timely Research Primers on Industries & Companies");
    ImGui::SameLine(ImGui::GetWindowWidth() - 75.0f);
    ImGui::TextColored(Colors::CyanBlue, "[ BIP ]");
    ImGui::EndChild();
    ImGui::PopStyleColor();

    if (state.fa.selected_news_idx >= 0 &&
        std::cmp_less(state.fa.selected_news_idx, news.size())) {
        ImGui::OpenPopup("Bloomberg News Story (BN)");
    }
    if (ImGui::BeginPopupModal("Bloomberg News Story (BN)", nullptr,
                               ImGuiWindowFlags_AlwaysAutoResize)) {
        const auto& item = news[static_cast<std::size_t>(state.fa.selected_news_idx)];
        ImGui::TextColored(Colors::AmberBright, "[%s] %s - %s", item.source.c_str(),
                           item.time_str.c_str(), item.headline.c_str());
        ImGui::Separator();
        ImGui::PushTextWrapPos(540.0f);
        ImGui::TextColored(Colors::TextWhite, "%s", item.body_detail.c_str());
        ImGui::PopTextWrapPos();
        ImGui::Dummy(ImVec2(0, 8));
        if (ImGui::Button("Close Story (ESC)", ImVec2(150, 24))) {
            state.fa.selected_news_idx = -1;
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
}

} // namespace

void RenderFAQuoteBanner(const MarketSimulator& sim) {
    const auto& eq = sim.GetActiveEquity();
    ImGui::PushStyleColor(ImGuiCol_ChildBg, Colors::BgTickerBanner);
    ImGui::BeginChild("##FAQuoteBanner", ImVec2(0, 44.0f), false, ImGuiWindowFlags_NoScrollbar);

    ImGui::SetCursorPos(ImVec2(10.0f, 2.0f));
    ImGui::TextColored(Colors::TextWhite, "%s %s", eq.ticker.c_str(), eq.exchange.c_str());
    ImGui::SameLine(86.0f);
    ImGui::TextColored(Colors::TextMutedGrey, "$");
    ImGui::SameLine(125.0f);
    ImGui::TextColored(Colors::UpGreen, "^");
    ImGui::SameLine(142.0f);

    const ImVec4 price_col = (eq.change >= 0.0) ? Colors::UpGreen : Colors::DownRed;
    ImGui::TextColored(price_col, "%.2f", eq.last_price);
    ImGui::SameLine(238.0f);
    ImGui::TextColored(price_col, "%+.2f", eq.change);
    ImGui::SameLine(420.0f);
    ImGui::TextColored(Colors::TextWhite, "B%.2f / %.2fT", eq.bid, eq.ask);
    ImGui::SameLine(625.0f);
    ImGui::TextColored(Colors::TextWhite, "%s", eq.bid_ask_size.c_str());

    ImGui::SetCursorPos(ImVec2(10.0f, 22.0f));
    ImGui::TextColored(Colors::Amber, ".... At %s", eq.last_time.c_str());
    ImGui::SameLine(158.0f);
    ImGui::TextColored(Colors::Amber, "Vol");
    ImGui::SameLine(192.0f);
    std::array<char, 32> vol_str{};
    (void)FormatNumberWithCommas(vol_str.data(), vol_str.size(), static_cast<double>(eq.volume), 0);
    ImGui::TextColored(Colors::TextWhite, "%s", vol_str.data());

    ImGui::SameLine(298.0f); ImGui::TextColored(Colors::Amber, "O");
    ImGui::SameLine(314.0f); ImGui::TextColored(Colors::TextWhite, "%.2fK", eq.open_price);
    ImGui::SameLine(400.0f); ImGui::TextColored(Colors::Amber, "H");
    ImGui::SameLine(416.0f); ImGui::TextColored(Colors::TextWhite, "%.2fZ", eq.high_price);
    ImGui::SameLine(502.0f); ImGui::TextColored(Colors::Amber, "L");
    ImGui::SameLine(518.0f); ImGui::TextColored(Colors::TextWhite, "%.2fP", eq.low_price);
    ImGui::SameLine(608.0f); ImGui::TextColored(Colors::Amber, "Val");
    ImGui::SameLine(645.0f); ImGui::TextColored(Colors::TextWhite, "%s", eq.val_traded.c_str());

    ImGui::EndChild();
    ImGui::PopStyleColor();
}

void RenderFARedMenuBar(MarketSimulator& sim, AppState& state, const ExportReportFn& on_export) {
    const auto& eq = sim.GetActiveEquity();
    ImGui::PushStyleColor(ImGuiCol_ChildBg, Colors::RedBarBg);
    ImGui::BeginChild("##FARedBar", ImVec2(0, 23.0f), false, ImGuiWindowFlags_NoScrollbar);

    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 p = ImGui::GetWindowPos();
    const ImVec2 s = ImGui::GetWindowSize();
    constexpr float kBadgeW = 162.0f;
    dl->AddRectFilled(p, ImVec2(p.x + kBadgeW, p.y + s.y), ToU32(Colors::AmberHeaderBg));
    ImGui::SetCursorPos(ImVec2(6.0f, 3.0f));
    ImGui::TextColored(Colors::TextBlack, "%s %s %s", eq.ticker.c_str(), eq.exchange.c_str(),
                       eq.yellow_key.c_str());

    ImGui::SetCursorPos(ImVec2(kBadgeW + 4.0f, 2.0f));
    ImGui::PushStyleColor(ImGuiCol_Button, Colors::RedBarBg);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, Colors::RedBarHover);
    ImGui::PushStyleColor(ImGuiCol_Text, Colors::TextWhite);
    if (ImGui::Button("  96) Actions   v ", ImVec2(126.0f, 19.0f))) ImGui::OpenPopup("FAActionsPopup");
    ImGui::SameLine(0, 2);
    if (ImGui::Button("  97) Output    v ", ImVec2(126.0f, 19.0f))) ImGui::OpenPopup("FAOutputPopup");
    ImGui::SameLine(0, 2);
    if (ImGui::Button("  98) Settings  v ", ImVec2(126.0f, 19.0f))) ImGui::OpenPopup("FASettingsPopup");
    ImGui::PopStyleColor(3);

    if (ImGui::BeginPopup("FAOutputPopup")) {
        ImGui::PushStyleColor(ImGuiCol_Text, Colors::TextWhite);
        if (ImGui::MenuItem("PDF / HTML Report                        >")) {
            on_export(export_engine::ExportFormat::Html);
        }
        if (ImGui::MenuItem("Excel (.csv)                             >")) {
            on_export(export_engine::ExportFormat::Csv);
        }
        if (ImGui::MenuItem("Excel Template Library (XLTP)            >")) {
            on_export(export_engine::ExportFormat::Xltp);
        }
        ImGui::PopStyleColor();
        ImGui::EndPopup();
    }
    if (ImGui::BeginPopup("FAActionsPopup")) {
        if (ImGui::MenuItem("Open Options Chain & Greeks (OMON <GO>)")) state.current_screen = ScreenId::OmonOptions;
        if (ImGui::MenuItem("Trade Security in EMSX (PORT <GO>)")) state.current_screen = ScreenId::PortEmsxTrade;
        if (ImGui::MenuItem("Open Level 2 Order Book (ALLQ <GO>)")) state.current_screen = ScreenId::AllqOrderBook;
        if (ImGui::MenuItem("Open Candlestick & Yield Chart (GP <GO>)")) state.current_screen = ScreenId::GpChartCurve;
        ImGui::EndPopup();
    }
    if (ImGui::BeginPopup("FASettingsPopup")) {
        bool lt = sim.IsLiveTicksEnabled();
        if (ImGui::Checkbox("Live Real-Time Quote Ticks", &lt)) sim.SetLiveTicksEnabled(lt);
        ImGui::EndPopup();
    }

    const char* title = "Financial Analysis";
    ImGui::SameLine(s.x - ImGui::CalcTextSize(title).x - 14.0f);
    ImGui::TextColored(Colors::TextWhite, "%s", title);

    ImGui::EndChild();
    ImGui::PopStyleColor();
}

void RenderFAMainTable(const MarketSimulator& sim, AppState& state) {
    const auto& eq = sim.GetActiveEquity();
    const float table_h = std::max(140.0f, ImGui::GetContentRegionAvail().y - 148.0f);
    const double fx_mult = (state.fa.currency == 0) ? 1.0 : (state.fa.currency == 1 ? 0.92 : 5.45);
    const double period_mult = (state.fa.periodicity == 0) ? 1.0 : 0.25;
    const char* curr_label = (state.fa.currency == 0)
                                 ? "In Millions of USD"
                                 : (state.fa.currency == 1 ? "In Millions of EUR" : "In Millions of BRL");

    const float zoom_scale = state.fa.zoom_pct / 100.0f;
    ImGui::SetWindowFontScale(zoom_scale);

    const ImGuiTableFlags flags = ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_RowBg |
                                  ImGuiTableFlags_ScrollY | ImGuiTableFlags_SizingStretchProp;
    if (ImGui::BeginTable("##FAMainTable", 8, flags, ImVec2(0, table_h))) {
        ImGui::TableSetupScrollFreeze(0, 2);
        const std::array<const char*, 8> h1 = {curr_label, "FY 2011", "FY 2012", "FY 2013",
                                               "FY 2014", "FY 2015", "Current/LTM", "FY 2016 Est"};
        const std::array<const char*, 8> h2 = {
            state.fa.periodicity == 0 ? "12 Months Ending" : "3 Months Ending",
            "12/31/2011", "12/31/2012", "12/31/2013", "12/31/2014",
            "12/31/2015", "06/30/2016", "12/31/2016"};
        ImGui::TableSetupColumn(curr_label, ImGuiTableColumnFlags_WidthStretch, 2.05f);
        for (int c = 1; c < 8; ++c) {
            ImGui::TableSetupColumn(h1[static_cast<std::size_t>(c)],
                                    ImGuiTableColumnFlags_WidthStretch, c >= 6 ? 1.05f : 1.0f);
        }

        auto render_header_row = [&](const std::array<const char*, 8>& cols, ImU32 bg) {
            ImGui::TableNextRow(ImGuiTableRowFlags_Headers, 19.0f * zoom_scale);
            for (int c = 0; c < 8; ++c) {
                ImGui::TableSetColumnIndex(c);
                ImGui::TableSetBgColor(ImGuiTableBgTarget_CellBg, bg);
                if (c == 0) {
                    ImGui::TextColored(Colors::TextMutedGrey, "%s", cols[0]);
                } else {
                    DrawColoredCellTextRight(cols[static_cast<std::size_t>(c)],
                                             (c == 6) ? Colors::TextWhite : Colors::TextMutedGrey);
                }
            }
        };
        render_header_row(h1, ToU32(Colors::BgHeaderGrey));
        render_header_row(h2, ToU32(ImVec4(0.14f, 0.15f, 0.17f, 1.0f)));

        ImDrawList* dl = ImGui::GetWindowDrawList();
        std::array<char, 48> num_buf{};
        for (std::size_t r_idx = 0; r_idx < eq.fa_rows.size(); ++r_idx) {
            const auto& row = eq.fa_rows[r_idx];
            if (row.has_section_gap_above) {
                ImGui::TableNextRow(ImGuiTableRowFlags_None, 8.0f * zoom_scale);
            }
            ImGui::TableNextRow(ImGuiTableRowFlags_None, 19.5f * zoom_scale);
            ImGui::TableSetColumnIndex(0);
            if (DrawClickableMiniBarChartIcon(dl, ImGui::GetCursorScreenPos(), 16.0f * zoom_scale,
                                              static_cast<int>(r_idx))) {
                state.fa.selected_sparkline_row = static_cast<int>(r_idx);
            }
            ImGui::SameLine(22.0f * zoom_scale);

            const ImVec4 row_color = row.is_sub_margin
                                         ? Colors::TextMutedGrey
                                         : (row.is_amber_highlight ? Colors::Amber : Colors::TextWhite);
            ImGui::TextColored(row_color, row.is_sub_margin ? "   %s" : "%s", row.name.c_str());

            const bool is_eps = (row.name.find("EPS") != std::string::npos);
            const int decimals = is_eps ? 2 : 1;
            for (std::size_t c = 0; c < 7; ++c) {
                ImGui::TableSetColumnIndex(static_cast<int>(c + 1));
                if (!row.has_val[c]) continue;
                double v = row.values[c];
                if (!row.is_sub_margin && !is_eps) {
                    v *= fx_mult * period_mult;
                }
                (void)FormatNumberWithCommas(num_buf.data(), num_buf.size(), v, decimals);
                DrawColoredCellTextRight(
                    num_buf.data(), (c == 6 && !row.is_sub_margin) ? Colors::TextWhite : row_color);
            }
        }
        ImGui::EndTable();
    }
    ImGui::SetWindowFontScale(1.0f);

    RenderFASparklineModal(sim, state);
    RenderFAPagerAndZoomBar(state);
}

void RenderScreenFA(MarketSimulator& sim, AppState& state, const ExportReportFn& on_export) {
    RenderFAQuoteBanner(sim);
    RenderFARedMenuBar(sim, state, on_export);
    RenderFASubFilterBar(sim, state);
    RenderFATabsBar(state);
    RenderFAMainTable(sim, state);
    RenderFABottomNewsPanel(sim, state);
}

} // namespace bbg::ui
