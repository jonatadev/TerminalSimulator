#pragma once

#include "commands/command_parser.h"
#include "export/report_exporter.h"

#include <array>
#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace bbg::ui {

using ExecuteCommandFn = std::function<void(std::string_view)>;
using ExportReportFn = std::function<void(export_engine::ExportFormat)>;

struct CommandBarState {
    std::array<char, 256> input_buf{};
    bool focus_requested = false;
    bool show_autocomplete = false;
    std::string status_message =
        "Ready - Use F1..F10 or type OMON, PORT, EMSX, IMAP, FXC, QUAD, IB";
};

struct GPViewState {
    bool show_sma = true;
    bool show_bollinger = true;
    bool show_rsi = true;
    std::vector<double> x_axis_cache;
};

struct OMONViewState {
    float days_to_expiry = 30.0f;
    float risk_free_pct = 1.85f;
    std::uint64_t cached_revision = 0;
    int cached_equity_idx = -1;
    float cached_dte = -1.0f;
    float cached_rfr = -1.0f;
    std::vector<double> strikes_cache;
    std::vector<double> ivs_cache;
};

struct EMSXTicketState {
    int quantity = 100;
    int order_type_idx = 0; // 0 = MKT, 1 = LMT
    double limit_price = 113.50;
};

struct FAViewState {
    int main_tab = 0;
    int sub_tab = 0;
    int periodicity = 0;
    int currency = 0;
    float zoom_pct = 100.0f;
    int selected_news_idx = -1;
    int selected_sparkline_row = -1;
};

struct ExportModalState {
    bool open_requested = false;
    std::string title;
    std::string file_path;
};

struct IBChatState {
    bool show_drawer = false;
    std::array<char, 256> input_buf{};
};

struct AppState {
    commands::ScreenId current_screen = commands::ScreenId::UsswSwaps;
    CommandBarState command_bar;
    GPViewState gp;
    OMONViewState omon;
    EMSXTicketState emsx;
    FAViewState fa;
    ExportModalState export_modal;
    IBChatState ib_chat;
};

} // namespace bbg::ui
