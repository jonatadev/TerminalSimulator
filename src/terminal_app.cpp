#include "terminal_app.h"

#include "commands/command_parser.h"
#include "imgui.h"
#include "theme.h"
#include "ui/chrome_bar.h"
#include "ui/screen_fa.h"
#include "ui/screen_gp.h"
#include "ui/screen_imap_fxc.h"
#include "ui/screen_market_views.h"
#include "ui/screen_omon.h"
#include "ui/screen_port_emsx.h"
#include "ui/screen_quad_ib.h"
#include "ui/screen_ussw.h"

#include <string>

using namespace BloombergTheme;
using bbg::commands::ScreenId;

void TerminalApp::ExportCurrentViewToFile(bbg::export_engine::ExportFormat format) {
    const auto& eq = sim_.GetActiveEquity();
    const auto result = bbg::export_engine::ExportFinancialAnalysis(eq, format);
    if (result.has_value()) {
        state_.export_modal.file_path = result->file_path.string();
        state_.export_modal.title =
            (format == bbg::export_engine::ExportFormat::Html)
                ? "Bloomberg Formatted Report (HTML/PDF-ready) Saved!"
                : "Bloomberg Excel / CSV Export Completed Successfully!";
        state_.command_bar.status_message = "Exported " + eq.ticker + " report (" +
                                            std::to_string(result->bytes_written) + " bytes)";
    } else {
        state_.export_modal.file_path = std::string(bbg::export_engine::ToString(result.error()));
        state_.export_modal.title = "Export Failed";
        state_.command_bar.status_message = state_.export_modal.file_path;
    }
    state_.export_modal.open_requested = true;
}

void TerminalApp::ExecuteCommand(std::string_view raw_cmd) {
    (void)sim_.SelectEquityByTicker(raw_cmd);

    const auto parsed = bbg::commands::ParseTerminalCommand(raw_cmd);
    if (parsed.toggle_ib_chat) {
        state_.ib_chat.show_drawer = !state_.ib_chat.show_drawer;
        state_.command_bar.status_message = std::string(parsed.status_message);
    } else if (parsed.target_screen.has_value()) {
        state_.current_screen = *parsed.target_screen;
        if (*parsed.target_screen == ScreenId::FaFinancials) {
            state_.command_bar.status_message =
                "Loaded " + sim_.GetActiveEquity().full_name + " - FA <GO> Financial Analysis";
        } else {
            state_.command_bar.status_message = std::string(parsed.status_message);
        }
    }
    state_.command_bar.show_autocomplete = false;
}

void TerminalApp::HandleGlobalShortcuts() {
    if (ImGui::IsKeyPressed(ImGuiKey_F1)) state_.current_screen = ScreenId::UsswSwaps;
    if (ImGui::IsKeyPressed(ImGuiKey_F2)) state_.current_screen = ScreenId::FaFinancials;
    if (ImGui::IsKeyPressed(ImGuiKey_F3)) state_.current_screen = ScreenId::GpChartCurve;
    if (ImGui::IsKeyPressed(ImGuiKey_F4)) state_.current_screen = ScreenId::AllqOrderBook;
    if (ImGui::IsKeyPressed(ImGuiKey_F5)) state_.current_screen = ScreenId::WeiWorldIndex;
    if (ImGui::IsKeyPressed(ImGuiKey_F6)) state_.current_screen = ScreenId::TopNewsDesk;
    if (ImGui::IsKeyPressed(ImGuiKey_F7)) state_.current_screen = ScreenId::OmonOptions;
    if (ImGui::IsKeyPressed(ImGuiKey_F8)) state_.current_screen = ScreenId::PortEmsxTrade;
    if (ImGui::IsKeyPressed(ImGuiKey_F9)) state_.current_screen = ScreenId::ImapHeatmap;
    if (ImGui::IsKeyPressed(ImGuiKey_F10)) state_.current_screen = ScreenId::QuadLaunchpad;

    if (ImGui::GetIO().KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_L)) {
        state_.command_bar.focus_requested = true;
    }
    if (ImGui::IsKeyPressed(ImGuiKey_Escape)) {
        state_.command_bar.show_autocomplete = false;
        state_.fa.selected_news_idx = -1;
        state_.fa.selected_sparkline_row = -1;
    }
}

void TerminalApp::RenderActiveScreen() {
    const auto on_export = [this](bbg::export_engine::ExportFormat fmt) {
        ExportCurrentViewToFile(fmt);
    };
    switch (state_.current_screen) {
    case ScreenId::UsswSwaps:     bbg::ui::RenderScreenUSSW(sim_); break;
    case ScreenId::FaFinancials:  bbg::ui::RenderScreenFA(sim_, state_, on_export); break;
    case ScreenId::GpChartCurve:  bbg::ui::RenderScreenGP(sim_, state_); break;
    case ScreenId::AllqOrderBook: bbg::ui::RenderScreenALLQ(sim_); break;
    case ScreenId::WeiWorldIndex: bbg::ui::RenderScreenWEI(sim_); break;
    case ScreenId::TopNewsDesk:   bbg::ui::RenderScreenTOP(sim_, state_); break;
    case ScreenId::OmonOptions:   bbg::ui::RenderScreenOMON(sim_, state_); break;
    case ScreenId::PortEmsxTrade: bbg::ui::RenderScreenPORT(sim_, state_); break;
    case ScreenId::ImapHeatmap:   bbg::ui::RenderScreenIMAP(sim_, state_); break;
    case ScreenId::QuadLaunchpad: bbg::ui::RenderScreenQUAD(sim_, state_, on_export); break;
    }
}

void TerminalApp::RenderStatusStripAndModals() {
    ImGui::BeginChild("##StatusStrip", ImVec2(0, 18.0f), false, ImGuiWindowFlags_NoScrollbar);
    ImGui::TextColored(Colors::UpGreen, "ONLINE");
    ImGui::SameLine(62.0f);
    ImGui::TextColored(Colors::CyanBlue, "[%s | Ticks: %lld]", sim_.GetFeedStatus().c_str(),
                       sim_.TotalTicksProcessed());
    ImGui::SameLine();
    ImGui::TextColored(Colors::TextMutedGrey, "| %s", state_.command_bar.status_message.c_str());
    ImGui::EndChild();

    if (state_.export_modal.open_requested) {
        ImGui::OpenPopup("Bloomberg Output Action");
        state_.export_modal.open_requested = false;
    }
    if (ImGui::BeginPopupModal("Bloomberg Output Action", nullptr,
                               ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::TextColored(Colors::AmberBright, "%s", state_.export_modal.title.c_str());
        ImGui::Separator();
        ImGui::TextColored(Colors::TextWhite, "File written to disk:");
        ImGui::TextColored(Colors::UpGreen, "%s", state_.export_modal.file_path.c_str());
        ImGui::Dummy(ImVec2(0, 8));
        if (ImGui::Button("OK (Close)", ImVec2(140, 24))) {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
}

bool TerminalApp::RenderUI(float dt) {
    const bool has_active_flashes = sim_.UpdateUIState(dt);
    HandleGlobalShortcuts();

    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->Pos);
    ImGui::SetNextWindowSize(viewport->Size);
    constexpr ImGuiWindowFlags kRootFlags =
        ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoBringToFrontOnFocus |
        ImGuiWindowFlags_NoScrollbar;

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::Begin("##BloombergRoot", nullptr, kRootFlags);
    ImGui::PopStyleVar();

    bbg::ui::RenderTopSecurityBar(sim_, state_);
    bbg::ui::RenderBloombergKeyboardStrip(
        sim_, state_,
        [this](bbg::export_engine::ExportFormat fmt) { ExportCurrentViewToFile(fmt); });
    bbg::ui::RenderCommandBar(state_, [this](std::string_view cmd) { ExecuteCommand(cmd); });

    ImGui::BeginChild("##MainContentArea", ImVec2(0, -20.0f), false);
    RenderActiveScreen();
    ImGui::EndChild();

    bbg::ui::RenderIBChatDrawer(sim_, state_);
    RenderStatusStripAndModals();

    ImGui::End();
    return has_active_flashes;
}
