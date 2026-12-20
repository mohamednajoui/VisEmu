#pragma once
#include <string>
#include <cstdint>
#include <vector>

namespace visemu::nodes {

enum class PinKind {
    Input,
    Output
};

enum class PinType {
    Flow,       // Execution wire (White triangle)
    Bool,       // Boolean (Red)
    Int,        // Integer (Cyan)
    Float,      // Floating point (Lime green)
    String,     // Text string (Magenta)
    Color,      // RGBA color uint32 (Yellow/Gold)
    Buffer,     // Binary buffer, tile tensor, audio pcm (Orange)
    Any         // Generic object / dictionary (Light gray)
};

enum class NodeCategory {
    Events,         // Triggers (On Frame, On Boot, Key Press...)
    FlowControl,    // Branch, Sequence, Loop...
    Variables,      // Get/Set Graph Variable
    CPU,            // Registers, Flags, Stepping
    Memory,         // Read/Write Byte/Word, Search, Snapshot
    PPU,            // Layer visibility, Tiles, OAM Sprites, Scroll
    APU,            // Play Tone, Volume, WAV Record, Channels
    Timer,          // TIMA, TMA, TAC, Interrupts
    Cheats,         // Action Replay, GameShark, Game Genie
    VideoEffects,   // Tint, CRT, Ghosting, Camera, Shake
    HUD,            // Vector Draw: Rect, Circle, Line, Text, Vision Box
    StudioUI,       // Slider, Button, Checkbox, Tooltips
    MathLogic,      // +, -, *, /, Compare, AND/OR/NOT
    ExternalLibrary,// OpenCV, NumPy, Requests...
    CustomSnippet,  // Freeform Python Snippet node
    Macros,         // Subgraphs & Reusable Function nodes
    Comments,       // Group boxes and visual comment frames
    System,
    Cartridge,
    Input,
    Data,
    Count
};

inline const char* pin_type_to_string(PinType t) {
    switch (t) {
        case PinType::Flow:   return "flow";
        case PinType::Bool:   return "bool";
        case PinType::Int:    return "int";
        case PinType::Float:  return "float";
        case PinType::String: return "string";
        case PinType::Color:  return "color";
        case PinType::Buffer: return "buffer";
        case PinType::Any:    return "any";
        default:              return "unknown";
    }
}

inline PinType string_to_pin_type(const std::string& str) {
    if (str == "flow")   return PinType::Flow;
    if (str == "bool")   return PinType::Bool;
    if (str == "int")    return PinType::Int;
    if (str == "float")  return PinType::Float;
    if (str == "string") return PinType::String;
    if (str == "color")  return PinType::Color;
    if (str == "buffer") return PinType::Buffer;
    return PinType::Any;
}

inline const char* node_category_to_string(NodeCategory c) {
    switch (c) {
        case NodeCategory::Events:          return "Events";
        case NodeCategory::FlowControl:     return "Flow Control";
        case NodeCategory::Variables:       return "Variables";
        case NodeCategory::CPU:             return "CPU & Registers";
        case NodeCategory::Memory:          return "Memory & Bus";
        case NodeCategory::PPU:             return "PPU & Graphics";
        case NodeCategory::APU:             return "Audio & APU";
        case NodeCategory::Timer:           return "Timer & Interrupts";
        case NodeCategory::Cheats:          return "Cheats Engine";
        case NodeCategory::VideoEffects:    return "Post-Processing & Camera";
        case NodeCategory::HUD:             return "HUD Vector & Vision";
        case NodeCategory::StudioUI:        return "Studio UI";
        case NodeCategory::MathLogic:       return "Math & Logic";
        case NodeCategory::ExternalLibrary: return "External Libraries";
        case NodeCategory::CustomSnippet:   return "Custom Python Snippet";
        case NodeCategory::Macros:          return "Macros & Subgraphs";
        case NodeCategory::Comments:        return "Comments & Groups";
        case NodeCategory::System:          return "Sistema";
        case NodeCategory::Cartridge:       return "Cartucho";
        case NodeCategory::Input:           return "Entrada";
        case NodeCategory::Data:            return "Datos";
        default:                            return "General";
    }
}

// 32-bit RGBA Colors for UI Pins & Headers
inline uint32_t get_pin_color(PinType t) {
    switch (t) {
        case PinType::Flow:   return 0xFFFFFFFF; // Pure White
        case PinType::Bool:   return 0xFF4040EE; // Bright Red
        case PinType::Int:    return 0xFFE0C040; // Bright Cyan / Light Blue
        case PinType::Float:  return 0xFF40E040; // Lime Green
        case PinType::String: return 0xFFE040E0; // Magenta / Pink
        case PinType::Color:  return 0xFF20D0FF; // Gold / Yellow
        case PinType::Buffer: return 0xFF2080FF; // Orange
        case PinType::Any:    return 0xFFB0B0B0; // Light Gray
        default:              return 0xFFFFFFFF;
    }
}

inline uint32_t get_category_color(NodeCategory c) {
    switch (c) {
        case NodeCategory::Events:          return 0xFF2030C0; // Dark Red / Crimson
        case NodeCategory::FlowControl:     return 0xFF404040; // Slate Gray
        case NodeCategory::Variables:       return 0xFF207060; // Dark Teal
        case NodeCategory::CPU:             return 0xFF804020; // Deep Navy / Blue
        case NodeCategory::Memory:          return 0xFF704020; // Slate Blue
        case NodeCategory::PPU:             return 0xFF702080; // Violet / Purple
        case NodeCategory::APU:             return 0xFF206080; // Amber / Ochre
        case NodeCategory::Timer:           return 0xFF605020; // Muted Teal
        case NodeCategory::Cheats:          return 0xFF208090; // Gold / Bronze
        case NodeCategory::VideoEffects:    return 0xFF802060; // Magenta / Purple
        case NodeCategory::HUD:             return 0xFF207030; // Emerald Green
        case NodeCategory::StudioUI:        return 0xFF707020; // Cyan / Aqua
        case NodeCategory::MathLogic:       return 0xFF406040; // Olive Green
        case NodeCategory::ExternalLibrary: return 0xFF205080; // Royal Blue
        case NodeCategory::CustomSnippet:   return 0xFF803020; // Rust Orange
        case NodeCategory::Macros:          return 0xFF7030A0; // Rich Indigo / Violet
        case NodeCategory::Comments:        return 0xFF353535; // Charcoal Gray
        default:                            return 0xFF303030;
    }
}

} // namespace visemu::nodes
