#include "terminal_app.h"
#include "theme.h"
#include "imgui.h"
#include "implot.h"
#include "implot_internal.h"
#include <cstdio>
#include <ctime>
#include <cmath>
#include <algorithm>
#include <cctype>
#include <fstream>
#include <filesystem>

using namespace BloombergTheme;

TerminalApp::TerminalApp() {
}

static void DrawColoredCellTextRight(const char* text, const ImVec4& color) {
    float text_w = ImGui::CalcTextSize(text).x;
    float avail_w = ImGui::GetContentRegionAvail().x;
    if (avail_w > text_w) {
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + avail_w - text_w);
    }
    ImGui::TextColored(color, "%s", text);
}

static bool DrawClickableMiniBarChartIcon(ImDrawList* dl, ImVec2 pos, float h, int row_id) {
    ImGui::PushID(row_id);
    ImVec2 sz_vec(h - 1.0f, h - 1.0f);
    bool clicked = ImGui::InvisibleButton("##SparkBtn", sz_vec);
    bool hovered = ImGui::IsItemHovered();
    if (hovered) {
        ImGui::SetTooltip("Click to inspect historical multi-year chart & trendline");
    }
    ImU32 border_col = hovered ? ToU32(Colors::AmberBright) : ToU32(ImVec4(0.25f, 0.55f, 0.85f, 1.0f));
    ImU32 fill_col   = hovered ? ToU32(Colors::Amber)       : ToU32(ImVec4(0.15f, 0.68f, 0.98f, 1.0f));
    float sz = h - 3.0f;
    ImVec2 p0(pos.x + 1.0f, pos.y + 1.5f);
    ImVec2 p1(p0.x + sz, p0.y + sz);
    dl->AddRect(p0, p1, border_col);
    float bw = (sz - 4.0f) / 3.0f;
    dl->AddRectFilled(ImVec2(p0.x + 2.0f, p1.y - sz * 0.45f), ImVec2(p0.x + 2.0f + bw - 1.0f, p1.y - 1.5f), fill_col);
    dl->AddRectFilled(ImVec2(p0.x + 2.0f + bw, p1.y - sz * 0.78f), ImVec2(p0.x + 2.0f + bw * 2.0f - 1.0f, p1.y - 1.5f), fill_col);
    dl->AddRectFilled(ImVec2(p0.x + 2.0f + bw * 2.0f, p1.y - sz * 0.60f), ImVec2(p0.x + 2.0f + bw * 3.0f - 1.0f, p1.y - 1.5f), fill_col);
    ImGui::PopID();
    return clicked;
}

void TerminalApp::ExportCurrentViewToFile(std::string_view format_type) {
    const auto& eq = sim_.GetActiveEquity();
    std::filesystem::create_directories("exports");

    if (format_type == "CSV" || format_type == "XLTP") {
        std::string filename = "exports/" + eq.ticker + "_Financial_Analysis_" + std::string(format_type) + ".csv";
        std::ofstream out(filename);
        out << "Metric,FY 2011,FY 2012,FY 2013,FY 2014,FY 2015,Current/LTM,FY 2016 Est\n";
        for (const auto& r : eq.fa_rows) {
            out << "\"" << r.name << "\"";
            for (int c = 0; c < 7; ++c) {
                out << ",";
                if (r.has_val[c]) out << r.values[c];
            }
            out << "\n";
        }
        out.close();
        export_file_path_ = std::filesystem::absolute(filename).string();
        export_modal_title_ = "Bloomberg Excel / CSV Export Completed Successfully!";
        show_export_modal_ = true;
    } else {
        std::string filename = "exports/" + eq.ticker + "_Bloomberg_Report.html";
        std::ofstream out(filename);
        out << "<html><head><title>" << eq.full_name << " - FA Report</title>"
            << "<style>body{background:#000;color:#f59e24;font-family:Consolas,monospace;padding:20px;}"
            << "table{border-collapse:collapse;width:100%;}th,td{border:1px solid #333;padding:6px;text-align:right;}"
            << "th{background:#94121c;color:#fff;}td:first-child{text-align:left;}</style></head><body>"
            << "<h2>BLOOMBERG PROFESSIONAL TERMINAL — " << eq.full_name << " (FA)</h2>"
            << "<p>Last Price: $" << eq.last_price << " | Volume: " << eq.volume << "</p>"
            << "<table><tr><th>In Millions of USD</th><th>FY 2011</th><th>FY 2012</th><th>FY 2013</th><th>FY 2014</th><th>FY 2015</th><th>Current/LTM</th><th>FY 2016 Est</th></tr>";
        for (const auto& r : eq.fa_rows) {
            out << "<tr><td>" << r.name << "</td>";
            for (int c = 0; c < 7; ++c) {
                out << "<td>" << (r.has_val[c] ? std::to_string(r.values[c]) : "") << "</td>";
            }
            out << "</tr>";
        }
        out << "</table></body></html>";
        out.close();
        export_file_path_ = std::filesystem::absolute(filename).string();
        export_modal_title_ = "Bloomberg Formatted Report (HTML/PDF-ready) Saved!";
        show_export_modal_ = true;
    }
}

void TerminalApp::ExecuteCommand(std::string_view raw_cmd) {
    std::string cmd(raw_cmd);
    std::transform(cmd.begin(), cmd.end(), cmd.begin(), [](unsigned char c) {
        return static_cast<char>(std::toupper(c));
    });

    sim_.SelectEquityByTicker(cmd);

    if (cmd.find("IB") != std::string::npos || cmd.find("CHAT") != std::string::npos || cmd.find("MSG") != std::string::npos) {
        show_ib_chat_drawer_ = !show_ib_chat_drawer_;
        status_message_ = "Toggled IB <GO> — Instant Bloomberg Live Trader Chat Drawer";
    } else if (cmd.find("OMON") != std::string::npos || cmd.find("OPT") != std::string::npos || cmd.find("GREEK") != std::string::npos) {
        current_screen_ = ScreenMode::OMON_OPTIONS;
        status_message_ = "Loaded OMON <GO> — Black-Scholes Options Chain, Greeks & Volatility Smile";
    } else if (cmd.find("PORT") != std::string::npos || cmd.find("EMSX") != std::string::npos || cmd.find("TRADE") != std::string::npos) {
        current_screen_ = ScreenMode::PORT_EMSX_TRADE;
        status_message_ = "Loaded PORT / EMSX <GO> — Institutional Portfolio Risk, VaR & Order Execution";
    } else if (cmd.find("IMAP") != std::string::npos || cmd.find("HEAT") != std::string::npos || cmd.find("FXC") != std::string::npos) {
        current_screen_ = ScreenMode::IMAP_HEATMAP;
        status_message_ = "Loaded IMAP / FXC <GO> — S&P 500 Sector Heatmap & Cross-Currency Matrix";
    } else if (cmd.find("QUAD") != std::string::npos || cmd.find("DUAL") != std::string::npos || cmd.find("LAUNCH") != std::string::npos) {
        current_screen_ = ScreenMode::QUAD_LAUNCHPAD;
        status_message_ = "Loaded QUAD <GO> — 4-Panel (2x2) Institutional Trading Desk Launchpad";
    } else if (cmd.find("USSW") != std::string::npos || cmd.find("SWAP") != std::string::npos || cmd.find("GOVT") != std::string::npos) {
        current_screen_ = ScreenMode::USSW_SWAPS;
        status_message_ = "Loaded USSW <GO> — Swaps Markets: United States";
    } else if (cmd.find("FA") != std::string::npos || cmd.find("FIN") != std::string::npos) {
        current_screen_ = ScreenMode::FA_FINANCIALS;
        status_message_ = "Loaded " + sim_.GetActiveEquity().full_name + " — FA <GO> Financial Analysis";
    } else if (cmd.find("GP") != std::string::npos || cmd.find("CHART") != std::string::npos || cmd.find("CURVE") != std::string::npos) {
        current_screen_ = ScreenMode::GP_CHART_CURVE;
        status_message_ = "Loaded GP / GC <GO> — Candlestick OHLC + Bollinger + RSI + Yield Curve";
    } else if (cmd.find("ALLQ") != std::string::npos || cmd.find("BOOK") != std::string::npos || cmd.find("DEPTH") != std::string::npos) {
        current_screen_ = ScreenMode::ALLQ_ORDER_BOOK;
        status_message_ = "Loaded ALLQ <GO> — Level 2 Market Maker Order Book & Time/Sales";
    } else if (cmd.find("WEI") != std::string::npos || cmd.find("INDEX") != std::string::npos) {
        current_screen_ = ScreenMode::WEI_WORLD_INDEX;
        status_message_ = "Loaded WEI <GO> — World Equity Indices Real-Time Monitor";
    } else if (cmd.find("TOP") != std::string::npos || cmd.find("NEWS") != std::string::npos) {
        current_screen_ = ScreenMode::TOP_NEWS_DESK;
        status_message_ = "Loaded TOP <GO> — Bloomberg Live News & Intelligence Desk";
    } else if (!cmd.empty()) {
        current_screen_ = ScreenMode::FA_FINANCIALS;
        status_message_ = "Switched active security to " + sim_.GetActiveEquity().full_name;
    }
    show_autocomplete_ = false;
}

void TerminalApp::RenderTopSecurityBar() {
    ImGui::PushStyleColor(ImGuiCol_ChildBg, Colors::BgTopChrome);
    ImGui::BeginChild("##TopSecurityBar", ImVec2(0, 26.0f), false, ImGuiWindowFlags_NoScrollbar);

    ImGui::SetCursorPosY(3.0f);
    ImGui::SetCursorPosX(4.0f);

    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.14f, 0.14f, 0.14f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_Text, Colors::TextWhite);
    if (ImGui::Button("<", ImVec2(18, 20))) {
        int next = (static_cast<int>(current_screen_) + 9) % 10;
        current_screen_ = static_cast<ScreenMode>(next);
    }
    ImGui::SameLine(0, 2);
    if (ImGui::Button(">", ImVec2(18, 20))) {
        int next = (static_cast<int>(current_screen_) + 1) % 10;
        current_screen_ = static_cast<ScreenMode>(next);
    }
    ImGui::PopStyleColor(2);

    ImGui::SameLine(0, 5);
    ImGui::PushStyleColor(ImGuiCol_FrameBg, Colors::BgDropdownLight);
    ImGui::PushStyleColor(ImGuiCol_FrameBgHovered, ImVec4(0.92f, 0.92f, 0.92f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_PopupBg, ImVec4(0.15f, 0.15f, 0.18f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_Text, Colors::TextBlack);

    const auto& equities = sim_.GetAllEquities();
    int eq_idx = sim_.GetActiveEquityIndex();
    ImGui::SetNextItemWidth(182.0f);
    if (ImGui::BeginCombo("##EquityCombo", equities[eq_idx].full_name.c_str())) {
        ImGui::PushStyleColor(ImGuiCol_Text, Colors::TextWhite);
        for (int i = 0; i < static_cast<int>(equities.size()); ++i) {
            bool selected = (i == eq_idx);
            if (ImGui::Selectable(equities[i].full_name.c_str(), selected)) {
                sim_.SetActiveEquityIndex(i);
                emsx_limit_price_ = sim_.GetActiveEquity().last_price;
            }
        }
        ImGui::PopStyleColor();
        ImGui::EndCombo();
    }

    ImGui::SameLine(0, 3);
    const char* func_names[] = { "USSW", "FA", "GP", "ALLQ", "WEI", "TOP", "OMON", "PORT", "IMAP", "QUAD" };
    int cur_fn = static_cast<int>(current_screen_);
    ImGui::SetNextItemWidth(66.0f);
    if (ImGui::BeginCombo("##FuncCombo", func_names[cur_fn])) {
        ImGui::PushStyleColor(ImGuiCol_Text, Colors::TextWhite);
        const char* func_labels[] = {
            "USSW - US Swaps & Rates",
            "FA   - Financial Analysis",
            "GP   - Candles, BB, RSI & Curve",
            "ALLQ - Level 2 Order Book",
            "WEI  - World Equity Indices",
            "TOP  - Live News & Research",
            "OMON - Options & Black-Scholes",
            "PORT - Portfolio & EMSX Trading",
            "IMAP - S&P Heatmap & FX Matrix",
            "QUAD - 4-Panel Launchpad (2x2)"
        };
        for (int i = 0; i < 10; ++i) {
            if (ImGui::Selectable(func_labels[i], cur_fn == i)) {
                current_screen_ = static_cast<ScreenMode>(i);
            }
        }
        ImGui::PopStyleColor();
        ImGui::EndCombo();
    }

    ImGui::SameLine(0, 3);
    ImGui::SetNextItemWidth(155.0f);
    if (ImGui::BeginCombo("##RelatedMenu", "Related Functions Menu")) {
        ImGui::PushStyleColor(ImGuiCol_Text, Colors::AmberBright);
        if (ImGui::Selectable("F1)  USSW <GO>  Swaps Markets: United States")) current_screen_ = ScreenMode::USSW_SWAPS;
        if (ImGui::Selectable("F2)  FA <GO>    Financial Analysis (MCD/AAPL/NVDA)")) current_screen_ = ScreenMode::FA_FINANCIALS;
        if (ImGui::Selectable("F3)  GP <GO>    Candlesticks, Bollinger, RSI & Curve")) current_screen_ = ScreenMode::GP_CHART_CURVE;
        if (ImGui::Selectable("F4)  ALLQ <GO>  Level 2 Order Book & Time/Sales")) current_screen_ = ScreenMode::ALLQ_ORDER_BOOK;
        if (ImGui::Selectable("F5)  WEI <GO>   World Equity Indices Monitor")) current_screen_ = ScreenMode::WEI_WORLD_INDEX;
        if (ImGui::Selectable("F6)  TOP <GO>   Bloomberg Real-Time News Desk")) current_screen_ = ScreenMode::TOP_NEWS_DESK;
        if (ImGui::Selectable("F7)  OMON <GO>  Options Chain & Black-Scholes Greeks")) current_screen_ = ScreenMode::OMON_OPTIONS;
        if (ImGui::Selectable("F8)  PORT <GO>  Portfolio P&L, VaR & EMSX Order Ticket")) current_screen_ = ScreenMode::PORT_EMSX_TRADE;
        if (ImGui::Selectable("F9)  IMAP <GO>  S&P 500 Sector Heatmap & FX Matrix")) current_screen_ = ScreenMode::IMAP_HEATMAP;
        if (ImGui::Selectable("F10) QUAD <GO>  4-Panel (2x2) Multi-Screen Launchpad")) current_screen_ = ScreenMode::QUAD_LAUNCHPAD;
        ImGui::Separator();
        bool live_ticks = sim_.live_ticks_enabled.load();
        if (ImGui::Checkbox("Live Real-Time Market Ticks (jthread)", &live_ticks)) {
            sim_.live_ticks_enabled.store(live_ticks);
        }
        bool live_web = sim_.live_web_api_enabled.load();
        if (ImGui::Checkbox("Live HTTPS Market Feed (BTCUSDT)", &live_web)) {
            sim_.live_web_api_enabled.store(live_web);
        }
        ImGui::PopStyleColor();
        ImGui::EndCombo();
    }
    ImGui::PopStyleColor(4);

    // Quick Function buttons (F1..F10)
    ImGui::SameLine(0, 6);
    auto QuickBtn = [&](const char* label, ScreenMode mode) {
        bool active = (current_screen_ == mode);
        ImGui::PushStyleColor(ImGuiCol_Button, active ? Colors::AmberHeaderBg : ImVec4(0.18f, 0.20f, 0.24f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_Text, active ? Colors::TextBlack : Colors::AmberBright);
        if (ImGui::Button(label, ImVec2(0, 20))) {
            current_screen_ = mode;
        }
        ImGui::PopStyleColor(2);
    };
    QuickBtn("F1:USSW", ScreenMode::USSW_SWAPS);     ImGui::SameLine(0, 2);
    QuickBtn("F2:FA",   ScreenMode::FA_FINANCIALS);  ImGui::SameLine(0, 2);
    QuickBtn("F3:GP",   ScreenMode::GP_CHART_CURVE); ImGui::SameLine(0, 2);
    QuickBtn("F4:ALLQ", ScreenMode::ALLQ_ORDER_BOOK);ImGui::SameLine(0, 2);
    QuickBtn("F5:WEI",  ScreenMode::WEI_WORLD_INDEX);ImGui::SameLine(0, 2);
    QuickBtn("F6:TOP",  ScreenMode::TOP_NEWS_DESK);  ImGui::SameLine(0, 2);
    QuickBtn("F7:OMON", ScreenMode::OMON_OPTIONS);   ImGui::SameLine(0, 2);
    QuickBtn("F8:PORT", ScreenMode::PORT_EMSX_TRADE);ImGui::SameLine(0, 2);
    QuickBtn("F9:IMAP", ScreenMode::IMAP_HEATMAP);   ImGui::SameLine(0, 2);
    QuickBtn("F10:QUAD",ScreenMode::QUAD_LAUNCHPAD);

    // Right-aligned Instant Bloomberg (IB) chat button
    ImGui::SameLine(0, 6);
    ImGui::PushStyleColor(ImGuiCol_Button, show_ib_chat_drawer_ ? Colors::CyanBlue : ImVec4(0.12f, 0.28f, 0.48f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_Text, show_ib_chat_drawer_ ? Colors::TextBlack : Colors::TextWhite);
    if (ImGui::Button("IB Chat", ImVec2(64, 20))) {
        show_ib_chat_drawer_ = !show_ib_chat_drawer_;
    }
    ImGui::PopStyleColor(2);

    ImGui::EndChild();
    ImGui::PopStyleColor();
}

void TerminalApp::RenderBloombergKeyboardStrip() {
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.05f, 0.05f, 0.06f, 1.0f));
    ImGui::BeginChild("##BBGKeyStrip", ImVec2(0, 21.0f), false, ImGuiWindowFlags_NoScrollbar);
    ImGui::SetCursorPos(ImVec2(4.0f, 2.0f));

    auto AppendCmdToken = [&](const char* token, ScreenMode target_mode) {
        std::snprintf(command_buf_, sizeof(command_buf_), "%s", token);
        current_screen_ = target_mode;
    };

    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.75f, 0.12f, 0.12f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_Text, Colors::TextWhite);
    if (ImGui::Button("ESC <CANCEL>", ImVec2(90, 17))) {
        command_buf_[0] = '\0';
        show_autocomplete_ = false;
    }
    ImGui::PopStyleColor(2);

    // Yellow Sector Keys
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.88f, 0.64f, 0.10f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(1.00f, 0.76f, 0.20f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_Text, Colors::TextBlack);

    ImGui::SameLine(0, 4);
    if (ImGui::Button("<GOVT>", ImVec2(54, 17))) AppendCmdToken("USSW GOVT", ScreenMode::USSW_SWAPS);
    ImGui::SameLine(0, 3);
    if (ImGui::Button("<CORP>", ImVec2(54, 17))) AppendCmdToken("AAPL US CORP FA", ScreenMode::FA_FINANCIALS);
    ImGui::SameLine(0, 3);
    if (ImGui::Button("<MTGE>", ImVec2(54, 17))) AppendCmdToken("FNMA MTGE USSW", ScreenMode::USSW_SWAPS);
    ImGui::SameLine(0, 3);
    if (ImGui::Button("<MMKT>", ImVec2(54, 17))) AppendCmdToken("LIBOR SOFR MMKT", ScreenMode::USSW_SWAPS);
    ImGui::SameLine(0, 3);
    if (ImGui::Button("<EQUITY>", ImVec2(64, 17))) AppendCmdToken("MCD US Equity FA", ScreenMode::FA_FINANCIALS);
    ImGui::SameLine(0, 3);
    if (ImGui::Button("<INDEX>", ImVec2(58, 17))) AppendCmdToken("SPX INDEX WEI", ScreenMode::WEI_WORLD_INDEX);
    ImGui::SameLine(0, 3);
    if (ImGui::Button("<CRNCY>", ImVec2(58, 17))) {
        sim_.SelectEquityByTicker("BTC");
        AppendCmdToken("BTCUSD Curncy GP", ScreenMode::GP_CHART_CURVE);
    }
    ImGui::PopStyleColor(3);

    // Green Action Keys
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.11f, 0.48f, 0.20f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0.16f, 0.64f, 0.28f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_Text, Colors::TextWhite);

    ImGui::SameLine(0, 6);
    if (ImGui::Button("<OMON OPT>", ImVec2(78, 17))) current_screen_ = ScreenMode::OMON_OPTIONS;
    ImGui::SameLine(0, 3);
    if (ImGui::Button("<EMSX TRADE>", ImVec2(88, 17))) current_screen_ = ScreenMode::PORT_EMSX_TRADE;
    ImGui::SameLine(0, 3);
    if (ImGui::Button("<IMAP/FXC>", ImVec2(78, 17))) current_screen_ = ScreenMode::IMAP_HEATMAP;
    ImGui::SameLine(0, 3);
    if (ImGui::Button("<2x2 QUAD>", ImVec2(78, 17))) current_screen_ = ScreenMode::QUAD_LAUNCHPAD;
    ImGui::SameLine(0, 3);
    if (ImGui::Button("<EXPORT CSV>", ImVec2(88, 17))) ExportCurrentViewToFile("CSV");
    ImGui::PopStyleColor(3);

    ImGui::EndChild();
    ImGui::PopStyleColor();
}

void TerminalApp::RenderCommandAutocompletePopup() {
    if (!show_autocomplete_ || command_buf_[0] == '\0') return;

    std::string query = command_buf_;
    std::transform(query.begin(), query.end(), query.begin(), [](unsigned char c) {
        return static_cast<char>(std::toupper(c));
    });

    struct Suggestion {
        const char* cmd;
        const char* category;
        const char* desc;
    };
    static const Suggestion kCatalog[] = {
        {"USSW",               "FUNCTION", "Swaps Markets: United States (Rates, Spreads, Futures, Swaptions)"},
        {"FA",                 "FUNCTION", "Financial Analysis (Key Stats, I/S, B/S, C/F, Multiples)"},
        {"GP",                 "FUNCTION", "Price Candlesticks (OHLC + Bollinger Bands + RSI 14 + Yield Curve)"},
        {"ALLQ",               "FUNCTION", "All Quotes — Level 2 Market Maker Depth & Time/Sales"},
        {"WEI",                "FUNCTION", "World Equity Indices Monitor (Americas, EMEA, APAC)"},
        {"TOP",                "FUNCTION", "Top Bloomberg News & Intelligence Research Desk"},
        {"OMON",               "FUNCTION", "Options Monitor — Real-Time Black-Scholes Greeks & Vol Smile"},
        {"PORT",               "FUNCTION", "Portfolio Risk Analytics (P&L, VaR 95%, Sharpe) & EMSX Order Ticket"},
        {"EMSX",               "FUNCTION", "Execution Management System — Live Buy/Sell Order Entry"},
        {"IMAP",               "FUNCTION", "Intraday S&P 500 Sector Heatmap & Cross-Currency FXC Matrix"},
        {"FXC",                "FUNCTION", "Cross-Currency 8x8 Live Spot FX Rates Matrix"},
        {"QUAD",               "FUNCTION", "4-Panel (2x2) Multi-Screen Trading Launchpad"},
        {"IB",                 "FUNCTION", "Instant Bloomberg Trader Chat & Block Trade Alerts"},
        {"MCD US Equity FA",   "SECURITY", "McDonald's Corp — Financial Analysis & Live Quote"},
        {"AAPL US Equity OMON","SECURITY", "Apple Inc — Black-Scholes Option Chain & Greeks"},
        {"NVDA US Equity GP",  "SECURITY", "NVIDIA Corp — OHLC Candlesticks, Bollinger & RSI"},
        {"BTCUSD Curncy GP",   "SECURITY", "Bitcoin / USD Spot — Live Binance HTTPS Feed & Candlesticks"}
    };

    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.06f, 0.08f, 0.12f, 0.98f));
    ImGui::BeginChild("##AutocompleteBar", ImVec2(0, 74.0f), true);
    ImGui::TextColored(Colors::CyanBlue, "BLOOMBERG COMMAND AUTOCOMPLETE (Click any match or press Enter):");
    int shown = 0;
    for (const auto& item : kCatalog) {
        std::string c_up = item.cmd;
        std::transform(c_up.begin(), c_up.end(), c_up.begin(), [](unsigned char c) {
            return static_cast<char>(std::toupper(c));
        });
        std::string d_up = item.desc;
        std::transform(d_up.begin(), d_up.end(), d_up.begin(), [](unsigned char c) {
            return static_cast<char>(std::toupper(c));
        });

        if (c_up.find(query) != std::string::npos || d_up.find(query) != std::string::npos) {
            ImGui::PushID(shown);
            ImGui::TextColored(Colors::AmberBright, "[%-8s]", item.category);
            ImGui::SameLine(85.0f);
            if (ImGui::Selectable(item.cmd, false, 0, ImVec2(170.0f, 16.0f))) {
                ExecuteCommand(item.cmd);
                command_buf_[0] = '\0';
            }
            ImGui::SameLine(270.0f);
            ImGui::TextColored(Colors::TextMutedGrey, "%s", item.desc);
            ImGui::PopID();
            if (++shown >= 3) break;
        }
    }
    ImGui::EndChild();
    ImGui::PopStyleColor();
}

void TerminalApp::RenderCommandBar() {
    ImGui::PushStyleColor(ImGuiCol_ChildBg, Colors::BgBlack);
    ImGui::BeginChild("##CommandLineRow", ImVec2(0, 27.0f), false, ImGuiWindowFlags_NoScrollbar);

    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 win_p = ImGui::GetWindowPos();
    ImVec2 win_s = ImGui::GetWindowSize();

    float box_w = win_s.x * 0.80f;
    ImVec2 box_min(win_p.x + 2.0f, win_p.y + 2.0f);
    ImVec2 box_max(win_p.x + box_w, win_p.y + win_s.y - 2.0f);
    dl->AddRect(box_min, box_max, ToU32(Colors::CommandBorderBlue), 0.0f, 0, 1.5f);

    dl->AddRectFilled(ImVec2(box_min.x + 2.0f, box_min.y + 2.0f),
                      ImVec2(box_min.x + 14.0f, box_max.y - 2.0f),
                      ToU32(Colors::CursorBlockCyan));

    ImGui::SetCursorPos(ImVec2(20.0f, 3.0f));
    ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_Text, Colors::AmberBright);
    ImGui::SetNextItemWidth(box_w - 95.0f);

    if (focus_command_bar_) {
        ImGui::SetKeyboardFocusHere();
        focus_command_bar_ = false;
    }

    if (ImGui::InputTextWithHint("##CmdInput",
        "Type command (USSW, FA, GP, ALLQ, WEI, TOP, OMON, PORT, EMSX, IMAP, FXC, QUAD, IB) + <Enter>...",
        command_buf_, sizeof(command_buf_), ImGuiInputTextFlags_EnterReturnsTrue)) {
        ExecuteCommand(command_buf_);
        command_buf_[0] = '\0';
    }
    if (ImGui::IsItemEdited()) {
        show_autocomplete_ = (command_buf_[0] != '\0');
    }
    ImGui::PopStyleColor(3);

    ImGui::SameLine(box_w - 65.0f);
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.10f, 0.42f, 0.18f, 1.0f));
    ImGui::PushStyleColor(ImGuiCol_Text, Colors::TextWhite);
    if (ImGui::Button(" <GO> ", ImVec2(58.0f, 20.0f))) {
        ExecuteCommand(command_buf_);
        command_buf_[0] = '\0';
    }
    ImGui::PopStyleColor(2);

    ImGui::SameLine(win_s.x - 36.0f);
    ImGui::TextColored(Colors::UpGreen, "[+]");

    ImGui::EndChild();
    ImGui::PopStyleColor();

    RenderCommandAutocompletePopup();
}

// ============================================================================
// SCREEN 1: USSW (Swaps Markets: United States)
// ============================================================================
void TerminalApp::RenderUSSWRedHeaderBar() {
    ImGui::PushStyleColor(ImGuiCol_ChildBg, Colors::RedBarBg);
    ImGui::BeginChild("##USSWRedBar", ImVec2(0, 23.0f), false, ImGuiWindowFlags_NoScrollbar);

    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 p = ImGui::GetWindowPos();
    ImVec2 s = ImGui::GetWindowSize();
    dl->AddLine(ImVec2(p.x, p.y), ImVec2(p.x + s.x, p.y), ToU32(ImVec4(0.85f, 0.25f, 0.28f, 1.0f)));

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
        bool lt = sim_.live_ticks_enabled.load();
        if (ImGui::Checkbox("Enable Real-Time Market Ticks", &lt)) sim_.live_ticks_enabled.store(lt);
        ImGui::MenuItem("Show Spread in bps", nullptr, true);
        ImGui::MenuItem("Highlight Flash Ticks", nullptr, true);
        ImGui::EndPopup();
    }

    time_t now = time(nullptr);
    struct tm* t = localtime(&now);
    char time_buf[32];
    std::snprintf(time_buf, sizeof(time_buf), "%02d:%02d:%02d", t->tm_hour, t->tm_min, t->tm_sec);

    ImGui::SameLine(375.0f);
    ImGui::TextColored(Colors::TextWhite, "%s", time_buf);

    const char* title = "Swaps Markets: United States";
    float tw = ImGui::CalcTextSize(title).x;
    ImGui::SameLine(s.x - tw - 18.0f);
    ImGui::TextColored(Colors::TextWhite, "%s", title);

    ImGui::EndChild();
    ImGui::PopStyleColor();
}

static void RenderRateChangePairCellCached(const RatePair& rp) {
    if (rp.flash_dir != 0) {
        ImU32 flash_bg = (rp.flash_dir > 0)
            ? ToU32(ImVec4(0.08f, 0.38f, 0.16f, 0.70f))
            : ToU32(ImVec4(0.42f, 0.10f, 0.10f, 0.70f));
        ImGui::TableSetBgColor(ImGuiTableBgTarget_CellBg, flash_bg);
    }

    if (rp.has_value) {
        ImGui::TextColored(Colors::Amber, "%6s", rp.cached_val);
    } else {
        ImGui::Text("      ");
    }

    if (rp.has_change) {
        ImGui::SameLine();
        ImVec4 chg_col = (rp.change >= 0.0) ? Colors::UpGreen : Colors::DownRed;
        DrawColoredCellTextRight(rp.cached_chg, chg_col);
    }
}

void TerminalApp::RenderUSSWTopMatrix() {
    ImGuiTableFlags flags = ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp;
    if (ImGui::BeginTable("##USSWTopMatrix", 9, flags, ImVec2(0, 192.0f))) {
        ImGui::TableSetupColumn("GV Ask/Chg", ImGuiTableColumnFlags_WidthStretch, 1.35f);
        ImGui::TableSetupColumn("Swp/Govt",   ImGuiTableColumnFlags_WidthStretch, 1.15f);
        ImGui::TableSetupColumn("Swap Mid",   ImGuiTableColumnFlags_WidthStretch, 1.25f);
        ImGui::TableSetupColumn("FNMA",       ImGuiTableColumnFlags_WidthStretch, 0.65f);
        ImGui::TableSetupColumn("FN/GV",      ImGuiTableColumnFlags_WidthStretch, 1.05f);
        ImGui::TableSetupColumn("FN/SW",      ImGuiTableColumnFlags_WidthStretch, 1.05f);
        ImGui::TableSetupColumn("FHLMC",      ImGuiTableColumnFlags_WidthStretch, 0.65f);
        ImGui::TableSetupColumn("FH/GV",      ImGuiTableColumnFlags_WidthStretch, 1.05f);
        ImGui::TableSetupColumn("FH/SW",      ImGuiTableColumnFlags_WidthStretch, 1.05f);
        ImGui::TableHeadersRow();

        for (const auto& row : sim_.GetUSSWRows()) {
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
                char buf[24];
                std::snprintf(buf, sizeof(buf), "%.3f", row.fnma);
                DrawColoredCellTextRight(buf, Colors::Amber);
            }

            ImGui::TableSetColumnIndex(4);
            RenderRateChangePairCellCached(row.fn_gv);

            ImGui::TableSetColumnIndex(5);
            RenderRateChangePairCellCached(row.fn_sw);

            ImGui::TableSetColumnIndex(6);
            if (row.has_fhlmc) {
                char buf[24];
                std::snprintf(buf, sizeof(buf), "%.3f", row.fhlmc);
                DrawColoredCellTextRight(buf, Colors::Amber);
            }

            ImGui::TableSetColumnIndex(7);
            RenderRateChangePairCellCached(row.fh_gv);

            ImGui::TableSetColumnIndex(8);
            RenderRateChangePairCellCached(row.fh_sw);
        }

        ImGui::EndTable();
    }
}

void TerminalApp::RenderUSSWIndexCards() {
    ImGui::Dummy(ImVec2(0, 4.0f));
    const auto& indices = sim_.GetIndices();
    float total_w = ImGui::GetContentRegionAvail().x;
    float gap = 6.0f;
    float card_w = (total_w - gap * 3.0f) / 4.0f;

    for (size_t i = 0; i < indices.size(); ++i) {
        if (i > 0) ImGui::SameLine(0, gap);
        ImGui::PushID(static_cast<int>(i));
        ImGui::BeginChild("##IdxCard", ImVec2(card_w, 50.0f), true, ImGuiWindowFlags_NoScrollbar);

        ImDrawList* dl = ImGui::GetWindowDrawList();
        ImVec2 p = ImGui::GetWindowPos();
        ImVec2 s = ImGui::GetWindowSize();

        dl->AddRectFilled(p, ImVec2(p.x + s.x, p.y + 22.0f), ToU32(Colors::BgHeaderGrey));
        dl->AddLine(ImVec2(p.x, p.y + 22.0f), ImVec2(p.x + s.x, p.y + 22.0f), ToU32(Colors::GridBorder));

        ImGui::SetCursorPos(ImVec2(6.0f, 3.0f));
        ImGui::TextColored(Colors::TextWhite, "%s", indices[i].title.c_str());

        ImGui::SetCursorPos(ImVec2(6.0f, 26.0f));
        ImGui::TextColored(Colors::TextWhite, "%s", indices[i].symbol.c_str());

        char price_buf[32], chg_buf[32];
        std::snprintf(price_buf, sizeof(price_buf), "%.2f", indices[i].price);
        std::snprintf(chg_buf, sizeof(chg_buf), "%+.2f", indices[i].change);

        ImGui::SameLine(card_w * 0.43f);
        ImGui::TextColored(Colors::Amber, "%s", price_buf);

        ImGui::SameLine();
        ImVec4 chg_col = (indices[i].change >= 0.0) ? Colors::UpGreen : Colors::DownRed;
        DrawColoredCellTextRight(chg_buf, chg_col);

        ImGui::EndChild();
        ImGui::PopID();
    }
    ImGui::Dummy(ImVec2(0, 4.0f));
}

void TerminalApp::RenderUSSWBottomSection() {
    float avail_w = ImGui::GetContentRegionAvail().x;
    float avail_h = ImGui::GetContentRegionAvail().y;

    float w_cash = avail_w * 0.195f;
    float w_fut  = avail_w * 0.270f;
    float w_swp  = avail_w - w_cash - w_fut - 8.0f;

    ImGuiTableFlags tflags = ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp;

    if (ImGui::BeginTable("##CashMarketTable", 1, tflags, ImVec2(w_cash, avail_h))) {
        ImGui::TableSetupColumn("Cash Market");
        ImGui::TableHeadersRow();
        for (const auto& item : sim_.GetCashRates()) {
            ImGui::TableNextRow(ImGuiTableRowFlags_None, 22.0f);
            ImGui::TableSetColumnIndex(0);
            ImGui::TextColored(Colors::TextWhite, "%s", item.name.c_str());
            ImGui::SameLine();
            char buf[32];
            std::snprintf(buf, sizeof(buf), "%.5f", item.rate);
            DrawColoredCellTextRight(buf, Colors::Amber);
        }
        ImGui::EndTable();
    }

    ImGui::SameLine(0, 4.0f);

    if (ImGui::BeginTable("##ActiveFuturesTable", 1, tflags, ImVec2(w_fut, avail_h))) {
        ImGui::TableSetupColumn("Active Futures");
        ImGui::TableHeadersRow();
        for (const auto& fut : sim_.GetFutures()) {
            ImGui::TableNextRow(ImGuiTableRowFlags_None, 22.0f);
            ImGui::TableSetColumnIndex(0);
            ImGui::TextColored(Colors::TextWhite, "%-11s", fut.name.c_str());
            ImGui::SameLine(w_fut * 0.45f);
            ImGui::TextColored(Colors::Amber, "%7s", fut.quote_str.c_str());
            ImGui::SameLine();
            DrawColoredCellTextRight(fut.chg_str.c_str(), fut.is_positive ? Colors::UpGreen : Colors::DownRed);
        }
        ImGui::EndTable();
    }

    ImGui::SameLine(0, 4.0f);

    if (ImGui::BeginTable("##SwaptionMatrix", 6, tflags, ImVec2(w_swp, avail_h))) {
        ImGui::TableSetupColumn("Swaption 1Y", ImGuiTableColumnFlags_WidthStretch, 1.35f);
        ImGui::TableSetupColumn("3Y",          ImGuiTableColumnFlags_WidthStretch, 1.0f);
        ImGui::TableSetupColumn("5Y",          ImGuiTableColumnFlags_WidthStretch, 1.0f);
        ImGui::TableSetupColumn("7Y",          ImGuiTableColumnFlags_WidthStretch, 1.0f);
        ImGui::TableSetupColumn("10Y",         ImGuiTableColumnFlags_WidthStretch, 1.0f);
        ImGui::TableSetupColumn("Cap/Flr",     ImGuiTableColumnFlags_WidthStretch, 1.0f);
        ImGui::TableHeadersRow();

        for (const auto& srow : sim_.GetSwaptions()) {
            ImGui::TableNextRow(ImGuiTableRowFlags_None, 22.0f);

            ImGui::TableSetColumnIndex(0);
            ImGui::TextColored(Colors::TextWhite, "%-3s", srow.expiry.c_str());
            ImGui::SameLine();
            char b0[32];
            std::snprintf(b0, sizeof(b0), "%.3f", srow.tenors[0]);
            DrawColoredCellTextRight(b0, Colors::Amber);

            for (int c = 1; c < 6; ++c) {
                ImGui::TableSetColumnIndex(c);
                char bc[32];
                std::snprintf(bc, sizeof(bc), "%.3f", srow.tenors[c]);
                DrawColoredCellTextRight(bc, Colors::Amber);
            }
        }
        ImGui::EndTable();
    }
}

void TerminalApp::RenderScreenUSSW() {
    RenderUSSWRedHeaderBar();
    RenderUSSWTopMatrix();
    RenderUSSWIndexCards();
    RenderUSSWBottomSection();
}

// ============================================================================
// SCREEN 2: FA (Financial Analysis)
// ============================================================================
void TerminalApp::RenderFAQuoteBanner() {
    const auto& eq = sim_.GetActiveEquity();
    ImGui::PushStyleColor(ImGuiCol_ChildBg, Colors::BgTickerBanner);
    ImGui::BeginChild("##FAQuoteBanner", ImVec2(0, 44.0f), false, ImGuiWindowFlags_NoScrollbar);

    ImGui::SetCursorPos(ImVec2(10.0f, 2.0f));
    ImGui::TextColored(Colors::TextWhite, "%s %s", eq.ticker.c_str(), eq.exchange.c_str());
    ImGui::SameLine(86.0f);
    ImGui::TextColored(Colors::TextMutedGrey, "$");
    ImGui::SameLine(125.0f);
    ImGui::TextColored(Colors::UpGreen, "^");
    ImGui::SameLine(142.0f);

    ImVec4 price_col = (eq.change >= 0.0) ? Colors::UpGreen : Colors::DownRed;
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
    long long v = eq.volume;
    char vol_str[32];
    if (v >= 1000000) {
        std::snprintf(vol_str, sizeof(vol_str), "%lld,%03lld,%03lld", v / 1000000, (v / 1000) % 1000, v % 1000);
    } else {
        std::snprintf(vol_str, sizeof(vol_str), "%lld", v);
    }
    ImGui::TextColored(Colors::TextWhite, "%s", vol_str);

    ImGui::SameLine(298.0f);
    ImGui::TextColored(Colors::Amber, "O");
    ImGui::SameLine(314.0f);
    ImGui::TextColored(Colors::TextWhite, "%.2fK", eq.open_price);

    ImGui::SameLine(400.0f);
    ImGui::TextColored(Colors::Amber, "H");
    ImGui::SameLine(416.0f);
    ImGui::TextColored(Colors::TextWhite, "%.2fZ", eq.high_price);

    ImGui::SameLine(502.0f);
    ImGui::TextColored(Colors::Amber, "L");
    ImGui::SameLine(518.0f);
    ImGui::TextColored(Colors::TextWhite, "%.2fP", eq.low_price);

    ImGui::SameLine(608.0f);
    ImGui::TextColored(Colors::Amber, "Val");
    ImGui::SameLine(645.0f);
    ImGui::TextColored(Colors::TextWhite, "%s", eq.val_traded.c_str());

    ImGui::EndChild();
    ImGui::PopStyleColor();
}

void TerminalApp::RenderFARedMenuBar() {
    const auto& eq = sim_.GetActiveEquity();
    ImGui::PushStyleColor(ImGuiCol_ChildBg, Colors::RedBarBg);
    ImGui::BeginChild("##FARedBar", ImVec2(0, 23.0f), false, ImGuiWindowFlags_NoScrollbar);

    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 p = ImGui::GetWindowPos();
    ImVec2 s = ImGui::GetWindowSize();

    float badge_w = 162.0f;
    dl->AddRectFilled(p, ImVec2(p.x + badge_w, p.y + s.y), ToU32(Colors::AmberHeaderBg));
    ImGui::SetCursorPos(ImVec2(6.0f, 3.0f));
    ImGui::TextColored(Colors::TextBlack, "%s %s %s", eq.ticker.c_str(), eq.exchange.c_str(), eq.yellow_key.c_str());

    ImGui::SetCursorPos(ImVec2(badge_w + 4.0f, 2.0f));
    ImGui::PushStyleColor(ImGuiCol_Button, Colors::RedBarBg);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, Colors::RedBarHover);
    ImGui::PushStyleColor(ImGuiCol_Text, Colors::TextWhite);

    if (ImGui::Button("  96) Actions   v ", ImVec2(126.0f, 19.0f))) {
        ImGui::OpenPopup("FAActionsPopup");
    }
    ImGui::SameLine(0, 2);
    if (ImGui::Button("  97) Output    v ", ImVec2(126.0f, 19.0f))) {
        ImGui::OpenPopup("FAOutputPopup");
    }
    ImGui::SameLine(0, 2);
    if (ImGui::Button("  98) Settings  v ", ImVec2(126.0f, 19.0f))) {
        ImGui::OpenPopup("FASettingsPopup");
    }
    ImGui::PopStyleColor(3);

    if (ImGui::BeginPopup("FAOutputPopup")) {
        ImGui::PushStyleColor(ImGuiCol_Text, Colors::TextWhite);
        if (ImGui::MenuItem("PDF / HTML Report                        >")) {
            ExportCurrentViewToFile("PDF");
        }
        if (ImGui::MenuItem("Excel (.csv)                             >")) {
            ExportCurrentViewToFile("CSV");
        }
        if (ImGui::MenuItem("Excel Template Library (XLTP)            >")) {
            ExportCurrentViewToFile("XLTP");
        }
        ImGui::PopStyleColor();
        ImGui::EndPopup();
    }

    if (ImGui::BeginPopup("FAActionsPopup")) {
        if (ImGui::MenuItem("Open Options Chain & Greeks (OMON <GO>)")) current_screen_ = ScreenMode::OMON_OPTIONS;
        if (ImGui::MenuItem("Trade Security in EMSX (PORT <GO>)")) current_screen_ = ScreenMode::PORT_EMSX_TRADE;
        if (ImGui::MenuItem("Open Level 2 Order Book (ALLQ <GO>)")) current_screen_ = ScreenMode::ALLQ_ORDER_BOOK;
        if (ImGui::MenuItem("Open Candlestick & Yield Chart (GP <GO>)")) current_screen_ = ScreenMode::GP_CHART_CURVE;
        ImGui::EndPopup();
    }

    if (ImGui::BeginPopup("FASettingsPopup")) {
        bool lt = sim_.live_ticks_enabled.load();
        if (ImGui::Checkbox("Live Real-Time Quote Ticks", &lt)) sim_.live_ticks_enabled.store(lt);
        ImGui::EndPopup();
    }

    const char* title = "Financial Analysis";
    float tw = ImGui::CalcTextSize(title).x;
    ImGui::SameLine(s.x - tw - 14.0f);
    ImGui::TextColored(Colors::TextWhite, "%s", title);

    ImGui::EndChild();
    ImGui::PopStyleColor();
}

void TerminalApp::RenderFASubFilterBar() {
    const auto& eq = sim_.GetActiveEquity();
    ImGui::PushStyleColor(ImGuiCol_ChildBg, Colors::BgBlack);
    ImGui::BeginChild("##FASubFilterBar", ImVec2(0, 23.0f), false, ImGuiWindowFlags_NoScrollbar);

    ImDrawList* dl = ImGui::GetWindowDrawList();
    ImVec2 p = ImGui::GetWindowPos();

    dl->AddRectFilled(ImVec2(p.x + 3.0f, p.y + 3.0f), ImVec2(p.x + 31.0f, p.y + 20.0f), ToU32(Colors::BgDropdownLight));
    ImGui::SetCursorPos(ImVec2(5.0f, 3.0f));
    ImGui::TextColored(Colors::TextBlack, "ADJ");

    ImGui::SameLine(36.0f);
    ImGui::TextColored(Colors::CyanBlue, "%s", eq.short_name.c_str());
    ImGui::SameLine();
    ImGui::TextColored(Colors::TextMutedGrey, "(Click any blue chart icon [||] to plot metric history)");

    float right_start = ImGui::GetWindowWidth() - 320.0f;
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
    const char* periods[] = { "Annuals", "Quarterlies" };
    ImGui::Combo("##Periodicity", &fa_periodicity_, periods, 2);

    ImGui::SameLine(0, 12.0f);
    ImGui::PopStyleColor(2);
    ImGui::TextColored(Colors::Amber, "Currency");
    ImGui::SameLine();
    ImGui::PushStyleColor(ImGuiCol_FrameBg, Colors::AmberHeaderBg);
    ImGui::PushStyleColor(ImGuiCol_Text, Colors::TextBlack);
    ImGui::SetNextItemWidth(65.0f);
    const char* currs[] = { "USD", "EUR", "BRL" };
    ImGui::Combo("##Currency", &fa_currency_, currs, 3);
    ImGui::PopStyleColor(2);

    ImGui::EndChild();
    ImGui::PopStyleColor();
}

void TerminalApp::RenderFATabsBar() {
    const char* main_tabs[] = {
        "1) Key Stats", "2) I/S", "3) B/S", "4) C/F", "5) Ratios", "6) Segments", "7) Addl", "8) ESG", "9) Custom"
    };
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(2.0f, 1.0f));
    for (int i = 0; i < 9; ++i) {
        if (i > 0) ImGui::SameLine();
        bool active = (fa_main_tab_ == i);
        ImGui::PushStyleColor(ImGuiCol_Button, active ? ImVec4(0.55f, 0.57f, 0.60f, 1.0f) : Colors::TabInactiveGrey);
        ImGui::PushStyleColor(ImGuiCol_Text, active ? Colors::TextBlack : Colors::TextWhite);
        if (ImGui::Button(main_tabs[i], ImVec2(88.0f, 19.0f))) {
            fa_main_tab_ = i;
        }
        ImGui::PopStyleColor(2);
    }

    const char* sub_tabs[] = {
        "11) Adj Highlights", "12) GAAP Highlights", "13) Key Ratios", "14) Mkt & Valuation", "15) Ent Value", "16) Per Share", "17) Stock Value"
    };
    for (int i = 0; i < 7; ++i) {
        if (i > 0) ImGui::SameLine();
        bool active = (fa_sub_tab_ == i);
        ImGui::PushStyleColor(ImGuiCol_Button, active ? Colors::TabActiveBlue : ImVec4(0.24f, 0.25f, 0.27f, 1.0f));
        ImGui::PushStyleColor(ImGuiCol_Text, active ? Colors::TextBlack : Colors::TextWhite);
        if (ImGui::Button(sub_tabs[i], ImVec2(114.0f, 19.0f))) {
            fa_sub_tab_ = i;
        }
        ImGui::PopStyleColor(2);
    }
    ImGui::PopStyleVar();
}

static void FormatNumberWithCommas(char* buf, size_t sz, double val, int decimals) {
    double abs_v = std::abs(val);
    const char* sign = (val < 0.0) ? "-" : "";
    if (abs_v >= 1000.0) {
        long long whole = static_cast<long long>(abs_v);
        double frac = abs_v - static_cast<double>(whole);
        long long thousands = whole / 1000;
        long long rem = whole % 1000;
        if (thousands >= 1000) {
            std::snprintf(buf, sz, "%s%lld,%03lld,%03lld.%0*lld",
                sign, thousands / 1000, thousands % 1000, rem,
                decimals, static_cast<long long>(std::round(frac * std::pow(10, decimals))));
        } else {
            std::snprintf(buf, sz, "%s%lld,%03lld.%0*lld",
                sign, thousands, rem,
                decimals, static_cast<long long>(std::round(frac * std::pow(10, decimals))));
        }
    } else {
        std::snprintf(buf, sz, "%.*f", decimals, val);
    }
}

void TerminalApp::RenderFASparklineModal() {
    const auto& eq = sim_.GetActiveEquity();
    if (selected_sparkline_row_ >= 0 && selected_sparkline_row_ < static_cast<int>(eq.fa_rows.size())) {
        ImGui::OpenPopup("FA Metric Historical Trend (GP)");
    }
    if (ImGui::BeginPopupModal("FA Metric Historical Trend (GP)", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        const auto& row = eq.fa_rows[selected_sparkline_row_];
        ImGui::TextColored(Colors::AmberBright, "%s — %s (FY 2011 to FY 2016 Est)", eq.full_name.c_str(), row.name.c_str());
        ImGui::Separator();

        double xs[7] = {2011, 2012, 2013, 2014, 2015, 2015.5, 2016};
        int count = 0;
        double x_valid[7], y_valid[7];
        for (int i = 0; i < 7; ++i) {
            if (row.has_val[i]) {
                x_valid[count] = xs[i];
                y_valid[count] = row.values[i];
                ++count;
            }
        }

        if (ImPlot::BeginPlot("##SparkModalPlot", ImVec2(540, 280))) {
            ImPlot::SetupAxes("Fiscal Year", row.name.c_str());
            ImPlot::SetNextFillStyle(Colors::CyanBlue, 0.35f);
            ImPlot::PlotBars(row.name.c_str(), x_valid, y_valid, count, 0.35);
            ImPlot::SetNextLineStyle(Colors::AmberBright, 2.5f);
            ImPlot::PlotLine("Trend", x_valid, y_valid, count);
            ImPlot::EndPlot();
        }

        if (ImGui::Button("Close Chart (ESC)", ImVec2(140, 24))) {
            selected_sparkline_row_ = -1;
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
}

void TerminalApp::RenderFAMainTable() {
    const auto& eq = sim_.GetActiveEquity();
    float footer_and_news_h = 148.0f;
    float table_h = std::max(140.0f, ImGui::GetContentRegionAvail().y - footer_and_news_h);

    double fx_mult = (fa_currency_ == 0) ? 1.0 : (fa_currency_ == 1 ? 0.92 : 5.45);
    double period_mult = (fa_periodicity_ == 0) ? 1.0 : 0.25;
    const char* curr_label = (fa_currency_ == 0) ? "In Millions of USD" : (fa_currency_ == 1 ? "In Millions of EUR" : "In Millions of BRL");

    float zoom_scale = fa_zoom_pct_ / 100.0f;
    ImGui::SetWindowFontScale(zoom_scale);

    ImGuiTableFlags flags = ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_SizingStretchProp;
    if (ImGui::BeginTable("##FAMainTable", 8, flags, ImVec2(0, table_h))) {
        ImGui::TableSetupScrollFreeze(0, 2);
        ImGui::TableSetupColumn(curr_label,    ImGuiTableColumnFlags_WidthStretch, 2.05f);
        ImGui::TableSetupColumn("FY 2011",     ImGuiTableColumnFlags_WidthStretch, 1.0f);
        ImGui::TableSetupColumn("FY 2012",     ImGuiTableColumnFlags_WidthStretch, 1.0f);
        ImGui::TableSetupColumn("FY 2013",     ImGuiTableColumnFlags_WidthStretch, 1.0f);
        ImGui::TableSetupColumn("FY 2014",     ImGuiTableColumnFlags_WidthStretch, 1.0f);
        ImGui::TableSetupColumn("FY 2015",     ImGuiTableColumnFlags_WidthStretch, 1.0f);
        ImGui::TableSetupColumn("Current/LTM", ImGuiTableColumnFlags_WidthStretch, 1.05f);
        ImGui::TableSetupColumn("FY 2016 Est", ImGuiTableColumnFlags_WidthStretch, 1.05f);

        ImGui::TableNextRow(ImGuiTableRowFlags_Headers, 19.0f * zoom_scale);
        const char* h1[] = { curr_label, "FY 2011", "FY 2012", "FY 2013", "FY 2014", "FY 2015", "Current/LTM", "FY 2016 Est" };
        for (int c = 0; c < 8; ++c) {
            ImGui::TableSetColumnIndex(c);
            ImGui::TableSetBgColor(ImGuiTableBgTarget_CellBg, ToU32(Colors::BgHeaderGrey));
            if (c == 0) {
                ImGui::TextColored(Colors::TextMutedGrey, "%s", h1[c]);
            } else {
                DrawColoredCellTextRight(h1[c], (c == 6) ? Colors::TextWhite : Colors::TextMutedGrey);
            }
        }

        ImGui::TableNextRow(ImGuiTableRowFlags_Headers, 19.0f * zoom_scale);
        const char* h2[] = {
            fa_periodicity_ == 0 ? "12 Months Ending" : "3 Months Ending",
            "12/31/2011", "12/31/2012", "12/31/2013", "12/31/2014", "12/31/2015", "06/30/2016", "12/31/2016"
        };
        for (int c = 0; c < 8; ++c) {
            ImGui::TableSetColumnIndex(c);
            ImGui::TableSetBgColor(ImGuiTableBgTarget_CellBg, ToU32(ImVec4(0.14f, 0.15f, 0.17f, 1.0f)));
            if (c == 0) {
                ImGui::TextColored(Colors::TextMutedGrey, "%s", h2[c]);
            } else {
                DrawColoredCellTextRight(h2[c], (c == 6) ? Colors::TextWhite : Colors::TextMutedGrey);
            }
        }

        ImDrawList* dl = ImGui::GetWindowDrawList();
        for (size_t r_idx = 0; r_idx < eq.fa_rows.size(); ++r_idx) {
            const auto& row = eq.fa_rows[r_idx];
            if (row.has_section_gap_above) {
                ImGui::TableNextRow(ImGuiTableRowFlags_None, 8.0f * zoom_scale);
            }

            ImGui::TableNextRow(ImGuiTableRowFlags_None, 19.5f * zoom_scale);
            ImGui::TableSetColumnIndex(0);

            ImVec2 cur_screen = ImGui::GetCursorScreenPos();
            if (DrawClickableMiniBarChartIcon(dl, cur_screen, 16.0f * zoom_scale, static_cast<int>(r_idx))) {
                selected_sparkline_row_ = static_cast<int>(r_idx);
            }
            ImGui::SameLine(22.0f * zoom_scale);

            ImVec4 row_color = row.is_sub_margin
                ? Colors::TextMutedGrey
                : (row.is_amber_highlight ? Colors::Amber : Colors::TextWhite);

            if (row.is_sub_margin) {
                ImGui::TextColored(row_color, "   %s", row.name.c_str());
            } else {
                ImGui::TextColored(row_color, "%s", row.name.c_str());
            }

            int decimals = (row.name.find("EPS") != std::string::npos) ? 2 : 1;

            for (int c = 0; c < 7; ++c) {
                ImGui::TableSetColumnIndex(c + 1);
                if (!row.has_val[c]) continue;

                double v = row.values[c];
                if (!row.is_sub_margin && row.name.find("EPS") == std::string::npos) {
                    v *= fx_mult * period_mult;
                }

                char num_buf[48];
                FormatNumberWithCommas(num_buf, sizeof(num_buf), v, decimals);

                ImVec4 cell_col = (c == 6 && !row.is_sub_margin) ? Colors::TextWhite : row_color;
                DrawColoredCellTextRight(num_buf, cell_col);
            }
        }

        ImGui::EndTable();
    }
    ImGui::SetWindowFontScale(1.0f);

    RenderFASparklineModal();

    ImGui::BeginChild("##FAPagerZoomBar", ImVec2(0, 22.0f), false, ImGuiWindowFlags_NoScrollbar);
    ImGui::PushStyleColor(ImGuiCol_Button, Colors::TabInactiveGrey);
    ImGui::PushStyleColor(ImGuiCol_Text, Colors::TextWhite);
    ImGui::Button("<<", ImVec2(28, 18)); ImGui::SameLine(0, 2);
    ImGui::Button("<",  ImVec2(28, 18)); ImGui::SameLine(0, 2);
    ImGui::Button(">",  ImVec2(28, 18)); ImGui::SameLine(0, 2);
    ImGui::Button(">>", ImVec2(28, 18));
    ImGui::PopStyleColor(2);

    float zoom_x = ImGui::GetWindowWidth() - 235.0f;
    if (zoom_x > 160.0f) ImGui::SameLine(zoom_x); else ImGui::SameLine();
    ImGui::TextColored(Colors::Amber, "Zoom -");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(100.0f);
    ImGui::SliderFloat("##FAZoom", &fa_zoom_pct_, 75.0f, 140.0f, "");
    ImGui::SameLine();
    ImGui::TextColored(Colors::Amber, "+");
    ImGui::SameLine();
    ImGui::PushStyleColor(ImGuiCol_Button, Colors::AmberHeaderBg);
    ImGui::PushStyleColor(ImGuiCol_Text, Colors::TextBlack);
    char zbuf[16];
    std::snprintf(zbuf, sizeof(zbuf), "%.0f%%", fa_zoom_pct_);
    if (ImGui::Button(zbuf, ImVec2(45, 18))) fa_zoom_pct_ = 100.0f;
    ImGui::PopStyleColor(2);
    ImGui::EndChild();
}

void TerminalApp::RenderFABottomNewsPanel() {
    ImGui::PushStyleColor(ImGuiCol_ChildBg, Colors::BgNewsHeader);
    ImGui::BeginChild("##NewsTopStrip", ImVec2(0, 22.0f), false, ImGuiWindowFlags_NoScrollbar);
    float w = ImGui::GetWindowWidth();
    ImGui::SetCursorPos(ImVec2(w - 340.0f, 2.0f));
    ImGui::TextColored(Colors::CyanBlue, "300)");
    ImGui::SameLine(0, 4);
    ImGui::TextColored(Colors::TextWhite, "Edit Panel");
    ImGui::SameLine(0, 18);
    ImGui::TextColored(Colors::CyanBlue, "301)");
    ImGui::SameLine(0, 4);
    if (ImGui::SmallButton("Expand Panel (TOP <GO>)")) {
        current_screen_ = ScreenMode::TOP_NEWS_DESK;
    }
    ImGui::EndChild();
    ImGui::PopStyleColor();

    ImGui::PushStyleColor(ImGuiCol_ChildBg, Colors::BgBlack);
    ImGui::BeginChild("##NewsListArea", ImVec2(0, 68.0f), true, ImGuiWindowFlags_NoScrollbar);
    const auto& news = sim_.GetNews();
    for (int i = 0; i < 3 && i < static_cast<int>(news.size()); ++i) {
        ImGui::PushID(i);
        if (i == 0 || i == 2) {
            ImGui::TextColored(Colors::Amber, "%3d", news[i].channel_id);
        } else {
            ImGui::Text("   ");
        }
        ImGui::SameLine(44.0f);
        ImGui::TextColored(Colors::Amber, "%-3s", news[i].source.c_str());
        ImGui::SameLine(92.0f);
        ImGui::TextColored(Colors::Amber, "%s", news[i].time_str.c_str());
        ImGui::SameLine(155.0f);
        ImGui::PushStyleColor(ImGuiCol_Text, Colors::YellowNews);
        if (ImGui::Selectable(news[i].headline.c_str(), selected_news_idx_ == i)) {
            selected_news_idx_ = i;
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

    if (selected_news_idx_ >= 0 && selected_news_idx_ < static_cast<int>(news.size())) {
        ImGui::OpenPopup("Bloomberg News Story (BN)");
    }
    if (ImGui::BeginPopupModal("Bloomberg News Story (BN)", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        const auto& item = news[selected_news_idx_];
        ImGui::TextColored(Colors::AmberBright, "[%s] %s — %s", item.source.c_str(), item.time_str.c_str(), item.headline.c_str());
        ImGui::Separator();
        ImGui::PushTextWrapPos(540.0f);
        ImGui::TextColored(Colors::TextWhite, "%s", item.body_detail.c_str());
        ImGui::PopTextWrapPos();
        ImGui::Dummy(ImVec2(0, 8));
        if (ImGui::Button("Close Story (ESC)", ImVec2(150, 24))) {
            selected_news_idx_ = -1;
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
}

void TerminalApp::RenderScreenFA() {
    RenderFAQuoteBanner();
    RenderFARedMenuBar();
    RenderFASubFilterBar();
    RenderFATabsBar();
    RenderFAMainTable();
    RenderFABottomNewsPanel();
}

// ============================================================================
// SCREEN 3: GP / GC (True OHLC Candlesticks + Bollinger Bands + RSI + Curve)
// ============================================================================
static void PlotOHLCCandlesticks(const char* label_id, const double* xs, const double* opens,
                                 const double* closes, const double* lows, const double* highs, int count) {
    ImDrawList* draw_list = ImPlot::GetPlotDrawList();
    double half_width = 0.34;

    if (ImPlot::BeginItem(label_id)) {
        ImPlot::GetCurrentItem()->Color = IM_COL32(46, 209, 89, 255);
        for (int i = 0; i < count; ++i) {
            ImVec2 open_pos  = ImPlot::PlotToPixels(xs[i] - half_width, opens[i]);
            ImVec2 close_pos = ImPlot::PlotToPixels(xs[i] + half_width, closes[i]);
            ImVec2 low_pos   = ImPlot::PlotToPixels(xs[i], lows[i]);
            ImVec2 high_pos  = ImPlot::PlotToPixels(xs[i], highs[i]);

            bool bull = (closes[i] >= opens[i]);
            ImU32 color = bull ? ToU32(Colors::UpGreen) : ToU32(Colors::DownRed);

            draw_list->AddLine(low_pos, high_pos, color, 1.2f);
            float y_min = std::min(open_pos.y, close_pos.y);
            float y_max = std::max(open_pos.y, close_pos.y);
            if (std::abs(y_max - y_min) < 1.5f) y_max = y_min + 1.5f;
            draw_list->AddRectFilled(ImVec2(open_pos.x, y_min), ImVec2(close_pos.x, y_max), color);
        }
        ImPlot::EndItem();
    }
}

void TerminalApp::RenderScreenGP() {
    const auto& eq = sim_.GetActiveEquity();
    RenderFAQuoteBanner();

    float avail_w = ImGui::GetContentRegionAvail().x;
    float avail_h = ImGui::GetContentRegionAvail().y;

    ImGui::BeginChild("##GPChartLeft", ImVec2(avail_w * 0.56f - 3.0f, avail_h), true);
    ImGui::TextColored(Colors::AmberBright, "%s %s — GP <GO> Techs:", eq.ticker.c_str(), eq.exchange.c_str());
    ImGui::SameLine();
    ImGui::Checkbox("SMA(20/50)", &gp_show_sma_);
    ImGui::SameLine();
    ImGui::Checkbox("Bollinger(20,2)", &gp_show_bollinger_);
    ImGui::SameLine();
    ImGui::Checkbox("RSI(14)", &gp_show_rsi_);
    ImGui::Separator();

    int n = static_cast<int>(eq.price_history.size());
    std::vector<double> xs(n);
    for (int i = 0; i < n; ++i) xs[i] = static_cast<double>(i + 1);

    float plot_h = ImGui::GetContentRegionAvail().y;
    float main_ratio = gp_show_rsi_ ? 0.54f : 0.72f;

    if (ImPlot::BeginPlot("##CandlestickPlot", ImVec2(-1, plot_h * main_ratio))) {
        ImPlot::SetupAxes("Trading Days (90D)", "Price (USD)");
        if (gp_show_bollinger_) {
            ImPlot::SetNextFillStyle(ImVec4(0.30f, 0.55f, 0.90f, 0.14f));
            ImPlot::PlotShaded("BB Band", xs.data(), eq.bb_upper.data(), eq.bb_lower.data(), n);
            ImPlot::SetNextLineStyle(ImVec4(0.45f, 0.70f, 0.95f, 0.65f), 1.0f);
            ImPlot::PlotLine("BB Upper", xs.data(), eq.bb_upper.data(), n);
            ImPlot::SetNextLineStyle(ImVec4(0.45f, 0.70f, 0.95f, 0.65f), 1.0f);
            ImPlot::PlotLine("BB Lower", xs.data(), eq.bb_lower.data(), n);
        }

        PlotOHLCCandlesticks("OHLC Candles", xs.data(), eq.ohlc_open.data(), eq.ohlc_close.data(),
                             eq.ohlc_low.data(), eq.ohlc_high.data(), n);

        if (gp_show_sma_) {
            ImPlot::SetNextLineStyle(Colors::AmberBright, 1.8f);
            ImPlot::PlotLine("SMA 20", xs.data(), eq.sma20.data(), n);
            ImPlot::SetNextLineStyle(Colors::CyanBlue, 1.8f);
            ImPlot::PlotLine("SMA 50", xs.data(), eq.sma50.data(), n);
        }

        // Financial Crosshair OHLCV Tooltip
        if (ImPlot::IsPlotHovered()) {
            ImPlotPoint mouse = ImPlot::GetPlotMousePos();
            int day_idx = std::clamp(static_cast<int>(std::round(mouse.x)) - 1, 0, n - 1);
            ImGui::BeginTooltip();
            ImGui::TextColored(Colors::AmberBright, "%s — Day %d OHLCV", eq.ticker.c_str(), day_idx + 1);
            ImGui::Text("Open:  $%.2f   High:  $%.2f", eq.ohlc_open[day_idx], eq.ohlc_high[day_idx]);
            ImGui::Text("Low:   $%.2f   Close: $%.2f", eq.ohlc_low[day_idx],  eq.ohlc_close[day_idx]);
            ImGui::TextColored(Colors::CyanBlue, "SMA20: $%.2f   RSI14: %.1f", eq.sma20[day_idx], eq.rsi14[day_idx]);
            ImGui::EndTooltip();
        }
        ImPlot::EndPlot();
    }

    if (gp_show_rsi_) {
        if (ImPlot::BeginPlot("##RSIPlot", ImVec2(-1, plot_h * 0.22f))) {
            ImPlot::SetupAxes("", "RSI(14)");
            ImPlot::SetupAxisLimits(ImAxis_Y1, 0.0, 100.0);
            double ob[2] = {70.0, 70.0}, os[2] = {30.0, 30.0}, x_lim[2] = {1.0, static_cast<double>(n)};
            ImPlot::SetNextLineStyle(Colors::DownRed, 1.0f);
            ImPlot::PlotLine("Overbought 70", x_lim, ob, 2);
            ImPlot::SetNextLineStyle(Colors::UpGreen, 1.0f);
            ImPlot::PlotLine("Oversold 30", x_lim, os, 2);
            ImPlot::SetNextLineStyle(Colors::AmberBright, 1.8f);
            ImPlot::PlotLine("RSI(14)", xs.data(), eq.rsi14.data(), n);
            ImPlot::EndPlot();
        }
    }

    if (ImPlot::BeginPlot("##VolumePlot", ImVec2(-1, -1))) {
        ImPlot::SetupAxes("Trading Days (90D)", "Volume");
        ImPlot::SetNextFillStyle(ImVec4(0.25f, 0.58f, 0.88f, 0.65f));
        ImPlot::PlotBars("Volume", xs.data(), eq.ohlc_volume.data(), n, 0.65);
        ImPlot::EndPlot();
    }
    ImGui::EndChild();

    ImGui::SameLine(0, 6.0f);

    ImGui::BeginChild("##GCCurveRight", ImVec2(0, avail_h), true);
    ImGui::TextColored(Colors::CyanBlue, "US Swaps & Treasury Yield Curve — GC / USSW <GO> Live Curve");
    ImGui::Separator();

    if (ImPlot::BeginPlot("##YieldCurvePlot", ImVec2(-1, -1))) {
        ImPlot::SetupAxes("Maturity Tenor (Years)", "Yield / Rate (%)");
        double tenors_x[] = { 2.0, 3.0, 4.0, 5.0, 7.0, 10.0, 30.0 };
        double gv_y[7], swp_y[7];
        const auto& rows = sim_.GetUSSWRows();
        for (int i = 0; i < 7; ++i) {
            gv_y[i]  = rows[i].gv_ask_chg.value;
            swp_y[i] = rows[i].swap_mid.value;
        }
        ImPlot::SetNextLineStyle(Colors::UpGreen, 2.2f);
        ImPlot::PlotLine("US Govt Ask Yield", tenors_x, gv_y, 7);
        ImPlot::SetNextMarkerStyle(ImPlotMarker_Circle, 5.0f, Colors::UpGreen, IMPLOT_AUTO, Colors::UpGreen);
        ImPlot::PlotScatter("US Govt Ask Yield", tenors_x, gv_y, 7);

        ImPlot::SetNextLineStyle(Colors::AmberBright, 2.2f);
        ImPlot::PlotLine("US Swap Mid Rate", tenors_x, swp_y, 7);
        ImPlot::SetNextMarkerStyle(ImPlotMarker_Square, 5.0f, Colors::AmberBright, IMPLOT_AUTO, Colors::AmberBright);
        ImPlot::PlotScatter("US Swap Mid Rate", tenors_x, swp_y, 7);

        ImPlot::EndPlot();
    }
    ImGui::EndChild();
}

// ============================================================================
// SCREEN 4: ALLQ <GO> (Level 2 Market Maker Depth & Time/Sales Tape)
// ============================================================================
void TerminalApp::RenderScreenALLQ() {
    const auto& eq = sim_.GetActiveEquity();
    RenderFAQuoteBanner();

    float avail_w = ImGui::GetContentRegionAvail().x;
    float avail_h = ImGui::GetContentRegionAvail().y;

    ImGui::BeginChild("##ALLQLeftBook", ImVec2(avail_w * 0.58f, avail_h), true);
    ImGui::TextColored(Colors::AmberBright, "%s %s — ALLQ <GO> Level 2 Market Maker Depth", eq.ticker.c_str(), eq.exchange.c_str());
    ImGui::Separator();

    ImGuiTableFlags flags = ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp;
    if (ImGui::BeginTable("##L2OrderBookTable", 6, flags)) {
        ImGui::TableSetupColumn("MMID (Bid)", ImGuiTableColumnFlags_WidthStretch, 0.9f);
        ImGui::TableSetupColumn("Bid Size",   ImGuiTableColumnFlags_WidthStretch, 0.9f);
        ImGui::TableSetupColumn("Bid Price",  ImGuiTableColumnFlags_WidthStretch, 1.1f);
        ImGui::TableSetupColumn("Ask Price",  ImGuiTableColumnFlags_WidthStretch, 1.1f);
        ImGui::TableSetupColumn("Ask Size",   ImGuiTableColumnFlags_WidthStretch, 0.9f);
        ImGui::TableSetupColumn("MMID (Ask)", ImGuiTableColumnFlags_WidthStretch, 0.9f);
        ImGui::TableHeadersRow();

        for (const auto& lvl : eq.order_book) {
            ImGui::TableNextRow(ImGuiTableRowFlags_None, 24.0f);
            ImGui::TableSetColumnIndex(0);
            ImGui::TextColored(Colors::CyanBlue, "%s", lvl.mmid.c_str());
            ImGui::TableSetColumnIndex(1);
            ImGui::TextColored(Colors::TextWhite, "%d", lvl.bid_size);
            ImGui::TableSetColumnIndex(2);
            ImGui::TextColored(Colors::UpGreen, "%.2f", lvl.bid_price);
            ImGui::TableSetColumnIndex(3);
            ImGui::TextColored(Colors::DownRed, "%.2f", lvl.ask_price);
            ImGui::TableSetColumnIndex(4);
            ImGui::TextColored(Colors::TextWhite, "%d", lvl.ask_size);
            ImGui::TableSetColumnIndex(5);
            ImGui::TextColored(Colors::CyanBlue, "%s", lvl.mmid.c_str());
        }
        ImGui::EndTable();
    }
    ImGui::EndChild();

    ImGui::SameLine(0, 6.0f);

    ImGui::BeginChild("##ALLQRightTape", ImVec2(0, avail_h), true);
    ImGui::TextColored(Colors::CyanBlue, "QR <GO> — Real-Time Trade Tape (Time & Sales)");
    ImGui::Separator();

    if (ImGui::BeginTable("##TimeSalesTable", 4, flags)) {
        ImGui::TableSetupColumn("Time");
        ImGui::TableSetupColumn("Price");
        ImGui::TableSetupColumn("Volume");
        ImGui::TableSetupColumn("Exchange");
        ImGui::TableHeadersRow();

        for (const auto& tr : eq.trades) {
            ImGui::TableNextRow(ImGuiTableRowFlags_None, 22.0f);
            ImGui::TableSetColumnIndex(0);
            ImGui::TextColored(Colors::Amber, "%s", tr.time_str.c_str());
            ImGui::TableSetColumnIndex(1);
            ImGui::TextColored(tr.is_up ? Colors::UpGreen : Colors::DownRed, "%.2f", tr.price);
            ImGui::TableSetColumnIndex(2);
            ImGui::TextColored(Colors::TextWhite, "%d", tr.size);
            ImGui::TableSetColumnIndex(3);
            ImGui::TextColored(Colors::CyanBlue, "%s", tr.venue.c_str());
        }
        ImGui::EndTable();
    }
    ImGui::EndChild();
}

// ============================================================================
// SCREEN 5: WEI <GO> (World Equity Indices Monitor)
// ============================================================================
void TerminalApp::RenderScreenWEI() {
    ImGui::PushStyleColor(ImGuiCol_ChildBg, Colors::RedBarBg);
    ImGui::BeginChild("##WEIRedBar", ImVec2(0, 23.0f), false, ImGuiWindowFlags_NoScrollbar);
    ImGui::SetCursorPos(ImVec2(8.0f, 3.0f));
    ImGui::TextColored(Colors::TextWhite, "WEI <GO> — WORLD EQUITY INDICES REAL-TIME MONITOR (Americas / EMEA / Asia-Pacific)");
    ImGui::EndChild();
    ImGui::PopStyleColor();

    ImGuiTableFlags flags = ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp;
    if (ImGui::BeginTable("##WEITable", 6, flags)) {
        ImGui::TableSetupColumn("Region",     ImGuiTableColumnFlags_WidthStretch, 0.8f);
        ImGui::TableSetupColumn("Index Name", ImGuiTableColumnFlags_WidthStretch, 1.8f);
        ImGui::TableSetupColumn("Ticker",     ImGuiTableColumnFlags_WidthStretch, 0.8f);
        ImGui::TableSetupColumn("Last Price", ImGuiTableColumnFlags_WidthStretch, 1.0f);
        ImGui::TableSetupColumn("Net Chg",    ImGuiTableColumnFlags_WidthStretch, 0.9f);
        ImGui::TableSetupColumn("YTD %",      ImGuiTableColumnFlags_WidthStretch, 0.9f);
        ImGui::TableHeadersRow();

        for (const auto& idx : sim_.GetWorldIndices()) {
            ImGui::TableNextRow(ImGuiTableRowFlags_None, 24.0f);
            ImGui::TableSetColumnIndex(0);
            ImGui::TextColored(Colors::CyanBlue, "%s", idx.region.c_str());
            ImGui::TableSetColumnIndex(1);
            ImGui::TextColored(Colors::AmberBright, "%s", idx.title.c_str());
            ImGui::TableSetColumnIndex(2);
            ImGui::TextColored(Colors::TextWhite, "%s", idx.symbol.c_str());
            ImGui::TableSetColumnIndex(3);
            ImGui::TextColored(Colors::Amber, "%.2f", idx.price);
            ImGui::TableSetColumnIndex(4);
            ImGui::TextColored(idx.change >= 0 ? Colors::UpGreen : Colors::DownRed, "%+.2f (%+.2f%%)", idx.change, idx.pct_change);
            ImGui::TableSetColumnIndex(5);
            ImGui::TextColored(idx.ytd_pct >= 0 ? Colors::UpGreen : Colors::DownRed, "%+.2f%%", idx.ytd_pct);
        }
        ImGui::EndTable();
    }
}

// ============================================================================
// SCREEN 6: TOP <GO> (Bloomberg Live News & Intelligence Desk)
// ============================================================================
void TerminalApp::RenderScreenTOP() {
    ImGui::PushStyleColor(ImGuiCol_ChildBg, Colors::RedBarBg);
    ImGui::BeginChild("##TOPRedBar", ImVec2(0, 23.0f), false, ImGuiWindowFlags_NoScrollbar);
    ImGui::SetCursorPos(ImVec2(8.0f, 3.0f));
    ImGui::TextColored(Colors::TextWhite, "TOP <GO> — BLOOMBERG LIVE NEWS & INTELLIGENCE DESK (BN / BFW / BIP)");
    ImGui::EndChild();
    ImGui::PopStyleColor();

    const auto& news = sim_.GetNews();
    float avail_h = ImGui::GetContentRegionAvail().y;

    ImGui::BeginChild("##TOPNewsList", ImVec2(0, avail_h * 0.56f), true);
    for (int i = 0; i < static_cast<int>(news.size()); ++i) {
        ImGui::PushID(i);
        ImGui::TextColored(Colors::CyanBlue, "[%-6s]", news[i].category.c_str());
        ImGui::SameLine(78.0f);
        ImGui::TextColored(Colors::Amber, "%3d %-3s %s", news[i].channel_id, news[i].source.c_str(), news[i].time_str.c_str());
        ImGui::SameLine(195.0f);
        ImGui::PushStyleColor(ImGuiCol_Text, Colors::YellowNews);
        if (ImGui::Selectable(news[i].headline.c_str(), selected_news_idx_ == i)) {
            selected_news_idx_ = i;
        }
        ImGui::PopStyleColor();
        ImGui::PopID();
    }
    ImGui::EndChild();

    ImGui::BeginChild("##TOPArticleReader", ImVec2(0, 0), true);
    int active_n = (selected_news_idx_ >= 0 && selected_news_idx_ < static_cast<int>(news.size())) ? selected_news_idx_ : 0;
    const auto& st = news[active_n];
    ImGui::TextColored(Colors::AmberBright, "STORY WIRE [%s] %s — %s", st.source.c_str(), st.time_str.c_str(), st.headline.c_str());
    ImGui::Separator();
    ImGui::Dummy(ImVec2(0, 4.0f));
    ImGui::TextWrapped("%s", st.body_detail.c_str());
    ImGui::EndChild();
}

// ============================================================================
// SCREEN 7: OMON <GO> (Black-Scholes Options Monitor, Greeks & Vol Smile)
// ============================================================================
void TerminalApp::RenderScreenOMON() {
    auto& eq = sim_.GetActiveEquityMut();
    RenderFAQuoteBanner();

    ImGui::PushStyleColor(ImGuiCol_ChildBg, Colors::RedBarBg);
    ImGui::BeginChild("##OMONRedBar", ImVec2(0, 25.0f), false, ImGuiWindowFlags_NoScrollbar);
    ImGui::SetCursorPos(ImVec2(8.0f, 3.0f));
    ImGui::TextColored(Colors::TextWhite, "OMON <GO> — OPTIONS MONITOR & REAL-TIME BLACK-SCHOLES GREEKS (%s)", eq.full_name.c_str());
    ImGui::SameLine(560.0f);
    ImGui::TextColored(Colors::AmberBright, "Days to Expiry:");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(100.0f);
    if (ImGui::SliderFloat("##OMONDTE", &omon_days_to_expiry_, 7.0f, 180.0f, "%.0f DTE")) {
        sim_.RecomputeBlackScholesChain(eq, omon_days_to_expiry_, omon_risk_free_pct_ * 0.01);
    }
    ImGui::SameLine();
    ImGui::TextColored(Colors::AmberBright, "Risk-Free Rate:");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(80.0f);
    if (ImGui::SliderFloat("##OMONRFR", &omon_risk_free_pct_, 0.5f, 6.0f, "%.2f%%")) {
        sim_.RecomputeBlackScholesChain(eq, omon_days_to_expiry_, omon_risk_free_pct_ * 0.01);
    }
    ImGui::EndChild();
    ImGui::PopStyleColor();

    // Recompute live with underlying price ticks
    sim_.RecomputeBlackScholesChain(eq, omon_days_to_expiry_, omon_risk_free_pct_ * 0.01);

    float avail_w = ImGui::GetContentRegionAvail().x;
    float avail_h = ImGui::GetContentRegionAvail().y;

    // Left 68%: Call / Strike / Put Chain Table
    ImGui::BeginChild("##OMONChainLeft", ImVec2(avail_w * 0.68f, avail_h), true);
    ImGuiTableFlags flags = ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp;
    if (ImGui::BeginTable("##OMONTable", 12, flags)) {
        ImGui::TableSetupColumn("C Bid");
        ImGui::TableSetupColumn("C Ask");
        ImGui::TableSetupColumn("C Delta");
        ImGui::TableSetupColumn("Gamma");
        ImGui::TableSetupColumn("Vega");
        ImGui::TableSetupColumn("STRIKE", ImGuiTableColumnFlags_WidthStretch, 1.25f);
        ImGui::TableSetupColumn("IV %");
        ImGui::TableSetupColumn("P Bid");
        ImGui::TableSetupColumn("P Ask");
        ImGui::TableSetupColumn("P Delta");
        ImGui::TableSetupColumn("C Theta");
        ImGui::TableSetupColumn("P Theta");
        ImGui::TableHeadersRow();

        for (const auto& row : eq.option_chain) {
            bool is_atm = (std::abs(row.strike - eq.last_price) < (eq.last_price * 0.012));
            ImGui::TableNextRow(ImGuiTableRowFlags_None, 22.0f);
            if (is_atm) {
                ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0, ToU32(ImVec4(0.18f, 0.24f, 0.34f, 0.85f)));
            }

            ImGui::TableSetColumnIndex(0); ImGui::TextColored(Colors::UpGreen, "%.2f", row.call_bid);
            ImGui::TableSetColumnIndex(1); ImGui::TextColored(Colors::UpGreen, "%.2f", row.call_ask);
            ImGui::TableSetColumnIndex(2); ImGui::TextColored(Colors::TextWhite, "%+.3f", row.call_delta);
            ImGui::TableSetColumnIndex(3); ImGui::TextColored(Colors::TextMutedGrey, "%.4f", row.call_gamma);
            ImGui::TableSetColumnIndex(4); ImGui::TextColored(Colors::TextMutedGrey, "%.3f", row.call_vega);

            ImGui::TableSetColumnIndex(5);
            ImGui::TextColored(Colors::AmberBright, "%.2f", row.strike);

            ImGui::TableSetColumnIndex(6);
            ImGui::TextColored(Colors::CyanBlue, "%.1f%%", row.iv_pct);

            ImGui::TableSetColumnIndex(7); ImGui::TextColored(Colors::DownRed, "%.2f", row.put_bid);
            ImGui::TableSetColumnIndex(8); ImGui::TextColored(Colors::DownRed, "%.2f", row.put_ask);
            ImGui::TableSetColumnIndex(9); ImGui::TextColored(Colors::TextWhite, "%+.3f", row.put_delta);
            ImGui::TableSetColumnIndex(10);ImGui::TextColored(Colors::DownRed, "%.3f", row.call_theta);
            ImGui::TableSetColumnIndex(11);ImGui::TextColored(Colors::DownRed, "%.3f", row.put_theta);
        }
        ImGui::EndTable();
    }
    ImGui::EndChild();

    ImGui::SameLine(0, 6.0f);

    // Right 32%: Volatility Smile Curve (OVDV <GO>)
    ImGui::BeginChild("##OMONSmileRight", ImVec2(0, avail_h), true);
    ImGui::TextColored(Colors::CyanBlue, "OVDV <GO> — Implied Volatility Smile");
    ImGui::Separator();
    if (ImPlot::BeginPlot("##VolSmilePlot", ImVec2(-1, -1))) {
        ImPlot::SetupAxes("Strike Price ($)", "Implied Volatility (%)");
        std::vector<double> strikes, ivs;
        for (const auto& r : eq.option_chain) {
            strikes.push_back(r.strike);
            ivs.push_back(r.iv_pct);
        }
        ImPlot::SetNextLineStyle(Colors::AmberBright, 2.4f);
        ImPlot::PlotLine("IV Smile", strikes.data(), ivs.data(), static_cast<int>(strikes.size()));
        ImPlot::SetNextMarkerStyle(ImPlotMarker_Circle, 5.0f, Colors::CyanBlue, IMPLOT_AUTO, Colors::CyanBlue);
        ImPlot::PlotScatter("Strikes", strikes.data(), ivs.data(), static_cast<int>(strikes.size()));
        ImPlot::EndPlot();
    }
    ImGui::EndChild();
}

// ============================================================================
// SCREEN 8: PORT & EMSX <GO> (Portfolio Risk, VaR & Live Order Execution)
// ============================================================================
void TerminalApp::RenderScreenPORT() {
    ImGui::PushStyleColor(ImGuiCol_ChildBg, Colors::RedBarBg);
    ImGui::BeginChild("##PORTRedBar", ImVec2(0, 23.0f), false, ImGuiWindowFlags_NoScrollbar);
    ImGui::SetCursorPos(ImVec2(8.0f, 3.0f));
    ImGui::TextColored(Colors::TextWhite, "PORT / EMSX <GO> — INSTITUTIONAL PORTFOLIO ANALYTICS & EXECUTION MANAGEMENT SYSTEM");
    ImGui::EndChild();
    ImGui::PopStyleColor();

    // Compute live portfolio totals
    double total_mkt_val = 0.0;
    double total_cost = 0.0;
    double day_pnl = 0.0;
    for (const auto& pos : sim_.GetPortfolio()) {
        total_mkt_val += pos.current_price * pos.quantity;
        total_cost    += pos.avg_cost * pos.quantity;
        day_pnl       += pos.day_change * pos.quantity;
    }
    double unreal_pnl = total_mkt_val - total_cost;
    double nav = total_mkt_val + sim_.cash_balance_usd;
    double var_95 = total_mkt_val * 0.0215; // Parametric 1-Day 95% VaR

    // Top Summary Strip
    ImGui::BeginChild("##PORTSummaryCards", ImVec2(0, 52.0f), true);
    ImGui::TextColored(Colors::Amber, "NET ASSET VALUE (NAV):"); ImGui::SameLine();
    ImGui::TextColored(Colors::TextWhite, "$%.2f", nav); ImGui::SameLine(290.0f);
    ImGui::TextColored(Colors::Amber, "UNREALIZED P&L:"); ImGui::SameLine();
    ImGui::TextColored(unreal_pnl >= 0 ? Colors::UpGreen : Colors::DownRed, "$%+.2f", unreal_pnl); ImGui::SameLine(540.0f);
    ImGui::TextColored(Colors::Amber, "INTRADAY P&L:"); ImGui::SameLine();
    ImGui::TextColored(day_pnl >= 0 ? Colors::UpGreen : Colors::DownRed, "$%+.2f", day_pnl); ImGui::SameLine(780.0f);
    ImGui::TextColored(Colors::CyanBlue, "1D VaR (95%%): $%.2f  |  Sharpe: 2.14", var_95);

    ImGui::TextColored(Colors::TextMutedGrey, "Cash Balance: $%.2f   |   Realized P&L: $%+.2f   |   Gross Exposure: $%.2f",
                       sim_.cash_balance_usd, sim_.realized_pnl_usd, total_mkt_val);
    ImGui::EndChild();

    float avail_w = ImGui::GetContentRegionAvail().x;
    float avail_h = ImGui::GetContentRegionAvail().y;

    // Left 62%: Live Holdings Table
    ImGui::BeginChild("##PORTHoldingsLeft", ImVec2(avail_w * 0.62f, avail_h), true);
    ImGui::TextColored(Colors::AmberBright, "PORTFOLIO HOLDINGS — LIVE MARK-TO-MARKET");
    ImGui::Separator();

    ImGuiTableFlags flags = ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp;
    if (ImGui::BeginTable("##PORTTable", 7, flags)) {
        ImGui::TableSetupColumn("Security");
        ImGui::TableSetupColumn("Position");
        ImGui::TableSetupColumn("Avg Cost");
        ImGui::TableSetupColumn("Last Px");
        ImGui::TableSetupColumn("Market Val");
        ImGui::TableSetupColumn("Unreal P&L");
        ImGui::TableSetupColumn("Weight %");
        ImGui::TableHeadersRow();

        for (const auto& pos : sim_.GetPortfolio()) {
            double mval = pos.current_price * pos.quantity;
            double upnl = (pos.current_price - pos.avg_cost) * pos.quantity;
            double wt   = (total_mkt_val > 0) ? (mval / total_mkt_val * 100.0) : 0.0;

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

    ImGui::SameLine(0, 6.0f);

    // Right 38%: EMSX Order Ticket + Blotter
    ImGui::BeginChild("##EMSXRightTicket", ImVec2(0, avail_h), true);
    const auto& eq = sim_.GetActiveEquity();
    ImGui::TextColored(Colors::AmberBright, "EMSX <GO> — ORDER ROUTING TICKET (%s @ $%.2f)", eq.ticker.c_str(), eq.last_price);
    ImGui::Separator();

    ImGui::TextColored(Colors::Amber, "Quantity:"); ImGui::SameLine(110.0f);
    ImGui::SetNextItemWidth(120.0f);
    ImGui::InputInt("##EMSXQty", &emsx_qty_, 100, 500);
    if (emsx_qty_ < 1) emsx_qty_ = 1;

    ImGui::TextColored(Colors::Amber, "Order Type:"); ImGui::SameLine(110.0f);
    ImGui::SetNextItemWidth(120.0f);
    const char* otypes[] = { "MKT (Market)", "LMT (Limit)" };
    ImGui::Combo("##EMSXType", &emsx_type_idx_, otypes, 2);

    if (emsx_type_idx_ == 1) {
        ImGui::TextColored(Colors::Amber, "Limit Price:"); ImGui::SameLine(110.0f);
        ImGui::SetNextItemWidth(120.0f);
        ImGui::InputDouble("##EMSXLmt", &emsx_limit_price_, 0.05, 0.50, "%.2f");
    }

    ImGui::Dummy(ImVec2(0, 4.0f));
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.10f, 0.55f, 0.22f, 1.0f));
    if (ImGui::Button("BUY / ROUTE TO EXCHANGE", ImVec2(195, 28))) {
        sim_.SubmitEMSXOrder("BUY", emsx_qty_, emsx_type_idx_ == 0 ? "MKT" : "LMT", emsx_limit_price_);
    }
    ImGui::PopStyleColor();
    ImGui::SameLine(0, 8.0f);
    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.75f, 0.14f, 0.14f, 1.0f));
    if (ImGui::Button("SELL / ROUTE TO EXCHANGE", ImVec2(195, 28))) {
        sim_.SubmitEMSXOrder("SELL", emsx_qty_, emsx_type_idx_ == 0 ? "MKT" : "LMT", emsx_limit_price_);
    }
    ImGui::PopStyleColor();

    ImGui::Dummy(ImVec2(0, 6.0f));
    ImGui::TextColored(Colors::CyanBlue, "EXECUTION BLOTTER (FILLED ORDERS):");
    if (ImGui::BeginTable("##EMSXBlotter", 6, flags)) {
        ImGui::TableSetupColumn("ID");
        ImGui::TableSetupColumn("Time");
        ImGui::TableSetupColumn("Side");
        ImGui::TableSetupColumn("Ticker");
        ImGui::TableSetupColumn("Qty");
        ImGui::TableSetupColumn("Fill Px");
        ImGui::TableHeadersRow();

        const auto& orders = sim_.GetOrders();
        for (int i = static_cast<int>(orders.size()) - 1; i >= 0; --i) {
            const auto& o = orders[i];
            ImGui::TableNextRow(ImGuiTableRowFlags_None, 20.0f);
            ImGui::TableSetColumnIndex(0); ImGui::TextColored(Colors::TextMutedGrey, "#%d", o.order_id);
            ImGui::TableSetColumnIndex(1); ImGui::TextColored(Colors::Amber, "%s", o.time_str.c_str());
            ImGui::TableSetColumnIndex(2); ImGui::TextColored(o.side == "BUY" ? Colors::UpGreen : Colors::DownRed, "%s", o.side.c_str());
            ImGui::TableSetColumnIndex(3); ImGui::TextColored(Colors::TextWhite, "%s", o.ticker.c_str());
            ImGui::TableSetColumnIndex(4); ImGui::TextColored(Colors::TextWhite, "%d", o.quantity);
            ImGui::TableSetColumnIndex(5); ImGui::TextColored(Colors::AmberBright, "$%.2f", o.fill_price);
        }
        ImGui::EndTable();
    }
    ImGui::EndChild();
}

// ============================================================================
// SCREEN 9: IMAP & FXC <GO> (S&P 500 Sector Heatmap + 8x8 Cross-Currency Matrix)
// ============================================================================
void TerminalApp::RenderScreenIMAP() {
    ImGui::PushStyleColor(ImGuiCol_ChildBg, Colors::RedBarBg);
    ImGui::BeginChild("##IMAPRedBar", ImVec2(0, 23.0f), false, ImGuiWindowFlags_NoScrollbar);
    ImGui::SetCursorPos(ImVec2(8.0f, 3.0f));
    ImGui::TextColored(Colors::TextWhite, "IMAP / FXC <GO> — S&P 500 EQUITY SECTOR HEATMAP & CROSS-CURRENCY RATES MATRIX");
    ImGui::EndChild();
    ImGui::PopStyleColor();

    float avail_w = ImGui::GetContentRegionAvail().x;
    float avail_h = ImGui::GetContentRegionAvail().y;

    // Left 54%: Interactive Visual Heatmap Tiles (Click tile to load ticker)
    ImGui::BeginChild("##IMAPLeftTiles", ImVec2(avail_w * 0.54f, avail_h), true);
    ImGui::TextColored(Colors::AmberBright, "IMAP <GO> — S&P 500 / GLOBAL SECTOR HEATMAP (Click any block to inspect)");
    ImGui::Separator();

    const auto& tiles = sim_.GetHeatmapTiles();
    float grid_w = ImGui::GetContentRegionAvail().x;
    int cols = 4;
    float tile_w = (grid_w - (cols - 1) * 6.0f) / cols;
    float tile_h = 68.0f;

    for (size_t i = 0; i < tiles.size(); ++i) {
        if (i % cols != 0) ImGui::SameLine(0, 6.0f);
        const auto& t = tiles[i];

        float intensity = std::clamp(static_cast<float>(std::abs(t.pct_change) / 4.0), 0.20f, 0.90f);
        ImVec4 bg_col = (t.pct_change >= 0.0)
            ? ImVec4(0.06f, 0.22f + intensity * 0.45f, 0.12f, 1.0f)
            : ImVec4(0.28f + intensity * 0.50f, 0.07f, 0.08f, 1.0f);

        ImGui::PushID(static_cast<int>(i));
        ImGui::PushStyleColor(ImGuiCol_Button, bg_col);
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, Colors::AmberHeaderBg);
        char label[96];
        std::snprintf(label, sizeof(label), "%s (%s)\n$%.2f\n%+0.2f%%",
                      t.ticker.c_str(), t.sector.c_str(), t.last_price, t.pct_change);
        if (ImGui::Button(label, ImVec2(tile_w, tile_h))) {
            if (sim_.SelectEquityByTicker(t.ticker)) {
                current_screen_ = ScreenMode::FA_FINANCIALS;
            }
        }
        ImGui::PopStyleColor(2);
        ImGui::PopID();
    }
    ImGui::EndChild();

    ImGui::SameLine(0, 6.0f);

    // Right 46%: FXC 8x8 Cross-Currency Spot Matrix
    ImGui::BeginChild("##FXCRightMatrix", ImVec2(0, avail_h), true);
    ImGui::TextColored(Colors::CyanBlue, "FXC <GO> — LIVE CROSS-CURRENCY SPOT MATRIX");
    ImGui::Separator();

    const auto& currs = sim_.GetFXCurrencies();
    const auto& mat   = sim_.GetFXMatrix();

    ImGuiTableFlags flags = ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp;
    if (ImGui::BeginTable("##FXCTable", 9, flags)) {
        ImGui::TableSetupColumn("BASE \\ QUOTE");
        for (int c = 0; c < 8; ++c) {
            ImGui::TableSetupColumn(currs[c].c_str());
        }
        ImGui::TableHeadersRow();

        for (int r = 0; r < 8; ++r) {
            ImGui::TableNextRow(ImGuiTableRowFlags_None, 28.0f);
            ImGui::TableSetColumnIndex(0);
            ImGui::TextColored(Colors::AmberBright, "%s", currs[r].c_str());

            for (int c = 0; c < 8; ++c) {
                ImGui::TableSetColumnIndex(c + 1);
                if (r == c) {
                    ImGui::TextColored(Colors::TextMutedGrey, "1.0000");
                } else {
                    double v = mat[r][c];
                    ImGui::TextColored(Colors::Amber, (v > 20.0) ? "%.2f" : "%.4f", v);
                }
            }
        }
        ImGui::EndTable();
    }
    ImGui::EndChild();
}

// ============================================================================
// SCREEN 10: QUAD LAUNCHPAD (2x2 Multi-Panel Trading Desk) + IB CHAT DRAWER
// ============================================================================
void TerminalApp::RenderScreenQUAD() {
    float avail_w = ImGui::GetContentRegionAvail().x;
    float avail_h = ImGui::GetContentRegionAvail().y;
    float half_w = avail_w * 0.50f - 3.0f;
    float half_h = avail_h * 0.50f - 3.0f;

    // Top-Left: USSW
    ImGui::BeginChild("##QuadTL_USSW", ImVec2(half_w, half_h), true);
    RenderUSSWRedHeaderBar();
    RenderUSSWTopMatrix();
    ImGui::EndChild();

    ImGui::SameLine(0, 6.0f);

    // Top-Right: FA
    ImGui::BeginChild("##QuadTR_FA", ImVec2(0, half_h), true);
    RenderFARedMenuBar();
    RenderFAMainTable();
    ImGui::EndChild();

    // Bottom-Left: GP Candlesticks
    ImGui::BeginChild("##QuadBL_GP", ImVec2(half_w, 0), true);
    RenderScreenGP();
    ImGui::EndChild();

    ImGui::SameLine(0, 6.0f);

    // Bottom-Right: ALLQ Order Book
    ImGui::BeginChild("##QuadBR_ALLQ", ImVec2(0, 0), true);
    RenderScreenALLQ();
    ImGui::EndChild();
}

void TerminalApp::RenderIBChatDrawer() {
    if (!show_ib_chat_drawer_) return;

    ImGui::SetNextWindowSize(ImVec2(460, 340), ImGuiCond_FirstUseEver);
    if (ImGui::Begin("IB <GO> — Instant Bloomberg Live Trader Chat & Alerts", &show_ib_chat_drawer_)) {
        ImGui::BeginChild("##IBHistory", ImVec2(0, -32.0f), true);
        for (const auto& msg : sim_.GetIBMessages()) {
            ImGui::TextColored(Colors::TextMutedGrey, "[%s]", msg.timestamp.c_str());
            ImGui::SameLine();
            ImGui::TextColored(msg.is_system_alert ? Colors::UpGreen : Colors::CyanBlue, "%s (%s):", msg.sender.c_str(), msg.desk.c_str());
            ImGui::TextColored(msg.is_system_alert ? Colors::AmberBright : Colors::TextWhite, "  %s", msg.text.c_str());
            ImGui::Separator();
        }
        ImGui::EndChild();

        ImGui::SetNextItemWidth(340.0f);
        if (ImGui::InputTextWithHint("##IBInput", "Send message to desk or type trade note...", ib_input_buf_, sizeof(ib_input_buf_), ImGuiInputTextFlags_EnterReturnsTrue)) {
            if (ib_input_buf_[0] != '\0') {
                sim_.PostIBMessage("YOU (TRADER)", ib_input_buf_, false);
                ib_input_buf_[0] = '\0';
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("SEND", ImVec2(80, 22)) && ib_input_buf_[0] != '\0') {
            sim_.PostIBMessage("YOU (TRADER)", ib_input_buf_, false);
            ib_input_buf_[0] = '\0';
        }
    }
    ImGui::End();
}

// ============================================================================
// MAIN RENDER LOOP
// ============================================================================
bool TerminalApp::RenderUI(float dt) {
    bool has_active_flashes = sim_.UpdateUIState(dt);

    // Global Function Keys (F1-F10, Ctrl+L to focus command bar, ESC to clear)
    if (ImGui::IsKeyPressed(ImGuiKey_F1))  current_screen_ = ScreenMode::USSW_SWAPS;
    if (ImGui::IsKeyPressed(ImGuiKey_F2))  current_screen_ = ScreenMode::FA_FINANCIALS;
    if (ImGui::IsKeyPressed(ImGuiKey_F3))  current_screen_ = ScreenMode::GP_CHART_CURVE;
    if (ImGui::IsKeyPressed(ImGuiKey_F4))  current_screen_ = ScreenMode::ALLQ_ORDER_BOOK;
    if (ImGui::IsKeyPressed(ImGuiKey_F5))  current_screen_ = ScreenMode::WEI_WORLD_INDEX;
    if (ImGui::IsKeyPressed(ImGuiKey_F6))  current_screen_ = ScreenMode::TOP_NEWS_DESK;
    if (ImGui::IsKeyPressed(ImGuiKey_F7))  current_screen_ = ScreenMode::OMON_OPTIONS;
    if (ImGui::IsKeyPressed(ImGuiKey_F8))  current_screen_ = ScreenMode::PORT_EMSX_TRADE;
    if (ImGui::IsKeyPressed(ImGuiKey_F9))  current_screen_ = ScreenMode::IMAP_HEATMAP;
    if (ImGui::IsKeyPressed(ImGuiKey_F10)) current_screen_ = ScreenMode::QUAD_LAUNCHPAD;
    if (ImGui::GetIO().KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_L)) focus_command_bar_ = true;
    if (ImGui::IsKeyPressed(ImGuiKey_Escape)) {
        show_autocomplete_ = false;
        selected_news_idx_ = -1;
        selected_sparkline_row_ = -1;
    }

    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);

    ImGuiWindowFlags root_flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                                  ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoSavedSettings |
                                  ImGuiWindowFlags_NoBringToFrontOnFocus;

    ImGui::Begin("##BloombergRootWindow", nullptr, root_flags);

    RenderTopSecurityBar();
    RenderBloombergKeyboardStrip();
    RenderCommandBar();

    float content_h = ImGui::GetContentRegionAvail().y - 20.0f;
    ImGui::BeginChild("##WorkspaceArea", ImVec2(0, content_h), false);

    switch (current_screen_) {
        case ScreenMode::USSW_SWAPS:      RenderScreenUSSW(); break;
        case ScreenMode::FA_FINANCIALS:   RenderScreenFA();   break;
        case ScreenMode::GP_CHART_CURVE:  RenderScreenGP();   break;
        case ScreenMode::ALLQ_ORDER_BOOK: RenderScreenALLQ(); break;
        case ScreenMode::WEI_WORLD_INDEX: RenderScreenWEI();  break;
        case ScreenMode::TOP_NEWS_DESK:   RenderScreenTOP();  break;
        case ScreenMode::OMON_OPTIONS:    RenderScreenOMON(); break;
        case ScreenMode::PORT_EMSX_TRADE: RenderScreenPORT(); break;
        case ScreenMode::IMAP_HEATMAP:    RenderScreenIMAP(); break;
        case ScreenMode::QUAD_LAUNCHPAD:  RenderScreenQUAD(); break;
    }

    ImGui::EndChild();

    RenderIBChatDrawer();

    // Bottom Status Strip
    ImGui::BeginChild("##StatusStrip", ImVec2(0, 18.0f), false, ImGuiWindowFlags_NoScrollbar);
    ImGui::TextColored(Colors::UpGreen, "ONLINE");
    ImGui::SameLine(62.0f);
    ImGui::TextColored(Colors::CyanBlue, "[%s | Ticks: %lld]", sim_.GetFeedStatus().c_str(), sim_.total_ticks_processed.load());
    ImGui::SameLine();
    ImGui::TextColored(Colors::TextMutedGrey, "| %s", status_message_.c_str());
    ImGui::EndChild();

    if (show_export_modal_) {
        ImGui::OpenPopup("Bloomberg Output Action");
        show_export_modal_ = false;
    }
    if (ImGui::BeginPopupModal("Bloomberg Output Action", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::TextColored(Colors::AmberBright, "%s", export_modal_title_.c_str());
        ImGui::Separator();
        ImGui::TextColored(Colors::TextWhite, "File written to disk:");
        ImGui::TextColored(Colors::UpGreen, "%s", export_file_path_.c_str());
        ImGui::Dummy(ImVec2(0, 8));
        if (ImGui::Button("OK (Close)", ImVec2(140, 24))) {
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }

    ImGui::End();
    return has_active_flashes;
}
