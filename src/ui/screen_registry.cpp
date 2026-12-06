#include "ui/screen_registry.h"

#include "ui/screen_fa.h"
#include "ui/screen_gp.h"
#include "ui/screen_imap_fxc.h"
#include "ui/screen_market_views.h"
#include "ui/screen_omon.h"
#include "ui/screen_port_emsx.h"
#include "ui/screen_quad_ib.h"
#include "ui/screen_ussw.h"

#include <array>

namespace bbg::ui {

std::span<const ScreenDescriptor> GetScreenRegistry() noexcept {
    static const std::array<ScreenDescriptor, static_cast<std::size_t>(commands::kScreenCount)>
        kRegistry = {{
            {commands::ScreenId::UsswSwaps, ImGuiKey_F1, "USSW", "F1:USSW",
             "USSW - US Swaps & Rates",
             [](MarketSimulator& sim, AppState&, const ExportReportFn&) {
                 RenderScreenUSSW(sim);
             }},
            {commands::ScreenId::FaFinancials, ImGuiKey_F2, "FA", "F2:FA",
             "FA   - Financial Analysis",
             [](MarketSimulator& sim, AppState& state, const ExportReportFn& on_export) {
                 RenderScreenFA(sim, state, on_export);
             }},
            {commands::ScreenId::GpChartCurve, ImGuiKey_F3, "GP", "F3:GP",
             "GP   - Candles, BB, RSI & Curve",
             [](MarketSimulator& sim, AppState& state, const ExportReportFn&) {
                 RenderScreenGP(sim, state);
             }},
            {commands::ScreenId::AllqOrderBook, ImGuiKey_F4, "ALLQ", "F4:ALLQ",
             "ALLQ - Level 2 Order Book",
             [](MarketSimulator& sim, AppState&, const ExportReportFn&) {
                 RenderScreenALLQ(sim);
             }},
            {commands::ScreenId::WeiWorldIndex, ImGuiKey_F5, "WEI", "F5:WEI",
             "WEI  - World Equity Indices",
             [](MarketSimulator& sim, AppState&, const ExportReportFn&) {
                 RenderScreenWEI(sim);
             }},
            {commands::ScreenId::TopNewsDesk, ImGuiKey_F6, "TOP", "F6:TOP",
             "TOP  - Live News & Research",
             [](MarketSimulator& sim, AppState& state, const ExportReportFn&) {
                 RenderScreenTOP(sim, state);
             }},
            {commands::ScreenId::OmonOptions, ImGuiKey_F7, "OMON", "F7:OMON",
             "OMON - Options & Black-Scholes",
             [](MarketSimulator& sim, AppState& state, const ExportReportFn&) {
                 RenderScreenOMON(sim, state);
             }},
            {commands::ScreenId::PortEmsxTrade, ImGuiKey_F8, "PORT", "F8:PORT",
             "PORT - Portfolio & EMSX Trading",
             [](MarketSimulator& sim, AppState& state, const ExportReportFn&) {
                 RenderScreenPORT(sim, state);
             }},
            {commands::ScreenId::ImapHeatmap, ImGuiKey_F9, "IMAP", "F9:IMAP",
             "IMAP - S&P Heatmap & FX Matrix",
             [](MarketSimulator& sim, AppState& state, const ExportReportFn&) {
                 RenderScreenIMAP(sim, state);
             }},
            {commands::ScreenId::QuadLaunchpad, ImGuiKey_F10, "QUAD", "F10:QUAD",
             "QUAD - 4-Panel Launchpad (2x2)",
             [](MarketSimulator& sim, AppState& state, const ExportReportFn& on_export) {
                 RenderScreenQUAD(sim, state, on_export);
             }},
        }};
    return kRegistry;
}

const ScreenDescriptor* FindScreenDescriptor(commands::ScreenId id) noexcept {
    for (const auto& desc : GetScreenRegistry()) {
        if (desc.id == id) {
            return &desc;
        }
    }
    return nullptr;
}

} // namespace bbg::ui
