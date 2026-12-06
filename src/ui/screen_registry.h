#pragma once

#include "commands/command_parser.h"
#include "imgui.h"
#include "market/market_simulator.h"
#include "ui/app_state.h"

#include <span>

namespace bbg::ui {

using ScreenRenderFn = void (*)(MarketSimulator&, AppState&, const ExportReportFn&);

struct ScreenDescriptor {
    commands::ScreenId id;
    ImGuiKey shortcut_key;
    const char* short_name;
    const char* quick_label;
    const char* menu_label;
    ScreenRenderFn render_fn;
};

[[nodiscard]] std::span<const ScreenDescriptor> GetScreenRegistry() noexcept;
[[nodiscard]] const ScreenDescriptor* FindScreenDescriptor(commands::ScreenId id) noexcept;

} // namespace bbg::ui
