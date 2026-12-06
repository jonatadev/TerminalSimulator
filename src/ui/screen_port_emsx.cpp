#include "ui/screen_port_emsx.h"

#include "imgui.h"
#include "theme.h"

#include <array>

namespace bbg::ui {

namespace {

using namespace BloombergTheme;

void RenderPortSummaryStrip(const MarketSimulator& sim, double total_mkt_val, double total_cost,
                            double day_pnl) {
    const double unreal_pnl = total_mkt_val - total_cost;
    const double nav = total_mkt_val + sim.CashBalanceUsd();
    const double var_95 = total_mkt_val * 0.0215;

    ImGui::BeginChild("##PORTSummaryCards", ImVec2(0, 52.0f), true);
    ImGui::TextColored(Colors::Amber, "NET ASSET VALUE (NAV):"); ImGui::SameLine();
    ImGui::TextColored(Colors::TextWhite, "$%.2f", nav);         ImGui::SameLine(290.0f);
    ImGui::TextColored(Colors::Amber, "UNREALIZED P&L:");        ImGui::SameLine();
    ImGui::TextColored(unreal_pnl >= 0 ? Colors::UpGreen : Colors::DownRed, "$%+.2f", unreal_pnl);
    ImGui::SameLine(540.0f);
    ImGui::TextColored(Colors::Amber, "INTRADAY P&L:");          ImGui::SameLine();
    ImGui::TextColored(day_pnl >= 0 ? Colors::UpGreen : Colors::DownRed, "$%+.2f", day_pnl);
    ImGui::SameLine(780.0f);
    ImGui::TextColored(Colors::CyanBlue, "1D VaR (95%%): $%.2f  |  Sharpe: 2.14", var_95);
    ImGui::TextColored(Colors::TextMutedGrey,
                       "Cash Balance: $%.2f   |   Realized P&L: $%+.2f   |   Gross Exposure: $%.2f",
                       sim.CashBalanceUsd(), sim.RealizedPnlUsd(), total_mkt_val);
    ImGui::EndChild();
}

void RenderPortHoldingsTable(const MarketSimulator& sim, double total_mkt_val, float width,
                             float height) {
    ImGui::BeginChild("##PORTHoldingsLeft", ImVec2(width, height), true);
    ImGui::TextColored(Colors::AmberBright, "PORTFOLIO HOLDINGS - LIVE MARK-TO-MARKET");
    ImGui::Separator();

    const ImGuiTableFlags flags =
        ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp;
    if (ImGui::BeginTable("##PortHoldingsTable", 7, flags)) {
        ImGui::TableSetupColumn("Ticker");
        ImGui::TableSetupColumn("Position");
        ImGui::TableSetupColumn("Avg Cost");
        ImGui::TableSetupColumn("Last Px");
        ImGui::TableSetupColumn("Market Val");
        ImGui::TableSetupColumn("Unreal P&L");
        ImGui::TableSetupColumn("Weight %");
        ImGui::TableHeadersRow();

        for (const auto& pos : sim.GetPortfolio()) {
            const double mval = pos.current_price * pos.quantity;
            const double upnl = (pos.current_price - pos.avg_cost) * pos.quantity;
            const double wt = (total_mkt_val > 0.0) ? (mval / total_mkt_val * 100.0) : 0.0;

            ImGui::TableNextRow(ImGuiTableRowFlags_None, 24.0f);
            ImGui::TableSetColumnIndex(0); ImGui::TextColored(Colors::CyanBlue, "%s", pos.ticker.c_str());
            ImGui::TableSetColumnIndex(1); ImGui::TextColored(Colors::TextWhite, "%d", pos.quantity);
            ImGui::TableSetColumnIndex(2); ImGui::TextColored(Colors::Amber, "%.2f", pos.avg_cost);
            ImGui::TableSetColumnIndex(3); ImGui::TextColored(Colors::AmberBright, "%.2f", pos.current_price);
            ImGui::TableSetColumnIndex(4); ImGui::TextColored(Colors::TextWhite, "$%.0f", mval);
            ImGui::TableSetColumnIndex(5); ImGui::TextColored(upnl >= 0 ? Colors::UpGreen : Colors::DownRed, "$%+.0f", upnl);
            ImGui::TableSetColumnIndex(6); ImGui::TextColored(Colors::TextMutedGrey, "%.1f%%", wt);
        }
        ImGui::EndTable();
    }
    ImGui::EndChild();
}

void RenderEMSXTicketAndBlotter(MarketSimulator& sim, AppState& state, float height) {
    ImGui::BeginChild("##EMSXRightTicket", ImVec2(0, height), true);
    const auto& eq = sim.GetActiveEquity();
    ImGui::TextColored(Colors::AmberBright, "EMSX <GO> - ORDER ROUTING TICKET (%s @ $%.2f)",
                       eq.ticker.c_str(), eq.last_price);
    ImGui::Separator();

    ImGui::TextColored(Colors::Amber, "Quantity:"); ImGui::SameLine(110.0f);
    ImGui::SetNextItemWidth(120.0f);
    ImGui::InputInt("##EMSXQty", &state.emsx.quantity, 100, 500);
    if (state.emsx.quantity < 1) {
        state.emsx.quantity = 1;
    }

    ImGui::TextColored(Colors::Amber, "Order Type:"); ImGui::SameLine(110.0f);
    ImGui::SetNextItemWidth(120.0f);
    constexpr std::array<const char*, 2> kOrderTypes = {"MKT (Market)", "LMT (Limit)"};
    ImGui::Combo("##EMSXType", &state.emsx.order_type_idx, kOrderTypes.data(),
                 static_cast<int>(kOrderTypes.size()));

    if (state.emsx.order_type_idx == 1) {
        ImGui::TextColored(Colors::Amber, "Limit Price:"); ImGui::SameLine(110.0f);
        ImGui::SetNextItemWidth(120.0f);
        ImGui::InputDouble("##EMSXLmt", &state.emsx.limit_price, 0.05, 0.50, "%.2f");
    }

    auto submit = [&](OrderSide side) {
        const auto otype = (state.emsx.order_type_idx == 0) ? OrderType::Market : OrderType::Limit;
        if (const auto res =
                sim.SubmitEMSXOrder(side, state.emsx.quantity, otype, state.emsx.limit_price);
            !res.has_value()) {
            state.command_bar.status_message = std::string(ToString(res.error()));
        }
    };

    ImGui::Dummy(ImVec2(0, 4.0f));
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.10f, 0.55f, 0.22f, 1.0f));
    if (ImGui::Button("BUY / ROUTE TO EXCHANGE", ImVec2(195, 28))) submit(OrderSide::Buy);
    ImGui::PopStyleColor();
    ImGui::SameLine(0, 8.0f);
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.75f, 0.14f, 0.14f, 1.0f));
    if (ImGui::Button("SELL / ROUTE TO EXCHANGE", ImVec2(195, 28))) submit(OrderSide::Sell);
    ImGui::PopStyleColor();

    ImGui::Dummy(ImVec2(0, 6.0f));
    ImGui::TextColored(Colors::CyanBlue, "EXECUTION BLOTTER (FILLED ORDERS):");
    const ImGuiTableFlags flags =
        ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp;
    if (ImGui::BeginTable("##EMSXBlotter", 6, flags)) {
        ImGui::TableSetupColumn("ID");
        ImGui::TableSetupColumn("Time");
        ImGui::TableSetupColumn("Side");
        ImGui::TableSetupColumn("Ticker");
        ImGui::TableSetupColumn("Qty");
        ImGui::TableSetupColumn("Fill Px");
        ImGui::TableHeadersRow();

        const auto& orders = sim.GetOrders();
        for (int i = static_cast<int>(orders.size()) - 1; i >= 0; --i) {
            const auto& o = orders[static_cast<std::size_t>(i)];
            const std::string_view side_sv = ToString(o.side);
            ImGui::TableNextRow(ImGuiTableRowFlags_None, 20.0f);
            ImGui::TableSetColumnIndex(0); ImGui::TextColored(Colors::TextMutedGrey, "#%d", o.order_id);
            ImGui::TableSetColumnIndex(1); ImGui::TextColored(Colors::Amber, "%s", o.time_str.c_str());
            ImGui::TableSetColumnIndex(2);
            ImGui::TextColored(o.side == OrderSide::Buy ? Colors::UpGreen : Colors::DownRed, "%.*s",
                               static_cast<int>(side_sv.size()), side_sv.data());
            ImGui::TableSetColumnIndex(3); ImGui::TextColored(Colors::TextWhite, "%s", o.ticker.c_str());
            ImGui::TableSetColumnIndex(4); ImGui::TextColored(Colors::TextWhite, "%d", o.quantity);
            ImGui::TableSetColumnIndex(5); ImGui::TextColored(Colors::AmberBright, "$%.2f", o.fill_price);
        }
        ImGui::EndTable();
    }
    ImGui::EndChild();
}

} // namespace

void RenderScreenPORT(MarketSimulator& sim, AppState& state) {
    ImGui::PushStyleColor(ImGuiCol_ChildBg, Colors::RedBarBg);
    ImGui::BeginChild("##PORTRedBar", ImVec2(0, 23.0f), false, ImGuiWindowFlags_NoScrollbar);
    ImGui::SetCursorPos(ImVec2(8.0f, 3.0f));
    ImGui::TextColored(Colors::TextWhite,
                       "PORT / EMSX <GO> - INSTITUTIONAL PORTFOLIO ANALYTICS, VAR & LIVE ORDER EXECUTION");
    ImGui::EndChild();
    ImGui::PopStyleColor();

    double total_mkt_val = 0.0;
    double total_cost = 0.0;
    double day_pnl = 0.0;
    for (const auto& pos : sim.GetPortfolio()) {
        total_mkt_val += pos.current_price * pos.quantity;
        total_cost += pos.avg_cost * pos.quantity;
        day_pnl += pos.day_change * pos.quantity;
    }

    RenderPortSummaryStrip(sim, total_mkt_val, total_cost, day_pnl);

    const float avail_w = ImGui::GetContentRegionAvail().x;
    const float avail_h = ImGui::GetContentRegionAvail().y;
    RenderPortHoldingsTable(sim, total_mkt_val, avail_w * 0.62f, avail_h);
    ImGui::SameLine(0, 6.0f);
    RenderEMSXTicketAndBlotter(sim, state, avail_h);
}

} // namespace bbg::ui
