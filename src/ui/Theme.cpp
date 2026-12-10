#include "ui/Theme.h"

namespace el::ui {

namespace {
constexpr ImU32 kBackground = IM_COL32(10, 11, 12, 255);      // #0a0b0c
constexpr ImU32 kPanel = IM_COL32(15, 16, 18, 255);           // #0f1012
constexpr ImU32 kSurface = IM_COL32(22, 24, 27, 255);         // #16181b
constexpr ImU32 kSurfaceHover = IM_COL32(30, 33, 37, 255);    // #1e2125
constexpr ImU32 kBorder = IM_COL32(42, 45, 50, 255);          // #2a2d32
constexpr ImU32 kBorderSoft = IM_COL32(30, 33, 37, 255);      // #1e2125
constexpr ImU32 kText = IM_COL32(232, 230, 225, 255);         // #e8e6e1
constexpr ImU32 kMuted = IM_COL32(139, 143, 150, 255);        // #8b8f96
constexpr ImU32 kDim = IM_COL32(128, 133, 141, 255);          // #80858d
constexpr ImU32 kAccent = IM_COL32(255, 181, 71, 255);        // #ffb547
constexpr ImU32 kAccentHover = IM_COL32(255, 199, 112, 255);
constexpr ImU32 kCode = IM_COL32(143, 180, 255, 255);         // #8fb4ff
constexpr ImU32 kDoc = IM_COL32(217, 201, 163, 255);          // #d9c9a3
constexpr ImU32 kSuccess = IM_COL32(127, 209, 139, 255);      // #7fd18b
constexpr ImU32 kDanger = IM_COL32(224, 122, 122, 255);
constexpr ImU32 kTrack = IM_COL32(38, 41, 46, 255);           // #26292e
} // namespace

void Theme::apply()
{
    ImGuiStyle& style = ImGui::GetStyle();
    ImVec4* c = style.Colors;

    c[ImGuiCol_Text] = ImVec4(0.910f, 0.902f, 0.882f, 1.00f);
    c[ImGuiCol_TextDisabled] = ImVec4(0.545f, 0.561f, 0.588f, 1.00f);
    c[ImGuiCol_WindowBg] = ImVec4(0.039f, 0.043f, 0.047f, 1.00f);
    c[ImGuiCol_ChildBg] = ImVec4(0.000f, 0.000f, 0.000f, 0.00f);
    c[ImGuiCol_PopupBg] = ImVec4(0.086f, 0.094f, 0.106f, 0.98f);
    c[ImGuiCol_Border] = ImVec4(0.165f, 0.176f, 0.196f, 1.00f);
    c[ImGuiCol_BorderShadow] = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);
    c[ImGuiCol_FrameBg] = ImVec4(0.086f, 0.094f, 0.106f, 1.00f);
    c[ImGuiCol_FrameBgHovered] = ImVec4(0.118f, 0.129f, 0.145f, 1.00f);
    c[ImGuiCol_FrameBgActive] = ImVec4(0.157f, 0.173f, 0.196f, 1.00f);
    c[ImGuiCol_TitleBg] = ImVec4(0.059f, 0.063f, 0.071f, 1.00f);
    c[ImGuiCol_TitleBgActive] = ImVec4(0.078f, 0.086f, 0.098f, 1.00f);
    c[ImGuiCol_TitleBgCollapsed] = ImVec4(0.039f, 0.043f, 0.047f, 1.00f);
    c[ImGuiCol_MenuBarBg] = ImVec4(0.059f, 0.063f, 0.071f, 1.00f);
    c[ImGuiCol_ScrollbarBg] = ImVec4(0.039f, 0.043f, 0.047f, 0.00f);
    c[ImGuiCol_ScrollbarGrab] = ImVec4(0.157f, 0.173f, 0.196f, 1.00f);
    c[ImGuiCol_ScrollbarGrabHovered] = ImVec4(0.235f, 0.255f, 0.286f, 1.00f);
    c[ImGuiCol_ScrollbarGrabActive] = ImVec4(0.322f, 0.345f, 0.384f, 1.00f);
    c[ImGuiCol_CheckMark] = ImVec4(1.000f, 0.710f, 0.278f, 1.00f);
    c[ImGuiCol_SliderGrab] = ImVec4(1.000f, 0.710f, 0.278f, 1.00f);
    c[ImGuiCol_SliderGrabActive] = ImVec4(1.000f, 0.780f, 0.439f, 1.00f);
    c[ImGuiCol_Button] = ImVec4(0.086f, 0.094f, 0.106f, 1.00f);
    c[ImGuiCol_ButtonHovered] = ImVec4(0.118f, 0.129f, 0.145f, 1.00f);
    c[ImGuiCol_ButtonActive] = ImVec4(0.157f, 0.173f, 0.196f, 1.00f);
    c[ImGuiCol_Header] = ImVec4(0.118f, 0.129f, 0.145f, 1.00f);
    c[ImGuiCol_HeaderHovered] = ImVec4(0.118f, 0.129f, 0.145f, 1.00f);
    c[ImGuiCol_HeaderActive] = ImVec4(0.157f, 0.173f, 0.196f, 1.00f);
    c[ImGuiCol_Separator] = ImVec4(0.165f, 0.176f, 0.196f, 1.00f);
    c[ImGuiCol_SeparatorHovered] = ImVec4(1.000f, 0.710f, 0.278f, 0.60f);
    c[ImGuiCol_SeparatorActive] = ImVec4(1.000f, 0.710f, 0.278f, 0.90f);
    c[ImGuiCol_ResizeGrip] = ImVec4(1.000f, 0.710f, 0.278f, 0.20f);
    c[ImGuiCol_ResizeGripHovered] = ImVec4(1.000f, 0.710f, 0.278f, 0.50f);
    c[ImGuiCol_ResizeGripActive] = ImVec4(1.000f, 0.710f, 0.278f, 0.80f);
    c[ImGuiCol_Tab] = ImVec4(0.086f, 0.094f, 0.106f, 1.00f);
    c[ImGuiCol_TabHovered] = ImVec4(1.000f, 0.710f, 0.278f, 0.40f);
    c[ImGuiCol_TabActive] = ImVec4(1.000f, 0.710f, 0.278f, 0.25f);
    c[ImGuiCol_TabUnfocused] = ImVec4(0.059f, 0.063f, 0.071f, 1.00f);
    c[ImGuiCol_TabUnfocusedActive] = ImVec4(0.086f, 0.094f, 0.106f, 1.00f);
    c[ImGuiCol_TableHeaderBg] = ImVec4(0.059f, 0.063f, 0.071f, 1.00f);
    c[ImGuiCol_TableBorderStrong] = ImVec4(0.165f, 0.176f, 0.196f, 1.00f);
    c[ImGuiCol_TableBorderLight] = ImVec4(0.118f, 0.129f, 0.145f, 1.00f);
    c[ImGuiCol_TableRowBg] = ImVec4(0.00f, 0.00f, 0.00f, 0.00f);
    c[ImGuiCol_TableRowBgAlt] = ImVec4(1.00f, 1.00f, 1.00f, 0.018f);
    c[ImGuiCol_TextSelectedBg] = ImVec4(1.000f, 0.710f, 0.278f, 0.30f);
    c[ImGuiCol_NavHighlight] = ImVec4(1.000f, 0.710f, 0.278f, 0.80f);
    c[ImGuiCol_DragDropTarget] = ImVec4(1.000f, 0.710f, 0.278f, 0.90f);

    style.WindowRounding = 0.0f;
    style.ChildRounding = 0.0f;
    style.FrameRounding = 5.0f;
    style.PopupRounding = 8.0f;
    style.ScrollbarRounding = 6.0f;
    style.GrabRounding = 5.0f;
    style.TabRounding = 5.0f;
    style.WindowBorderSize = 0.0f;
    style.ChildBorderSize = 0.0f;
    style.PopupBorderSize = 1.0f;
    style.WindowTitleAlign = ImVec2(0.0f, 0.5f);
    style.FramePadding = ImVec2(8.0f, 5.0f);
    style.ItemSpacing = ImVec2(8.0f, 6.0f);
    style.CellPadding = ImVec2(8.0f, 5.0f);
    style.ScrollbarSize = 10.0f;
}

ImU32 Theme::accent() { return kAccent; }
ImU32 Theme::accentHover() { return kAccentHover; }
ImU32 Theme::mutedText() { return kMuted; }
ImU32 Theme::success() { return kSuccess; }
ImU32 Theme::warning() { return kAccent; }
ImU32 Theme::danger() { return kDanger; }
ImU32 Theme::panel() { return kPanel; }
ImU32 Theme::background() { return kBackground; }
ImU32 Theme::surface() { return kSurface; }
ImU32 Theme::surfaceHover() { return kSurfaceHover; }
ImU32 Theme::border() { return kBorder; }
ImU32 Theme::borderSoft() { return kBorderSoft; }
ImU32 Theme::text() { return kText; }
ImU32 Theme::dim() { return kDim; }
ImU32 Theme::code() { return kCode; }
ImU32 Theme::document() { return kDoc; }
ImU32 Theme::track() { return kTrack; }

void Theme::drawBadge(ImDrawList* drawList, ImVec2 topLeft, const char* text, ImU32 color)
{
    const ImVec2 size = ImGui::CalcTextSize(text);
    const ImVec2 padding(5.0f, 2.0f);
    const ImVec2 bottomRight(topLeft.x + size.x + padding.x * 2.0f,
                             topLeft.y + size.y + padding.y * 2.0f);
    drawList->AddRect(topLeft, bottomRight, color, 3.0f);
    drawList->AddText(ImVec2(topLeft.x + padding.x, topLeft.y + padding.y), color, text);
}

void Theme::drawSeparatorText(const char* text)
{
    ImGui::Spacing();
    ImGui::TextDisabled("%s", text);
    ImGui::Separator();
}

} // namespace el::ui
