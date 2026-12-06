#pragma once
#include "imgui.h"

namespace BloombergTheme {

// Exact Bloomberg Terminal Color Palette from reference screenshots
namespace Colors {
    // Backgrounds
    inline constexpr ImVec4 BgBlack           = ImVec4(0.00f, 0.00f, 0.00f, 1.00f); // #000000 Pure black canvas
    inline constexpr ImVec4 BgPanelDark       = ImVec4(0.04f, 0.04f, 0.05f, 1.00f); // #0A0A0D Table/Panel background
    inline constexpr ImVec4 BgRowAlt          = ImVec4(0.08f, 0.09f, 0.11f, 1.00f); // #14171C Alternating row dark slate
    inline constexpr ImVec4 BgTopChrome       = ImVec4(0.09f, 0.09f, 0.09f, 1.00f); // #171717 Top chrome bar
    inline constexpr ImVec4 BgTickerBanner    = ImVec4(0.03f, 0.03f, 0.04f, 1.00f); // #08080A Real-time quote strip
    inline constexpr ImVec4 BgNewsHeader      = ImVec4(0.02f, 0.11f, 0.24f, 1.00f); // #051C3D Dark blue news panel bar
    inline constexpr ImVec4 BgNewsFooter      = ImVec4(0.04f, 0.16f, 0.35f, 1.00f); // #0A2959 Bloomberg Intelligence banner
    inline constexpr ImVec4 BgHeaderGrey      = ImVec4(0.18f, 0.20f, 0.22f, 1.00f); // #2E3338 Section header gradient base
    inline constexpr ImVec4 BgDropdownLight   = ImVec4(0.85f, 0.85f, 0.85f, 1.00f); // #D9D9D9 Classic top combo box

    // Red Action / Function Bar ("96) Actions | 97) Output | 98) Settings")
    inline constexpr ImVec4 RedBarBg          = ImVec4(0.58f, 0.07f, 0.11f, 1.00f); // #94121C Classic Bloomberg Crimson
    inline constexpr ImVec4 RedBarHover       = ImVec4(0.75f, 0.11f, 0.16f, 1.00f); // #BF1C29 Hover crimson
    inline constexpr ImVec4 RedMenuPopupBg    = ImVec4(0.52f, 0.06f, 0.10f, 0.98f); // #850F1A Dropdown menu background

    // Classic Bloomberg Amber / Orange accents
    inline constexpr ImVec4 Amber             = ImVec4(0.96f, 0.62f, 0.14f, 1.00f); // #F59E24 Primary Amber data/labels
    inline constexpr ImVec4 AmberBright       = ImVec4(1.00f, 0.72f, 0.18f, 1.00f); // #FFB82E Highlighted Amber
    inline constexpr ImVec4 AmberHeaderBg     = ImVec4(0.95f, 0.58f, 0.11f, 1.00f); // #F2941C Orange Ticker Box ("MCD US Equity")
    inline constexpr ImVec4 YellowNews        = ImVec4(0.93f, 0.78f, 0.20f, 1.00f); // #EDC733 News headline yellow

    // Data Text & Status Colors
    inline constexpr ImVec4 TextWhite         = ImVec4(0.95f, 0.95f, 0.95f, 1.00f); // #F2F2F2 Crisp white labels/values
    inline constexpr ImVec4 TextMutedGrey     = ImVec4(0.66f, 0.68f, 0.72f, 1.00f); // #A8ADB8 Secondary/Margin % row
    inline constexpr ImVec4 TextBlack         = ImVec4(0.02f, 0.02f, 0.02f, 1.00f); // #050505 Black text on amber/light

    // Market Up / Down / Cyan
    inline constexpr ImVec4 UpGreen           = ImVec4(0.18f, 0.82f, 0.35f, 1.00f); // #2ED159 Positive change green
    inline constexpr ImVec4 DownRed           = ImVec4(0.95f, 0.24f, 0.24f, 1.00f); // #F23D3D Negative change red
    inline constexpr ImVec4 CyanBlue          = ImVec4(0.15f, 0.65f, 0.95f, 1.00f); // #26A6F2 Command bar / Active tab / Icons
    inline constexpr ImVec4 CommandBorderBlue = ImVec4(0.12f, 0.42f, 0.85f, 1.00f); // #1F6BD9 Command line blue frame
    inline constexpr ImVec4 CursorBlockCyan   = ImVec4(0.00f, 0.78f, 1.00f, 1.00f); // #00C7FF Solid blinking block cursor

    // Tabs (FA screen gray/blue tabs)
    inline constexpr ImVec4 TabInactiveGrey   = ImVec4(0.32f, 0.34f, 0.36f, 1.00f); // #52575C Inactive gray tab
    inline constexpr ImVec4 TabActiveBlue     = ImVec4(0.45f, 0.64f, 0.84f, 1.00f); // #73A3D6 Active sub-tab light steel blue
    inline constexpr ImVec4 GridBorder        = ImVec4(0.24f, 0.25f, 0.28f, 1.00f); // #3D4047 1px cell/panel border
}

void ApplyStyle();
ImU32 ToU32(const ImVec4& c);

} // namespace BloombergTheme
