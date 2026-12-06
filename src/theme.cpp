#include "theme.h"

namespace BloombergTheme {

ImU32 ToU32(const ImVec4& c) {
    return ImGui::ColorConvertFloat4ToU32(c);
}

void ApplyStyle() {
    ImGuiStyle& style = ImGui::GetStyle();

    // Sharp 0px rounding everywhere like classic Bloomberg Terminal
    style.WindowRounding    = 0.0f;
    style.ChildRounding     = 0.0f;
    style.FrameRounding     = 0.0f;
    style.PopupRounding     = 0.0f;
    style.ScrollbarRounding = 0.0f;
    style.GrabRounding      = 0.0f;
    style.TabRounding       = 0.0f;

    // High density padding & spacing
    style.WindowPadding     = ImVec2(2.0f, 2.0f);
    style.FramePadding      = ImVec2(4.0f, 2.0f);
    style.CellPadding       = ImVec2(4.0f, 2.0f);
    style.ItemSpacing       = ImVec2(4.0f, 2.0f);
    style.ItemInnerSpacing  = ImVec2(3.0f, 2.0f);
    style.WindowBorderSize  = 1.0f;
    style.ChildBorderSize   = 1.0f;
    style.PopupBorderSize   = 1.0f;
    style.FrameBorderSize   = 1.0f;

    ImVec4* colors = style.Colors;
    colors[ImGuiCol_Text]                  = Colors::TextWhite;
    colors[ImGuiCol_TextDisabled]          = Colors::TextMutedGrey;
    colors[ImGuiCol_WindowBg]              = Colors::BgBlack;
    colors[ImGuiCol_ChildBg]               = Colors::BgPanelDark;
    colors[ImGuiCol_PopupBg]               = Colors::RedMenuPopupBg;
    colors[ImGuiCol_Border]                = Colors::GridBorder;
    colors[ImGuiCol_BorderShadow]          = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);
    colors[ImGuiCol_FrameBg]               = ImVec4(0.08f, 0.08f, 0.10f, 1.0f);
    colors[ImGuiCol_FrameBgHovered]        = ImVec4(0.16f, 0.18f, 0.22f, 1.0f);
    colors[ImGuiCol_FrameBgActive]         = ImVec4(0.20f, 0.24f, 0.30f, 1.0f);
    colors[ImGuiCol_TitleBg]               = Colors::BgHeaderGrey;
    colors[ImGuiCol_TitleBgActive]         = Colors::RedBarBg;
    colors[ImGuiCol_MenuBarBg]             = Colors::RedBarBg;
    colors[ImGuiCol_ScrollbarBg]           = ImVec4(0.05f, 0.05f, 0.05f, 1.0f);
    colors[ImGuiCol_ScrollbarGrab]         = ImVec4(0.30f, 0.30f, 0.33f, 1.0f);
    colors[ImGuiCol_ScrollbarGrabHovered]  = Colors::Amber;
    colors[ImGuiCol_ScrollbarGrabActive]   = Colors::AmberBright;
    colors[ImGuiCol_CheckMark]             = Colors::AmberBright;
    colors[ImGuiCol_Button]                = Colors::TabInactiveGrey;
    colors[ImGuiCol_ButtonHovered]         = Colors::RedBarHover;
    colors[ImGuiCol_ButtonActive]          = Colors::AmberHeaderBg;
    colors[ImGuiCol_Header]                = ImVec4(0.20f, 0.35f, 0.55f, 0.80f);
    colors[ImGuiCol_HeaderHovered]         = ImVec4(0.25f, 0.48f, 0.75f, 0.90f);
    colors[ImGuiCol_HeaderActive]          = Colors::CyanBlue;
    colors[ImGuiCol_Separator]             = Colors::GridBorder;
    colors[ImGuiCol_TableHeaderBg]         = Colors::BgHeaderGrey;
    colors[ImGuiCol_TableBorderStrong]     = Colors::GridBorder;
    colors[ImGuiCol_TableBorderLight]      = ImVec4(0.16f, 0.17f, 0.20f, 1.0f);
    colors[ImGuiCol_TableRowBg]            = Colors::BgBlack;
    colors[ImGuiCol_TableRowBgAlt]         = Colors::BgRowAlt;
}

} // namespace BloombergTheme
