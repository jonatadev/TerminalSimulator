#include "ui/screen_market_views.h"

#include "imgui.h"
#include "theme.h"
#include "ui/screen_fa.h"

#include <utility>

namespace bbg::ui {

using namespace BloombergTheme;

void RenderScreenALLQ(const MarketSimulator& sim) {
    const auto& eq = sim.GetActiveEquity();
    RenderFAQuoteBanner(sim);

    const float avail_w = ImGui::GetContentRegionAvail().x;
    const float avail_h = ImGui::GetContentRegionAvail().y;
    const ImGuiTableFlags flags =
        ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp;

    ImGui::BeginChild("##ALLQLeftBook", ImVec2(avail_w * 0.58f, avail_h), true);
    ImGui::TextColored(Colors::AmberBright, "%s %s - ALLQ <GO> Level 2 Market Maker Depth",
                       eq.ticker.c_str(), eq.exchange.c_str());
    ImGui::Separator();
    if (ImGui::BeginTable("##L2OrderBookTable", 6, flags)) {
        ImGui::TableSetupColumn("MMID (Bid)", ImGuiTableColumnFlags_WidthStretch, 0.9f);
        ImGui::TableSetupColumn("Bid Size", ImGuiTableColumnFlags_WidthStretch, 0.9f);
        ImGui::TableSetupColumn("Bid Price", ImGuiTableColumnFlags_WidthStretch, 1.1f);
        ImGui::TableSetupColumn("Ask Price", ImGuiTableColumnFlags_WidthStretch, 1.1f);
        ImGui::TableSetupColumn("Ask Size", ImGuiTableColumnFlags_WidthStretch, 0.9f);
        ImGui::TableSetupColumn("MMID (Ask)", ImGuiTableColumnFlags_WidthStretch, 0.9f);
        ImGui::TableHeadersRow();
        for (const auto& lvl : eq.order_book) {
            ImGui::TableNextRow(ImGuiTableRowFlags_None, 24.0f);
            ImGui::TableSetColumnIndex(0); ImGui::TextColored(Colors::CyanBlue, "%s", lvl.mmid.c_str());
            ImGui::TableSetColumnIndex(1); ImGui::TextColored(Colors::TextWhite, "%d", lvl.bid_size);
            ImGui::TableSetColumnIndex(2); ImGui::TextColored(Colors::UpGreen, "%.2f", lvl.bid_price);
            ImGui::TableSetColumnIndex(3); ImGui::TextColored(Colors::DownRed, "%.2f", lvl.ask_price);
            ImGui::TableSetColumnIndex(4); ImGui::TextColored(Colors::TextWhite, "%d", lvl.ask_size);
            ImGui::TableSetColumnIndex(5); ImGui::TextColored(Colors::CyanBlue, "%s", lvl.mmid.c_str());
        }
        ImGui::EndTable();
    }
    ImGui::EndChild();

    ImGui::SameLine(0, 6.0f);

    ImGui::BeginChild("##ALLQRightTape", ImVec2(0, avail_h), true);
    ImGui::TextColored(Colors::CyanBlue, "QR <GO> - Real-Time Trade Tape (Time & Sales)");
    ImGui::Separator();
    if (ImGui::BeginTable("##TimeSalesTable", 4, flags)) {
        ImGui::TableSetupColumn("Time");
        ImGui::TableSetupColumn("Price");
        ImGui::TableSetupColumn("Volume");
        ImGui::TableSetupColumn("Exchange");
        ImGui::TableHeadersRow();
        for (const auto& tr : eq.trades) {
            ImGui::TableNextRow(ImGuiTableRowFlags_None, 22.0f);
            ImGui::TableSetColumnIndex(0); ImGui::TextColored(Colors::Amber, "%s", tr.time_str.c_str());
            ImGui::TableSetColumnIndex(1); ImGui::TextColored(tr.is_up ? Colors::UpGreen : Colors::DownRed, "%.2f", tr.price);
            ImGui::TableSetColumnIndex(2); ImGui::TextColored(Colors::TextWhite, "%d", tr.size);
            ImGui::TableSetColumnIndex(3); ImGui::TextColored(Colors::CyanBlue, "%s", tr.venue.c_str());
        }
        ImGui::EndTable();
    }
    ImGui::EndChild();
}

void RenderScreenWEI(const MarketSimulator& sim) {
    ImGui::PushStyleColor(ImGuiCol_ChildBg, Colors::RedBarBg);
    ImGui::BeginChild("##WEIRedBar", ImVec2(0, 23.0f), false, ImGuiWindowFlags_NoScrollbar);
    ImGui::SetCursorPos(ImVec2(8.0f, 3.0f));
    ImGui::TextColored(Colors::TextWhite,
                       "WEI <GO> - WORLD EQUITY INDICES REAL-TIME MONITOR (Americas / EMEA / APAC)");
    ImGui::EndChild();
    ImGui::PopStyleColor();

    const ImGuiTableFlags flags =
        ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp;
    if (ImGui::BeginTable("##WEITable", 6, flags)) {
        ImGui::TableSetupColumn("Region", ImGuiTableColumnFlags_WidthStretch, 0.8f);
        ImGui::TableSetupColumn("Index Name", ImGuiTableColumnFlags_WidthStretch, 1.8f);
        ImGui::TableSetupColumn("Ticker", ImGuiTableColumnFlags_WidthStretch, 0.8f);
        ImGui::TableSetupColumn("Last Price", ImGuiTableColumnFlags_WidthStretch, 1.0f);
        ImGui::TableSetupColumn("Net Chg", ImGuiTableColumnFlags_WidthStretch, 0.9f);
        ImGui::TableSetupColumn("YTD %", ImGuiTableColumnFlags_WidthStretch, 0.9f);
        ImGui::TableHeadersRow();
        for (const auto& idx : sim.GetWorldIndices()) {
            ImGui::TableNextRow(ImGuiTableRowFlags_None, 24.0f);
            ImGui::TableSetColumnIndex(0); ImGui::TextColored(Colors::CyanBlue, "%s", idx.region.c_str());
            ImGui::TableSetColumnIndex(1); ImGui::TextColored(Colors::AmberBright, "%s", idx.title.c_str());
            ImGui::TableSetColumnIndex(2); ImGui::TextColored(Colors::TextWhite, "%s", idx.symbol.c_str());
            ImGui::TableSetColumnIndex(3); ImGui::TextColored(Colors::Amber, "%.2f", idx.price);
            ImGui::TableSetColumnIndex(4);
            ImGui::TextColored(idx.change >= 0 ? Colors::UpGreen : Colors::DownRed, "%+.2f (%+.2f%%)",
                               idx.change, idx.pct_change);
            ImGui::TableSetColumnIndex(5);
            ImGui::TextColored(idx.ytd_pct >= 0 ? Colors::UpGreen : Colors::DownRed, "%+.2f%%",
                               idx.ytd_pct);
        }
        ImGui::EndTable();
    }
}

void RenderScreenTOP(const MarketSimulator& sim, AppState& state) {
    ImGui::PushStyleColor(ImGuiCol_ChildBg, Colors::RedBarBg);
    ImGui::BeginChild("##TOPRedBar", ImVec2(0, 23.0f), false, ImGuiWindowFlags_NoScrollbar);
    ImGui::SetCursorPos(ImVec2(8.0f, 3.0f));
    ImGui::TextColored(Colors::TextWhite,
                       "TOP <GO> - BLOOMBERG LIVE NEWS & INTELLIGENCE DESK (BN / BFW / BIP)");
    ImGui::EndChild();
    ImGui::PopStyleColor();

    const auto& news = sim.GetNews();
    const float avail_h = ImGui::GetContentRegionAvail().y;

    ImGui::BeginChild("##TOPNewsList", ImVec2(0, avail_h * 0.56f), true);
    for (int i = 0; std::cmp_less(i, news.size()); ++i) {
        const auto idx = static_cast<std::size_t>(i);
        ImGui::PushID(i);
        ImGui::TextColored(Colors::CyanBlue, "[%-6s]", news[idx].category.c_str());
        ImGui::SameLine(78.0f);
        ImGui::TextColored(Colors::Amber, "%3d %-3s %s", news[idx].channel_id,
                           news[idx].source.c_str(), news[idx].time_str.c_str());
        ImGui::SameLine(195.0f);
        ImGui::PushStyleColor(ImGuiCol_Text, Colors::YellowNews);
        if (ImGui::Selectable(news[idx].headline.c_str(), state.fa.selected_news_idx == i)) {
            state.fa.selected_news_idx = i;
        }
        ImGui::PopStyleColor();
        ImGui::PopID();
    }
    ImGui::EndChild();

    ImGui::BeginChild("##TOPArticleReader", ImVec2(0, 0), true);
    if (!news.empty()) {
        const int active_n = (state.fa.selected_news_idx >= 0 &&
                              std::cmp_less(state.fa.selected_news_idx, news.size()))
                                 ? state.fa.selected_news_idx
                                 : 0;
        const auto& st = news[static_cast<std::size_t>(active_n)];
        ImGui::TextColored(Colors::AmberBright, "STORY WIRE [%s] %s - %s", st.source.c_str(),
                           st.time_str.c_str(), st.headline.c_str());
        ImGui::Separator();
        ImGui::Dummy(ImVec2(0, 4.0f));
        ImGui::TextWrapped("%s", st.body_detail.c_str());
    }
    ImGui::EndChild();
}

} // namespace bbg::ui
