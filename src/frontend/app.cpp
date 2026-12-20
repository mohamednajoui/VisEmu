#include "frontend/app.hpp"
#include "frontend/ui_style.hpp"
#include <SDL3/SDL.h>
#include <imgui.h>
#include <imgui_memory_editor.h>
#include <IconsFontAwesome6.h>
#include <backends/imgui_impl_sdl3.h>
#include <backends/imgui_impl_opengl3.h>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <commdlg.h>
#include <GL/gl.h>

#include <iostream>
#include <fstream>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <span>
#include <ctime>

#ifdef max
#undef max
#endif
#ifdef min
#undef min
#endif

#include "core/plugins/plugin_manager.hpp"
#include "core/cartridge/cartridge.hpp"
#include "core/settings/settings.hpp"
#include "frontend/embedded_icon.hpp"
#include "frontend/embedded_font.hpp"
#include "frontend/node_studio/node_studio_window.hpp"

namespace tremu::frontend {

namespace {
using Surface = std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)>;

Surface load_brand_png(std::span<const uint8_t> data) {
    return Surface(SDL_LoadPNG_IO(SDL_IOFromConstMem(data.data(), data.size()), true), SDL_DestroySurface);
}

GLuint load_logo_texture(std::span<const uint8_t> data) {
    auto image = load_brand_png(data);
    if (!image || image->format != SDL_PIXELFORMAT_RGBA32) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "No se pudo cargar el logo RGBA de VisEmu: %s", SDL_GetError());
        return 0;
    }
    GLuint texture = 0;
    glGenTextures(1, &texture);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, image->w, image->h, 0, GL_RGBA, GL_UNSIGNED_BYTE, image->pixels);
    return texture;
}
} // namespace

App::App()
    : m_core(tremu::core::create_emulator_core()),
      m_accessibility_pipeline(),
      m_node_studio(std::make_unique<visemu::frontend::NodeStudioWindow>()) {
    visemu::plugins::PluginManager::instance().set_paused(m_paused);
}

App::~App() {
    shutdown();
}

void App::set_paused(bool paused) {
    if (paused != m_paused) {
        if (paused) release_controls();
        reset_audio_timing();
    }
    m_paused = paused;
    visemu::plugins::PluginManager::instance().set_paused(paused);
}

bool App::init(const char* title, int width, int height) {
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_GAMEPAD)) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Error al inicializar SDL3: %s", SDL_GetError());
        return false;
    }

    SDL_GL_SetAttribute(SDL_GL_CONTEXT_FLAGS, 0);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);

    m_window = SDL_CreateWindow(title, width, height, SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    if (!m_window) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Error al crear la ventana SDL3: %s", SDL_GetError());
        return false;
    }

    SDL_SetWindowMinimumSize(m_window, 800, 540);
    if (auto icon = load_brand_png(icon_png); !icon || !SDL_SetWindowIcon(m_window, icon.get())) {
        SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "No se pudo aplicar el icono: %s", SDL_GetError());
    }

    m_gl_context = SDL_GL_CreateContext(m_window);
    if (!m_gl_context) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Error al crear contexto OpenGL: %s", SDL_GetError());
        return false;
    }

    SDL_GL_MakeCurrent(m_window, m_gl_context);
    SDL_GL_SetSwapInterval(1);

    if (!m_audio_output.open()) {
        SDL_LogError(SDL_LOG_CATEGORY_AUDIO, "No se pudo abrir la salida de audio: %s", SDL_GetError());
        add_toast("Comprueba el dispositivo de reproducción.", "Audio no disponible");
    }
    // At 10x speed and a capped 100 ms update, audio contains at most one second of samples.
    m_audio_mix.reserve(AudioOutput::sample_rate * AudioOutput::channels + 32);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    io.IniFilename = nullptr; // Evitar que un archivo imgui.ini antiguo restaure ventanas rotas

    auto find_existing_file = [](std::initializer_list<const char*> paths) -> std::string {
        std::error_code ec;
        for (const char* p : paths) {
            if (std::filesystem::exists(p, ec) && std::filesystem::is_regular_file(p, ec)) {
                return std::string(p);
            }
        }
        return {};
    };

    const char* base_path = SDL_GetBasePath();
    const std::string font_base = std::string(base_path ? base_path : "") + "fonts/";
    const std::string bundled_regular = font_base + "Ubuntu-R.ttf";
    const std::string bundled_bold = font_base + "Ubuntu-B.ttf";
    const std::string bundled_mono = font_base + "UbuntuMono-R.ttf";
    const std::string ui_font_path = find_existing_file({
        bundled_regular.c_str(), "assets/fonts/Ubuntu-R.ttf",
        "C:/Windows/Fonts/segoeui.ttf",
        "extern/imgui/misc/fonts/Roboto-Medium.ttf",
        "../../extern/imgui/misc/fonts/Roboto-Medium.ttf",
        "../../../extern/imgui/misc/fonts/Roboto-Medium.ttf",
        "C:/Windows/Fonts/arial.ttf"
    });
    const std::string ui_bold_path = find_existing_file({
        bundled_bold.c_str(), "assets/fonts/Ubuntu-B.ttf",
        "C:/Windows/Fonts/segoeuib.ttf",
        "C:/Windows/Fonts/segoeui.ttf",
        "extern/imgui/misc/fonts/Roboto-Medium.ttf",
        "../../extern/imgui/misc/fonts/Roboto-Medium.ttf"
    });
    const std::string mono_font_path = find_existing_file({
        bundled_mono.c_str(), "assets/fonts/UbuntuMono-R.ttf",
        "C:/Windows/Fonts/consola.ttf",
        "extern/imgui/misc/fonts/Cousine-Regular.ttf",
        "../../extern/imgui/misc/fonts/Cousine-Regular.ttf"
    });
    const std::string installed_icons = std::string(base_path ? base_path : "") + "fa-solid-900.ttf";
    const std::string fa_font_path = find_existing_file({
        installed_icons.c_str(),
        "fa-solid-900.ttf",
        "assets/fonts/fa-solid-900.ttf",
        "../../assets/fonts/fa-solid-900.ttf",
        "../../../assets/fonts/fa-solid-900.ttf"
    });

    static const ImWchar fa_ranges[] = { ICON_MIN_FA, ICON_MAX_16_FA, 0 };

    ImFontConfig font_cfg;
    font_cfg.OversampleH = 3;
    font_cfg.OversampleV = 2;
    font_cfg.PixelSnapH = true;

    if (!ui_font_path.empty()) {
        m_font_default = io.Fonts->AddFontFromFileTTF(
            ui_font_path.c_str(), 23.0f, &font_cfg, io.Fonts->GetGlyphRangesDefault()
        );
    }
    if (!m_font_default) {
        m_font_default = io.Fonts->AddFontDefault();
    }

    if (!fa_font_path.empty()) {
        ImFontConfig fa_cfg;
        fa_cfg.MergeMode = true;
        fa_cfg.PixelSnapH = true;
        fa_cfg.OversampleH = 2;
        fa_cfg.OversampleV = 2;
        fa_cfg.GlyphMinAdvanceX = 22.0f;
        fa_cfg.GlyphOffset = ImVec2(0.0f, 1.0f);
        io.Fonts->AddFontFromFileTTF(fa_font_path.c_str(), 21.0f, &fa_cfg, fa_ranges);
    }

    if (!ui_bold_path.empty()) {
        ImFontConfig font_cfg_large;
        font_cfg_large.OversampleH = 3;
        font_cfg_large.OversampleV = 2;
        font_cfg_large.PixelSnapH = true;
        m_font_large = io.Fonts->AddFontFromFileTTF(
            ui_bold_path.c_str(), 30.0f, &font_cfg_large, io.Fonts->GetGlyphRangesDefault()
        );
        if (m_font_large && !fa_font_path.empty()) {
            ImFontConfig fa_cfg_large;
            fa_cfg_large.MergeMode = true;
            fa_cfg_large.PixelSnapH = true;
            fa_cfg_large.GlyphMinAdvanceX = 27.0f;
            fa_cfg_large.GlyphOffset = ImVec2(0.0f, 1.0f);
            io.Fonts->AddFontFromFileTTF(fa_font_path.c_str(), 25.0f, &fa_cfg_large, fa_ranges);
        }
    }
    if (!m_font_large) {
        m_font_large = m_font_default;
    }

    if (!mono_font_path.empty()) {
        ImFontConfig mono_cfg;
        mono_cfg.OversampleH = 2;
        mono_cfg.OversampleV = 2;
        mono_cfg.PixelSnapH = true;
        m_font_mono = io.Fonts->AddFontFromFileTTF(
            mono_font_path.c_str(), 19.0f, &mono_cfg, io.Fonts->GetGlyphRangesDefault()
        );
    }
    if (!m_font_mono) {
        m_font_mono = m_font_default;
    }

    io.FontDefault = m_font_default;

    setup_modern_theme();

    ImGui_ImplSDL3_InitForOpenGL(m_window, m_gl_context);
    ImGui_ImplOpenGL3_Init("#version 130");

    m_logo_light = load_logo_texture(logo_light_png);
    m_logo_dark = load_logo_texture(logo_dark_png);
    glGenTextures(1, &m_screen_texture);
    glBindTexture(GL_TEXTURE_2D, m_screen_texture);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);

    std::vector<uint32_t> initial_screen(160 * 144, 0xFF0FBC9B);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 160, 144, 0, GL_RGBA, GL_UNSIGNED_BYTE, initial_screen.data());

    visemu::plugins::PluginManager::instance().initialize(m_core.get(), &m_accessibility_pipeline);
    load_aids();
    const auto& audio = tremu::settings::SettingsManager::instance().audio;
    m_core->set_channel_muted(1, audio.ch1_muted);
    m_core->set_channel_muted(2, audio.ch2_muted);
    m_core->set_channel_muted(3, audio.ch3_muted);
    m_core->set_channel_muted(4, audio.ch4_muted);
    refresh_rom_catalog();

    return true;
}

void App::refresh_rom_catalog() {
    m_rom_catalog.clear();
    const char* base_path = SDL_GetBasePath();
    const std::filesystem::path base(base_path ? base_path : ".");
    const std::filesystem::path search_dirs[] = { "roms", base / "roms", base / "../../../roms", "." };
    for (const auto& dir_path : search_dirs) {
        std::error_code ec;
        if (!std::filesystem::exists(dir_path, ec) || !std::filesystem::is_directory(dir_path, ec)) {
            continue;
        }
        for (const auto& entry : std::filesystem::directory_iterator(dir_path, ec)) {
            if (!entry.is_regular_file(ec)) continue;
            auto ext = entry.path().extension().string();
            std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            if (ext == ".gb" || ext == ".gbc" || ext == ".bin") {
                std::string fname = entry.path().filename().string();
                bool duplicate = false;
                for (const auto& existing : m_rom_catalog) {
                    if (std::filesystem::equivalent(existing.full_path, entry.path(), ec) && !ec) {
                        duplicate = true;
                        break;
                    }
                }
                if (duplicate) continue;

                RomCatalogEntry cat{};
                cat.display_name = fname;
                cat.full_path = entry.path().string();
                cat.size_kb = static_cast<size_t>(entry.file_size(ec) / 1024);

                if (ec || cat.size_kb < 16 || cat.size_kb > 8192 || (ext == ".bin" && dir_path == ".")) continue;

                // Construir ruta .sav asociada al cartucho
                std::filesystem::path sav_p = entry.path();
                sav_p.replace_extension(".sav");
                cat.sav_path = sav_p.string();
                cat.has_sav_file = std::filesystem::exists(sav_p, ec) && std::filesystem::is_regular_file(sav_p, ec);

                // Formatear titulo limpio para jugadores (quitar extension, extraer region y arreglar ", The")
                std::string stem = entry.path().stem().string();
                cat.region_badge = "Universal";
                if (stem.find("USA") != std::string::npos && stem.find("Europe") != std::string::npos) {
                    cat.region_badge = "USA / EUR";
                } else if (stem.find("USA") != std::string::npos) {
                    cat.region_badge = "USA";
                } else if (stem.find("Europe") != std::string::npos) {
                    cat.region_badge = "Europa";
                } else if (stem.find("Japan") != std::string::npos) {
                    cat.region_badge = "Japon";
                }

                // Quitar parentesis de metadatos de archivo como (USA, Europe)
                size_t paren_pos = stem.find(" (");
                if (paren_pos != std::string::npos && paren_pos > 2) {
                    stem = stem.substr(0, paren_pos);
                }
                size_t the_pos = stem.find(", The");
                if (the_pos != std::string::npos) {
                    stem = "The " + stem.substr(0, the_pos) + stem.substr(the_pos + 5);
                }
                cat.clean_title = stem;
                cat.is_gbc = (ext == ".gbc");

                // Leer los primeros 336 bytes ($0150) para extraer metadatos reales de la cabecera clásica
                std::ifstream hdr_file(cat.full_path, std::ios::binary);
                uint8_t hdr[0x0150] = { 0 };
                if (hdr_file.is_open() && hdr_file.read(reinterpret_cast<char*>(hdr), sizeof(hdr))) {
                    if (!tremu::core::Cartridge::valid_header(hdr, entry.file_size(ec)) || ec) continue;
                    char raw_title[17] = { 0 };
                    for (int t = 0; t < 15; ++t) {
                        uint8_t ch = hdr[0x0134 + t];
                        if (ch >= 32 && ch <= 126) {
                            raw_title[t] = static_cast<char>(ch);
                        } else {
                            break;
                        }
                    }
                    cat.internal_title = raw_title;
                    uint8_t cgb_flag = hdr[0x0143];
                    if (cgb_flag == 0x80 || cgb_flag == 0xC0) {
                        cat.is_gbc = true;
                    }
                    cat.is_sgb = (hdr[0x0146] == 0x03);

                    uint8_t cart_type = hdr[0x0147];
                    switch (cart_type) {
                        case 0x00: cat.cart_type_label = "Cartucho Estandar (ROM)"; break;
                        case 0x01:
                        case 0x02: cat.cart_type_label = "Chip MBC1"; break;
                        case 0x03: cat.cart_type_label = "MBC1 + Bateria Interna"; cat.has_battery = true; break;
                        case 0x05: cat.cart_type_label = "Chip MBC2"; break;
                        case 0x06: cat.cart_type_label = "MBC2 + Bateria Interna"; cat.has_battery = true; break;
                        case 0x0F:
                        case 0x10: cat.cart_type_label = "MBC3 + Reloj Real + Bateria"; cat.has_battery = true; cat.has_rtc = true; break;
                        case 0x11:
                        case 0x12: cat.cart_type_label = "Chip MBC3"; break;
                        case 0x13: cat.cart_type_label = "MBC3 + Bateria Interna"; cat.has_battery = true; break;
                        case 0x19:
                        case 0x1A: cat.cart_type_label = "Chip MBC5 Alta Velocidad"; break;
                        case 0x1B: cat.cart_type_label = "MBC5 + Bateria Interna"; cat.has_battery = true; break;
                        case 0x1C:
                        case 0x1D:
                        case 0x1E: cat.cart_type_label = "MBC5 + Vibracion Rumble"; cat.has_battery = (cart_type == 0x1E); break;
                        default:   cat.cart_type_label = "Cartucho especial"; break;
                    }

                    uint8_t ram_code = hdr[0x0149];
                    switch (ram_code) {
                        case 0x01: cat.sram_kb = 2; break;
                        case 0x02: cat.sram_kb = 8; break;
                        case 0x03: cat.sram_kb = 32; break;
                        case 0x04: cat.sram_kb = 128; break;
                        case 0x05: cat.sram_kb = 64; break;
                        default:   cat.sram_kb = 0; break;
                    }
                } else {
                    continue;
                }

                m_rom_catalog.push_back(std::move(cat));
            }
        }
    }

    // Ordenar poniendo primero los juegos comerciales más grandes o con partida guardada
    std::sort(m_rom_catalog.begin(), m_rom_catalog.end(), [](const RomCatalogEntry& a, const RomCatalogEntry& b) {
        if (a.has_sav_file != b.has_sav_file) return a.has_sav_file > b.has_sav_file;
        if (a.has_battery != b.has_battery) return a.has_battery > b.has_battery;
        if (a.size_kb != b.size_kb) return a.size_kb > b.size_kb;
        return a.clean_title < b.clean_title;
    });

}

void App::shutdown() {
    set_mod_session(false);
    visemu::plugins::PluginManager::instance().shutdown();

    for (auto& slot : m_save_previews) {
        if (slot.gl_tex != 0) {
            glDeleteTextures(1, &slot.gl_tex);
            slot.gl_tex = 0;
        }
    }

    if (m_logo_light) glDeleteTextures(1, &m_logo_light);
    if (m_logo_dark) glDeleteTextures(1, &m_logo_dark);
    m_logo_light = m_logo_dark = 0;
    if (m_screen_texture) {
        glDeleteTextures(1, &m_screen_texture);
        m_screen_texture = 0;
    }

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();

    m_audio_output.close();

    if (m_gl_context) {
        SDL_GL_DestroyContext(m_gl_context);
        m_gl_context = nullptr;
    }
    if (m_window) {
        SDL_DestroyWindow(m_window);
        m_window = nullptr;
    }

    SDL_Quit();
}

void App::apply_ui_theme(UITheme theme) {
    m_ui_theme = theme;
    auto& style = ImGui::GetStyle();
    struct Palette {
        unsigned bg, panel, field, hover, pressed, border, text, muted, accent, bright;
    };
    static constexpr Palette palettes[] = {
        {0xEEECE7, 0xFAF8F3, 0xE2DFD7, 0xD6DCD2, 0xC6D4C7, 0xBDBDB3, 0x252A26, 0x5E685F, 0x286B4E, 0x357D5C},
        {0x15191B, 0x202527, 0x2A3032, 0x353E3F, 0x414D48, 0x394342, 0xF0F3EF, 0xA6B2AE, 0xABE9BF, 0xC7F5D4},
        {0xE8EBF0, 0xF7F9FC, 0xDCE2E9, 0xCFDCE8, 0xBED1E2, 0xB4C0CC, 0x202C39, 0x586878, 0x275D8C, 0x346D9A},
        {0x19171F, 0x24212D, 0x302B3D, 0x3E364B, 0x4C405B, 0x4A4158, 0xF5EFFA, 0xB6A9C6, 0xD9B6F9, 0xE9D1FF}
    };
    const auto& p = palettes[std::clamp(static_cast<int>(theme), 0, 3)];
    auto rgb = [](unsigned n, float a = 1.0f) { return ui::rgb(n, a); };
    style.WindowRounding = 12;
    style.ChildRounding = 9;
    style.FrameRounding = 8;
    style.PopupRounding = 12;
    style.ScrollbarRounding = 5;
    style.GrabRounding = 6;
    style.TabRounding = 7;
    style.WindowBorderSize = 1;
    style.ChildBorderSize = 0;
    style.PopupBorderSize = 1;
    style.FrameBorderSize = 0;
    style.TabBorderSize = 0;
    style.WindowPadding = ImVec2(18, 16);
    style.FramePadding = ImVec2(12, 8);
    style.ItemSpacing = ImVec2(9, 8);
    style.ItemInnerSpacing = ImVec2(8, 6);
    style.ScrollbarSize = 10;
    style.GrabMinSize = 14;
    style.IndentSpacing = 18;
    auto* c = style.Colors;
    c[ImGuiCol_Text] = rgb(p.text);
    c[ImGuiCol_TextDisabled] = rgb(p.muted);
    c[ImGuiCol_WindowBg] = rgb(p.bg);
    c[ImGuiCol_ChildBg] = rgb(p.bg);
    c[ImGuiCol_PopupBg] = rgb(p.panel);
    c[ImGuiCol_Border] = rgb(p.border);
    c[ImGuiCol_BorderShadow] = rgb(0, 0);
    c[ImGuiCol_FrameBg] = rgb(p.field);
    c[ImGuiCol_FrameBgHovered] = rgb(p.hover);
    c[ImGuiCol_FrameBgActive] = rgb(p.pressed);
    c[ImGuiCol_TitleBg] = c[ImGuiCol_TitleBgActive] = c[ImGuiCol_TitleBgCollapsed] = rgb(p.panel);
    c[ImGuiCol_MenuBarBg] = rgb(p.panel);
    c[ImGuiCol_ScrollbarBg] = rgb(p.bg, 0);
    c[ImGuiCol_ScrollbarGrab] = rgb(p.border);
    c[ImGuiCol_ScrollbarGrabHovered] = rgb(p.muted);
    c[ImGuiCol_ScrollbarGrabActive] = rgb(p.accent);
    c[ImGuiCol_CheckMark] = c[ImGuiCol_SliderGrab] = rgb(p.accent);
    c[ImGuiCol_SliderGrabActive] = rgb(p.bright);
    c[ImGuiCol_Button] = rgb(p.field);
    c[ImGuiCol_ButtonHovered] = c[ImGuiCol_HeaderHovered] = rgb(p.hover);
    c[ImGuiCol_ButtonActive] = c[ImGuiCol_HeaderActive] = rgb(p.pressed);
    c[ImGuiCol_Header] = rgb(p.field);
    c[ImGuiCol_Separator] = rgb(p.border, 0.65f);
    c[ImGuiCol_SeparatorHovered] = c[ImGuiCol_SeparatorActive] = rgb(p.accent);
    c[ImGuiCol_ResizeGrip] = rgb(p.border, 0.45f);
    c[ImGuiCol_ResizeGripHovered] = c[ImGuiCol_ResizeGripActive] = rgb(p.accent);
    c[ImGuiCol_Tab] = c[ImGuiCol_TabUnfocused] = rgb(p.panel);
    c[ImGuiCol_TabHovered] = rgb(p.hover);
    c[ImGuiCol_TabActive] = c[ImGuiCol_TabUnfocusedActive] = rgb(p.field);
    c[ImGuiCol_DockingPreview] = rgb(p.accent, 0.35f);
    c[ImGuiCol_DockingEmptyBg] = rgb(p.bg);
    c[ImGuiCol_PlotLines] = c[ImGuiCol_PlotHistogram] = rgb(p.accent);
    c[ImGuiCol_PlotLinesHovered] = c[ImGuiCol_PlotHistogramHovered] = rgb(p.bright);
    c[ImGuiCol_TableHeaderBg] = rgb(p.panel);
    c[ImGuiCol_TableBorderStrong] = c[ImGuiCol_TableBorderLight] = rgb(p.border, 0.6f);
    c[ImGuiCol_TableRowBg] = rgb(p.bg, 0);
    c[ImGuiCol_TableRowBgAlt] = rgb(p.panel, 0.5f);
    c[ImGuiCol_TextSelectedBg] = rgb(p.accent, 0.28f);
    c[ImGuiCol_NavCursor] = rgb(p.accent);
}

void App::setup_modern_theme() {
    apply_ui_theme(m_ui_theme);
}

void App::add_toast(const std::string& message, const std::string& title, const std::string& icon, const ImVec4& color, float duration) {
    if (m_toasts.size() >= 5) {
        m_toasts.erase(m_toasts.begin());
    }
    m_toasts.push_back({ message, title, icon, color, duration, duration });
}

void App::render_toasts() {
    if (m_toasts.empty()) return;
    const float dt = ImGui::GetIO().DeltaTime;
    for (auto it = m_toasts.begin(); it != m_toasts.end();) {
        it->timer -= dt;
        if (it->timer <= 0) it = m_toasts.erase(it);
        else ++it;
    }
    auto* draw = ImGui::GetForegroundDrawList();
    const float width = std::min(400.0f, ImGui::GetIO().DisplaySize.x - 32);
    float y = m_header_height + 12;
    const float x = ImGui::GetIO().DisplaySize.x - width - 16;
    for (const auto& toast : m_toasts) {
        const float alpha = std::clamp(std::min((toast.max_duration - toast.timer) / 0.15f, toast.timer / 0.25f), 0.0f, 1.0f);
        const float wrap = width - 36;
        const float h = ImGui::CalcTextSize(toast.message.c_str(), nullptr, false, wrap).y;
        const float height = 50 + h;
        auto tinted = [alpha](ImVec4 c) { c.w *= alpha; return ImGui::ColorConvertFloat4ToU32(c); };
        const ImVec2 a(x, y), b(x + width, y + height);
        draw->AddRectFilled(a, b, tinted(ui::color(ImGuiCol_PopupBg)), 10);
        draw->AddRect(a, b, tinted(ui::color(ImGuiCol_Border)), 10);
        draw->AddCircleFilled(ImVec2(x + 17, y + 20), 4, tinted(toast.color));
        draw->AddText(m_font_large, 21, ImVec2(x + 29, y + 10), tinted(ui::color(ImGuiCol_Text)), toast.title.c_str());
        draw->AddText(m_font_default, 20, ImVec2(x + 18, y + 35), tinted(ui::color(ImGuiCol_TextDisabled)),
                      toast.message.c_str(), nullptr, wrap);
        y += height + 8;
    }
}

std::string App::open_rom_file_dialog() {
#if defined(_WIN32)
    OPENFILENAMEW ofn;
    wchar_t sz_file[512] = { 0 };
    ZeroMemory(&ofn, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = nullptr;
    ofn.lpstrFile = sz_file;
    ofn.nMaxFile = sizeof(sz_file) / sizeof(wchar_t);
    ofn.lpstrFilter = L"Archivos de juego (*.gb;*.gbc;*.bin)\0*.gb;*.gbc;*.bin\0Todos los archivos (*.*)\0*.*\0";
    ofn.nFilterIndex = 1;
    ofn.lpstrFileTitle = nullptr;
    ofn.nMaxFileTitle = 0;
    ofn.lpstrInitialDir = nullptr;
    ofn.Flags = OFN_PATHMUSTEXIST | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;

    if (GetOpenFileNameW(&ofn) == TRUE) {
        int size_needed = WideCharToMultiByte(CP_UTF8, 0, ofn.lpstrFile, -1, nullptr, 0, nullptr, nullptr);
        if (size_needed > 0) {
            std::string utf8_path(size_needed, '\0');
            WideCharToMultiByte(CP_UTF8, 0, ofn.lpstrFile, -1, utf8_path.data(), size_needed, nullptr, nullptr);
            utf8_path.pop_back();
            return utf8_path;
        }
    }
#endif
    return "";
}

bool App::auto_save_battery_sram() {
    if (!m_core || !m_core->has_cartridge() || m_loaded_rom_path.empty()) return true;
    if (m_core->get_ram_size() == 0) return true;

    std::filesystem::path sav_p(m_loaded_rom_path);
    sav_p.replace_extension(".sav");
    if (m_battery_load_failed) sav_p.replace_extension(".recovered.sav");
    std::string sav_str = sav_p.string();
    if (m_core->dump_sram_to_file(sav_str)) {
        strncpy_s(m_sram_file_path, sav_str.c_str(), sizeof(m_sram_file_path) - 1);
        for (auto& cat : m_rom_catalog) {
            if (cat.full_path == m_loaded_rom_path || cat.sav_path == sav_str) {
                cat.has_sav_file = true;
            }
        }
        return true;
    }
    add_toast("Comprueba la ubicación y el espacio disponible.", "No se pudo guardar la memoria del cartucho");
    return false;
}

void App::auto_load_battery_sram(const std::string& rom_path) {
    m_battery_load_failed = false;
    if (!m_core || !m_core->has_cartridge() || rom_path.empty()) return;
    std::filesystem::path sav_p(rom_path);
    sav_p.replace_extension(".sav");
    std::string sav_str = sav_p.string();
    strncpy_s(m_sram_file_path, sav_str.c_str(), sizeof(m_sram_file_path) - 1);

    std::error_code ec;
    if (std::filesystem::exists(sav_p, ec) && std::filesystem::is_regular_file(sav_p, ec)) {
        if (m_core->load_sram_from_file(sav_str)) {
            add_toast("Partida de bateria (.sav) cargada automaticamente", "Memoria de Cartucho", ICON_FA_FLOPPY_DISK, ImVec4(0.22f, 0.85f, 0.52f, 1.0f), 2.5f);
        } else {
            m_battery_load_failed = true;
            auto recovered = sav_p;
            recovered.replace_extension(".recovered.sav");
            if (m_core->load_sram_from_file(recovered.string())) {
                add_toast("Se recuperó la memoria desde el archivo alternativo.", "Partida recuperada");
                return;
            }
            add_toast("Se conservará el archivo original. Los nuevos datos se guardarán en .recovered.sav.", "No se pudo cargar la partida de batería");
        }
    }
}

bool App::perform_quick_save(int slot) {
    if (slot < 0 || slot >= 10 || !m_core || !m_core->has_cartridge()) return false;
    m_selected_save_slot = slot;
    if (!visemu::plugins::PluginManager::instance().save_state_slot(slot)) {
        add_toast("Comprueba el espacio disponible y los permisos.", "No se pudo guardar la partida");
        return false;
    }
    auto_save_battery_sram();

    auto& prev = m_save_previews[static_cast<size_t>(slot)];
    if (prev.gl_tex == 0) {
        glGenTextures(1, &prev.gl_tex);
        glBindTexture(GL_TEXTURE_2D, prev.gl_tex);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP);
        auto fb = m_core->get_framebuffer();
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 160, 144, 0, GL_RGBA, GL_UNSIGNED_BYTE, fb.data());
    } else {
        glBindTexture(GL_TEXTURE_2D, prev.gl_tex);
        const uint32_t* src_px = (!m_postprocessed_framebuffer.empty())
            ? m_postprocessed_framebuffer.data()
            : m_core->get_framebuffer().data();
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 160, 144, GL_RGBA, GL_UNSIGNED_BYTE, src_px);
    }

    prev.occupied = true;
    std::string ctitle = m_core->get_cartridge_title();
    std::snprintf(prev.rom_title, sizeof(prev.rom_title), "%s", ctitle.empty() ? "Juego portátil" : ctitle.c_str());

    std::time_t now = std::time(nullptr);
    std::tm local_tm{};
#if defined(_WIN32)
    localtime_s(&local_tm, &now);
#else
    localtime_r(&now, &local_tm);
#endif
    std::snprintf(prev.timestamp, sizeof(prev.timestamp), "Guardado %02d:%02d:%02d",
                  local_tm.tm_hour, local_tm.tm_min, local_tm.tm_sec);

    m_status_message = "Partida guardada en Espacio " + std::to_string(slot + 1);
    add_toast(m_status_message, "Partida Guardada", ICON_FA_FLOPPY_DISK, ImVec4(0.20f, 0.86f, 0.48f, 1.0f), 2.2f);
    return true;
}

bool App::perform_quick_load(int slot) {
    if (slot < 0 || slot >= 10 || !m_core || !m_core->has_cartridge()) return false;
    m_selected_save_slot = slot;
    if (visemu::plugins::PluginManager::instance().load_state_slot(slot)) {
        release_controls();
        reset_audio_timing();
        update_screen_texture();
        navigate(Page::Game);
        m_status_message = "Partida cargada del Espacio " + std::to_string(slot + 1);
        add_toast(m_status_message, "Partida Cargada", ICON_FA_UPLOAD, ImVec4(0.28f, 0.78f, 1.0f, 1.0f), 2.2f);
        return true;
    } else {
        m_status_message = "No se pudo cargar el espacio " + std::to_string(slot + 1) + ". Puede estar vacío o contener un archivo dañado.";
        add_toast(m_status_message, "No se pudo cargar", ICON_FA_CIRCLE_INFO, ImVec4(0.95f, 0.65f, 0.25f, 1.0f), 2.2f);
        return false;
    }
}

bool App::load_rom(const std::string& filepath) {
    // Guardar el juego anterior antes de sustituirlo.
    if (!auto_save_battery_sram()) return false;

    std::string candidate_paths[] = {
        filepath,
        "../../" + filepath,
        "../../../" + filepath,
        "roms/" + filepath,
        "../../roms/" + filepath
    };

    std::ifstream file;
    std::string resolved_path = filepath;
    for (const auto& cp : candidate_paths) {
        file.open(cp, std::ios::binary | std::ios::ate);
        if (file.is_open()) {
            resolved_path = cp;
            break;
        }
    }

    if (!file.is_open()) {
        m_status_message = "Error: no se pudo abrir " + filepath;
        add_toast("Comprueba la ubicación del archivo.", "No se pudo abrir el juego");
        return false;
    }

    std::streamsize size = file.tellg();
    if (size < 16384 || size > 8 * 1024 * 1024) {
        add_toast("Comprueba que el archivo contiene un juego de consola portátil.", "Tamaño de archivo incompatible");
        return false;
    }
    file.seekg(0, std::ios::beg);

    std::vector<uint8_t> buffer(static_cast<size_t>(size));
    if (!file.read(reinterpret_cast<char*>(buffer.data()), size)) {
        m_status_message = "Error de lectura de archivo.";
        add_toast(m_status_message, "No se pudo leer el juego");
        return false;
    }

    if (!tremu::core::Cartridge::valid_header(buffer, buffer.size())) {
        add_toast("Cabecera, tamaño o tipo de cartucho incompatible.", "Juego incompatible");
        return false;
    }
    set_mod_session(false);
    if (m_core->load_rom(buffer)) {
        reset_audio_timing();
        visemu::plugins::PluginManager::instance().clear_rewind_history();
        for (auto& preview : m_save_previews) preview.occupied = false;
        release_controls();
        m_loaded_rom_path = resolved_path;
        navigate(Page::Game);
        set_paused(false);
        auto_load_battery_sram(resolved_path);

        std::string title = m_core->get_cartridge_title();
        if (title.empty()) {
            size_t last_slash = filepath.find_last_of("\\/");
            title = (last_slash != std::string::npos) ? filepath.substr(last_slash + 1) : filepath;
        }
        if (m_window) {
            std::string win_title = "VisEmu — " + title;
            SDL_SetWindowTitle(m_window, win_title.c_str());
        }
        m_loaded_rom_title = title;
        m_status_message = "Jugando: " + title;
        add_toast(title, "Juego Iniciado", ICON_FA_GAMEPAD, ImVec4(0.18f, 0.84f, 0.48f, 1.0f), 2.5f);

        const auto& plug_cfg = tremu::settings::SettingsManager::instance().plugins;
        if (plug_cfg.auto_run_on_rom_load && !plug_cfg.auto_run_script_path.empty()) {
            visemu::plugins::PluginManager::instance().run_script_file(plug_cfg.auto_run_script_path);
        }
        visemu::plugins::PluginManager::instance().trigger_start_callbacks();
        set_mod_session(true);
        return true;
    } else {
        set_mod_session(m_core->has_cartridge());
        m_status_message = "Selecciona un archivo de consola portátil válido.";
        add_toast(m_status_message, "Juego incompatible");
        return false;
    }
}

void App::reset_game(bool notify_scripts) {
    visemu::plugins::PluginManager::instance().clear_rewind_history();
    set_mod_session(false);
    {
        auto guard = visemu::plugins::PluginManager::instance().lock_core();
        m_core->reset();
        reset_audio_timing();
        release_controls();
    }
    if (notify_scripts) visemu::plugins::PluginManager::instance().trigger_start_callbacks();
    set_mod_session(m_core->has_cartridge());
}

void App::handle_input_event(const SDL_Event& event) {
    if (event.type == SDL_EVENT_DROP_FILE) {
        if (event.drop.data) {
            load_rom(event.drop.data);
            refresh_rom_catalog();
        }
        return;
    }

    if (event.type == SDL_EVENT_KEY_DOWN || event.type == SDL_EVENT_KEY_UP) {
        bool pressed = (event.type == SDL_EVENT_KEY_DOWN);

        if (pressed && m_rebinding_key_index >= 0) {
            if (event.key.scancode == SDL_SCANCODE_ESCAPE) {
                m_rebinding_key_index = -1;
                return;
            }
            auto& cfg = tremu::settings::SettingsManager::instance().controls;
            switch (m_rebinding_key_index) {
                case 0: cfg.key_up = static_cast<uint32_t>(event.key.scancode); break;
                case 1: cfg.key_down = static_cast<uint32_t>(event.key.scancode); break;
                case 2: cfg.key_left = static_cast<uint32_t>(event.key.scancode); break;
                case 3: cfg.key_right = static_cast<uint32_t>(event.key.scancode); break;
                case 4: cfg.key_a = static_cast<uint32_t>(event.key.scancode); break;
                case 5: cfg.key_b = static_cast<uint32_t>(event.key.scancode); break;
                case 6: cfg.key_select = static_cast<uint32_t>(event.key.scancode); break;
                case 7: cfg.key_start = static_cast<uint32_t>(event.key.scancode); break;
            }
            m_rebinding_key_index = -1;
            return;
        }

        if (pressed && event.key.repeat) return;
        if (pressed) {
            if ((event.key.mod & SDL_KMOD_CTRL) && event.key.scancode == SDL_SCANCODE_N) {
                m_workshop = Workshop::Create;
                return;
            }
            if (event.key.scancode == SDL_SCANCODE_F1) {
                m_workshop = Workshop::Manage;
                return;
            }
            if (event.key.scancode == SDL_SCANCODE_F2) {
                m_show_settings = !m_show_settings;
                return;
            }
            if (event.key.scancode == SDL_SCANCODE_F4) {
                m_open_options = true;
                return;
            }
            if ((event.key.mod & SDL_KMOD_CTRL) && event.key.scancode == SDL_SCANCODE_O) {
                std::string path = open_rom_file_dialog();
                if (!path.empty()) {
                    load_rom(path);
                }
                return;
            }
            if (event.key.scancode == SDL_SCANCODE_F5) {
                perform_quick_save(m_selected_save_slot);
                return;
            }
            if (event.key.scancode == SDL_SCANCODE_F8) {
                perform_quick_load(m_selected_save_slot);
                return;
            }
            if (event.key.scancode == SDL_SCANCODE_F6) {
                m_step_single_frame = true;
                return;
            }
            if (event.key.scancode == SDL_SCANCODE_F7) {
                m_step_single_inst = true;
                return;
            }
            if ((event.key.mod & SDL_KMOD_CTRL) && event.key.scancode == SDL_SCANCODE_R) {
                if (m_core->has_cartridge()) m_confirm_reset = true;
                return;
            }
            if (event.key.scancode == SDL_SCANCODE_F12) {
                std::string sc = "captura_" + std::to_string(std::chrono::system_clock::now().time_since_epoch().count()) + ".bmp";
                if (visemu::plugins::PluginManager::instance().save_screenshot_bmp(sc)) {
                    m_status_message = "Captura guardada: " + sc;
                    add_toast(sc, "Captura de Pantalla", ICON_FA_CAMERA, ImVec4(0.3f, 0.8f, 1.0f, 1.0f), 2.5f);
                }
                return;
            }
            if ((event.key.mod & SDL_KMOD_CTRL) && event.key.scancode == SDL_SCANCODE_B) {
                m_show_node_studio = !m_show_node_studio;
                return;
            }
        }

        if (m_page != Page::Game || ImGui::GetIO().WantTextInput) return;
        if (event.key.scancode == SDL_SCANCODE_SPACE) {
            if (pressed) {
                if (m_profile.scanning) {
                    trigger_switch_selection();
                } else {
                    set_paused(!m_paused);
                }
            }
            return;
        }

        if (m_paused) return;
        const auto& binds = settings::SettingsManager::instance().controls;
        struct Binding {
            core::Button button;
            uint32_t key;
            SDL_Scancode alternate;
        };
        const Binding keys[] = {
            {core::Button::Right, binds.key_right, SDL_SCANCODE_D},
            {core::Button::Left, binds.key_left, SDL_SCANCODE_A},
            {core::Button::Up, binds.key_up, SDL_SCANCODE_W},
            {core::Button::Down, binds.key_down, SDL_SCANCODE_S},
            {core::Button::A, binds.key_a, SDL_SCANCODE_J},
            {core::Button::B, binds.key_b, SDL_SCANCODE_K},
            {core::Button::Select, binds.key_select, SDL_SCANCODE_RSHIFT},
            {core::Button::Start, binds.key_start, SDL_SCANCODE_KP_ENTER}
        };
        for (const auto& binding : keys) {
            if (static_cast<uint32_t>(event.key.scancode) == binding.key) {
                m_accessibility_pipeline.set_raw_input(binding.button, pressed, accessibility::InputSource::Keyboard);
                return;
            }
        }
        for (const auto& binding : keys) {
            if (event.key.scancode == binding.alternate) {
                m_accessibility_pipeline.set_raw_input(binding.button, pressed, accessibility::InputSource::AlternateKey);
                return;
            }
        }
    }
}

void App::trigger_switch_selection() {
    if (m_paused || m_page != Page::Game) return;
    auto& input = m_accessibility_pipeline;
    input.set_raw_input(m_switch_button, false, accessibility::InputSource::Switch);
    m_switch_button = accessibility::buttons[m_switch_scan_idx].button;
    input.set_raw_input(m_switch_button, true, accessibility::InputSource::Switch);
    m_switch_pulse = 0.12f;
}

void App::update_screen_texture() {
    auto& pm = visemu::plugins::PluginManager::instance();
    if (pm.has_framebuffer_override()) {
        std::vector<uint32_t> custom_fb;
        if (pm.copy_custom_framebuffer(custom_fb)) {
            glBindTexture(GL_TEXTURE_2D, m_screen_texture);
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 160, 144, GL_RGBA, GL_UNSIGNED_BYTE, custom_fb.data());
            return;
        }
    }

    auto fb = m_core->get_framebuffer();
    const auto& gfx = tremu::settings::SettingsManager::instance().graphics;

    if (m_previous_framebuffer.size() != fb.size()) {
        m_previous_framebuffer.assign(fb.begin(), fb.end());
    }
    if (m_postprocessed_framebuffer.size() != fb.size()) {
        m_postprocessed_framebuffer.resize(fb.size());
    }

    // Muestrear color promedio del cuadro para el efecto Ambilight (Resplandor Ambiental)
    if (!fb.empty()) {
        uint64_t sum_r = 0, sum_g = 0, sum_b = 0;
        uint32_t samples = 0;
        for (size_t i = 0; i < fb.size(); i += 16) {
            uint32_t px = fb[i];
            sum_r += (px & 0xFFU);
            sum_g += ((px >> 8) & 0xFFU);
            sum_b += ((px >> 16) & 0xFFU);
            ++samples;
        }
        if (samples > 0) {
            float target_r = static_cast<float>(sum_r) / static_cast<float>(samples);
            float target_g = static_cast<float>(sum_g) / static_cast<float>(samples);
            float target_b = static_cast<float>(sum_b) / static_cast<float>(samples);
            m_ambient_r = m_ambient_r * 0.88f + target_r * 0.12f;
            m_ambient_g = m_ambient_g * 0.88f + target_g * 0.12f;
            m_ambient_b = m_ambient_b * 0.88f + target_b * 0.12f;
        }
    }

    bool needs_postprocessing = gfx.lcd_ghosting_enabled || gfx.lcd_grid_enabled ||
                                gfx.color_tint_enabled || gfx.crt_scanlines;

    if (!needs_postprocessing) {
        glBindTexture(GL_TEXTURE_2D, m_screen_texture);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 160, 144, GL_RGBA, GL_UNSIGNED_BYTE, fb.data());
        std::copy(fb.begin(), fb.end(), m_previous_framebuffer.begin());
        std::copy(fb.begin(), fb.end(), m_postprocessed_framebuffer.begin());
        return;
    }

    float ghost = gfx.lcd_ghosting_enabled ? std::clamp(gfx.lcd_ghosting_factor, 0.0f, 0.85f) : 0.0f;
    float grid_decay = gfx.lcd_grid_enabled ? (1.0f - std::clamp(gfx.lcd_grid_intensity, 0.0f, 0.5f)) : 1.0f;
    float crt_scan_decay = gfx.crt_scanlines ? (1.0f - std::clamp(gfx.crt_scanlines_intensity, 0.0f, 0.8f)) : 1.0f;

    float tint_r = 0.0f, tint_g = 0.0f, tint_b = 0.0f, tint_a = 0.0f;
    if (gfx.color_tint_enabled) {
        tint_r = static_cast<float>(gfx.color_tint & 0xFF);
        tint_g = static_cast<float>((gfx.color_tint >> 8) & 0xFF);
        tint_b = static_cast<float>((gfx.color_tint >> 16) & 0xFF);
        tint_a = std::clamp(static_cast<float>((gfx.color_tint >> 24) & 0xFF) / 255.0f, 0.0f, 1.0f);
    }

    for (int y = 0; y < 144; ++y) {
        bool is_scanline = (y % 2 == 1);
        for (int x = 0; x < 160; ++x) {
            size_t idx = static_cast<size_t>(y * 160 + x);
            uint32_t curr = fb[idx];
            uint32_t prev = m_previous_framebuffer[idx];

            float r1 = static_cast<float>(curr & 0xFF);
            float g1 = static_cast<float>((curr >> 8) & 0xFF);
            float b1 = static_cast<float>((curr >> 16) & 0xFF);

            float r0 = static_cast<float>(prev & 0xFF);
            float g0 = static_cast<float>((prev >> 8) & 0xFF);
            float b0 = static_cast<float>((prev >> 16) & 0xFF);

            float r = r1 * (1.0f - ghost) + r0 * ghost;
            float g = g1 * (1.0f - ghost) + g0 * ghost;
            float b = b1 * (1.0f - ghost) + b0 * ghost;

            if (gfx.lcd_grid_enabled && (x % 2 == 1 || y % 2 == 1)) {
                r *= grid_decay;
                g *= grid_decay;
                b *= grid_decay;
            }

            if (gfx.crt_scanlines && is_scanline) {
                r *= crt_scan_decay;
                g *= crt_scan_decay;
                b *= crt_scan_decay;
            }

            if (gfx.color_tint_enabled && tint_a > 0.0f) {
                r = r * (1.0f - tint_a) + tint_r * tint_a;
                g = g * (1.0f - tint_a) + tint_g * tint_a;
                b = b * (1.0f - tint_a) + tint_b * tint_a;
            }

            uint32_t r_byte = static_cast<uint32_t>(std::clamp(r, 0.0f, 255.0f));
            uint32_t g_byte = static_cast<uint32_t>(std::clamp(g, 0.0f, 255.0f));
            uint32_t b_byte = static_cast<uint32_t>(std::clamp(b, 0.0f, 255.0f));

            m_postprocessed_framebuffer[idx] = (0xFF000000U) | (b_byte << 16) | (g_byte << 8) | r_byte;
            m_previous_framebuffer[idx] = curr;
        }
    }

    glBindTexture(GL_TEXTURE_2D, m_screen_texture);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 160, 144, GL_RGBA, GL_UNSIGNED_BYTE, m_postprocessed_framebuffer.data());
}

void App::render_main_menu_bar() {
    if (m_open_options) {
        ImGui::OpenPopup("##options");
        m_open_options = false;
    }
    const auto* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x + vp->WorkSize.x - 18, vp->WorkPos.y + m_header_height + 6),
                            ImGuiCond_Appearing, ImVec2(1, 0));
    ImGui::SetNextWindowSizeConstraints(ImVec2(325, 0), ImVec2(430, vp->WorkSize.y - m_header_height - 18));
    if (ImGui::BeginPopup("##options")) {
        auto& pm = visemu::plugins::PluginManager::instance();
        const bool game = m_core->has_cartridge();
        if (ImGui::MenuItem(ICON_FA_FOLDER_OPEN "  Abrir juego", "Ctrl+O")) {
            const auto path = open_rom_file_dialog();
            if (!path.empty()) load_rom(path);
        }
        if (ImGui::MenuItem(ICON_FA_FOLDER "  Abrir por ruta")) m_show_load_rom_dialog = true;
        if (game) {
            ui::section("Partida");
            char slot[48];
            std::snprintf(slot, sizeof(slot), "Ranura %d", m_selected_save_slot + 1);
            if (ImGui::BeginMenu(slot)) {
                for (int s = 0; s < 10; ++s) {
                    char label[32];
                    std::snprintf(label, sizeof(label), "Ranura %d", s + 1);
                    if (ImGui::MenuItem(label, nullptr, m_selected_save_slot == s)) m_selected_save_slot = s;
                }
                ImGui::EndMenu();
            }
            if (ImGui::MenuItem(ICON_FA_FLOPPY_DISK "  Guardar", "F5")) perform_quick_save(m_selected_save_slot);
            if (ImGui::MenuItem(ICON_FA_UPLOAD "  Cargar", "F8")) perform_quick_load(m_selected_save_slot);
            if (ImGui::MenuItem(ICON_FA_BACKWARD "  Rebobinar", nullptr, false, pm.get_rewind_snapshots_count() > 0)) {
                std::vector<uint8_t> snap;
                if (pm.pop_rewind_snapshot(snap) && m_core->load_state(snap)) {
                    release_controls();
                    reset_audio_timing();
                    update_screen_texture();
                }
            }
            if (ImGui::MenuItem(ICON_FA_ROTATE_LEFT "  Reiniciar", "Ctrl+R")) m_confirm_reset = true;
            if (ImGui::MenuItem(ICON_FA_CAMERA "  Captura", "F12")) {
                std::string path = "captura_" + std::to_string(SDL_GetTicks()) + ".bmp";
                if (pm.save_screenshot_bmp(path)) add_toast(path, "Captura guardada", ICON_FA_CAMERA);
                else add_toast("Comprueba los permisos de escritura.", "No se pudo guardar la captura");
            }
        }
        ui::section("Herramientas");
        if (ImGui::MenuItem(ICON_FA_DIAGRAM_PROJECT "  Node Studio", "Ctrl+B")) m_show_node_studio = true;
        if (ImGui::MenuItem(ICON_FA_CODE "  Python")) m_show_python_plugins = true;
        if (ImGui::BeginMenu(ICON_FA_MICROCHIP "  Inspección")) {
            ImGui::MenuItem("CPU", nullptr, &m_show_debugger);
            ImGui::MenuItem("Memoria", nullptr, &m_show_memory_viewer);
            ImGui::MenuItem("Vídeo", nullptr, &m_show_tile_viewer);
            ImGui::MenuItem("Audio", nullptr, &m_show_audio_visualizer);
            ImGui::MenuItem("Cartucho y trucos", nullptr, &m_show_cheats_panel);
            ImGui::EndMenu();
        }
        ImGui::Separator();
        if (ImGui::MenuItem(ICON_FA_POWER_OFF "  Salir", "Alt+F4")) {
            set_paused(true);
            if (auto_save_battery_sram()) m_running = false;
        }
        ImGui::EndPopup();
    }
    if (m_confirm_reset) {
        ImGui::OpenPopup("Reiniciar partida");
        m_confirm_reset = false;
    }
    if (ImGui::BeginPopupModal("Reiniciar partida", nullptr, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::TextUnformatted("¿Volver al inicio del juego?");
        if (ui::button("Cancelar", ImVec2(130, 40))) ImGui::CloseCurrentPopup();
        ImGui::SetItemDefaultFocus();
        ImGui::SameLine();
        if (ui::button("Reiniciar", ImVec2(130, 40), true)) {
            if (auto_save_battery_sram()) {
                reset_game(true);
                add_toast("El juego ha vuelto al inicio.", "Partida reiniciada");
                ImGui::CloseCurrentPopup();
            }
        }
        ImGui::EndPopup();
    }

    if (m_show_load_rom_dialog) {
        ImGui::OpenPopup("Abrir por ruta");
    }

    if (ImGui::BeginPopupModal("Abrir por ruta", &m_show_load_rom_dialog, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::TextUnformatted("Archivo de juego");
        ImGui::SetNextItemWidth(380.0f);
        ImGui::InputText("##RomPathInput", m_manual_rom_path, sizeof(m_manual_rom_path));
        ImGui::Spacing();
        if (ImGui::Button(ICON_FA_PLAY " Abrir", ImVec2(150, 34))) {
            if (std::strlen(m_manual_rom_path) > 0) {
                if (load_rom(m_manual_rom_path)) {
                    m_show_load_rom_dialog = false;
                    ImGui::CloseCurrentPopup();
                }
            }
        }
        ImGui::SameLine();
        if (ImGui::Button(ICON_FA_FOLDER_OPEN " Examinar", ImVec2(145, 34))) {
            std::string path = open_rom_file_dialog();
            if (!path.empty()) {
                strncpy_s(m_manual_rom_path, path.c_str(), sizeof(m_manual_rom_path) - 1);
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancelar", ImVec2(105, 34))) {
            m_show_load_rom_dialog = false;
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
}

void App::render_game_viewport() {
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x, vp->WorkPos.y + m_header_height));
    ImGui::SetNextWindowSize(ImVec2(vp->WorkSize.x, vp->WorkSize.y - m_header_height));
    const auto flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus |
        ImGuiWindowFlags_NoDocking;
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ui::color(ImGuiCol_WindowBg));
    ImGui::Begin("##MainGameStage", nullptr, flags);
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(3);
    auto& settings = tremu::settings::SettingsManager::instance();
    auto& pm = visemu::plugins::PluginManager::instance();
    ImVec2 avail = ImGui::GetContentRegionAvail();
    ImVec2 win_pos = ImGui::GetCursorScreenPos();
    ImDrawList* dl = ImGui::GetWindowDrawList();

    if (m_page == Page::Game && m_core->has_cartridge()) {
        // Fondo limpio oscuro de sala de juego para resaltar la pantalla
        dl->AddRectFilled(win_pos, ImVec2(win_pos.x + avail.x, win_pos.y + avail.y), IM_COL32(14, 16, 20, 255));

        constexpr float gb_w = 160.0f;
        constexpr float gb_h = 144.0f;

        const float scan_height = m_paused ? 58.0f : m_profile.scanning ? 58.0f : 0.0f;
        const float unit = std::clamp((avail.y - scan_height - 190.0f) / 3.0f, 50.0f, 68.0f);
        const bool side_controls = m_profile.show_pad && avail.x >= 970.0f;
        const float shell_controls_h = m_profile.show_pad && !side_controls ? unit * 3.0f + 12.0f : 0.0f;
        avail.y -= scan_height;
        if (side_controls) avail.x -= unit * 6.0f;

        float margin_x = 24.0f;
        float margin_y = 20.0f;
        float max_w = std::max(160.0f, avail.x - margin_x * 2.0f);
        float max_h = std::max(144.0f, avail.y - shell_controls_h - margin_y * 2.0f);

        ImVec2 lcd_size(gb_w, gb_h);
        float scale = 1.0f;

        switch (settings.graphics.scaling_mode) {
            case tremu::settings::ScalingMode::Integer1x:
                scale = 1.0f;
                lcd_size = ImVec2(gb_w * scale, gb_h * scale);
                break;
            case tremu::settings::ScalingMode::Integer2x:
                scale = std::min(2.0f, std::min(max_w / gb_w, max_h / gb_h));
                lcd_size = ImVec2(gb_w * scale, gb_h * scale);
                break;
            case tremu::settings::ScalingMode::Integer3x:
                scale = std::min(3.0f, std::min(max_w / gb_w, max_h / gb_h));
                lcd_size = ImVec2(gb_w * scale, gb_h * scale);
                break;
            case tremu::settings::ScalingMode::Integer4x:
                scale = std::min(4.0f, std::min(max_w / gb_w, max_h / gb_h));
                lcd_size = ImVec2(gb_w * scale, gb_h * scale);
                break;
            case tremu::settings::ScalingMode::Stretch:
                lcd_size = ImVec2(max_w, max_h);
                scale = lcd_size.x / gb_w;
                break;
            case tremu::settings::ScalingMode::Aspect10_9:
            default: {
                scale = std::max(1.0f, std::min(max_w / gb_w, max_h / gb_h));
                lcd_size = ImVec2(std::floor(gb_w * scale), std::floor(gb_h * scale));
                break;
            }
        }

        float total_h = lcd_size.y + shell_controls_h;
        float offset_x = std::max(0.0f, (avail.x - lcd_size.x) * 0.5f);
        float offset_y = std::max(0.0f, (avail.y - total_h) * 0.5f);

        float shake_dx = 0.0f;
        float shake_dy = 0.0f;
        if (pm.get_screen_shake_frames() > 0) {
            float amp = pm.get_screen_shake_amp();
            shake_dx = std::sin(static_cast<float>(m_frame_counter) * 1.9f) * amp;
            shake_dy = std::cos(static_cast<float>(m_frame_counter) * 2.3f) * amp;
            pm.decrement_screen_shake();
        }

        ImVec2 lcd_p0(win_pos.x + offset_x + shake_dx, win_pos.y + offset_y + shake_dy);
        ImVec2 lcd_p1(lcd_p0.x + lcd_size.x, lcd_p0.y + lcd_size.y);

        // Sombra suave y borde fino elegante alrededor de la pantalla del juego
        dl->AddRectFilled(ImVec2(lcd_p0.x - 6.0f, lcd_p0.y - 4.0f),
                          ImVec2(lcd_p1.x + 10.0f, lcd_p1.y + 12.0f),
                          IM_COL32(0, 0, 0, 140), 6.0f);
        dl->AddRectFilled(ImVec2(lcd_p0.x - 3.0f, lcd_p0.y - 3.0f),
                          ImVec2(lcd_p1.x + 3.0f, lcd_p1.y + 3.0f),
                          IM_COL32(28, 32, 40, 255), 4.0f);
        dl->AddRect(ImVec2(lcd_p0.x - 3.0f, lcd_p0.y - 3.0f),
                    ImVec2(lcd_p1.x + 3.0f, lcd_p1.y + 3.0f),
                    IM_COL32(55, 62, 76, 255), 4.0f, 0, 1.5f);

        // Imagen del juego
        ImGui::SetCursorScreenPos(lcd_p0);
        ImGui::Image(static_cast<ImTextureID>(static_cast<uintptr_t>(m_screen_texture)), lcd_size);

        // Telemetria de raton en el viewport para plugins de VisEmu
        ImVec2 mouse_pos = ImGui::GetMousePos();
        bool inside_lcd = (mouse_pos.x >= lcd_p0.x && mouse_pos.x < lcd_p1.x &&
                           mouse_pos.y >= lcd_p0.y && mouse_pos.y < lcd_p1.y);
        float scale_x_inv = (lcd_size.x > 0.0f) ? (gb_w / lcd_size.x) : 1.0f;
        float scale_y_inv = (lcd_size.y > 0.0f) ? (gb_h / lcd_size.y) : 1.0f;
        int gx = inside_lcd ? std::clamp(static_cast<int>((mouse_pos.x - lcd_p0.x) * scale_x_inv), 0, 159) : -1;
        int gy = inside_lcd ? std::clamp(static_cast<int>((mouse_pos.y - lcd_p0.y) * scale_y_inv), 0, 143) : -1;
        pm.update_mouse_viewport(gx, gy,
                                 inside_lcd && ImGui::IsMouseDown(ImGuiMouseButton_Left),
                                 inside_lcd && ImGui::IsMouseDown(ImGuiMouseButton_Right),
                                 inside_lcd);

        if (pm.get_screen_flash_frames() > 0) {
            int max_f = std::max(1, pm.get_screen_flash_max_frames());
            float alpha = static_cast<float>(pm.get_screen_flash_frames()) / static_cast<float>(max_f);
            uint32_t fcol = pm.get_screen_flash_color();
            ImU32 col_u32 = IM_COL32(fcol & 0xFF, (fcol >> 8) & 0xFF, (fcol >> 16) & 0xFF, static_cast<int>(alpha * 180.0f));
            dl->AddRectFilled(lcd_p0, lcd_p1, col_u32);
            pm.decrement_screen_flash();
        }

        // Overlays opcionales de plugins
        float ov_sx = lcd_size.x / gb_w;
        float ov_sy = lcd_size.y / gb_h;
        if (settings.plugins.show_vision_overlay) {
            for (const auto& ov : settings.vision_overlays) {
                ImVec2 p_min(lcd_p0.x + ov.x * ov_sx, lcd_p0.y + ov.y * ov_sy);
                ImVec2 p_max(p_min.x + ov.w * ov_sx, p_min.y + ov.h * ov_sy);
                dl->AddRect(p_min, p_max, ov.color, 0.0f, 0, 2.0f);
                if (!ov.label.empty()) {
                    dl->AddRectFilled(ImVec2(p_min.x, p_min.y - 18.0f),
                                      ImVec2(p_min.x + ImGui::CalcTextSize(ov.label.c_str()).x + 8.0f, p_min.y),
                                      IM_COL32(0, 0, 0, 195));
                    dl->AddText(ImVec2(p_min.x + 4.0f, p_min.y - 17.0f), ov.color, ov.label.c_str());
                }
            }
        }
        for (const auto& r : settings.rect_overlays) {
            ImVec2 p_min(lcd_p0.x + r.x * ov_sx, lcd_p0.y + r.y * ov_sy);
            ImVec2 p_max(p_min.x + r.w * ov_sx, p_min.y + r.h * ov_sy);
            if (r.filled) dl->AddRectFilled(p_min, p_max, r.color, r.rounding);
            else dl->AddRect(p_min, p_max, r.color, r.rounding, 0, std::max(1.0f, r.thickness));
        }
        for (const auto& c : settings.circle_overlays) {
            ImVec2 center(lcd_p0.x + c.cx * ov_sx, lcd_p0.y + c.cy * ov_sy);
            float rad = c.radius * ov_sx;
            if (c.filled) dl->AddCircleFilled(center, rad, c.color);
            else dl->AddCircle(center, rad, c.color, 0, std::max(1.0f, c.thickness));
        }
        for (const auto& l : settings.line_overlays) {
            dl->AddLine(ImVec2(lcd_p0.x + l.x1 * ov_sx, lcd_p0.y + l.y1 * ov_sy),
                        ImVec2(lcd_p0.x + l.x2 * ov_sx, lcd_p0.y + l.y2 * ov_sy),
                        l.color, std::max(1.0f, l.thickness));
        }
        for (const auto& t : settings.triangle_overlays) {
            ImVec2 p1(lcd_p0.x + t.x1 * ov_sx, lcd_p0.y + t.y1 * ov_sy);
            ImVec2 p2(lcd_p0.x + t.x2 * ov_sx, lcd_p0.y + t.y2 * ov_sy);
            ImVec2 p3(lcd_p0.x + t.x3 * ov_sx, lcd_p0.y + t.y3 * ov_sy);
            if (t.filled) dl->AddTriangleFilled(p1, p2, p3, t.color);
            else dl->AddTriangle(p1, p2, p3, t.color, std::max(1.0f, t.thickness));
        }
        for (const auto& tx : settings.text_overlays) {
            ImVec2 tp(lcd_p0.x + tx.x * ov_sx, lcd_p0.y + tx.y * ov_sy);
            dl->AddText(ImVec2(tp.x + 1.0f, tp.y + 1.0f), IM_COL32(0, 0, 0, 220), tx.text.c_str());
            dl->AddText(tp, tx.color, tx.text.c_str());
        }

        // Indicador sutil cuando el juego está en pausa
        if (m_paused) {
            const char* pause_txt = ICON_FA_PAUSE "  En pausa";
            ImVec2 ptsz = ImGui::CalcTextSize(pause_txt);
            ImVec2 badge_p0(lcd_p0.x + (lcd_size.x - ptsz.x - 28.0f) * 0.5f, lcd_p0.y + 14.0f);
            ImVec2 badge_p1(badge_p0.x + ptsz.x + 28.0f, badge_p0.y + ptsz.y + 14.0f);
            dl->AddRectFilled(badge_p0, badge_p1, IM_COL32(15, 18, 24, 215), 8.0f);
            dl->AddRect(badge_p0, badge_p1, IM_COL32(171, 233, 191, 170), 8.0f, 0, 1.0f);
            dl->AddText(ImVec2(badge_p0.x + 14.0f, badge_p0.y + 7.0f), IM_COL32(231, 246, 235, 255), pause_txt);
        }

        if (settings.graphics.show_fps) {
            char fps[32];
            std::snprintf(fps, sizeof(fps), "%.0f FPS", m_current_fps);
            dl->AddText(ImVec2(win_pos.x + 14, win_pos.y + 10), IM_COL32(158, 169, 166, 255), fps);
        }
        if (m_profile.show_pad) {
            const float pad_x = side_controls ? avail.x : (avail.x - 6.0f * unit) * 0.5f;
            const float pad_y = side_controls ? (avail.y - unit * 3.0f) * 0.5f : offset_y + lcd_size.y + 8.0f;
            render_controller(ImVec2(win_pos.x + pad_x, win_pos.y + pad_y), unit);
        }
        if (m_paused) {
            const float bottom = win_pos.y + avail.y + 3;
            const float left = win_pos.x + std::max(12.0f, (vp->WorkSize.x - 480) * 0.5f);
            ImGui::SetCursorScreenPos(ImVec2(left, bottom));
            char slot[32];
            std::snprintf(slot, sizeof(slot), "Ranura %d", m_selected_save_slot + 1);
            ImGui::SetNextItemWidth(124);
            if (ImGui::BeginCombo("##pauseSlot", slot)) {
                for (int i = 0; i < 10; ++i) {
                    char caption[32];
                    std::snprintf(caption, sizeof(caption), "Ranura %d", i + 1);
                    if (ImGui::Selectable(caption, m_selected_save_slot == i)) m_selected_save_slot = i;
                }
                ImGui::EndCombo();
            }
            ImGui::SameLine();
            if (ui::button(ICON_FA_FLOPPY_DISK " Guardar", ImVec2(112, 38))) perform_quick_save(m_selected_save_slot);
            ImGui::SameLine();
            if (ui::button(ICON_FA_UPLOAD " Cargar", ImVec2(105, 38))) perform_quick_load(m_selected_save_slot);
            ImGui::SameLine();
            ImGui::BeginDisabled(pm.get_rewind_snapshots_count() == 0);
            if (ui::button(ICON_FA_BACKWARD "##Rebobinar", ImVec2(42, 38))) {
                std::vector<uint8_t> snap;
                if (pm.pop_rewind_snapshot(snap) && m_core->load_state(snap)) {
                    release_controls();
                    reset_audio_timing();
                    update_screen_texture();
                }
            }
            ImGui::SetItemTooltip("Rebobinar");
            ImGui::EndDisabled();
            ImGui::SameLine();
            if (ui::button(ICON_FA_ROTATE_LEFT "##Reiniciar", ImVec2(42, 38))) m_confirm_reset = true;
            ImGui::SetItemTooltip("Reiniciar partida");
        } else if (m_profile.scanning) {
            ImGui::SetCursorScreenPos(ImVec2(win_pos.x + 12, win_pos.y + avail.y + 4));
            render_scan_bar(vp->WorkSize.x - 24);
        }
    } else {
        pm.update_mouse_viewport(-1, -1, false, false, false);
        const float width = std::min(1120.0f, avail.x - 56.0f);
        ImGui::SetCursorPosX((avail.x - width) * 0.5f);
        ImGui::BeginChild("##content", ImVec2(width, avail.y));
        if (m_reset_scroll) {
            ImGui::SetScrollY(0);
            m_reset_scroll = false;
        }
        ImGui::Dummy(ImVec2(0, 24));
        ImGui::PushFont(m_font_default, 23);
        if (m_page == Page::Aids) render_aids();
        else if (m_page == Page::Create) render_creator();
        else render_library();
        ImGui::PopFont();
        ImGui::Dummy(ImVec2(0, 30));
        ImGui::EndChild();
    }
    ImGui::End();
}

void App::render_debugger_panel() {
    ImGui::Begin("CPU", &m_show_debugger);
    auto& pm = visemu::plugins::PluginManager::instance();
    auto regs = m_core->get_cpu_registers();

    static uint16_t s_disasm_base_addr = 0x0100;

    if (ImGui::Button(m_paused ? ICON_FA_PLAY " Continuar" : ICON_FA_PAUSE " Pausar")) {
        set_paused(!m_paused);
    }
    ImGui::SameLine();
    if (ImGui::Button(ICON_FA_FORWARD_STEP " Step Inst")) {
        set_paused(true);
        m_core->step_instruction();
        regs = m_core->get_cpu_registers();
        if (m_debugger_follow_pc) s_disasm_base_addr = regs.pc;
        update_screen_texture();
    }
    ImGui::SameLine();
    if (ImGui::Button("Step Over")) {
        set_paused(true);
        uint8_t inst_len = 1;
        m_core->disassemble(regs.pc, &inst_len);
        uint8_t op = m_core->read_byte(regs.pc);
        bool is_call_or_rst = (op == 0xCD || op == 0xC4 || op == 0xCC || op == 0xD4 || op == 0xDC ||
                               op == 0xC7 || op == 0xCF || op == 0xD7 || op == 0xDF ||
                               op == 0xE7 || op == 0xEF || op == 0xF7 || op == 0xFF);
        if (is_call_or_rst) {
            uint16_t ret_addr = static_cast<uint16_t>(regs.pc + inst_len);
            m_step_over_temp_bp = static_cast<int>(ret_addr);
            pm.add_breakpoint(ret_addr);
            set_paused(false);
        } else {
            m_core->step_instruction();
            regs = m_core->get_cpu_registers();
            if (m_debugger_follow_pc) s_disasm_base_addr = regs.pc;
            update_screen_texture();
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("Step Frame")) {
        set_paused(true);
        m_core->step_frame();
        regs = m_core->get_cpu_registers();
        if (m_debugger_follow_pc) s_disasm_base_addr = regs.pc;
        update_screen_texture();
    }
    ImGui::SameLine();
    if (ImGui::Button("Ir a PC")) {
        s_disasm_base_addr = regs.pc;
    }
    ImGui::SameLine();
    ImGui::Checkbox("Follow PC", &m_debugger_follow_pc);
    if (m_debugger_follow_pc && m_paused) {
        s_disasm_base_addr = regs.pc;
    }

    ImGui::Separator();

    if (ImGui::BeginTabBar("SM83DebuggerTabs")) {
        if (ImGui::BeginTabItem("Registros y código")) {
            uint16_t af = static_cast<uint16_t>((regs.a << 8) | regs.f);
            uint16_t bc = static_cast<uint16_t>((regs.b << 8) | regs.c);
            uint16_t de = static_cast<uint16_t>((regs.d << 8) | regs.e);
            uint16_t hl = static_cast<uint16_t>((regs.h << 8) | regs.l);

            if (ImGui::BeginTable("SM83RegsTable", 4, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchSame)) {
                ImGui::TableSetupColumn("Par 16-bit");
                ImGui::TableSetupColumn("Valor Hex");
                ImGui::TableSetupColumn("Reg 8-bit");
                ImGui::TableSetupColumn("Estado CPU");
                ImGui::TableHeadersRow();

                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0); ImGui::TextColored(ui::accent(), "AF");
                ImGui::TableSetColumnIndex(1); ImGui::Text("$%04X", af);
                ImGui::TableSetColumnIndex(2); ImGui::Text("A:$%02X  F:$%02X", regs.a, regs.f);
                ImGui::TableSetColumnIndex(3); ImGui::Text("IME: %s", regs.ime ? "ON" : "OFF");

                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0); ImGui::TextColored(ui::accent(), "BC");
                ImGui::TableSetColumnIndex(1); ImGui::Text("$%04X", bc);
                ImGui::TableSetColumnIndex(2); ImGui::Text("B:$%02X  C:$%02X", regs.b, regs.c);
                ImGui::TableSetColumnIndex(3); ImGui::Text("HALT: %s", regs.halted ? "SI" : "NO");

                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0); ImGui::TextColored(ui::accent(), "DE");
                ImGui::TableSetColumnIndex(1); ImGui::Text("$%04X", de);
                ImGui::TableSetColumnIndex(2); ImGui::Text("D:$%02X  E:$%02X", regs.d, regs.e);
                ImGui::TableSetColumnIndex(3); ImGui::Text("ROM Bank: %02u", m_core->get_current_rom_bank());

                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0); ImGui::TextColored(ui::accent(), "HL");
                ImGui::TableSetColumnIndex(1); ImGui::Text("$%04X", hl);
                ImGui::TableSetColumnIndex(2); ImGui::Text("H:$%02X  L:$%02X", regs.h, regs.l);
                ImGui::TableSetColumnIndex(3); ImGui::Text("[HL]: $%02X", m_core->read_byte(hl));

                ImGui::TableNextRow();
                ImGui::TableSetColumnIndex(0); ImGui::TextColored(ImVec4(0.95f, 0.78f, 0.30f, 1.0f), "SP / PC");
                ImGui::TableSetColumnIndex(1); ImGui::Text("SP:$%04X", regs.sp);
                ImGui::TableSetColumnIndex(2); ImGui::TextColored(ImVec4(0.98f, 0.82f, 0.32f, 1.0f), "PC:$%04X", regs.pc);
                ImGui::TableSetColumnIndex(3); ImGui::Text("Ciclos: %llu", static_cast<unsigned long long>(m_core->get_total_cycles()));

                ImGui::EndTable();
            }

            ImGui::Text("Flags ALU:");
            ImGui::SameLine();
            auto flag_btn = [&](const char* name, const char* key, bool state) {
                if (state) {
                    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.25f, 0.68f, 0.35f, 1.0f));
                }
                if (ImGui::SmallButton(name)) {
                    m_core->set_cpu_flag(key, !state);
                }
                if (state) {
                    ImGui::PopStyleColor();
                }
                ImGui::SameLine();
            };
            flag_btn(regs.flag_z ? "Z:1" : "Z:0", "Z", regs.flag_z);
            flag_btn(regs.flag_n ? "N:1" : "N:0", "N", regs.flag_n);
            flag_btn(regs.flag_h ? "H:1" : "H:0", "H", regs.flag_h);
            flag_btn(regs.flag_c ? "C:1" : "C:0", "C", regs.flag_c);

            static int reg_idx = 0;
            static constexpr const char* kRegNames[] = {"PC", "SP", "AF", "BC", "DE", "HL", "A", "B", "C", "D", "E", "H", "L"};
            ImGui::SetNextItemWidth(68.0f);
            ImGui::Combo("##reg_sel", &reg_idx, kRegNames, IM_ARRAYSIZE(kRegNames));
            ImGui::SameLine();
            ImGui::SetNextItemWidth(62.0f);
            ImGui::InputText("##reg_hex", m_disasm_goto_buf, sizeof(m_disasm_goto_buf), ImGuiInputTextFlags_CharsHexadecimal | ImGuiInputTextFlags_CharsUppercase);
            ImGui::SameLine();
            if (ImGui::SmallButton("Escribir Reg")) {
                uint16_t val = static_cast<uint16_t>(std::strtoul(m_disasm_goto_buf, nullptr, 16));
                m_core->set_cpu_register(kRegNames[reg_idx], val);
            }

            ImGui::Spacing();

            float avail_h = std::max(180.0f, ImGui::GetContentRegionAvail().y - 4.0f);
            float avail_w = ImGui::GetContentRegionAvail().x;

            if (ImGui::BeginTable("DisasmTable", 4,
                                  ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_SizingStretchProp,
                                  ImVec2(avail_w * 0.70f, avail_h))) {
                ImGui::TableSetupScrollFreeze(0, 1);
                ImGui::TableSetupColumn("BP", ImGuiTableColumnFlags_WidthFixed, 34.0f);
                ImGui::TableSetupColumn("Dir", ImGuiTableColumnFlags_WidthFixed, 56.0f);
                ImGui::TableSetupColumn("Bytes", ImGuiTableColumnFlags_WidthFixed, 76.0f);
                ImGui::TableSetupColumn("Instruccion SM83 / Simbolo", ImGuiTableColumnFlags_WidthStretch);
                ImGui::TableHeadersRow();

                uint16_t cur = m_debugger_follow_pc ? regs.pc : s_disasm_base_addr;
                for (int row = 0; row < 28; ++row) {
                    uint8_t inst_len = 1;
                    std::string mnem = m_core->disassemble(cur, &inst_len);
                    if (inst_len == 0) inst_len = 1;

                    bool is_pc = (cur == regs.pc);
                    bool has_bp = pm.check_breakpoint(cur);

                    ImGui::PushID(static_cast<int>(cur));
                    ImGui::TableNextRow();
                    if (is_pc) {
                        ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0, IM_COL32(55, 95, 45, 160));
                    } else if (has_bp) {
                        ImGui::TableSetBgColor(ImGuiTableBgTarget_RowBg0, IM_COL32(120, 32, 32, 140));
                    }

                    ImGui::TableSetColumnIndex(0);
                    if (has_bp) {
                        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.85f, 0.20f, 0.20f, 1.0f));
                    }
                    if (ImGui::SmallButton(has_bp ? "●" : "·")) {
                        if (has_bp) pm.remove_breakpoint(cur);
                        else pm.add_breakpoint(cur);
                    }
                    if (has_bp) {
                        ImGui::PopStyleColor();
                    }

                    ImGui::TableSetColumnIndex(1);
                    ImGui::Text(is_pc ? ">%04X" : "$%04X", cur);

                    ImGui::TableSetColumnIndex(2);
                    char bytes_str[16];
                    if (inst_len == 1) {
                        std::snprintf(bytes_str, sizeof(bytes_str), "%02X", m_core->read_byte(cur));
                    } else if (inst_len == 2) {
                        std::snprintf(bytes_str, sizeof(bytes_str), "%02X %02X",
                                      m_core->read_byte(cur), m_core->read_byte(static_cast<uint16_t>(cur + 1)));
                    } else {
                        std::snprintf(bytes_str, sizeof(bytes_str), "%02X %02X %02X",
                                      m_core->read_byte(cur),
                                      m_core->read_byte(static_cast<uint16_t>(cur + 1)),
                                      m_core->read_byte(static_cast<uint16_t>(cur + 2)));
                    }
                    ImGui::TextDisabled("%s", bytes_str);

                    ImGui::TableSetColumnIndex(3);
                    std::string sym = pm.get_symbol(cur);
                    if (!sym.empty()) {
                        ImGui::TextColored(ImVec4(0.45f, 0.85f, 0.95f, 1.0f), "[%s] ", sym.c_str());
                        ImGui::SameLine(0.0f, 2.0f);
                    }
                    ImGui::TextUnformatted(mnem.c_str());

                    ImGui::PopID();
                    cur = static_cast<uint16_t>(cur + inst_len);
                }
                ImGui::EndTable();
            }

            ImGui::SameLine();

            if (ImGui::BeginTable("StackViewTable", 2,
                                  ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY,
                                  ImVec2(0.0f, avail_h))) {
                ImGui::TableSetupScrollFreeze(0, 1);
                ImGui::TableSetupColumn("Pila (SP)");
                ImGui::TableSetupColumn("Palabra 16b");
                ImGui::TableHeadersRow();

                for (int s = 0; s < 14; ++s) {
                    uint16_t stack_addr = static_cast<uint16_t>(regs.sp + s * 2);
                    uint16_t stack_val = m_core->read_word(stack_addr);
                    ImGui::TableNextRow();
                    ImGui::TableSetColumnIndex(0);
                    ImGui::Text("$%04X", stack_addr);
                    ImGui::TableSetColumnIndex(1);
                    ImGui::TextColored(s == 0 ? ImVec4(0.95f, 0.82f, 0.30f, 1.0f) : ImVec4(0.82f, 0.85f, 0.88f, 1.0f),
                                       "$%04X", stack_val);
                }
                ImGui::EndTable();
            }

            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("Entradas/salidas")) {
            ImGui::Text("Disparo Manual de Interrupciones Hardware (IF $FF0F):");
            static constexpr const char* kIrqNames[5] = {"VBlank (Bit 0)", "LCD STAT (Bit 1)", "Timer (Bit 2)", "Serial (Bit 3)", "Joypad (Bit 4)"};
            for (int bit = 0; bit < 5; ++bit) {
                if (bit > 0) ImGui::SameLine();
                if (ImGui::SmallButton(kIrqNames[bit])) {
                    m_core->request_interrupt(static_cast<uint8_t>(bit));
                }
            }
            ImGui::Separator();

            struct IoRegDesc {
                uint16_t addr;
                const char* name;
                const char* desc;
            };
            static constexpr IoRegDesc kIoRegs[] = {
                {0xFF00, "P1 / JOYP", "Matriz de Botones y Cruceta"},
                {0xFF01, "SB", "Dato de Transferencia Serie"},
                {0xFF02, "SC", "Control de Puerto Serie"},
                {0xFF04, "DIV", "Divisor de Reloj (16384 Hz)"},
                {0xFF05, "TIMA", "Contador de Temporizador"},
                {0xFF06, "TMA", "Modulo de Recarga de Timer"},
                {0xFF07, "TAC", "Control de Timer (Enable / Freq)"},
                {0xFF0F, "IF", "Banderas de Peticion de Interrupcion"},
                {0xFF40, "LCDC", "Control Maestro de PPU / LCD"},
                {0xFF41, "STAT", "Estado de LCD y Coincidencia LYC"},
                {0xFF42, "SCY", "Scroll Vertical de Fondo (BG)"},
                {0xFF43, "SCX", "Scroll Horizontal de Fondo (BG)"},
                {0xFF44, "LY", "Scanline Actual de PPU (0-153)"},
                {0xFF45, "LYC", "Comparacion de Scanline LYC"},
                {0xFF47, "BGP", "Paleta de Tonos de Fondo (BG)"},
                {0xFF48, "OBP0", "Paleta de Sprites OBJ 0"},
                {0xFF49, "OBP1", "Paleta de Sprites OBJ 1"},
                {0xFF4A, "WY", "Posicion Y de Ventana (Window)"},
                {0xFF4B, "WX", "Posicion X de Ventana (Window + 7)"},
                {0xFFFF, "IE", "Mascara de Interrupciones Habilitadas"}
            };

            if (ImGui::BeginTable("HardwareIoTable", 4,
                                  ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY)) {
                ImGui::TableSetupScrollFreeze(0, 1);
                ImGui::TableSetupColumn("Dir", ImGuiTableColumnFlags_WidthFixed, 58.0f);
                ImGui::TableSetupColumn("Registro", ImGuiTableColumnFlags_WidthFixed, 86.0f);
                ImGui::TableSetupColumn("Hex / Binario", ImGuiTableColumnFlags_WidthFixed, 138.0f);
                ImGui::TableSetupColumn("Funcion Hardware", ImGuiTableColumnFlags_WidthStretch);
                ImGui::TableHeadersRow();

                for (const auto& io : kIoRegs) {
                    uint8_t val = m_core->read_byte(io.addr);
                    char bin_str[10];
                    for (int b = 7; b >= 0; --b) {
                        bin_str[7 - b] = ((val >> b) & 1) ? '1' : '0';
                    }
                    bin_str[8] = '\0';

                    ImGui::TableNextRow();
                    ImGui::TableSetColumnIndex(0);
                    ImGui::Text("$%04X", io.addr);
                    ImGui::TableSetColumnIndex(1);
                    ImGui::TextColored(ui::accent(), "%s", io.name);
                    ImGui::TableSetColumnIndex(2);
                    ImGui::Text("$%02X  (%s)", val, bin_str);
                    ImGui::TableSetColumnIndex(3);
                    ImGui::TextDisabled("%s", io.desc);
                }
                ImGui::EndTable();
            }
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("Puntos y símbolos")) {
            ImGui::SetNextItemWidth(76.0f);
            ImGui::InputText("Direccion PC (Hex)##bp", m_bp_input_buf, sizeof(m_bp_input_buf),
                             ImGuiInputTextFlags_CharsHexadecimal | ImGuiInputTextFlags_CharsUppercase);
            ImGui::SameLine();
            if (ImGui::Button("Anadir Breakpoint")) {
                uint16_t addr = static_cast<uint16_t>(std::strtoul(m_bp_input_buf, nullptr, 16));
                pm.add_breakpoint(addr);
            }
            ImGui::SameLine();
            if (ImGui::Button("Limpiar BPs")) {
                pm.clear_breakpoints();
            }

            auto bps = pm.get_breakpoints();
            ImGui::Text("Breakpoints Activos (%zu):", bps.size());
            for (uint16_t bp : bps) {
                ImGui::PushID(static_cast<int>(bp));
                ImGui::BulletText("PC == $%04X (%s)", bp, m_core->disassemble(bp).c_str());
                ImGui::SameLine();
                if (ImGui::SmallButton("Quitar")) {
                    pm.remove_breakpoint(bp);
                }
                ImGui::PopID();
            }

            ImGui::Separator();
            ImGui::SetNextItemWidth(76.0f);
            ImGui::InputText("Dir Simbolo##sym_a", m_sym_addr_buf, sizeof(m_sym_addr_buf),
                             ImGuiInputTextFlags_CharsHexadecimal | ImGuiInputTextFlags_CharsUppercase);
            ImGui::SameLine();
            ImGui::SetNextItemWidth(130.0f);
            ImGui::InputText("Etiqueta##sym_n", m_sym_name_buf, sizeof(m_sym_name_buf));
            ImGui::SameLine();
            if (ImGui::Button("Registrar Simbolo")) {
                uint16_t addr = static_cast<uint16_t>(std::strtoul(m_sym_addr_buf, nullptr, 16));
                pm.add_symbol(addr, m_sym_name_buf);
            }

            ImGui::Separator();
            ImGui::SetNextItemWidth(76.0f);
            ImGui::InputText("Direccion RAM (Hex)##wp", m_wp_input_buf, sizeof(m_wp_input_buf),
                             ImGuiInputTextFlags_CharsHexadecimal | ImGuiInputTextFlags_CharsUppercase);
            ImGui::SameLine();
            ImGui::Checkbox("Lectura", &m_wp_on_read);
            ImGui::SameLine();
            ImGui::Checkbox("Escritura", &m_wp_on_write);
            ImGui::SameLine();
            if (ImGui::Button("Vigilar Direccion")) {
                uint16_t addr = static_cast<uint16_t>(std::strtoul(m_wp_input_buf, nullptr, 16));
                pm.add_watchpoint(addr, m_wp_on_read, m_wp_on_write);
            }
            ImGui::SameLine();
            if (ImGui::Button("Limpiar Watchpoints")) {
                pm.clear_watchpoints();
            }

            auto hits = pm.get_watchpoint_hits();
            if (ImGui::BeginTable("WatchpointHitsTable", 4,
                                  ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY,
                                  ImVec2(0.0f, 150.0f))) {
                ImGui::TableSetupScrollFreeze(0, 1);
                ImGui::TableSetupColumn("Acceso");
                ImGui::TableSetupColumn("Direccion");
                ImGui::TableSetupColumn("Valor");
                ImGui::TableSetupColumn("Origen PC");
                ImGui::TableHeadersRow();
                for (const auto& h : hits) {
                    ImGui::TableNextRow();
                    ImGui::TableSetColumnIndex(0);
                    ImGui::TextColored(h.is_write ? ImVec4(0.95f, 0.45f, 0.35f, 1.0f) : ImVec4(0.45f, 0.85f, 0.95f, 1.0f),
                                       h.is_write ? "WRITE" : "READ");
                    ImGui::TableSetColumnIndex(1); ImGui::Text("$%04X", h.address);
                    ImGui::TableSetColumnIndex(2); ImGui::Text("$%02X", h.value);
                    ImGui::TableSetColumnIndex(3); ImGui::Text("$%04X", h.pc);
                }
                ImGui::EndTable();
            }

            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("Perfilador")) {
            bool active = pm.is_profiler_active();
            if (ImGui::Button(active ? ICON_FA_STOP " Detener Profiler" : ICON_FA_PLAY " Iniciar Muestreo PC")) {
                if (active) pm.stop_profiler();
                else pm.start_profiler();
            }
            ImGui::SameLine();
            if (ImGui::Button("Reiniciar Contadores")) {
                pm.reset_profiler();
            }

            auto hotspots = pm.get_profiler_hotspots(25);
            uint64_t total_samples = 0;
            for (const auto& kv : hotspots) total_samples += kv.second;

            if (ImGui::BeginTable("HotspotsTable", 4,
                                  ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY)) {
                ImGui::TableSetupScrollFreeze(0, 1);
                ImGui::TableSetupColumn("Direccion PC", ImGuiTableColumnFlags_WidthFixed, 86.0f);
                ImGui::TableSetupColumn("Ejecuciones", ImGuiTableColumnFlags_WidthFixed, 95.0f);
                ImGui::TableSetupColumn("Carga Relativa", ImGuiTableColumnFlags_WidthFixed, 130.0f);
                ImGui::TableSetupColumn("Instruccion SM83", ImGuiTableColumnFlags_WidthStretch);
                ImGui::TableHeadersRow();

                for (const auto& [addr, count] : hotspots) {
                    float ratio = (total_samples > 0) ? static_cast<float>(count) / static_cast<float>(total_samples) : 0.0f;
                    ImGui::TableNextRow();
                    ImGui::TableSetColumnIndex(0);
                    ImGui::Text("$%04X", addr);
                    ImGui::TableSetColumnIndex(1);
                    ImGui::Text("%llu", static_cast<unsigned long long>(count));
                    ImGui::TableSetColumnIndex(2);
                    char pct[32];
                    std::snprintf(pct, sizeof(pct), "%.1f%%", ratio * 100.0f);
                    ImGui::ProgressBar(ratio, ImVec2(-1.0f, 16.0f), pct);
                    ImGui::TableSetColumnIndex(3);
                    ImGui::TextUnformatted(m_core->disassemble(addr).c_str());
                }
                ImGui::EndTable();
            }
            ImGui::EndTabItem();
        }

        ImGui::EndTabBar();
    }

    ImGui::End();
}

static tremu::core::IEmulatorCore* s_hex_editor_core = nullptr;

static ImU8 hex_bus_read(const ImU8* /*data*/, size_t off, void* /*user_data*/) {
    if (!s_hex_editor_core) return 0;
    return s_hex_editor_core->read_byte(static_cast<uint16_t>(off & 0xFFFF));
}

static void hex_bus_write(ImU8* /*data*/, size_t off, ImU8 d, void* /*user_data*/) {
    if (!s_hex_editor_core) return;
    s_hex_editor_core->write_byte(static_cast<uint16_t>(off & 0xFFFF), static_cast<uint8_t>(d));
}

void App::render_memory_viewer_panel() {
    ImGui::Begin("Memoria", &m_show_memory_viewer);

    static MemoryEditor mem_edit;
    static int region = 0;
    static constexpr const char* kRegions[] = {
        "Bus completo · 64 KB",
        "VRAM · 8 KB",
        "WRAM · 8 KB",
        "OAM · 160 B",
        "HRAM · 127 B"
    };

    ImGui::SetNextItemWidth(420.0f);
    ImGui::Combo("Región", &region, kRegions, IM_ARRAYSIZE(kRegions));
    ImGui::Separator();

    s_hex_editor_core = m_core.get();

    if (region == 0) {
        static uint8_t dummy_bus_byte = 0;
        mem_edit.ReadOnly = false;
        mem_edit.ReadFn = hex_bus_read;
        mem_edit.WriteFn = hex_bus_write;
        mem_edit.DrawContents(&dummy_bus_byte, 0x10000, 0x0000);
    } else {
        mem_edit.ReadOnly = true;
        mem_edit.ReadFn = nullptr;
        mem_edit.WriteFn = nullptr;
        std::span<const uint8_t> span_data;
        size_t base_addr = 0;
        if (region == 1) { span_data = m_core->get_vram(); base_addr = 0x8000; }
        else if (region == 2) { span_data = m_core->get_wram(); base_addr = 0xC000; }
        else if (region == 3) { span_data = m_core->get_oam();  base_addr = 0xFE00; }
        else if (region == 4) { span_data = m_core->get_hram(); base_addr = 0xFF80; }

        if (!span_data.empty()) {
            mem_edit.DrawContents(const_cast<uint8_t*>(span_data.data()), span_data.size(), base_addr);
        }
    }

    ImGui::End();
}

void App::render_python_plugins_panel() {
    ImGui::SetNextWindowSize(ImVec2(740, 530), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("Python", &m_show_python_plugins)) { ImGui::End(); return; }
    auto& pm = visemu::plugins::PluginManager::instance();
    const bool running = pm.is_script_running();
    ImGui::SetNextItemWidth(std::max(130.0f, ImGui::GetContentRegionAvail().x - 202));
    ImGui::InputTextWithHint("##script", "Ruta del script .py", m_python_script_path, sizeof(m_python_script_path));
    ImGui::SameLine();
    if (ui::button(ICON_FA_PLAY " Ejecutar", ImVec2(112, 36), true)) pm.run_script_file(m_python_script_path);
    ImGui::SameLine();
    if (ui::button(ICON_FA_STOP "##Detener", ImVec2(42, 36))) pm.stop_script();
    ImGui::SetItemTooltip("Detener script");
    if (running) ImGui::TextColored(ui::accent(), "%s", pm.get_current_script().c_str());
    ui::section("Editor");
    ImGui::PushFont(m_font_mono, 19);
    ImGui::InputTextMultiline("##py_code_editor", m_python_code_buffer, sizeof(m_python_code_buffer),
                              ImVec2(-1, std::max(100.0f, ImGui::GetContentRegionAvail().y * 0.45f)));
    ImGui::PopFont();
    if (ui::button(ICON_FA_PLAY " Ejecutar código", ImVec2(156, 37), true)) pm.run_code_string(m_python_code_buffer);
    ImGui::SameLine();
    if (ui::button("Limpiar registro", ImVec2(142, 37), false, true)) pm.clear_logs();
    ui::section("Registro");
    const auto logs = pm.get_logs();
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ui::color(ImGuiCol_PopupBg));
    ImGui::BeginChild("PythonLogScroll", ImVec2(0, 0));
    ImGui::PushFont(m_font_mono, 18);
    for (const auto& line : logs) ImGui::TextUnformatted(line.c_str());
    ImGui::PopFont();
    ImGui::EndChild();
    ImGui::PopStyleColor();
    ImGui::End();
}

void App::render_tile_sprite_inspector() {
    ImGui::Begin("Vídeo", &m_show_tile_viewer);
    auto& pm = visemu::plugins::PluginManager::instance();

    bool bg_vis = m_core->is_layer_visible("bg");
    bool win_vis = m_core->is_layer_visible("window");
    bool obj_vis = m_core->is_layer_visible("sprites");

    ImGui::TextColored(ui::accent(), "Capas");
    ImGui::SameLine();
    if (ImGui::Checkbox("Fondo (BG)", &bg_vis)) {
        m_core->set_layer_visible("bg", bg_vis);
        update_screen_texture();
    }
    ImGui::SameLine();
    if (ImGui::Checkbox("Ventana (WIN)", &win_vis)) {
        m_core->set_layer_visible("window", win_vis);
        update_screen_texture();
    }
    ImGui::SameLine();
    if (ImGui::Checkbox("Sprites (OBJ)", &obj_vis)) {
        m_core->set_layer_visible("sprites", obj_vis);
        update_screen_texture();
    }

    uint8_t lcdc = m_core->read_byte(0xFF40);
    uint8_t scy  = m_core->read_byte(0xFF42);
    uint8_t scx  = m_core->read_byte(0xFF43);
    uint8_t wy   = m_core->read_byte(0xFF4A);
    uint8_t wx   = m_core->read_byte(0xFF4B);
    ImGui::SameLine(0.0f, 18.0f);
    ImGui::TextDisabled("LCDC:$%02X | SCX:%u SCY:%u | WX:%u WY:%u", lcdc, scx, scy, wx, wy);
    ImGui::Separator();

    auto pal_colors = m_core->get_current_palette_colors();
    auto to_imcol = [&](uint8_t shade) -> ImU32 {
        uint32_t c = pal_colors[shade & 3];
        uint8_t r = static_cast<uint8_t>((c >> 24) & 0xFF);
        uint8_t g = static_cast<uint8_t>((c >> 16) & 0xFF);
        uint8_t b = static_cast<uint8_t>((c >> 8) & 0xFF);
        return IM_COL32(r, g, b, 255);
    };

    static int s_selected_tile_idx = 0;
    static int s_tile_paint_color = 3;
    static int s_bg_map_select = 0;

    auto vram = m_core->get_vram();

    if (ImGui::BeginTabBar("VramStudioTabs")) {
        if (ImGui::BeginTabItem("Mosaicos")) {
            ImGui::BeginChild("TileAtlasPane", ImVec2(284.0f, 0.0f), true);
            ImGui::Text("Banco VRAM ($8000-$97FF):");
            ImDrawList* dl = ImGui::GetWindowDrawList();
            ImVec2 grid_origin = ImGui::GetCursorScreenPos();
            constexpr float kPixelSz = 2.0f;
            constexpr float kTileSz = 8.0f * kPixelSz;
            constexpr float kCellPitch = kTileSz + 1.0f;

            ImGui::InvisibleButton("TileAtlasHitbox", ImVec2(16.0f * kCellPitch, 24.0f * kCellPitch));
            if (ImGui::IsItemClicked(ImGuiMouseButton_Left)) {
                ImVec2 mp = ImGui::GetIO().MousePos;
                int tx = static_cast<int>((mp.x - grid_origin.x) / kCellPitch);
                int ty = static_cast<int>((mp.y - grid_origin.y) / kCellPitch);
                if (tx >= 0 && tx < 16 && ty >= 0 && ty < 24) {
                    s_selected_tile_idx = ty * 16 + tx;
                }
            }

            if (vram.size() >= 0x1800) {
                for (int tid = 0; tid < 384; ++tid) {
                    int gx = tid % 16;
                    int gy = tid / 16;
                    float x0 = grid_origin.x + gx * kCellPitch;
                    float y0 = grid_origin.y + gy * kCellPitch;
                    size_t base = static_cast<size_t>(tid) * 16;

                    for (int py = 0; py < 8; ++py) {
                        uint8_t lo = vram[base + py * 2];
                        uint8_t hi = vram[base + py * 2 + 1];
                        for (int px = 0; px < 8; ++px) {
                            int bit = 7 - px;
                            uint8_t shade = static_cast<uint8_t>(((lo >> bit) & 1) | (((hi >> bit) & 1) << 1));
                            dl->AddRectFilled(
                                ImVec2(x0 + px * kPixelSz, y0 + py * kPixelSz),
                                ImVec2(x0 + (px + 1) * kPixelSz, y0 + (py + 1) * kPixelSz),
                                to_imcol(shade));
                        }
                    }

                    if (tid == s_selected_tile_idx) {
                        dl->AddRect(ImVec2(x0 - 1.0f, y0 - 1.0f),
                                    ImVec2(x0 + kTileSz + 1.0f, y0 + kTileSz + 1.0f),
                                    IM_COL32(255, 215, 40, 255), 0.0f, 0, 2.0f);
                    }
                }
            }
            ImGui::EndChild();

            ImGui::SameLine();

            ImGui::BeginChild("TilePixelEditorPane", ImVec2(0.0f, 0.0f), true);
            uint16_t tile_addr = static_cast<uint16_t>(0x8000 + s_selected_tile_idx * 16);
            ImGui::TextColored(ui::accent(),
                               "EDITOR INTERACTIVO 2BPP — Tile #%d ($%04X)",
                               s_selected_tile_idx, tile_addr);
            ImGui::TextDisabled("Editor 8×8");

            ImGui::Text("Pincel de Tono DMG:");
            for (int c = 0; c < 4; ++c) {
                ImGui::SameLine();
                ImGui::PushID(c);
                uint32_t col_rgba = pal_colors[c];
                ImVec4 btn_col(
                    static_cast<float>((col_rgba >> 24) & 0xFF) / 255.0f,
                    static_cast<float>((col_rgba >> 16) & 0xFF) / 255.0f,
                    static_cast<float>((col_rgba >> 8) & 0xFF) / 255.0f,
                    1.0f);
                ImGui::PushStyleColor(ImGuiCol_Button, btn_col);
                char lbl[16];
                std::snprintf(lbl, sizeof(lbl), s_tile_paint_color == c ? "[Tono %d]" : " Tono %d ", c);
                if (ImGui::Button(lbl, ImVec2(68.0f, 24.0f))) {
                    s_tile_paint_color = c;
                }
                ImGui::PopStyleColor();
                ImGui::PopID();
            }

            ImGui::Spacing();
            ImDrawList* ed_dl = ImGui::GetWindowDrawList();
            ImVec2 canvas_p0 = ImGui::GetCursorScreenPos();
            constexpr float kZoomPx = 22.0f;
            ImGui::InvisibleButton("TileEditorCanvas", ImVec2(8.0f * kZoomPx, 8.0f * kZoomPx));
            bool painting = ImGui::IsItemActive() && ImGui::IsMouseDown(ImGuiMouseButton_Left);
            if (painting) {
                ImVec2 mp = ImGui::GetIO().MousePos;
                int px = static_cast<int>((mp.x - canvas_p0.x) / kZoomPx);
                int py = static_cast<int>((mp.y - canvas_p0.y) / kZoomPx);
                if (px >= 0 && px < 8 && py >= 0 && py < 8) {
                    uint16_t row_addr = static_cast<uint16_t>(tile_addr + py * 2);
                    uint8_t lo = m_core->read_byte(row_addr);
                    uint8_t hi = m_core->read_byte(static_cast<uint16_t>(row_addr + 1));
                    int bit = 7 - px;
                    uint8_t mask = static_cast<uint8_t>(~(1u << bit));
                    lo = static_cast<uint8_t>((lo & mask) | (((s_tile_paint_color & 1) ? 1u : 0u) << bit));
                    hi = static_cast<uint8_t>((hi & mask) | (((s_tile_paint_color & 2) ? 1u : 0u) << bit));
                    m_core->write_byte(row_addr, lo);
                    m_core->write_byte(static_cast<uint16_t>(row_addr + 1), hi);
                    update_screen_texture();
                }
            }

            for (int py = 0; py < 8; ++py) {
                uint8_t lo = m_core->read_byte(static_cast<uint16_t>(tile_addr + py * 2));
                uint8_t hi = m_core->read_byte(static_cast<uint16_t>(tile_addr + py * 2 + 1));
                for (int px = 0; px < 8; ++px) {
                    int bit = 7 - px;
                    uint8_t shade = static_cast<uint8_t>(((lo >> bit) & 1) | (((hi >> bit) & 1) << 1));
                    ImVec2 a(canvas_p0.x + px * kZoomPx, canvas_p0.y + py * kZoomPx);
                    ImVec2 b(a.x + kZoomPx, a.y + kZoomPx);
                    ed_dl->AddRectFilled(a, b, to_imcol(shade));
                    ed_dl->AddRect(a, b, IM_COL32(45, 55, 45, 160));
                }
            }

            ImGui::Spacing();
            if (ImGui::Button("Invertir Tonos")) {
                for (int py = 0; py < 8; ++py) {
                    uint16_t row_addr = static_cast<uint16_t>(tile_addr + py * 2);
                    m_core->write_byte(row_addr, static_cast<uint8_t>(~m_core->read_byte(row_addr)));
                    m_core->write_byte(static_cast<uint16_t>(row_addr + 1),
                                       static_cast<uint8_t>(~m_core->read_byte(static_cast<uint16_t>(row_addr + 1))));
                }
                update_screen_texture();
            }
            ImGui::SameLine();
            if (ImGui::Button("Limpiar Tile")) {
                std::vector<uint8_t> zeros(16, 0);
                pm.set_vram_tile(s_selected_tile_idx, zeros);
                update_screen_texture();
            }
            ImGui::EndChild();
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("Mapa")) {
            ImGui::RadioButton("Mapa 0 ($9800-$9BFF)", &s_bg_map_select, 0);
            ImGui::SameLine();
            ImGui::RadioButton("Mapa 1 ($9C00-$9FFF)", &s_bg_map_select, 1);
            ImGui::SameLine(0.0f, 16.0f);
            bool unsigned_mode = (lcdc & 0x10) != 0;
            ImGui::TextDisabled("Modo Direccionamiento LCDC.4: %s", unsigned_mode ? "$8000 (Unsigned 0..255)" : "$8800 (Signed -128..127)");

            ImDrawList* mdl = ImGui::GetWindowDrawList();
            ImVec2 map_p0 = ImGui::GetCursorScreenPos();
            constexpr float kMapPx = 1.5f;
            constexpr float kMapTileSz = 8.0f * kMapPx;
            constexpr float kFullMapSz = 32.0f * kMapTileSz;

            ImGui::InvisibleButton("BgMapCanvas", ImVec2(kFullMapSz, kFullMapSz));
            uint16_t map_base = (s_bg_map_select == 0) ? 0x1800 : 0x1C00;

            if (vram.size() >= 0x2000) {
                for (int ty = 0; ty < 32; ++ty) {
                    for (int tx = 0; tx < 32; ++tx) {
                        uint8_t raw_id = vram[map_base + ty * 32 + tx];
                        int actual_tile = unsigned_mode
                            ? static_cast<int>(raw_id)
                            : (256 + static_cast<int>(static_cast<int8_t>(raw_id)));
                        size_t t_off = static_cast<size_t>(actual_tile) * 16;

                        float x0 = map_p0.x + tx * kMapTileSz;
                        float y0 = map_p0.y + ty * kMapTileSz;

                        for (int py = 0; py < 8; ++py) {
                            uint8_t lo = vram[t_off + py * 2];
                            uint8_t hi = vram[t_off + py * 2 + 1];
                            for (int px = 0; px < 8; ++px) {
                                int bit = 7 - px;
                                uint8_t shade = static_cast<uint8_t>(((lo >> bit) & 1) | (((hi >> bit) & 1) << 1));
                                mdl->AddRectFilled(
                                    ImVec2(x0 + px * kMapPx, y0 + py * kMapPx),
                                    ImVec2(x0 + (px + 1) * kMapPx, y0 + (py + 1) * kMapPx),
                                    to_imcol(shade));
                            }
                        }
                    }
                }

                // Recuadro del viewport de cámara SCX / SCY (160x144 sobre 256x256)
                float vx = map_p0.x + scx * kMapPx;
                float vy = map_p0.y + scy * kMapPx;
                float vw = std::min(160.0f, static_cast<float>(256 - scx)) * kMapPx;
                float vh = std::min(144.0f, static_cast<float>(256 - scy)) * kMapPx;
                mdl->AddRect(ImVec2(vx, vy), ImVec2(vx + vw, vy + vh), IM_COL32(255, 70, 70, 235), 0.0f, 0, 2.0f);

                if (ImGui::IsItemHovered()) {
                    ImVec2 mp = ImGui::GetIO().MousePos;
                    int htx = std::clamp(static_cast<int>((mp.x - map_p0.x) / kMapTileSz), 0, 31);
                    int hty = std::clamp(static_cast<int>((mp.y - map_p0.y) / kMapTileSz), 0, 31);
                    uint16_t cell_addr = static_cast<uint16_t>(0x8000 + map_base + hty * 32 + htx);
                    uint8_t tid = vram[map_base + hty * 32 + htx];
                    ImGui::SetTooltip("Celda (%d, %d)\nDireccion VRAM: $%04X\nTile ID: $%02X (%u)",
                                      htx, hty, cell_addr, tid, tid);
                }
            }
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("Sprites")) {
            auto oam = m_core->get_oam();
            if (ImGui::BeginTable("OamSpritesTable", 7,
                                  ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY)) {
                ImGui::TableSetupScrollFreeze(0, 1);
                ImGui::TableSetupColumn("ID", ImGuiTableColumnFlags_WidthFixed, 36.0f);
                ImGui::TableSetupColumn("Vista", ImGuiTableColumnFlags_WidthFixed, 34.0f);
                ImGui::TableSetupColumn("Pos X", ImGuiTableColumnFlags_WidthFixed, 64.0f);
                ImGui::TableSetupColumn("Pos Y", ImGuiTableColumnFlags_WidthFixed, 64.0f);
                ImGui::TableSetupColumn("Tile", ImGuiTableColumnFlags_WidthFixed, 56.0f);
                ImGui::TableSetupColumn("Atributos Hardware", ImGuiTableColumnFlags_WidthStretch);
                ImGui::TableSetupColumn("Accion", ImGuiTableColumnFlags_WidthFixed, 68.0f);
                ImGui::TableHeadersRow();

                for (size_t i = 0; i < 40 && (i * 4 + 3) < oam.size(); ++i) {
                    uint8_t sy = oam[i * 4 + 0];
                    uint8_t sx = oam[i * 4 + 1];
                    uint8_t st = oam[i * 4 + 2];
                    uint8_t sf = oam[i * 4 + 3];

                    ImGui::PushID(static_cast<int>(i));
                    ImGui::TableNextRow();

                    ImGui::TableSetColumnIndex(0);
                    ImGui::Text("#%02zu", i);

                    ImGui::TableSetColumnIndex(1);
                    ImVec2 sp_pos = ImGui::GetCursorScreenPos();
                    ImDrawList* sdl = ImGui::GetWindowDrawList();
                    ImGui::Dummy(ImVec2(18.0f, 18.0f));
                    if (vram.size() >= static_cast<size_t>((st + 1) * 16)) {
                        size_t base = static_cast<size_t>(st) * 16;
                        for (int py = 0; py < 8; ++py) {
                            uint8_t lo = vram[base + py * 2];
                            uint8_t hi = vram[base + py * 2 + 1];
                            for (int px = 0; px < 8; ++px) {
                                int bit = 7 - px;
                                uint8_t shade = static_cast<uint8_t>(((lo >> bit) & 1) | (((hi >> bit) & 1) << 1));
                                sdl->AddRectFilled(
                                    ImVec2(sp_pos.x + px * 2.0f, sp_pos.y + py * 2.0f),
                                    ImVec2(sp_pos.x + (px + 1) * 2.0f, sp_pos.y + (py + 1) * 2.0f),
                                    to_imcol(shade));
                            }
                        }
                    }

                    ImGui::TableSetColumnIndex(2);
                    ImGui::Text("%u (%d)", sx, static_cast<int>(sx) - 8);

                    ImGui::TableSetColumnIndex(3);
                    ImGui::Text("%u (%d)", sy, static_cast<int>(sy) - 16);

                    ImGui::TableSetColumnIndex(4);
                    ImGui::Text("$%02X", st);

                    ImGui::TableSetColumnIndex(5);
                    ImGui::Text("Pal:%s FlipX:%c FlipY:%c Prio:%s",
                                (sf & 0x10) ? "OBP1" : "OBP0",
                                (sf & 0x20) ? 'S' : 'N',
                                (sf & 0x40) ? 'S' : 'N',
                                (sf & 0x80) ? "Detras BG" : "Frente");

                    ImGui::TableSetColumnIndex(6);
                    if (ImGui::SmallButton("Ocultar")) {
                        pm.set_oam_sprite(i, 0, 0, st, sf);
                    }
                    ImGui::PopID();
                }
                ImGui::EndTable();
            }
            ImGui::EndTabItem();
        }

        ImGui::EndTabBar();
    }

    ImGui::End();
}

void App::render_audio_visualizer() {
    ImGui::Begin("Audio", &m_show_audio_visualizer);
    auto& settings = tremu::settings::SettingsManager::instance();
    auto& pm = visemu::plugins::PluginManager::instance();

    ImGui::Checkbox("Silenciar", &settings.audio.master_muted);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(std::min(280.0f, ImGui::GetContentRegionAvail().x));
    ui::volume_slider("Volumen", settings.audio.master_volume);
    ImGui::SameLine(0.0f, 16.0f);

    bool rec = pm.is_recording_audio();
    if (rec) {
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.80f, 0.18f, 0.18f, 1.0f));
    }
    if (ImGui::Button(rec ? ICON_FA_STOP " Detener Grabacion WAV" : ICON_FA_CIRCLE_DOT " Grabar Salida WAV")) {
        if (rec) {
            pm.stop_audio_recording();
            add_toast("Archivo WAV guardado en visemu_recording.wav", "Grabadora APU", ICON_FA_FLOPPY_DISK);
        } else {
            pm.start_audio_recording("visemu_recording.wav");
            add_toast("Grabando audio PCM en visemu_recording.wav...", "Grabadora APU", ICON_FA_VOLUME_HIGH);
        }
    }
    if (rec) {
        ImGui::PopStyleColor();
    }

    ImGui::Separator();

    // Osciloscopio CRT Fósforo
    ImGui::TextColored(ui::accent(), "Osciloscopio");
    ImVec2 osc_pos = ImGui::GetCursorScreenPos();
    float osc_w = std::max(240.0f, ImGui::GetContentRegionAvail().x);
    constexpr float osc_h = 110.0f;
    ImGui::Dummy(ImVec2(osc_w, osc_h));

    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(osc_pos, ImVec2(osc_pos.x + osc_w, osc_pos.y + osc_h), IM_COL32(10, 18, 12, 255), 4.0f);
    for (int g = 1; g < 4; ++g) {
        float gy = osc_pos.y + (osc_h * g) / 4.0f;
        dl->AddLine(ImVec2(osc_pos.x, gy), ImVec2(osc_pos.x + osc_w, gy), IM_COL32(30, 60, 35, 140));
    }
    for (int g = 1; g < 8; ++g) {
        float gx = osc_pos.x + (osc_w * g) / 8.0f;
        dl->AddLine(ImVec2(gx, osc_pos.y), ImVec2(gx, osc_pos.y + osc_h), IM_COL32(30, 60, 35, 140));
    }

    auto samples = m_core->get_recent_audio_samples();
    if (samples.size() >= 4) {
        size_t frames = samples.size() / 2;
        float mid_y = osc_pos.y + osc_h * 0.5f;
        ImVec2 prev_pt(osc_pos.x, mid_y);
        for (size_t i = 0; i < frames; ++i) {
            float mono = 0.5f * (samples[i * 2] + samples[i * 2 + 1]);
            float x = osc_pos.x + (static_cast<float>(i) / static_cast<float>(frames - 1)) * osc_w;
            float y = std::clamp(mid_y - mono * (osc_h * 0.44f), osc_pos.y + 2.0f, osc_pos.y + osc_h - 2.0f);
            ImVec2 cur_pt(x, y);
            if (i > 0) {
                dl->AddLine(prev_pt, cur_pt, IM_COL32(115, 245, 110, 240), 1.6f);
            }
            prev_pt = cur_pt;
        }
    }
    dl->AddRect(osc_pos, ImVec2(osc_pos.x + osc_w, osc_pos.y + osc_h), IM_COL32(85, 145, 75, 220), 4.0f);

    ImGui::Spacing();

    // Telemetría de los 4 canales hardware
    auto levels = m_core->get_apu_levels();
    uint16_t ch1_raw = static_cast<uint16_t>(m_core->read_byte(0xFF13) | ((m_core->read_byte(0xFF14) & 0x07) << 8));
    uint16_t ch2_raw = static_cast<uint16_t>(m_core->read_byte(0xFF18) | ((m_core->read_byte(0xFF19) & 0x07) << 8));
    uint16_t ch3_raw = static_cast<uint16_t>(m_core->read_byte(0xFF1D) | ((m_core->read_byte(0xFF1E) & 0x07) << 8));
    float ch1_hz = (ch1_raw < 2048) ? (131072.0f / static_cast<float>(2048 - ch1_raw)) : 0.0f;
    float ch2_hz = (ch2_raw < 2048) ? (131072.0f / static_cast<float>(2048 - ch2_raw)) : 0.0f;
    float ch3_hz = (ch3_raw < 2048) ? (65536.0f / static_cast<float>(2048 - ch3_raw)) : 0.0f;

    static constexpr const char* kDutyLabels[4] = {"12.5%", "25.0%", "50.0%", "75.0%"};
    uint8_t ch1_duty = (m_core->read_byte(0xFF11) >> 6) & 3;
    uint8_t ch2_duty = (m_core->read_byte(0xFF16) >> 6) & 3;
    uint8_t nr43 = m_core->read_byte(0xFF22);

    if (ImGui::BeginTable("ApuChannelsTable", 5, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg)) {
        ImGui::TableSetupColumn("Canal APU");
        ImGui::TableSetupColumn("Frecuencia / Modo");
        ImGui::TableSetupColumn("Ciclo / Registro");
        ImGui::TableSetupColumn("Nivel VU");
        ImGui::TableSetupColumn("Control");
        ImGui::TableHeadersRow();

        auto render_ch_row = [&](int ch_num, const char* name, float hz, const char* detail, float vu) {
            ImGui::PushID(ch_num);
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::TextColored(ui::accent(), "%s", name);
            ImGui::TableSetColumnIndex(1);
            if (ch_num < 4) ImGui::Text("%.1f Hz", hz);
            else ImGui::Text("LFSR %s", (nr43 & 0x08) ? "7-bit Metálico" : "15-bit Blanco");
            ImGui::TableSetColumnIndex(2);
            ImGui::TextUnformatted(detail);
            ImGui::TableSetColumnIndex(3);
            ImGui::ProgressBar(std::clamp(vu, 0.0f, 1.0f), ImVec2(-1.0f, 14.0f));
            ImGui::TableSetColumnIndex(4);
            bool muted = m_core->is_channel_muted(ch_num);
            if (ImGui::SmallButton(muted ? "Activar" : "Silenciar")) {
                m_core->set_channel_muted(ch_num, !muted);
            }
            ImGui::PopID();
        };

        render_ch_row(1, "CH1 Pulso + Sweep", ch1_hz, kDutyLabels[ch1_duty], levels.ch1);
        render_ch_row(2, "CH2 Pulso Puro",    ch2_hz, kDutyLabels[ch2_duty], levels.ch2);
        render_ch_row(3, "CH3 Wave RAM",      ch3_hz, "32 Muestras 4-bit ($FF30)", levels.ch3);
        char lfsr_info[32];
        std::snprintf(lfsr_info, sizeof(lfsr_info), "NR43: $%02X", nr43);
        render_ch_row(4, "CH4 Ruido LFSR",    0.0f,   lfsr_info, levels.ch4);

        ImGui::EndTable();
    }

    ImGui::Spacing();
    ImGui::Separator();

    // Editor Interactivo de Wave RAM ($FF30-$FF3F)
    ImGui::TextColored(ui::accent(), "Forma de onda · Canal 3");
    if (ImGui::SmallButton("Preset Senoidal")) {
        for (int i = 0; i < 16; ++i) {
            auto s0 = static_cast<uint8_t>(std::round(7.5 + 7.4 * std::sin((i * 2) * 3.14159265 / 16.0)));
            auto s1 = static_cast<uint8_t>(std::round(7.5 + 7.4 * std::sin((i * 2 + 1) * 3.14159265 / 16.0)));
            m_core->write_byte(static_cast<uint16_t>(0xFF30 + i), static_cast<uint8_t>((s0 << 4) | (s1 & 0x0F)));
        }
    }
    ImGui::SameLine();
    if (ImGui::SmallButton("Preset Diente de Sierra")) {
        for (int i = 0; i < 16; ++i) {
            uint8_t s0 = static_cast<uint8_t>((i * 2) / 2);
            uint8_t s1 = static_cast<uint8_t>((i * 2 + 1) / 2);
            m_core->write_byte(static_cast<uint16_t>(0xFF30 + i), static_cast<uint8_t>((s0 << 4) | (s1 & 0x0F)));
        }
    }
    ImGui::SameLine();
    if (ImGui::SmallButton("Preset Triangular")) {
        for (int i = 0; i < 16; ++i) {
            auto tri = [](int step) -> uint8_t { return static_cast<uint8_t>(step < 16 ? step : (31 - step)); };
            m_core->write_byte(static_cast<uint16_t>(0xFF30 + i), static_cast<uint8_t>((tri(i * 2) << 4) | (tri(i * 2 + 1) & 0x0F)));
        }
    }
    ImGui::SameLine();
    if (ImGui::SmallButton("Preset Cuadrada")) {
        for (int i = 0; i < 16; ++i) {
            m_core->write_byte(static_cast<uint16_t>(0xFF30 + i), i < 8 ? 0xFF : 0x00);
        }
    }

    ImVec2 wave_p0 = ImGui::GetCursorScreenPos();
    float wave_w = std::max(256.0f, ImGui::GetContentRegionAvail().x);
    constexpr float wave_h = 72.0f;
    ImGui::InvisibleButton("WaveRamCanvas", ImVec2(wave_w, wave_h));
    float bar_w = wave_w / 32.0f;

    if (ImGui::IsItemActive() && ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
        ImVec2 mp = ImGui::GetIO().MousePos;
        int step = std::clamp(static_cast<int>((mp.x - wave_p0.x) / bar_w), 0, 31);
        int val = std::clamp(15 - static_cast<int>(((mp.y - wave_p0.y) / wave_h) * 16.0f), 0, 15);
        uint16_t addr = static_cast<uint16_t>(0xFF30 + (step / 2));
        uint8_t cur = m_core->read_byte(addr);
        if ((step & 1) == 0) {
            cur = static_cast<uint8_t>((cur & 0x0F) | (val << 4));
        } else {
            cur = static_cast<uint8_t>((cur & 0xF0) | (val & 0x0F));
        }
        m_core->write_byte(addr, cur);
    }

    dl->AddRectFilled(wave_p0, ImVec2(wave_p0.x + wave_w, wave_p0.y + wave_h), IM_COL32(14, 22, 16, 255), 3.0f);
    for (int s = 0; s < 32; ++s) {
        uint8_t byte_val = m_core->read_byte(static_cast<uint16_t>(0xFF30 + (s / 2)));
        uint8_t nib = ((s & 1) == 0) ? ((byte_val >> 4) & 0x0F) : (byte_val & 0x0F);
        float bh = (static_cast<float>(nib) / 15.0f) * (wave_h - 6.0f);
        float x0 = wave_p0.x + s * bar_w + 1.0f;
        float y0 = wave_p0.y + wave_h - 3.0f - bh;
        dl->AddRectFilled(ImVec2(x0, y0), ImVec2(x0 + bar_w - 2.0f, wave_p0.y + wave_h - 3.0f),
                          IM_COL32(110, 215, 95, 230), 2.0f);
    }
    dl->AddRect(wave_p0, ImVec2(wave_p0.x + wave_w, wave_p0.y + wave_h), IM_COL32(80, 130, 70, 200), 3.0f);

    ImGui::Spacing();
    ImGui::Text("Teclado Sintetizador Chiptune de Prueba (1 Octava):");
    struct NoteKey { const char* name; float hz; };
    static constexpr NoteKey kNotes[] = {
        {"Do4", 261.63f}, {"Re4", 293.66f}, {"Mi4", 329.63f}, {"Fa4", 349.23f},
        {"Sol4", 392.00f}, {"La4", 440.00f}, {"Si4", 493.88f}, {"Do5", 523.25f}
    };
    for (size_t n = 0; n < IM_ARRAYSIZE(kNotes); ++n) {
        if (n > 0) ImGui::SameLine();
        if (ImGui::Button(kNotes[n].name, ImVec2(48.0f, 26.0f))) {
            pm.enqueue_beep(kNotes[n].hz, 0.18f, 0.35f, "square");
        }
    }

    ImGui::End();
}

void App::render_cheats_and_cartridge_panel() {
    ImGui::Begin("Cartucho y trucos", &m_show_cheats_panel);
    auto& pm = visemu::plugins::PluginManager::instance();

    if (ImGui::BeginTabBar("CheatsAndCartTabs")) {
        if (ImGui::BeginTabItem("Trucos")) {
            ImGui::TextColored(ui::accent(), "Congelar memoria");
            ImGui::SetNextItemWidth(150.0f);
            ImGui::InputText("Nombre##cf_n", m_cheat_name_input, sizeof(m_cheat_name_input));
            ImGui::SameLine();
            ImGui::SetNextItemWidth(68.0f);
            ImGui::InputText("Dir Hex##cf_a", m_cheat_addr_input, sizeof(m_cheat_addr_input),
                             ImGuiInputTextFlags_CharsHexadecimal | ImGuiInputTextFlags_CharsUppercase);
            ImGui::SameLine();
            ImGui::SetNextItemWidth(76.0f);
            ImGui::InputInt("Valor##cf_v", &m_cheat_val_input, 1, 10);
            m_cheat_val_input = std::clamp(m_cheat_val_input, 0, 255);
            ImGui::SameLine();
            if (ImGui::Button("Congelar Direccion")) {
                uint16_t addr = static_cast<uint16_t>(std::strtoul(m_cheat_addr_input, nullptr, 16));
                pm.add_freeze_cheat(m_cheat_name_input, addr, static_cast<uint8_t>(m_cheat_val_input));
            }

            ImGui::Separator();
            ImGui::TextColored(ui::accent(), "Parche ROM");
            ImGui::SetNextItemWidth(150.0f);
            ImGui::InputText("Etiqueta##gg_n", m_gg_name_input, sizeof(m_gg_name_input));
            ImGui::SameLine();
            ImGui::SetNextItemWidth(115.0f);
            ImGui::InputText("Codigo GG##gg_c", m_gg_code_input, sizeof(m_gg_code_input), ImGuiInputTextFlags_CharsUppercase);
            ImGui::SameLine();
            if (ImGui::Button("Aplicar Game Genie")) {
                uint16_t out_addr = 0;
                uint8_t out_val = 0;
                int out_cmp = -1;
                if (pm.add_game_genie_cheat(m_gg_name_input, m_gg_code_input, out_addr, out_val, out_cmp)) {
                    add_toast("Parche Game Genie activo en ROM", "Motor de Trucos", ICON_FA_WAND_MAGIC_SPARKLES);
                } else {
                    add_toast("Formato Game Genie invalido (use XXX-XXX o XXX-XXX-XXX)", "Error", ICON_FA_TRIANGLE_EXCLAMATION, ImVec4(0.95f, 0.35f, 0.25f, 1.0f));
                }
            }

            ImGui::Separator();
            auto cheats = pm.get_all_cheats();
            if (ImGui::Button("Eliminar trucos")) {
                pm.clear_named_cheats();
                pm.clear_frozen_memory();
            }

            if (ImGui::BeginTable("ActiveCheatsTable", 5, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY)) {
                ImGui::TableSetupColumn("Estado", ImGuiTableColumnFlags_WidthFixed, 64.0f);
                ImGui::TableSetupColumn("Nombre");
                ImGui::TableSetupColumn("Tipo", ImGuiTableColumnFlags_WidthFixed, 95.0f);
                ImGui::TableSetupColumn("Direccion", ImGuiTableColumnFlags_WidthFixed, 76.0f);
                ImGui::TableSetupColumn("Valor", ImGuiTableColumnFlags_WidthFixed, 64.0f);
                ImGui::TableHeadersRow();

                for (const auto& ch : cheats) {
                    ImGui::PushID(ch.name.c_str());
                    ImGui::TableNextRow();
                    ImGui::TableSetColumnIndex(0);
                    bool en = ch.enabled;
                    if (ImGui::Checkbox("##en", &en)) {
                        if (en) pm.enable_cheat(ch.name);
                        else pm.disable_cheat(ch.name);
                    }
                    ImGui::TableSetColumnIndex(1);
                    ImGui::TextUnformatted(ch.name.c_str());
                    ImGui::TableSetColumnIndex(2);
                    ImGui::TextUnformatted(ch.is_game_genie ? "Game Genie" : "RAM Freeze");
                    ImGui::TableSetColumnIndex(3);
                    ImGui::Text("$%04X", ch.address);
                    ImGui::TableSetColumnIndex(4);
                    ImGui::Text("$%02X (%u)", ch.value, ch.value);
                    ImGui::PopID();
                }
                ImGui::EndTable();
            }
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("Buscar RAM")) {
            ImGui::SetNextItemWidth(90.0f);
            ImGui::InputInt("Valor Exacto (0-255)", &m_ram_search_val);
            m_ram_search_val = std::clamp(m_ram_search_val, 0, 255);
            ImGui::SameLine();
            if (ImGui::Button("Buscar Valor Exacto")) {
                m_ram_search_results = pm.search_memory(static_cast<uint8_t>(m_ram_search_val));
            }
            ImGui::SameLine();
            if (ImGui::Button("Tomar Snapshot Base")) {
                pm.take_memory_snapshot();
                add_toast("Snapshot de RAM capturado para comparacion diferencial", "Cheat Finder", ICON_FA_CAMERA);
            }

            static constexpr const char* kDiffOps[] = {"==", "!=", ">", "<", "changed", "unchanged", "increased", "decreased"};
            ImGui::SetNextItemWidth(130.0f);
            ImGui::Combo("Operador Diferencial", &m_ram_diff_op_idx, kDiffOps, IM_ARRAYSIZE(kDiffOps));
            ImGui::SameLine();
            if (ImGui::Button("Filtrar contra Snapshot")) {
                m_ram_search_results = pm.memory_diff(kDiffOps[m_ram_diff_op_idx], m_ram_search_val, 0);
            }

            ImGui::Text("Direcciones Candidatas Encontradas: %zu", m_ram_search_results.size());
            if (ImGui::BeginTable("RamSearchTable", 4, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY)) {
                ImGui::TableSetupScrollFreeze(0, 1);
                ImGui::TableSetupColumn("Direccion");
                ImGui::TableSetupColumn("Valor Actual (Hex)");
                ImGui::TableSetupColumn("Valor Actual (Dec)");
                ImGui::TableSetupColumn("Accion Rapida");
                ImGui::TableHeadersRow();

                size_t limit = std::min<size_t>(m_ram_search_results.size(), 100);
                for (size_t i = 0; i < limit; ++i) {
                    uint16_t addr = m_ram_search_results[i];
                    uint8_t cur_v = m_core->read_byte(addr);
                    ImGui::PushID(static_cast<int>(addr));
                    ImGui::TableNextRow();
                    ImGui::TableSetColumnIndex(0); ImGui::Text("$%04X", addr);
                    ImGui::TableSetColumnIndex(1); ImGui::Text("$%02X", cur_v);
                    ImGui::TableSetColumnIndex(2); ImGui::Text("%u", cur_v);
                    ImGui::TableSetColumnIndex(3);
                    if (ImGui::SmallButton("Congelar (Freeze)")) {
                        char nm[32];
                        std::snprintf(nm, sizeof(nm), "Freeze_$%04X", addr);
                        pm.add_freeze_cheat(nm, addr, cur_v);
                    }
                    ImGui::PopID();
                }
                ImGui::EndTable();
            }
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("Cartucho")) {
            if (!m_core->has_cartridge()) {
                ImGui::TextDisabled("Abre un juego.");
            } else {
                auto rom = m_core->get_rom_data();
                uint8_t header_chk = (rom.size() > 0x014D) ? rom[0x014D] : 0;
                uint8_t calc_chk = 0;
                if (rom.size() > 0x014D) {
                    for (uint16_t a = 0x0134; a <= 0x014C; ++a) {
                        calc_chk = static_cast<uint8_t>(calc_chk - rom[a] - 1);
                    }
                }

                if (ImGui::BeginTable("CartHeaderTable", 2, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg)) {
                    ImGui::TableSetupColumn("Campo de Hardware ($0100-$014F)", ImGuiTableColumnFlags_WidthFixed, 230.0f);
                    ImGui::TableSetupColumn("Valor Detectado");
                    ImGui::TableHeadersRow();

                    auto row_str = [](const char* k, const char* v) {
                        ImGui::TableNextRow();
                        ImGui::TableSetColumnIndex(0); ImGui::TextUnformatted(k);
                        ImGui::TableSetColumnIndex(1); ImGui::TextColored(ui::accent(), "%s", v);
                    };

                    row_str("Titulo Interno ($0134)", m_core->get_cartridge_title().c_str());
                    row_str("Controlador MBC ($0147)", m_core->get_cartridge_type_name().c_str());

                    char buf[64];
                    std::snprintf(buf, sizeof(buf), "%zu KB (%zu bancos, activo: #%u)",
                                  m_core->get_rom_size() / 1024, m_core->get_rom_bank_count(), m_core->get_current_rom_bank());
                    row_str("Tamano ROM ($0148)", buf);

                    std::snprintf(buf, sizeof(buf), "%zu KB (%zu bancos, activo: #%u)",
                                  m_core->get_ram_size() / 1024, m_core->get_ram_bank_count(), m_core->get_current_ram_bank());
                    row_str("Tamano SRAM ($0149)", buf);

                    std::snprintf(buf, sizeof(buf), "Cabecera: $%02X | Calculado: $%02X (%s)",
                                  header_chk, calc_chk, (header_chk == calc_chk) ? "VALIDO" : "MODIFICADO");
                    row_str("Checksum Cabecera ($014D)", buf);

                    ImGui::EndTable();
                }

                ImGui::Spacing();
                ImGui::Separator();
                ImGui::TextColored(ui::accent(), "Memoria del cartucho");
                ImGui::SetNextItemWidth(240.0f);
                ImGui::InputText("Archivo .sav", m_sram_file_path, sizeof(m_sram_file_path));
                ImGui::SameLine();
                if (ImGui::Button("Exportar SRAM")) {
                    if (m_core->dump_sram_to_file(m_sram_file_path)) {
                        add_toast("Bateria SRAM exportada correctamente", "Cartucho SRAM", ICON_FA_FLOPPY_DISK);
                    }
                }
                ImGui::SameLine();
                if (ImGui::Button("Importar SRAM")) {
                    if (m_core->load_sram_from_file(m_sram_file_path)) {
                        add_toast("Bateria SRAM importada en el cartucho", "Cartucho SRAM", ICON_FA_FOLDER_OPEN);
                    }
                }

                ImGui::Spacing();
                ImGui::Separator();
                ImGui::TextColored(ui::accent(), "Reloj RTC");
                auto rtc = m_core->get_rtc_data();
                int s = rtc.seconds, m = rtc.minutes, h = rtc.hours;
                int days = static_cast<int>(rtc.day_low) | ((rtc.day_high & 1) << 8);
                bool changed = false;
                ImGui::SetNextItemWidth(70.0f); changed |= ImGui::SliderInt("Dias", &days, 0, 511); ImGui::SameLine();
                ImGui::SetNextItemWidth(70.0f); changed |= ImGui::SliderInt("Horas", &h, 0, 23); ImGui::SameLine();
                ImGui::SetNextItemWidth(70.0f); changed |= ImGui::SliderInt("Min", &m, 0, 59); ImGui::SameLine();
                ImGui::SetNextItemWidth(70.0f); changed |= ImGui::SliderInt("Seg", &s, 0, 59);
                if (changed) {
                    rtc.seconds = static_cast<uint8_t>(s);
                    rtc.minutes = static_cast<uint8_t>(m);
                    rtc.hours   = static_cast<uint8_t>(h);
                    rtc.day_low = static_cast<uint8_t>(days & 0xFF);
                    rtc.day_high = static_cast<uint8_t>((rtc.day_high & 0xFE) | ((days >> 8) & 1));
                    m_core->set_rtc_data(rtc);
                }
                if (ImGui::Button("Sincronizar RTC con Hora del Sistema")) {
                    std::time_t now = std::time(nullptr);
                    std::tm local_tm{};
#if defined(_WIN32)
                    localtime_s(&local_tm, &now);
#else
                    localtime_r(&now, &local_tm);
#endif
                    rtc.seconds = static_cast<uint8_t>(local_tm.tm_sec);
                    rtc.minutes = static_cast<uint8_t>(local_tm.tm_min);
                    rtc.hours   = static_cast<uint8_t>(local_tm.tm_hour);
                    rtc.day_low = static_cast<uint8_t>(local_tm.tm_yday & 0xFF);
                    rtc.day_high = static_cast<uint8_t>((local_tm.tm_yday >> 8) & 1);
                    m_core->set_rtc_data(rtc);
                    add_toast("Reloj MBC3 sincronizado con el reloj del PC", "MBC3 RTC", ICON_FA_CLOCK);
                }
            }
            ImGui::EndTabItem();
        }

        ImGui::EndTabBar();
    }

    ImGui::End();
}

void App::render_settings_panel() {
    const auto* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowSize(ImVec2(std::min(1040.0f, vp->WorkSize.x - 44), std::min(740.0f, vp->WorkSize.y - 30)), ImGuiCond_Appearing);
    ImGui::SetNextWindowPos(vp->GetCenter(), ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSizeConstraints(ImVec2(620, 410), ImVec2(vp->WorkSize.x, vp->WorkSize.y));
    if (!ImGui::Begin("Ajustes", &m_show_settings, ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoCollapse)) {
        ImGui::End();
        return;
    }
    auto& settings = tremu::settings::SettingsManager::instance();
    auto& gfx = settings.graphics;
    auto& audio = settings.audio;
    const char* pages[] = {"Pantalla", "Sonido", "Controles", "Juego", "Avanzado"};
    const char* nav[] = {ICON_FA_TV "  Pantalla", ICON_FA_VOLUME_HIGH "  Sonido", ICON_FA_KEYBOARD "  Controles",
                        ICON_FA_GAMEPAD "  Juego", ICON_FA_SLIDERS "  Avanzado"};
    const float height = std::max(200.0f, ImGui::GetContentRegionAvail().y - 64);
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ui::color(ImGuiCol_PopupBg));
    ImGui::BeginChild("##settingsNav", ImVec2(ImGui::GetWindowWidth() < 850 ? 182.0f : 220.0f, height), ImGuiChildFlags_AlwaysUseWindowPadding);
    for (int i = 0; i < IM_ARRAYSIZE(pages); ++i) {
        if (ui::button(nav[i], ImVec2(-1, 50), i == m_settings_page, i != m_settings_page)) m_settings_page = i;
    }
    ImGui::EndChild();
    ImGui::PopStyleColor();
    ImGui::SameLine(0, 20);
    ImGui::BeginChild("##settingsContent", ImVec2(0, height));
    ImGui::PushFont(m_font_large, 34);
    ImGui::TextUnformatted(pages[m_settings_page]);
    ImGui::PopFont();
    ImGui::Dummy(ImVec2(0, 5));
    auto row = [](const char* label) {
        const float width = ImGui::GetContentRegionAvail().x;
        const float start = ImGui::GetCursorPosX();
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(label);
        if (ImGui::CalcTextSize(label).x + 12 < width * 0.48f) ImGui::SameLine(start + width * 0.48f);
        ImGui::SetNextItemWidth(-1);
    };
    if (m_settings_page == 0) {
        static constexpr const char* themes[] = {"Claro cálido", "Oscuro", "Claro frío", "Violeta"};
        int theme = static_cast<int>(m_ui_theme);
        row("Tema de la interfaz");
        if (ImGui::Combo("##theme", &theme, themes, IM_ARRAYSIZE(themes))) apply_ui_theme(static_cast<UITheme>(theme));
        static constexpr const char* scales[] = {"Proporción original", "1×", "2×", "3×", "4×", "Estirar"};
        int scale = static_cast<int>(gfx.scaling_mode);
        row("Tamaño de imagen");
        if (ImGui::Combo("##scale", &scale, scales, IM_ARRAYSIZE(scales))) gfx.scaling_mode = static_cast<tremu::settings::ScalingMode>(scale);
        row("Paleta");
        struct PaletteChoice { const char* name; std::array<uint32_t, 4> colors; };
        static constexpr PaletteChoice choices[] = {
            {"Verde", {0xFF0FBC9B, 0xFF0FAC8B, 0xFF306230, 0xFF0F380F}},
            {"Gris", {0xFFFFFFFF, 0xFFAAAAAA, 0xFF555555, 0xFF000000}},
            {"Contraste alto", {0xFFFFFFFF, 0xFF00E5FF, 0xFFE65100, 0xFF000000}},
            {"Noche", {0xFF000000, 0xFF333333, 0xFF888888, 0xFFFFFFFF}},
            {"Pastel", {0xFFFFFFB5, 0xFF7BCEB5, 0xFF429484, 0xFF214242}},
            {"Atardecer", {0xFFFEE440, 0xFFF72585, 0xFF7209B7, 0xFF3A0CA3}},
            {"Cyberpunk", {0xFF00F0FF, 0xFFFF0055, 0xFF7209B7, 0xFF1A002C}},
            {"Synthwave", {0xFFFF71CE, 0xFF01CDFE, 0xFF05FFA1, 0xFF2B1055}}
        };
        const auto colors = m_core->get_current_palette_colors();
        int current = -1;
        for (int i = 0; i < IM_ARRAYSIZE(choices); ++i) if (colors == choices[i].colors) current = i;
        if (ImGui::BeginCombo("##palette", current >= 0 ? choices[current].name : "Personalizada")) {
            for (int i = 0; i < IM_ARRAYSIZE(choices); ++i) {
                ImGui::PushID(i);
                for (int c = 0; c < 4; ++c) {
                    const auto position = ImGui::GetCursorScreenPos();
                    ImGui::GetWindowDrawList()->AddRectFilled(position, ImVec2(position.x + 14, position.y + 20), choices[i].colors[c], 2);
                    ImGui::Dummy(ImVec2(14, 20));
                    ImGui::SameLine(0, 3);
                }
                if (ImGui::Selectable(choices[i].name, i == current)) {
                    if (i < 4) {
                        m_current_palette = static_cast<tremu::core::PaletteTheme>(i);
                        gfx.palette_theme = static_cast<uint8_t>(i);
                        m_core->set_palette_theme(m_current_palette);
                    } else {
                        const auto& palette = choices[i].colors;
                        m_core->set_custom_palette(palette[0], palette[1], palette[2], palette[3]);
                    }
                    update_screen_texture();
                }
                ImGui::PopID();
            }
            ImGui::EndCombo();
        }
        ui::section("Efectos");
        bool edited = ui::toggle("Persistencia LCD", gfx.lcd_ghosting_enabled);
        if (gfx.lcd_ghosting_enabled) { row("Intensidad"); edited |= ImGui::SliderFloat("##ghost", &gfx.lcd_ghosting_factor, 0.05f, 0.75f, "%.2f"); }
        edited |= ui::toggle("Retícula", gfx.lcd_grid_enabled);
        if (gfx.lcd_grid_enabled) { row("Intensidad"); edited |= ImGui::SliderFloat("##grid", &gfx.lcd_grid_intensity, 0.02f, 0.45f, "%.2f"); }
        edited |= ui::toggle("Líneas CRT", gfx.crt_scanlines);
        if (gfx.crt_scanlines) { row("Intensidad"); edited |= ImGui::SliderFloat("##crt", &gfx.crt_scanlines_intensity, 0.05f, 0.65f, "%.2f"); }
        ui::toggle("Luz ambiental", gfx.ambient_glow_enabled);
        if (edited) update_screen_texture();
    } else if (m_settings_page == 1) {
        ui::toggle("Silenciar", audio.master_muted);
        row("Volumen");
        ui::volume_slider("##volume", audio.master_volume);
        if (!m_audio_output.available()) {
            ImGui::TextDisabled("Audio no disponible");
            if (ui::button("Reconectar audio")) {
                if (!m_audio_output.open()) add_toast("Comprueba el dispositivo de reproducción.", "Audio no disponible");
            }
        }
        ui::section("Canales");
        const char* names[] = {"Melodía", "Armonía", "Onda", "Ruido"};
        bool* muted[] = {&audio.ch1_muted, &audio.ch2_muted, &audio.ch3_muted, &audio.ch4_muted};
        for (int ch = 0; ch < 4; ++ch) {
            bool enabled = !m_core->is_channel_muted(ch + 1);
            if (ui::toggle(names[ch], enabled)) {
                *muted[ch] = !enabled;
                m_core->set_channel_muted(ch + 1, !enabled);
            }
        }
        ui::section("Accesibilidad");
        ui::toggle("Atenuar audio", audio.ducking_active);
        if (audio.ducking_active) { row("Volumen atenuado"); ui::volume_slider("##ducking", audio.ducking_volume); }
    } else if (m_settings_page == 2) {
        if (ui::toggle("Mando en pantalla", m_profile.show_pad)) { release_controls(); save_aids(); }
        ui::section("Teclas");
        struct BindRow { const char* name; uint32_t* key; };
        BindRow bindings[] = {{"Arriba", &settings.controls.key_up}, {"Abajo", &settings.controls.key_down},
            {"Izquierda", &settings.controls.key_left}, {"Derecha", &settings.controls.key_right}, {"A", &settings.controls.key_a},
            {"B", &settings.controls.key_b}, {"Select", &settings.controls.key_select}, {"Start", &settings.controls.key_start}};
        for (int i = 0; i < IM_ARRAYSIZE(bindings); ++i) {
            ImGui::PushID(i);
            row(bindings[i].name);
            const auto* name = SDL_GetScancodeName(static_cast<SDL_Scancode>(*bindings[i].key));
            if (ui::button(m_rebinding_key_index == i ? "Pulsa una tecla…" : name && name[0] ? name : "Sin asignar",
                           ImVec2(-1, 34), m_rebinding_key_index == i)) m_rebinding_key_index = i;
            if (m_rebinding_key_index == i) ImGui::SetItemTooltip("Esc para cancelar");
            ImGui::PopID();
        }
    } else if (m_settings_page == 3) {
        row("Velocidad");
        ImGui::SliderFloat("##speed", &settings.emulation.speed_multiplier, 0.25f, 4, "%.2f×");
        m_emulation_speed = settings.emulation.speed_multiplier;
        ui::toggle("Pausar al perder el foco", settings.emulation.pause_on_focus_loss);
    } else {
        ui::toggle("Mostrar FPS", gfx.show_fps);
        ui::toggle("Superposiciones de plugins", settings.plugins.show_vision_overlay);
        ui::section("Herramientas");
        if (ui::button(ICON_FA_CODE "  Python", ImVec2(-1, 40))) m_show_python_plugins = true;
        if (ui::button(ICON_FA_DIAGRAM_PROJECT "  Node Studio", ImVec2(-1, 40))) m_show_node_studio = true;
    }
    ImGui::EndChild();
    ImGui::Separator();
    if (ui::button("Restaurar valores", ImVec2(203, 46))) {
        settings.reset_to_defaults();
        m_emulation_speed = settings.emulation.speed_multiplier;
        m_current_palette = static_cast<tremu::core::PaletteTheme>(gfx.palette_theme);
        m_core->set_palette_theme(m_current_palette);
        for (int ch = 1; ch <= 4; ++ch) m_core->set_channel_muted(ch, false);
        update_screen_texture();
        add_toast("Valores originales restaurados.", "Ajustes");
    }
    ImGui::SameLine(ImGui::GetWindowContentRegionMax().x - 172);
    if (ui::button(ICON_FA_CHECK " Guardar", ImVec2(172, 46), true)) {
        if (settings.save_to_file()) { m_show_settings = false; add_toast("Cambios guardados.", "Ajustes"); }
        else add_toast("Comprueba los permisos de escritura.", "No se pudieron guardar los ajustes");
    }
    ImGui::End();
}

void App::reset_audio_timing() {
    m_audio_output.reset();
    m_emulation_clock.reset();
    m_idle_audio_fraction = 0.0;
    m_last_audio_cycle = m_core ? m_core->get_total_cycles() : 0;
    if (m_core) m_core->clear_audio_buffer();
}

void App::process_audio(double seconds, bool playing) {
    auto& pm = visemu::plugins::PluginManager::instance();
    const auto& settings = tremu::settings::SettingsManager::instance().audio;
    if (playing) {
        auto guard = pm.lock_core();
        const auto samples = m_core->get_audio_buffer();
        m_audio_mix.assign(samples.begin(), samples.end());
        m_core->clear_audio_buffer();
        m_idle_audio_fraction = 0.0;
    } else {
        // Keep assistive cues and the audio test instrument audible even in pause or in the library.
        m_idle_audio_fraction += seconds * AudioOutput::sample_rate;
        const auto frames = static_cast<size_t>(m_idle_audio_fraction);
        m_idle_audio_fraction -= frames;
        m_audio_mix.assign(frames * AudioOutput::channels, 0.0f);
        auto guard = pm.lock_core();
        m_core->clear_audio_buffer();
    }
    pm.mix_injected_audio(m_audio_mix);
    float gain = settings.master_muted ? 0.0f : settings.master_volume;
    if (settings.ducking_active) gain *= settings.ducking_volume;
    gain = std::isfinite(gain) ? std::clamp(gain, 0.0f, 1.0f) : 0.0f;
    const float speed = playing ? m_emulation_speed : 1.0f;
    if (m_audio_output.available() && !m_audio_output.submit(m_audio_mix, speed, gain)) {
        SDL_LogError(SDL_LOG_CATEGORY_AUDIO, "Error de reproducción: %s", SDL_GetError());
        m_audio_output.close();
        add_toast("Reconecta la salida desde Ajustes > Sonido.", "Audio no disponible");
    }
    float l = 0.0f, r = 0.0f;
    for (size_t i = 0; i + 1 < m_audio_mix.size(); i += 2) {
        // Recording and meters represent the audible master level; playback uses SDL stream gain.
        m_audio_mix[i] *= gain;
        m_audio_mix[i + 1] *= gain;
        l = std::max(l, std::fabs(m_audio_mix[i]));
        r = std::max(r, std::fabs(m_audio_mix[i + 1]));
    }
    m_audio_vu_l = m_audio_vu_l * 0.75f + std::clamp(l * 1.6f, 0.0f, 1.0f) * 0.25f;
    m_audio_vu_r = m_audio_vu_r * 0.75f + std::clamp(r * 1.6f, 0.0f, 1.0f) * 0.25f;
    if (pm.is_recording_audio()) pm.feed_recorded_audio(m_audio_mix);
}

void App::run() {
    uint64_t last_ticks = SDL_GetTicksNS();
    m_fps_timer = SDL_GetTicks();

    while (m_running) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            ImGui_ImplSDL3_ProcessEvent(&event);
            if (event.type == SDL_EVENT_QUIT) {
                set_paused(true);
                if (auto_save_battery_sram()) m_running = false;
            } else if (event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED &&
                       event.window.windowID == SDL_GetWindowID(m_window)) {
                set_paused(true);
                if (auto_save_battery_sram()) m_running = false;
            } else if (event.type == SDL_EVENT_AUDIO_DEVICE_ADDED && !m_audio_output.available() && !event.adevice.recording) {
                m_audio_output.open();
            } else if (event.type == SDL_EVENT_WINDOW_FOCUS_LOST) {
                release_controls();
                if (tremu::settings::SettingsManager::instance().emulation.pause_on_focus_loss) {
                    set_paused(true);
                }
            }
            handle_input_event(event);
        }

        uint64_t now_ticks = SDL_GetTicksNS();
        const double seconds = std::min(static_cast<double>(now_ticks - last_ticks) / 1e9, 0.1);
        const float dt = static_cast<float>(seconds);
        last_ticks = now_ticks;

        auto& pm = visemu::plugins::PluginManager::instance();
        auto& settings = tremu::settings::SettingsManager::instance();

        // Procesar peticiones asíncronas desde Python
        if (pm.req_pause.exchange(false)) set_paused(true);
        if (pm.req_resume.exchange(false)) {
            if (m_core->has_cartridge()) navigate(Page::Game);
            set_paused(false);
        }
        if (pm.req_reset.exchange(false)) {
            reset_game(false);
        }
        if (pm.req_step_frame.exchange(false)) {
            m_step_single_frame = true;
            set_paused(true);
        }
        if (pm.req_step_instruction.exchange(false)) {
            m_step_single_inst = true;
            set_paused(true);
        }

        int rewind_steps = pm.req_rewind_steps.exchange(0);
        if (rewind_steps > 0) {
            std::vector<uint8_t> snap;
            bool ok = false;
            for (int i = 0; i < rewind_steps; ++i) {
                if (pm.pop_rewind_snapshot(snap)) ok = true;
            }
            if (ok && !snap.empty()) {
                auto guard = pm.lock_core();
                if (m_core->load_state(snap)) { reset_audio_timing(); update_screen_texture(); }
            }
        }

        int theme_req = pm.req_change_ui_theme.exchange(-1);
        if (theme_req >= 0 && theme_req <= 3) {
            apply_ui_theme(static_cast<UITheme>(theme_req));
        }

        {
            std::string req_rom;
            {
                std::lock_guard<std::mutex> lk(pm.req_rom_mutex);
                if (!pm.req_load_rom_path.empty()) {
                    req_rom = std::move(pm.req_load_rom_path);
                    pm.req_load_rom_path.clear();
                }
            }
            if (!req_rom.empty()) {
                load_rom(req_rom);
            }
        }

        for (const auto& t : pm.drain_toasts()) {
            ImVec4 col(
                static_cast<float>((t.color >> 24) & 0xFF) / 255.0f,
                static_cast<float>((t.color >> 16) & 0xFF) / 255.0f,
                static_cast<float>((t.color >> 8) & 0xFF) / 255.0f,
                1.0f);
            add_toast(t.message, t.title, t.icon, col, t.duration);
        }

        std::string new_title = pm.drain_window_title();
        if (!new_title.empty() && m_window) {
            SDL_SetWindowTitle(m_window, new_title.c_str());
        }

        if (m_profile.scanning && m_page == Page::Game && !m_paused) {
            m_switch_scan_timer += dt;
            if (m_switch_scan_timer >= m_profile.interval) {
                m_switch_scan_timer -= m_profile.interval;
                m_switch_scan_idx = (m_switch_scan_idx + 1) % static_cast<int>(accessibility::buttons.size());
            }
        }

        {
            auto guard = pm.lock_core();
            pm.drain_commands(*m_core, m_accessibility_pipeline);
            const float requested_speed = settings.emulation.speed_multiplier;
            m_emulation_speed = std::isfinite(requested_speed) ? std::clamp(requested_speed, 0.1f, 10.0f) : 1.0f;
            // Python may restore a state independently of the GUI.
            if (m_core->get_total_cycles() < m_last_audio_cycle) reset_audio_timing();
            m_accessibility_pipeline.update(dt);
            m_accessibility_pipeline.apply_to_core(*m_core);
            if (m_switch_pulse > 0) {
                m_switch_pulse -= dt;
                if (m_switch_pulse <= 0) {
                    m_accessibility_pipeline.set_raw_input(m_switch_button, false, accessibility::InputSource::Switch);
                }
            }
        }

        // Avance del núcleo de emulación SM83
        if (m_core->has_cartridge()) {
            if (m_step_single_inst) {
                auto guard = pm.lock_core();
                m_core->step_instruction();
                if (pm.is_profiler_active()) {
                    pm.record_pc_hit(m_core->get_cpu_registers().pc);
                }
                m_step_single_inst = false;
                update_screen_texture();
            } else if (!m_paused || m_step_single_frame) {
                const bool single_frame = m_step_single_frame;
                const uint32_t target_cycles = single_frame ? EmulationClock::cycles_per_frame
                    : m_emulation_clock.budget(seconds, m_emulation_speed);

                auto guard = pm.lock_core();
                uint32_t elapsed = 0;
                bool profiler_on = pm.is_profiler_active();

                while (elapsed < target_cycles) {
                    elapsed += m_core->step_instruction();
                    uint16_t pc = m_core->get_cpu_registers().pc;
                    if (profiler_on) {
                        pm.record_pc_hit(pc);
                    }
                    if (m_step_over_temp_bp >= 0 && pc == static_cast<uint16_t>(m_step_over_temp_bp)) {
                        m_step_over_temp_bp = -1;
                        set_paused(true);
                        break;
                    }
                    if (pm.check_breakpoint(pc)) {
                        set_paused(true);
                        char bp_msg[64];
                        std::snprintf(bp_msg, sizeof(bp_msg), "Breakpoint alcanzado en PC = $%04X", pc);
                        add_toast(bp_msg, "Depurador SM83", ICON_FA_BUG, ImVec4(0.95f, 0.55f, 0.20f, 1.0f));
                        break;
                    }
                }

                if (!m_paused && !single_frame) m_emulation_clock.consume(elapsed);
                // Aplicar memoria congelada (RAM Freeze cheats) al finalizar el cuadro
                for (const auto& [f_addr, f_val] : pm.get_frozen_memory()) {
                    m_core->write_byte(f_addr, f_val);
                }

                if (m_core->has_new_frame() || m_step_single_frame) {
                    update_screen_texture();
                    m_core->clear_frame_ready();
                    ++m_frame_counter;
                    pm.publish_frame(m_core->get_framebuffer(), m_frame_counter);

                }

                m_step_single_frame = false;
            }
        }

        const bool playing = m_core->has_cartridge() && !m_paused;
        process_audio(seconds, playing);
        m_last_audio_cycle = m_core->get_total_cycles();

        // Cálculo de FPS reales
        ++m_fps_frame_count;
        uint64_t cur_ms = SDL_GetTicks();
        if (cur_ms - m_fps_timer >= 500) {
            m_current_fps = static_cast<float>(m_fps_frame_count) * 1000.0f / static_cast<float>(cur_ms - m_fps_timer);
            m_fps_frame_count = 0;
            m_fps_timer = cur_ms;
        }

        // Renderizado de interfaz Dear ImGui
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplSDL3_NewFrame();
        ImGui::NewFrame();

        render_quick_toolbar();
        render_game_viewport();

        // DockSpace para paneles flotantes opcionales
        const ImGuiViewport* vp = ImGui::GetMainViewport();
        ImGui::SetNextWindowPos(ImVec2(vp->WorkPos.x, vp->WorkPos.y + m_header_height));
        ImGui::SetNextWindowSize(ImVec2(vp->WorkSize.x, std::max(100.0f, vp->WorkSize.y - m_header_height)));
        ImGui::SetNextWindowViewport(vp->ID);

        ImGuiWindowFlags host_flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse |
                                      ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove |
                                      ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNavFocus |
                                      ImGuiWindowFlags_NoBackground;
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
        ImGui::Begin("VisEmuDockHost", nullptr, host_flags);
        ImGui::PopStyleVar();

        ImGuiID dockspace_id = ImGui::GetID("VisEmuMainDockSpace");
        ImGui::DockSpace(dockspace_id, ImVec2(0.0f, 0.0f), ImGuiDockNodeFlags_PassthruCentralNode);
        ImGui::End();


        if (m_show_debugger)         render_debugger_panel();
        if (m_show_memory_viewer)    render_memory_viewer_panel();
        if (m_show_tile_viewer)      render_tile_sprite_inspector();
        if (m_show_audio_visualizer) render_audio_visualizer();
        if (m_show_cheats_panel)     render_cheats_and_cartridge_panel();
        if (m_show_python_plugins)   render_python_plugins_panel();
        if (m_show_settings)         render_settings_panel();
        if (m_show_node_studio && m_node_studio) {
            m_node_studio->render(&m_show_node_studio);
        }

        render_toasts();

        ImGui::Render();
        int fb_w = 0, fb_h = 0;
        SDL_GetWindowSizeInPixels(m_window, &fb_w, &fb_h);
        glViewport(0, 0, fb_w, fb_h);
        glClearColor(0.06f, 0.08f, 0.06f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        SDL_GL_SwapWindow(m_window);
        if (m_workshop != Workshop::Closed) {
            run_workshop();
            last_ticks = SDL_GetTicksNS();
        }
    }
}

} // namespace tremu::frontend
