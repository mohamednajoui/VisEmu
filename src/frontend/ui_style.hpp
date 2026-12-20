#pragma once

#include <imgui.h>
#include <algorithm>
#include <cmath>

namespace tremu::frontend::ui {

inline ImVec4 rgb(unsigned value, float alpha = 1.0f) {
    return ImVec4(static_cast<float>((value >> 16) & 255) / 255.0f,
                  static_cast<float>((value >> 8) & 255) / 255.0f,
                  static_cast<float>(value & 255) / 255.0f, alpha);
}

inline ImVec4 color(ImGuiCol index) { return ImGui::GetStyleColorVec4(index); }
inline ImU32 packed(ImGuiCol index) { return ImGui::GetColorU32(index); }
inline ImVec4 accent() { return color(ImGuiCol_CheckMark); }

inline ImVec4 on_accent() {
    const auto value = accent();
    const float luminance = value.x * 0.2126f + value.y * 0.7152f + value.z * 0.0722f;
    return luminance > 0.55f ? rgb(0x13231C) : rgb(0xFFFFFF);
}

inline bool button(const char* label, ImVec2 size = {}, bool primary = false, bool flat = false) {
    ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 8);
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0);
    ImGui::PushStyleColor(ImGuiCol_Button, primary ? accent() : flat ? ImVec4(0, 0, 0, 0) : color(ImGuiCol_Button));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, primary ? color(ImGuiCol_SliderGrabActive) : color(ImGuiCol_HeaderHovered));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, primary ? color(ImGuiCol_SliderGrab) : color(ImGuiCol_HeaderActive));
    ImGui::PushStyleColor(ImGuiCol_Text, primary ? on_accent() : color(ImGuiCol_Text));
    const bool pressed = ImGui::Button(label, size);
    ImGui::PopStyleColor(4);
    ImGui::PopStyleVar(2);
    return pressed;
}

inline bool volume_slider(const char* label, float& volume) {
    int percent = std::isfinite(volume) ? static_cast<int>(std::lround(std::clamp(volume, 0.0f, 1.0f) * 100.0f)) : 0;
    if (!ImGui::SliderInt(label, &percent, 0, 100, "%d%%", ImGuiSliderFlags_AlwaysClamp)) return false;
    volume = static_cast<float>(percent) / 100.0f;
    return true;
}

inline void section(const char* label) {
    ImGui::Dummy(ImVec2(0, 8));
    ImGui::TextColored(color(ImGuiCol_TextDisabled), "%s", label);
    ImGui::Separator();
    ImGui::Dummy(ImVec2(0, 3));
}

// A full-width button gives a switch a stable focus target and a readable state.
inline bool toggle(const char* label, bool& value, float width = 0) {
    ImGui::PushID(label);
    const float w = width > 0 ? width : ImGui::GetContentRegionAvail().x;
    const float height = 50.0f;
    const auto start = ImGui::GetCursorScreenPos();
    const bool changed = button("##toggle", ImVec2(w, height), false, true);
    if (changed) value = !value;
    auto* draw = ImGui::GetWindowDrawList();
    const float text_y = start.y + (height - ImGui::GetFontSize()) * 0.5f;
    draw->AddText(ImVec2(start.x + 8, text_y), packed(ImGuiCol_Text), label);
    const ImVec2 a(start.x + w - 47, start.y + 14);
    const ImVec2 b(a.x + 39, a.y + 22);
    draw->AddRectFilled(a, b, value ? packed(ImGuiCol_CheckMark) : packed(ImGuiCol_FrameBg), 11);
    if (!value) draw->AddRect(a, b, packed(ImGuiCol_Border), 11);
    draw->AddCircleFilled(ImVec2(value ? b.x - 11 : a.x + 11, a.y + 11), 7.5f,
                          value ? ImGui::ColorConvertFloat4ToU32(on_accent()) : packed(ImGuiCol_TextDisabled));
    ImGui::SetItemTooltip("%s: %s", label, value ? "activado" : "desactivado");
    ImGui::PopID();
    return changed;
}

} // namespace tremu::frontend::ui
