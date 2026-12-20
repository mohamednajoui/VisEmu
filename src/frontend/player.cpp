#include "frontend/app.hpp"
#include "frontend/ui_style.hpp"

#include <IconsFontAwesome6.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cfloat>

namespace tremu::frontend {
namespace {
using core::Button;
using accessibility::buttons;
using accessibility::InputSource;

const char* button_name(Button button) {
    for (const auto& item : buttons) {
        if (item.button == button) return item.name;
    }
    return "";
}

bool action(const char* label, float width, bool selected = false, float height = 50) {
    return ui::button(label, ImVec2(width, height), selected);
}

void heading(ImFont* font, const char* title) {
    ImGui::PushFont(font, 40);
    ImGui::TextUnformatted(title);
    ImGui::PopFont();
}

void gap(float height) {
    ImGui::Dummy(ImVec2(0, height));
}

} // namespace

void App::release_controls() {
    m_switch_pulse = 0;
    m_accessibility_pipeline.release_inputs();
    m_accessibility_pipeline.apply_to_core(*m_core);
}

void App::navigate(Page page) {
    if (page == m_page) return;
    if (m_page == Page::Game) {
        m_resume_on_return = !m_paused;
        set_paused(true);
    }
    release_controls();
    if (page == Page::Aids) m_preview = m_accessibility_pipeline;
    m_preview.release_inputs();
    m_page = page;
    m_reset_scroll = true;
    if (page == Page::Game && m_resume_on_return) set_paused(false);
}

void App::load_aids() {
    for (const auto& item : buttons) m_profile.apply(m_accessibility_pipeline, item.button);
    std::unique_ptr<char, decltype(&SDL_free)> folder(SDL_GetPrefPath("VisEmu", "Player"), SDL_free);
    if (!folder) {
        add_toast("No se pudo abrir la carpeta de preferencias.", "Mis ayudas");
        return;
    }
    m_aids_path = std::string(folder.get()) + "controles.txt";
    m_aids_temp_path = m_aids_path + ".tmp";
    SDL_PathInfo info{};
    if (!SDL_GetPathInfo(m_aids_path.c_str(), &info)) return;
    size_t size = 0;
    std::unique_ptr<char, decltype(&SDL_free)> data(
        info.size <= AidProfile::Buffer{}.size() ? static_cast<char*>(SDL_LoadFile(m_aids_path.c_str(), &size)) : nullptr,
        SDL_free);
    if (!data || !m_profile.parse({data.get(), size})) {
        add_toast("Revisa el archivo controles.txt de VisEmu.", "No se pudieron leer las ayudas");
        return;
    }
    for (const auto& item : buttons) m_profile.apply(m_accessibility_pipeline, item.button);
}

bool App::save_aids() {
    AidProfile::Buffer data;
    const auto used = m_profile.serialize(data);
    if (!used || m_aids_path.empty() || !SDL_SaveFile(m_aids_temp_path.c_str(), data.data(), used) ||
        !SDL_RenamePath(m_aids_temp_path.c_str(), m_aids_path.c_str())) {
        add_toast("Comprueba los permisos y el espacio disponible.", "No se pudo guardar");
        return false;
    }
    return true;
}

void App::render_quick_toolbar() {
    const auto* vp = ImGui::GetMainViewport();
    m_header_height = 80;
    ImGui::SetNextWindowPos(vp->WorkPos);
    ImGui::SetNextWindowSize(ImVec2(vp->WorkSize.x, m_header_height));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(20, 14));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0);
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ui::color(ImGuiCol_PopupBg));
    ImGui::Begin("##Navigation", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus);
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(3);
    auto* draw = ImGui::GetWindowDrawList();
    draw->AddLine(ImVec2(vp->WorkPos.x, vp->WorkPos.y + m_header_height - 1),
                  ImVec2(vp->WorkPos.x + vp->WorkSize.x, vp->WorkPos.y + m_header_height - 1), ui::packed(ImGuiCol_Separator));
    const bool game = m_page == Page::Game;
    const bool compact = vp->WorkSize.x < 970;
    const bool dark = m_ui_theme == UITheme::DMGDark || m_ui_theme == UITheme::AtomicPurple;
    const auto logo = dark ? m_logo_dark : m_logo_light;
    if (logo) {
        const ImVec2 size = compact ? ImVec2(105, 28) : ImVec2(150, 40);
        ImGui::SetCursorPosY((m_header_height - size.y) * 0.5f);
        ImGui::Image(static_cast<ImTextureID>(logo), size);
    } else {
        ImGui::SetCursorPosY(23);
        ImGui::PushFont(m_font_large, 30);
        ImGui::TextColored(ui::accent(), "VisEmu");
        ImGui::PopFont();
    }
    auto next = [] { ImGui::SameLine(0, 7); ImGui::SetCursorPosY(14); };
    auto tab = [&](const char* label, float width, bool active) {
        const bool clicked = ui::button(label, ImVec2(width, 52), false, !active);
        if (active) {
            const auto a = ImGui::GetItemRectMin();
            const auto b = ImGui::GetItemRectMax();
            draw->AddRectFilled(ImVec2(a.x + 14, b.y - 3), ImVec2(b.x - 14, b.y - 1), ui::packed(ImGuiCol_CheckMark), 1);
        }
        return clicked;
    };
    next();
    ImGui::SetCursorPosX(compact ? 137.0f : 178.0f);
    if (game) {
        if (tab(compact ? ICON_FA_ARROW_LEFT " Juegos" : ICON_FA_ARROW_LEFT " Biblioteca", compact ? 115.0f : 172.0f, false)) navigate(Page::Library);
        next();
        if (action(m_paused ? ICON_FA_PLAY " Seguir" : ICON_FA_PAUSE " Pausa", 116, true)) set_paused(!m_paused);
        next();
        if (tab(ICON_FA_GAMEPAD " Mando", 110, m_profile.show_pad)) {
            m_profile.show_pad = !m_profile.show_pad;
            release_controls();
            save_aids();
        }
    } else {
        if (tab(ICON_FA_GRIP " Biblioteca", 168, m_page == Page::Library)) navigate(Page::Library);
    }
    next();
    if (tab(ICON_FA_UNIVERSAL_ACCESS " Ayudas", 124, m_page == Page::Aids)) m_workshop = Workshop::Manage;
    ImGui::SetItemTooltip("Mis ayudas · F1");
    if (!game) {
        next();
        if (tab(ICON_FA_PLUS " Crear", 106, m_page == Page::Create)) m_workshop = Workshop::Create;
        ImGui::SetItemTooltip("Crear ayuda · Ctrl+N");
    }
    next();
    ImGui::SetCursorPosX(vp->WorkSize.x - 132);
    if (ui::button(ICON_FA_GEAR "##Ajustes", ImVec2(50, 50), false, !m_show_settings)) m_show_settings = !m_show_settings;
    ImGui::SetItemTooltip("Ajustes · F2");
    next();
    if (ui::button(ICON_FA_ELLIPSIS "##Más", ImVec2(50, 50), false, true)) m_open_options = true;
    ImGui::SetItemTooltip("Más opciones · F4");
    render_main_menu_bar();
    ImGui::End();
}

namespace {
bool matches_title(const char* title, const char* filter) {
    if (!filter[0]) return true;
    const auto length = std::strlen(filter);
    for (; *title; ++title) {
        if (SDL_strncasecmp(title, filter, length) == 0) return true;
    }
    return false;
}
}

void App::render_library() {
    const float width = ImGui::GetContentRegionAvail().x;
    heading(m_font_large, "Biblioteca");
    ImGui::SameLine(width - 260);
    if (action(ICON_FA_FOLDER_OPEN " Abrir juego", 200, true)) {
        const auto path = open_rom_file_dialog();
        if (!path.empty()) load_rom(path);
    }
    ImGui::SameLine();
    if (ui::button(ICON_FA_ARROWS_ROTATE "##Actualizar", ImVec2(50, 50), false, true)) refresh_rom_catalog();
    ImGui::SetItemTooltip("Actualizar biblioteca");
    gap(16);
    const bool in_session = m_core->has_cartridge();
    if (in_session) {
        ImGui::PushStyleColor(ImGuiCol_ChildBg, ui::color(ImGuiCol_PopupBg));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(16, 16));
        ImGui::BeginChild("##session", ImVec2(width, 160), ImGuiChildFlags_AlwaysUseWindowPadding);
        ImGui::Image(static_cast<ImTextureID>(m_screen_texture), ImVec2(128, 115));
        ImGui::SameLine(0, 20);
        ImGui::BeginGroup();
        ImGui::TextDisabled("Partida actual");
        ImGui::PushFont(m_font_large, 29);
        ImGui::TextUnformatted(m_loaded_rom_title.empty() ? "Juego abierto" : m_loaded_rom_title.c_str());
        ImGui::PopFont();
        if (action(ICON_FA_PLAY " Continuar", 180, true, 44)) navigate(Page::Game);
        ImGui::EndGroup();
        ImGui::EndChild();
        ImGui::PopStyleVar();
        ImGui::PopStyleColor();
        gap(14);
    }
    if (!m_rom_catalog.empty() || m_rom_search_filter[0]) {
        ImGui::SetNextItemWidth(-1);
        ImGui::InputTextWithHint("##buscar", "Buscar juego…", m_rom_search_filter, sizeof(m_rom_search_filter));
        gap(10);
    }
    int visible = 0;
    for (const auto& game : m_rom_catalog) {
        if (in_session && game.full_path == m_loaded_rom_path) continue;
        if (!matches_title(game.clean_title.c_str(), m_rom_search_filter)) continue;
        ++visible;
        ImGui::PushID(game.full_path.c_str());
        const auto a = ImGui::GetCursorScreenPos();
        const float row_width = ImGui::GetContentRegionAvail().x;
        const float wrap = std::max(120.0f, row_width - 160);
        const float title_size = 29.0f;
        const float title_h = m_font_large->CalcTextSizeA(title_size, FLT_MAX, wrap, game.clean_title.c_str()).y;
        const float height = std::max(96.0f, title_h + 48);
        ImGui::PushStyleColor(ImGuiCol_Button, ui::color(ImGuiCol_PopupBg));
        const bool clicked = ui::button("##juego", ImVec2(row_width, height));
        ImGui::PopStyleColor();
        auto* draw = ImGui::GetWindowDrawList();
        const auto b = ImGui::GetItemRectMax();
        const ImVec2 tile(a.x + 15, a.y + (height - 52) / 2);
        draw->AddRectFilled(tile, ImVec2(tile.x + 52, tile.y + 52), ui::packed(ImGuiCol_FrameBg), 10);
        draw->AddText(m_font_large, 24, ImVec2(tile.x + 13, tile.y + 13), ui::packed(ImGuiCol_CheckMark), ICON_FA_GAMEPAD);
        const float y = a.y + (height - title_h - ImGui::GetFontSize() - 3) * 0.5f;
        draw->AddText(m_font_large, title_size, ImVec2(a.x + 83, y), ui::packed(ImGuiCol_Text),
                      game.clean_title.c_str(), nullptr, wrap);
        char detail[80];
        std::snprintf(detail, sizeof(detail), "%s%s", game.region_badge.c_str(), game.has_sav_file ? "  ·  Partida guardada" : "");
        draw->AddText(m_font_default, 20, ImVec2(a.x + 83, y + title_h + 3), ui::packed(ImGuiCol_TextDisabled), detail);
        draw->AddText(ImVec2(b.x - 29, a.y + (height - ImGui::GetFontSize()) * 0.5f), ui::packed(ImGuiCol_TextDisabled), ICON_FA_CHEVRON_RIGHT);
        ImGui::SetItemTooltip("%s", game.full_path.c_str());
        if (clicked) load_rom(game.full_path);
        ImGui::PopID();
    }
    if (visible == 0) {
        if (m_rom_search_filter[0]) {
            ImGui::TextDisabled("Sin resultados");
            if (action("Borrar búsqueda", 160)) m_rom_search_filter[0] = '\0';
        } else if (!in_session) {
            gap(42);
            ImGui::PushFont(m_font_large, 26);
            ImGui::TextUnformatted("Tu biblioteca está vacía");
            ImGui::PopFont();
            ImGui::TextDisabled("Abre o arrastra un archivo de juego.");
        }
    }
}

void App::render_scan_bar(float width) {
    const float cell = (width - 7 * 8) / 8;
    for (int i = 0; i < static_cast<int>(buttons.size()); ++i) {
        if (i) ImGui::SameLine();
        if (action(buttons[i].name, cell, i == m_switch_scan_idx)) {
            m_switch_scan_idx = i;
            m_switch_scan_timer = 0;
            trigger_switch_selection();
        }
    }
}

void App::render_controller(ImVec2 origin, float unit) {
    auto& input = m_page == Page::Game ? m_accessibility_pipeline : m_preview;
    const bool playing = m_page != Page::Game || !m_paused;
    ImGui::PushID("controller");
    auto pad = [&](Button button, const char* label, float x, float y, float span = 1.0f) {
        ImGui::SetCursorScreenPos(ImVec2(origin.x + x * unit, origin.y + y * unit));
        const bool active = input.is_button_pressed(button);
        const bool held = input.is_latched(button);
        const float width = span * unit - 6;
        const bool clicked = action(label, width, active || held, unit - 6);
        const bool pressed = playing && (clicked || ImGui::IsItemActive());
        input.set_raw_input(button, pressed, InputSource::Pointer);
        input.set_hover_state(button, playing && ImGui::IsItemHovered());
        const auto pos = ImGui::GetItemRectMin();
        const auto end = ImGui::GetItemRectMax();
        auto* draw = ImGui::GetWindowDrawList();
        const float progress = input.get_dwell_progress(button);
        if (progress > 0) {
            draw->AddLine(ImVec2(pos.x + 5, end.y - 6), ImVec2(pos.x + 5 + (width - 10) * progress, end.y - 6),
                          active || held ? ImGui::ColorConvertFloat4ToU32(ui::on_accent()) : ui::packed(ImGuiCol_CheckMark), 4);
        }
        if (held) draw->AddText(m_font_large, 13, ImVec2(pos.x + 5, pos.y + 3), ImGui::ColorConvertFloat4ToU32(ui::on_accent()), ICON_FA_LOCK);
    };
    pad(Button::Up, ICON_FA_ARROW_UP "##Arriba", 1, 0);
    pad(Button::Left, ICON_FA_ARROW_LEFT "##Izquierda", 0, 1);
    pad(Button::Right, ICON_FA_ARROW_RIGHT "##Derecha", 2, 1);
    pad(Button::Down, ICON_FA_ARROW_DOWN "##Abajo", 1, 2);
    pad(Button::B, "B", 3.5f, 0.8f, 1.15f);
    pad(Button::A, "A", 4.8f, 0.25f, 1.15f);
    pad(Button::Select, "Select", 3, 2, 1.5f);
    pad(Button::Start, "Start", 4.5f, 2, 1.5f);
    ImGui::PopID();
}

void App::edit_aid(Button button) {
    navigate(Page::Create);
    m_edit_button = button;
    m_preview.release_inputs();
    auto& draft = m_preview.get_config(button);
    draft = m_profile.aids[static_cast<size_t>(button)].config;
    if (!configured(draft)) draft.latch_mode = true;
}

void App::render_aids() {
    const float width = ImGui::GetContentRegionAvail().x;
    heading(m_font_large, "Mis ayudas");
    ImGui::SameLine(width - 215);
    if (action(ICON_FA_CIRCLE_PLUS "  Crear ayuda", 210, true)) m_workshop = Workshop::Create;
    gap(12);
    const auto start = ImGui::GetCursorPos();
    const float unit = std::min(70.0f, width / 13);
    const float column = width - unit * 6 - 24;
    ImGui::BeginGroup();
    ImGui::PushFont(m_font_large, 30);
    ImGui::TextUnformatted("Mando en pantalla");
    ImGui::PopFont();
    gap(5);
    if (action(m_profile.show_pad ? ICON_FA_CHECK "  Mostrar al jugar" : "Mostrar al jugar",
               column, m_profile.show_pad)) {
        m_profile.show_pad = !m_profile.show_pad;
        save_aids();
    }
    if (action(m_profile.scanning ? ICON_FA_CHECK "  Barrido con Espacio" : "Barrido con Espacio",
               column, m_profile.scanning)) {
        m_profile.scanning = !m_profile.scanning;
        m_switch_scan_idx = 0;
        m_switch_scan_timer = 0;
        save_aids();
    }
    if (m_profile.scanning) {
        ImGui::TextUnformatted("Tiempo por botón");
        ImGui::SetNextItemWidth(column);
        ImGui::SliderFloat("##tiempo", &m_profile.interval, 0.25f, 2.5f, "%.2f s", ImGuiSliderFlags_AlwaysClamp);
        if (ImGui::IsItemDeactivatedAfterEdit()) save_aids();
    }
    ImGui::EndGroup();
    const float after = ImGui::GetCursorPosY();
    ImGui::SetCursorPos(ImVec2(start.x + column + 24, start.y));
    ImGui::TextUnformatted("Probar mando");
    m_preview.update(ImGui::GetIO().DeltaTime);
    ImGui::SetCursorPosX(start.x + column + 24);
    render_controller(ImGui::GetCursorScreenPos(), unit);
    ImGui::SetCursorPos(ImVec2(start.x, std::max(after, start.y + unit * 3 + 50)));
    if (m_core->has_cartridge()) {
        if (action(ICON_FA_PLAY "  Volver al juego", 205, true)) navigate(Page::Game);
        ImGui::SameLine();
    }
    if (action("Soltar todo", 160)) {
        m_preview.release_inputs();
        release_controls();
    }
    gap(12);
    ImGui::PushFont(m_font_large, 25);
    ImGui::TextUnformatted("Por botón");
    ImGui::PopFont();
    gap(2);
    bool any = false;
    for (const auto& [button, name] : buttons) {
        auto& aid = m_profile.aids[static_cast<size_t>(button)];
        const auto& cfg = aid.config;
        if (!configured(cfg)) continue;
        any = true;
        ImGui::PushID(name);
        ImGui::Separator();
        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted(name);
        ImGui::SameLine(120);
        ImGui::Text("%s%s%s%s%s", cfg.companion ? button_name(*cfg.companion) : "",
                    cfg.companion ? "   " : "", cfg.latch_mode ? "Fijar   " : "", cfg.auto_fire ? "Repetir   " : "",
                    cfg.dwell_time_sec > 0 ? "Puntero" : "");
        ImGui::SameLine(width - 260);
        if (action(aid.enabled ? ICON_FA_CHECK "  Activa" : "Inactiva", 124, aid.enabled)) {
            aid.enabled = !aid.enabled;
            if (save_aids()) {
                m_profile.apply(m_accessibility_pipeline, button);
                m_preview = m_accessibility_pipeline;
                m_preview.release_inputs();
            } else {
                aid.enabled = !aid.enabled;
            }
        }
        ImGui::SameLine();
        if (action(ICON_FA_PEN "  Editar", 124)) {
            m_edit_button = button;
            m_workshop = Workshop::Edit;
        }
        ImGui::PopID();
    }
    if (!any) ImGui::TextDisabled("Todavía no hay ayudas por botón.");
    gap(14);
    if (ImGui::TreeNode("Preajustes")) {
        const bool one_hand = action("Una mano", 168);
        ImGui::SetItemTooltip("Fija izquierda y derecha y repite A y B.");
        ImGui::SameLine();
        const bool hover = action("Permanencia", 180);
        ImGui::SetItemTooltip("Activa los ocho botones tras 0,45 s con el puntero.");
        if (one_hand || hover) {
            const auto previous = m_profile.aids;
            const bool previous_pad = m_profile.show_pad;
            for (const auto& item : buttons) {
                auto& aid = m_profile.aids[static_cast<size_t>(item.button)];
                if (hover) {
                    aid.config.dwell_time_sec = 0.45f;
                } else if (item.button == Button::Left || item.button == Button::Right) {
                    aid.config.latch_mode = true;
                } else if (item.button == Button::A || item.button == Button::B) {
                    aid.config.auto_fire = true;
                    aid.config.auto_fire_rate_hz = 10;
                } else {
                    continue;
                }
                aid.enabled = true;
            }
            if (hover) m_profile.show_pad = true;
            if (save_aids()) {
                for (const auto& item : buttons) m_profile.apply(m_accessibility_pipeline, item.button);
                m_preview = m_accessibility_pipeline;
                m_preview.release_inputs();
            } else {
                m_profile.aids = previous;
                m_profile.show_pad = previous_pad;
            }
        }
        ImGui::TreePop();
    }
}

void App::render_creator() {
    const float width = ImGui::GetContentRegionAvail().x;
    heading(m_font_large, "Crear una ayuda");
    ImGui::SameLine(width - 327);
    if (action(ICON_FA_DIAGRAM_PROJECT "  Node Studio", 184)) m_show_node_studio = true;
    ImGui::SameLine();
    if (action(ICON_FA_CODE "  Python", 130)) m_show_python_plugins = true;
    gap(16);
    ImGui::TextUnformatted("Botón");
    const int columns = width < 910 ? 4 : 8;
    const float button_w = (width + 8) / columns - 8;
    for (int i = 0; i < static_cast<int>(buttons.size()); ++i) {
        if (i % columns != 0) ImGui::SameLine();
        const auto& [button, name] = buttons[i];
        if (action(name, button_w, m_edit_button == button) && button != m_edit_button) edit_aid(button);
    }
    gap(18);
    const float left = std::min(width * 0.55f, 520.0f);
    auto& draft = m_preview.get_config(m_edit_button);
    bool changed = false;
    ImGui::BeginGroup();
    ImGui::PushFont(m_font_large, 25);
    ImGui::TextUnformatted("Comportamiento");
    ImGui::PopFont();
    gap(4);
    auto option = [&](const char* label, bool& value) {
        char caption[128];
        std::snprintf(caption, sizeof(caption), "%s%s###%s", value ? ICON_FA_CHECK "  " : "", label, label);
        if (action(caption, left, value)) {
            value = !value;
            changed = true;
        }
    };
    option("Mantener pulsado", draft.latch_mode);
    if (draft.companion) {
        ImGui::Text("También pulsa %s", button_name(*draft.companion));
        if (action("Quitar segundo botón", left)) {
            draft.companion.reset();
            changed = true;
        }
    }
    option("Repetir pulsaciones", draft.auto_fire);
    if (draft.auto_fire) {
        ImGui::SetNextItemWidth(left);
        changed |= ImGui::SliderFloat("##frecuencia", &draft.auto_fire_rate_hz, 1, 30,
                                      "%.0f veces por segundo", ImGuiSliderFlags_AlwaysClamp);
    }
    bool dwell = draft.dwell_time_sec > 0;
    option("Activar por permanencia", dwell);
    if (dwell) {
        if (draft.dwell_time_sec <= 0) draft.dwell_time_sec = 0.6f;
        ImGui::SetNextItemWidth(left);
        changed |= ImGui::SliderFloat("##espera", &draft.dwell_time_sec, 0.2f, 2.0f,
                                      "Esperar %.2f segundos", ImGuiSliderFlags_AlwaysClamp);
    } else {
        draft.dwell_time_sec = 0;
    }
    ImGui::EndGroup();
    if (changed) m_preview.release_inputs();
    ImGui::SameLine(0, 36);
    ImGui::BeginGroup();
    ImGui::PushFont(m_font_large, 25);
    ImGui::TextUnformatted("Vista previa");
    ImGui::PopFont();
    gap(4);
    const float preview_w = ImGui::GetContentRegionAvail().x;
    ImGui::PushFont(m_font_large, 34);
    const bool active = m_preview.is_button_pressed(m_edit_button);
    ImGui::PushID("preview");
    const bool clicked = action(button_name(m_edit_button), preview_w, active, 106);
    ImGui::PopID();
    m_preview.set_raw_input(m_edit_button, clicked || ImGui::IsItemActive(), InputSource::Pointer);
    m_preview.set_hover_state(m_edit_button, ImGui::IsItemHovered());
    m_preview.update(ImGui::GetIO().DeltaTime);
    ImGui::PopFont();
    if (dwell) ImGui::ProgressBar(m_preview.get_dwell_progress(m_edit_button), ImVec2(preview_w, 8), "");
    ImGui::TextUnformatted(m_preview.is_latched(m_edit_button) ? "Fijado · pulsa para soltar" :
                           m_preview.is_button_pressed(m_edit_button) ? "Pulsado" : "Suelto");
    if (action("Reiniciar prueba", preview_w, false, 46)) m_preview.release_inputs();
    ImGui::EndGroup();
    gap(16);
    auto& saved = m_profile.aids[static_cast<size_t>(m_edit_button)];
    const bool has_rule = configured(draft);
    if (dwell && !m_profile.show_pad) ImGui::TextWrapped("Al guardar se mostrará el mando en pantalla.");
    if (has_rule || configured(saved.config)) {
        if (action(has_rule ? ICON_FA_CHECK "  Guardar y activar" : ICON_FA_TRASH "  Eliminar ayuda", 245, true)) {
            const auto previous = saved;
            const bool previous_pad = m_profile.show_pad;
            if (dwell) m_profile.show_pad = true;
            saved = {draft, has_rule};
            if (save_aids()) {
                m_profile.apply(m_accessibility_pipeline, m_edit_button);
                navigate(Page::Aids);
            } else {
                saved = previous;
                m_profile.show_pad = previous_pad;
            }
        }
        ImGui::SameLine(0, 16);
    }
    if (action("Cancelar", 150)) navigate(Page::Aids);
}

} // namespace tremu::frontend
