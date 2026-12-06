#include "ui/screen_quad_ib.h"

#include "imgui.h"
#include "theme.h"
#include "ui/screen_fa.h"
#include "ui/screen_gp.h"
#include "ui/screen_market_views.h"
#include "ui/screen_ussw.h"

namespace bbg::ui {

using namespace BloombergTheme;

void RenderScreenQUAD(MarketSimulator& sim, AppState& state, const ExportReportFn& on_export) {
    const float avail_w = ImGui::GetContentRegionAvail().x;
    const float avail_h = ImGui::GetContentRegionAvail().y;
    const float half_w = avail_w * 0.50f - 3.0f;
    const float half_h = avail_h * 0.50f - 3.0f;

    ImGui::BeginChild("##QuadTL_USSW", ImVec2(half_w, half_h), true);
    RenderUSSWRedHeaderBar(sim);
    RenderUSSWTopMatrix(sim);
    ImGui::EndChild();

    ImGui::SameLine(0, 6.0f);

    ImGui::BeginChild("##QuadTR_FA", ImVec2(0, half_h), true);
    RenderFARedMenuBar(sim, state, on_export);
    RenderFAMainTable(sim, state);
    ImGui::EndChild();

    ImGui::BeginChild("##QuadBL_GP", ImVec2(half_w, 0), true);
    RenderScreenGP(sim, state);
    ImGui::EndChild();

    ImGui::SameLine(0, 6.0f);

    ImGui::BeginChild("##QuadBR_ALLQ", ImVec2(0, 0), true);
    RenderScreenALLQ(sim);
    ImGui::EndChild();
}

void RenderIBChatDrawer(MarketSimulator& sim, AppState& state) {
    if (!state.ib_chat.show_drawer) {
        return;
    }

    ImGui::SetNextWindowSize(ImVec2(460, 340), ImGuiCond_FirstUseEver);
    if (ImGui::Begin("IB <GO> - Instant Bloomberg Live Trader Chat & Alerts",
                     &state.ib_chat.show_drawer)) {
        ImGui::BeginChild("##IBHistory", ImVec2(0, -32.0f), true);
        for (const auto& msg : sim.GetIBMessages()) {
            ImGui::TextColored(Colors::TextMutedGrey, "[%s]", msg.timestamp.c_str());
            ImGui::SameLine();
            ImGui::TextColored(msg.is_system_alert ? Colors::UpGreen : Colors::CyanBlue,
                               "%s (%s):", msg.sender.c_str(), msg.desk.c_str());
            ImGui::TextColored(msg.is_system_alert ? Colors::AmberBright : Colors::TextWhite,
                               "  %s", msg.text.c_str());
            ImGui::Separator();
        }
        ImGui::EndChild();

        ImGui::SetNextItemWidth(340.0f);
        if (ImGui::InputTextWithHint("##IBInput", "Send message to desk or type trade note...",
                                     state.ib_chat.input_buf.data(), state.ib_chat.input_buf.size(),
                                     ImGuiInputTextFlags_EnterReturnsTrue)) {
            if (state.ib_chat.input_buf[0] != '\0') {
                sim.PostIBMessage("YOU (TRADER)", state.ib_chat.input_buf.data(), false);
                state.ib_chat.input_buf[0] = '\0';
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("SEND", ImVec2(80, 22)) && state.ib_chat.input_buf[0] != '\0') {
            sim.PostIBMessage("YOU (TRADER)", state.ib_chat.input_buf.data(), false);
            state.ib_chat.input_buf[0] = '\0';
        }
    }
    ImGui::End();
}

} // namespace bbg::ui
