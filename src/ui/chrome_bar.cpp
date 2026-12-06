#include "ui/chrome_bar.h"

#include "commands/command_parser.h"
#include "imgui.h"
#include "theme.h"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstring>
#include <utility>

namespace bbg::ui {

namespace {

using namespace BloombergTheme;
using commands::ScreenId;

void RenderSecurityAndFunctionCombos(MarketSimulator& sim, AppState& state) {
    ImGui::PushStyleColor(ImGuiCol_FrameBg, Colors::BgDropdownLight);
    ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, ImVec4(0.92f, 0.92f, 0.92f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_PopupBg, ImVec4(0.15f, 0.15f, 0.18f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_Text, Colors::TextBlack);

    const auto& equities = sim.GetAllEquities();
    const int eq_idx = sim.GetActiveEquityIndex();
    ImGui::SetNextItemWidth(182.0f);
    if (ImGui::BeginCombo("##EquityCombo", equities[static_cast<std::size_t>(eq_idx)].full_name.c_str())) {
        ImGui::PushStyleColor(ImGuiCol_Text, Colors::TextWhite);
        for (int i = 0; std::cmp_less(i, equities.size()); ++i) {
            if (ImGui::Selectable(equities[static_cast<std::size_t>(i)].full_name.c_str(),
                                  i == eq_idx)) {
                sim.SetActiveEquityIndex(i);
                state.emsx.limit_price = sim.GetActiveEquity().last_price;
            }
        }
        ImGui::PopStyleColor();
        ImGui::EndCombo();
    }

    ImGui::SameLine(0, 3);
    constexpr std::array<const char*, 10> kFuncNames = {"USSW", "FA",   "GP",   "ALLQ", "WEI",
                                                         "TOP",  "OMON", "PORT", "IMAP", "QUAD"};
    constexpr std::array<const char*, 10> kFuncLabels = {
        "USSW - US Swaps & Rates",      "FA   - Financial Analysis",
        "GP   - Candles, BB, RSI & Curve", "ALLQ - Level 2 Order Book",
        "WEI  - World Equity Indices",  "TOP  - Live News & Research",
        "OMON - Options & Black-Scholes", "PORT - Portfolio & EMSX Trading",
        "IMAP - S&P Heatmap & FX Matrix", "QUAD - 4-Panel Launchpad (2x2)",
    };
    const int cur_fn = static_cast<int>(state.current_screen);
    ImGui::SetNextItemWidth(66.0f);
    if (ImGui::BeginCombo("##FuncCombo", kFuncNames[static_cast<std::size_t>(cur_fn)])) {
        ImGui::PushStyleColor(ImGuiCol_Text, Colors::TextWhite);
        for (int i = 0; i < commands::kScreenCount; ++i) {
            if (ImGui::Selectable(kFuncLabels[static_cast<std::size_t>(i)], cur_fn == i)) {
                state.current_screen = static_cast<ScreenId>(i);
            }
        }
        ImGui::PopStyleColor();
        ImGui::EndCombo();
    }

    ImGui::SameLine(0, 3);
    ImGui::SetNextItemWidth(155.0f);
    if (ImGui::BeginCombo("##RelatedMenu", "Related Functions Menu")) {
        ImGui::PushStyleColor(ImGuiCol_Text, Colors::AmberBright);
        for (int i = 0; i < commands::kScreenCount; ++i) {
            if (ImGui::Selectable(kFuncLabels[static_cast<std::size_t>(i)])) {
                state.current_screen = static_cast<ScreenId>(i);
            }
        }
        ImGui::Separator();
        bool live_ticks = sim.IsLiveTicksEnabled();
        if (ImGui::Checkbox("Live Real-Time Market Ticks (jthread)", &live_ticks)) {
            sim.SetLiveTicksEnabled(live_ticks);
        }
        bool live_web = sim.IsLiveWebApiEnabled();
        if (ImGui::Checkbox("Live HTTPS Market Feed (BTCUSDT)", &live_web)) {
            sim.SetLiveWebApiEnabled(live_web);
        }
        ImGui::PopStyleColor();
        ImGui::EndCombo();
    }
    ImGui::PopStyleColor(4);
}

void RenderQuickFunctionButtons(AppState& state) {
    struct QuickEntry {
        const char* label;
        ScreenId id;
    };
    constexpr std::array<QuickEntry, 10> kQuick = {{
        {"F1:USSW", ScreenId::UsswSwaps},    {"F2:FA", ScreenId::FaFinancials},
        {"F3:GP", ScreenId::GpChartCurve},   {"F4:ALLQ", ScreenId::AllqOrderBook},
        {"F5:WEI", ScreenId::WeiWorldIndex}, {"F6:TOP", ScreenId::TopNewsDesk},
        {"F7:OMON", ScreenId::OmonOptions},  {"F8:PORT", ScreenId::PortEmsxTrade},
        {"F9:IMAP", ScreenId::ImapHeatmap},  {"F10:QUAD", ScreenId::QuadLaunchpad},
    }};

    ImGui::SameLine(0, 6);
    for (std::size_t i = 0; i < kQuick.size(); ++i) {
        if (i > 0) {
            ImGui::SameLine(0, 2);
        }
        const bool active = (state.current_screen == kQuick[i].id);
        ImGui::PushStyleColor(ImGuiCol_Button,
                              active ? Colors::AmberHeaderBg : ImVec4(0.18f, 0.20f, 0.24f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_Text, active ? Colors::TextBlack : Colors::AmberBright);
        if (ImGui::Button(kQuick[i].label, ImVec2(0, 20))) {
            state.current_screen = kQuick[i].id;
        }
        ImGui::PopStyleColor(2);
    }

    ImGui::SameLine(0, 4);
    ImGui::PushStyleColor(ImGuiCol_Button,
                          state.ib_chat.show_drawer ? Colors::CyanBlue : ImVec4(0.12f, 0.28f, 0.48f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_Text, Colors::TextWhite);
    if (ImGui::Button("IB Chat", ImVec2(0, 20))) {
        state.ib_chat.show_drawer = !state.ib_chat.show_drawer;
    }
    ImGui::PopStyleColor(2);
}

void RenderCommandAutocompletePopup(AppState& state, const ExecuteCommandFn& on_execute) {
    if (!state.command_bar.show_autocomplete || state.command_bar.input_buf[0] == '\0') {
        return;
    }
    const std::string_view query{state.command_bar.input_buf.data()};

    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.06f, 0.08f, 0.12f, 0.98f));
    ImGui::BeginChild("##AutocompleteBar", ImVec2(0, 74.0f), true);
    ImGui::TextColored(Colors::CyanBlue,
                       "BLOOMBERG COMMAND AUTOCOMPLETE (Click any match or press Enter):");
    int shown = 0;
    for (const auto& item : commands::GetCommandCatalog()) {
        if (commands::ContainsCaseInsensitive(item.cmd, query) ||
            commands::ContainsCaseInsensitive(item.desc, query)) {
            ImGui::PushID(shown);
            ImGui::TextColored(Colors::AmberBright, "[%-8.*s]",
                               static_cast<int>(item.category.size()), item.category.data());
            ImGui::SameLine(85.0f);
            std::array<char, 64> cmd_z{};
            const std::size_t copy_len = std::min(item.cmd.size(), cmd_z.size() - 1U);
            std::memcpy(cmd_z.data(), item.cmd.data(), copy_len);
            cmd_z[copy_len] = '\0';
            if (ImGui::Selectable(cmd_z.data(), false, 0, ImVec2(170.0f, 16.0f))) {
                on_execute(item.cmd);
                state.command_bar.input_buf[0] = '\0';
            }
            ImGui::SameLine(270.0f);
            ImGui::TextColored(Colors::TextMutedGrey, "%.*s", static_cast<int>(item.desc.size()),
                               item.desc.data());
            ImGui::PopID();
            if (++shown >= 3) {
                break;
            }
        }
    }
    ImGui::EndChild();
    ImGui::PopStyleColor();
}

} // namespace

void RenderTopSecurityBar(MarketSimulator& sim, AppState& state) {
    ImGui::PushStyleColor(ImGuiCol_ChildBg, Colors::BgTopChrome);
    ImGui::BeginChild("##TopSecurityBar", ImVec2(0, 26.0f), false, ImGuiWindowFlags_NoScrollbar);

    ImGui::SetCursorPos(ImVec2(4.0f, 3.0f));
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.14f, 0.14f, 0.14f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_Text, Colors::TextWhite);
    if (ImGui::Button("<", ImVec2(18, 20))) {
        const int next = (static_cast<int>(state.current_screen) + commands::kScreenCount - 1) %
                         commands::kScreenCount;
        state.current_screen = static_cast<ScreenId>(next);
    }
    ImGui::SameLine(0, 2);
    if (ImGui::Button(">", ImVec2(18, 20))) {
        const int next = (static_cast<int>(state.current_screen) + 1) % commands::kScreenCount;
        state.current_screen = static_cast<ScreenId>(next);
    }
    ImGui::PopStyleColor(2);

    ImGui::SameLine(0, 5);
    RenderSecurityAndFunctionCombos(sim, state);
    RenderQuickFunctionButtons(state);

    ImGui::EndChild();
    ImGui::PopStyleColor();
}

void RenderBloombergKeyboardStrip(MarketSimulator& sim, AppState& state,
                                  const ExportReportFn& on_export) {
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.05f, 0.05f, 0.06f, 1.0f));
    ImGui::BeginChild("##KeyboardStrip", ImVec2(0, 22.0f), false, ImGuiWindowFlags_NoScrollbar);
    ImGui::SetCursorPos(ImVec2(4.0f, 2.0f));

    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.68f, 0.10f, 0.12f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_Text, Colors::TextWhite);
    if (ImGui::Button("ESC <CANCEL>", ImVec2(82, 17))) {
        state.command_bar.input_buf[0] = '\0';
        state.command_bar.show_autocomplete = false;
        state.fa.selected_news_idx = -1;
        state.fa.selected_sparkline_row = -1;
    }
    ImGui::PopStyleColor(2);

    auto append_token = [&](const char* token, ScreenId target) {
        std::snprintf(state.command_bar.input_buf.data(), state.command_bar.input_buf.size(), "%s",
                      token);
        state.current_screen = target;
        state.command_bar.status_message = std::string("Sector Key Active: ") + token;
    };

    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.92f, 0.68f, 0.12f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, Colors::AmberBright);
    ImGui::PushStyleColor(ImGuiCol_Text, Colors::TextBlack);

    ImGui::SameLine(0, 4);
    if (ImGui::Button("<GOVT>", ImVec2(54, 17))) append_token("USSW GOVT", ScreenId::UsswSwaps);
    ImGui::SameLine(0, 3);
    if (ImGui::Button("<CORP>", ImVec2(54, 17))) append_token("AAPL US CORP FA", ScreenId::FaFinancials);
    ImGui::SameLine(0, 3);
    if (ImGui::Button("<MTGE>", ImVec2(54, 17))) append_token("FNMA MTGE USSW", ScreenId::UsswSwaps);
    ImGui::SameLine(0, 3);
    if (ImGui::Button("<MMKT>", ImVec2(54, 17))) append_token("LIBOR SOFR MMKT", ScreenId::UsswSwaps);
    ImGui::SameLine(0, 3);
    if (ImGui::Button("<EQUITY>", ImVec2(64, 17))) append_token("MCD US Equity FA", ScreenId::FaFinancials);
    ImGui::SameLine(0, 3);
    if (ImGui::Button("<INDEX>", ImVec2(58, 17))) append_token("SPX INDEX WEI", ScreenId::WeiWorldIndex);
    ImGui::SameLine(0, 3);
    if (ImGui::Button("<CRNCY>", ImVec2(58, 17))) {
        (void)sim.SelectEquityByTicker("BTC");
        append_token("BTCUSD Curncy GP", ScreenId::GpChartCurve);
    }
    ImGui::PopStyleColor(3);

    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.11f, 0.48f, 0.20f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.16f, 0.64f, 0.28f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_Text, Colors::TextWhite);

    ImGui::SameLine(0, 6);
    if (ImGui::Button("<OMON OPT>", ImVec2(78, 17))) state.current_screen = ScreenId::OmonOptions;
    ImGui::SameLine(0, 3);
    if (ImGui::Button("<EMSX TRADE>", ImVec2(88, 17))) state.current_screen = ScreenId::PortEmsxTrade;
    ImGui::SameLine(0, 3);
    if (ImGui::Button("<IMAP/FXC>", ImVec2(78, 17))) state.current_screen = ScreenId::ImapHeatmap;
    ImGui::SameLine(0, 3);
    if (ImGui::Button("<2x2 QUAD>", ImVec2(78, 17))) state.current_screen = ScreenId::QuadLaunchpad;
    ImGui::SameLine(0, 3);
    if (ImGui::Button("<EXPORT CSV>", ImVec2(88, 17))) {
        on_export(export_engine::ExportFormat::Csv);
    }
    ImGui::PopStyleColor(3);

    ImGui::EndChild();
    ImGui::PopStyleColor();
}

void RenderCommandBar(AppState& state, const ExecuteCommandFn& on_execute) {
    ImGui::PushStyleColor(ImGuiCol_ChildBg, Colors::BgBlack);
    ImGui::BeginChild("##CommandLineRow", ImVec2(0, 27.0f), false, ImGuiWindowFlags_NoScrollbar);

    ImDrawList* dl = ImGui::GetWindowDrawList();
    const ImVec2 win_p = ImGui::GetWindowPos();
    const ImVec2 win_s = ImGui::GetWindowSize();

    const float box_w = win_s.x * 0.80f;
    const ImVec2 box_min(win_p.x + 2.0f, win_p.y + 2.0f);
    const ImVec2 box_max(win_p.x + box_w, win_p.y + win_s.y - 2.0f);
    dl->AddRect(box_min, box_max, ToU32(Colors::CommandBorderBlue), 0.0f, 0, 1.5f);
    dl->AddRectFilled(ImVec2(box_min.x + 2.0f, box_min.y + 2.0f),
                      ImVec2(box_min.x + 14.0f, box_max.y - 2.0f),
                      ToU32(Colors::CursorBlockCyan));

    ImGui::SetCursorPos(ImVec2(20.0f, 3.0f));
    ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_Text, Colors::AmberBright);
    ImGui::SetNextItemWidth(box_w - 95.0f);

    if (state.command_bar.focus_requested) {
        ImGui::SetKeyboardFocusHere();
        state.command_bar.focus_requested = false;
    }

    if (ImGui::InputTextWithHint(
            "##CmdInput",
            "Type command (USSW, FA, GP, ALLQ, WEI, TOP, OMON, PORT, EMSX, IMAP, FXC, QUAD, IB) + <Enter>...",
            state.command_bar.input_buf.data(), state.command_bar.input_buf.size(),
            ImGuiInputTextFlags_EnterReturnsTrue)) {
        on_execute(state.command_bar.input_buf.data());
        state.command_bar.input_buf[0] = '\0';
    }
    if (ImGui::IsItemEdited()) {
        state.command_bar.show_autocomplete = (state.command_bar.input_buf[0] != '\0');
    }
    ImGui::PopStyleColor(3);

    ImGui::SameLine(box_w - 65.0f);
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.10f, 0.42f, 0.18f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_Text, Colors::TextWhite);
    if (ImGui::Button(" <GO> ", ImVec2(58.0f, 20.0f))) {
        on_execute(state.command_bar.input_buf.data());
        state.command_bar.input_buf[0] = '\0';
    }
    ImGui::PopStyleColor(2);

    ImGui::SameLine(win_s.x - 36.0f);
    ImGui::TextColored(Colors::UpGreen, "[+]");

    ImGui::EndChild();
    ImGui::PopStyleColor();

    RenderCommandAutocompletePopup(state, on_execute);
}

} // namespace bbg::ui
