#include "node_studio_window.hpp"
#include "frontend/ui_style.hpp"
#include <IconsFontAwesome6.h>
#include "core/plugins/plugin_manager.hpp"
#include <imgui_internal.h>
#include <algorithm>
#include <iostream>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <commdlg.h>
#endif

namespace visemu::frontend {
namespace ui = tremu::frontend::ui;

NodeStudioWindow::NodeStudioWindow() {
    ax::NodeEditor::Config config;
    config.SettingsFile = "visemu_node_editor.json";
    m_context = ax::NodeEditor::CreateEditor(&config);
    if (m_context) {
        ax::NodeEditor::SetCurrentEditor(m_context);
    }
    m_active_graph = &m_graph;

    // carreguem el preset inicial
    load_demo_node_graph(1);
}

NodeStudioWindow::~NodeStudioWindow() {
    if (m_context) {
        ax::NodeEditor::SetCurrentEditor(nullptr);
        ax::NodeEditor::DestroyEditor(m_context);
        m_context = nullptr;
    }
}

void NodeStudioWindow::push_undo_snapshot() {
    if (!m_active_graph) return;
    m_undo_stack.push_back(m_active_graph->to_json());
    if (m_undo_stack.size() > 50) {
        m_undo_stack.erase(m_undo_stack.begin());
    }
    m_redo_stack.clear();
}

void NodeStudioWindow::sync_and_recompile() {
    if (m_active_subgraph_node_id != 0) {
        auto* parent_node = m_graph.find_node(m_active_subgraph_node_id);
        if (parent_node) {
            parent_node->subgraph_json = m_subgraph_instance.to_json();
        }
    }
    m_last_compiled_code = m_compiler.compile(m_graph);
}

void NodeStudioWindow::undo() {
    if (!can_undo() || !m_active_graph) return;
    m_redo_stack.push_back(m_active_graph->to_json());
    std::string prev = m_undo_stack.back();
    m_undo_stack.pop_back();
    m_active_graph->from_json(prev);
    sync_and_recompile();
}

void NodeStudioWindow::redo() {
    if (!can_redo() || !m_active_graph) return;
    m_undo_stack.push_back(m_active_graph->to_json());
    std::string next = m_redo_stack.back();
    m_redo_stack.pop_back();
    m_active_graph->from_json(next);
    sync_and_recompile();
}

void NodeStudioWindow::enter_subgraph(uint32_t macro_node_id) {
    auto* node = m_graph.find_node(macro_node_id);
    if (!node || node->type_id != "macro_subgraph") return;

    m_active_subgraph_node_id = macro_node_id;
    m_active_subgraph_name = node->name;
    m_subgraph_instance.clear();

    if (!node->subgraph_json.empty()) {
        m_subgraph_instance.from_json(node->subgraph_json);
    } else {
        auto& reg = nodes::NodeRegistry::instance();
        reg.instantiate(m_subgraph_instance, "macro_input", 100, 150);
        reg.instantiate(m_subgraph_instance, "macro_output", 600, 150);
    }

    m_active_graph = &m_subgraph_instance;
    if (m_context) {
        ax::NodeEditor::SetCurrentEditor(m_context);
        ax::NodeEditor::NavigateToContent(0.0f);
    }
}

void NodeStudioWindow::exit_subgraph() {
    if (m_active_subgraph_node_id != 0) {
        auto* node = m_graph.find_node(m_active_subgraph_node_id);
        if (node) {
            node->subgraph_json = m_subgraph_instance.to_json();
        }
    }
    m_active_subgraph_node_id = 0;
    m_active_subgraph_name.clear();
    m_active_graph = &m_graph;
    m_last_compiled_code = m_compiler.compile(m_graph);
    if (m_context) {
        ax::NodeEditor::SetCurrentEditor(m_context);
        ax::NodeEditor::NavigateToContent(0.0f);
    }
}

void NodeStudioWindow::render_breadcrumbs() {
    if (m_active_subgraph_node_id != 0) {
        ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.12f, 0.15f, 0.22f, 1.0f));
        ImGui::BeginChild("BreadcrumbsBar", ImVec2(0, 32), false, ImGuiWindowFlags_NoScrollbar);
        ImGui::AlignTextToFramePadding();

        if (ImGui::Button(" Grafo Principal ")) {
            exit_subgraph();
        }
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(0.5f, 0.7f, 1.0f, 1.0f), ">");
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.2f, 1.0f), "Subgrafo: %s", m_active_subgraph_name.c_str());
        ImGui::SameLine(ImGui::GetWindowWidth() - 150);
        if (ImGui::Button(" < Volver al Grafo ")) {
            exit_subgraph();
        }

        ImGui::EndChild();
        ImGui::PopStyleColor();
        ImGui::Spacing();
    }
}

void NodeStudioWindow::render_search_bar() {
    if (!m_show_search_bar) return;

    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.14f, 0.16f, 0.20f, 1.0f));
    ImGui::BeginChild("NodeSearchBar", ImVec2(0, 34), true, ImGuiWindowFlags_NoScrollbar);
    ImGui::AlignTextToFramePadding();

    ImGui::TextColored(ImVec4(0.3f, 0.8f, 1.0f, 1.0f), "Buscar:");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(240.0f);
    ImGui::InputTextWithHint("##SearchNodeQuery", "Nombre, tipo o registro...", m_search_node_query, sizeof(m_search_node_query));

    std::string q = m_search_node_query;
    std::transform(q.begin(), q.end(), q.begin(), [](unsigned char c) { return static_cast<char>(::tolower(c)); });

    if (!q.empty() && m_active_graph) {
        for (const auto& n : m_active_graph->get_nodes()) {
            std::string n_name = n->name;
            std::transform(n_name.begin(), n_name.end(), n_name.begin(), [](unsigned char c) { return static_cast<char>(::tolower(c)); });
            if (n_name.find(q) != std::string::npos || n->type_id.find(q) != std::string::npos) {
                ImGui::SameLine();
                std::string btn_label = n->name + " (#" + std::to_string(n->id) + ")";
                if (ImGui::SmallButton(btn_label.c_str())) {
                    if (m_context) {
                        ax::NodeEditor::SetCurrentEditor(m_context);
                        ax::NodeEditor::SelectNode(n->id);
                        ax::NodeEditor::NavigateToSelection(true, 0.3f);
                    }
                }
            }
        }
    }

    ImGui::SameLine(ImGui::GetWindowWidth() - 40);
    if (ImGui::SmallButton(" X ")) {
        m_show_search_bar = false;
        m_search_node_query[0] = '\0';
    }

    ImGui::EndChild();
    ImGui::PopStyleColor();
    ImGui::Spacing();
}

void NodeStudioWindow::load_demo_node_graph(int demo_index) {
    push_undo_snapshot();
    m_graph.load_preset(demo_index);
    m_active_graph = &m_graph;
    m_active_subgraph_node_id = 0;
    m_last_compiled_code = m_compiler.compile(m_graph);
}

void NodeStudioWindow::render(bool* p_open) {
    if (!p_open || !*p_open) {
        m_open = false;
        return;
    }
    m_open = true;

    if (!m_context) return;
    ax::NodeEditor::SetCurrentEditor(m_context);

    auto& style = ax::NodeEditor::GetStyle();
    style.NodeRounding = 9;
    style.NodePadding = ImVec4(10, 8, 10, 8);
    style.Colors[ax::NodeEditor::StyleColor_Bg] = ui::color(ImGuiCol_WindowBg);
    auto grid = ui::color(ImGuiCol_Border); grid.w = 0.24f;
    style.Colors[ax::NodeEditor::StyleColor_Grid] = grid;
    style.Colors[ax::NodeEditor::StyleColor_NodeBg] = ui::color(ImGuiCol_PopupBg);
    style.Colors[ax::NodeEditor::StyleColor_NodeBorder] = ui::color(ImGuiCol_Border);
    style.Colors[ax::NodeEditor::StyleColor_HovNodeBorder] = ui::color(ImGuiCol_TextDisabled);
    style.Colors[ax::NodeEditor::StyleColor_SelNodeBorder] = ui::accent();
    ImGui::SetNextWindowSize(ImVec2(1050, 720), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("Node Studio###NodeStudioWindow", p_open, ImGuiWindowFlags_MenuBar)) {
        ax::NodeEditor::SetCurrentEditor(nullptr);
        ImGui::End();
        return;
    }

    render_toolbar();
    render_debugger_bar();
    render_breadcrumbs();
    render_search_bar();

    // pestanyes: llenç de nodes o vista prèvia del codi Python
    if (ImGui::BeginTabBar("NodeStudioTabs")) {
        if (ImGui::BeginTabItem("Grafo")) {
            render_canvas();
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("Python")) {
            render_code_viewer();
            ImGui::EndTabItem();
        }

        if (m_show_variables_panel && ImGui::BeginTabItem("Variables")) {
            render_variable_manager();
            ImGui::EndTabItem();
        }

        ImGui::EndTabBar();
    }

    render_export_modal();

    ax::NodeEditor::SetCurrentEditor(nullptr);
    ImGui::End();
}

void NodeStudioWindow::render_toolbar() {
    if (ImGui::BeginMenuBar()) {
        if (ImGui::BeginMenu("Archivo")) {
            if (ImGui::MenuItem("Nuevo Grafo", "Ctrl+N")) {
                push_undo_snapshot();
                m_graph.clear();
                m_active_graph = &m_graph;
                m_active_subgraph_node_id = 0;
                sync_and_recompile();
            }
            if (ImGui::MenuItem("Cargar Grafo (.ngraph)...", "Ctrl+O")) {
#ifdef _WIN32
                char filename[MAX_PATH] = "";
                OPENFILENAMEA ofn = {};
                ofn.lStructSize = sizeof(ofn);
                ofn.lpstrFilter = "VisEmu Node Graph (*.ngraph;*.vgraph)\0*.ngraph;*.vgraph\0All Files (*.*)\0*.*\0";
                ofn.lpstrFile = filename;
                ofn.nMaxFile = MAX_PATH;
                ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
                if (GetOpenFileNameA(&ofn)) {
                    push_undo_snapshot();
                    if (m_graph.load_from_file(filename)) {
                        m_active_graph = &m_graph;
                        m_active_subgraph_node_id = 0;
                        sync_and_recompile();
                    }
                }
#endif
            }
            if (ImGui::MenuItem("Guardar Grafo Como...", "Ctrl+S")) {
#ifdef _WIN32
                char filename[MAX_PATH] = "mi_plugin.ngraph";
                OPENFILENAMEA ofn = {};
                ofn.lStructSize = sizeof(ofn);
                ofn.lpstrFilter = "VisEmu Node Graph (*.ngraph)\0*.ngraph\0All Files (*.*)\0*.*\0";
                ofn.lpstrFile = filename;
                ofn.nMaxFile = MAX_PATH;
                ofn.Flags = OFN_OVERWRITEPROMPT;
                if (GetSaveFileNameA(&ofn)) {
                    m_graph.save_to_file(filename);
                }
#endif
            }
            ImGui::Separator();
            if (ImGui::MenuItem("Exportar Plugin Standalone (.py)...", "Ctrl+E")) {
                m_show_export_modal = true;
            }
            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("Edicion")) {
            if (ImGui::MenuItem("Deshacer", "Ctrl+Z", false, can_undo())) {
                undo();
            }
            if (ImGui::MenuItem("Rehacer", "Ctrl+Y", false, can_redo())) {
                redo();
            }
            ImGui::Separator();
            if (ImGui::MenuItem("Buscar Nodo...", "Ctrl+F")) {
                m_show_search_bar = true;
            }
            if (ImGui::MenuItem("Centrar Todo el Grafo", "Home")) {
                ax::NodeEditor::NavigateToContent(0.3f);
            }
            ImGui::Separator();
            if (ImGui::MenuItem("Crear Caja de Comentario / Grupo", "C")) {
                push_undo_snapshot();
                auto& reg = nodes::NodeRegistry::instance();
                reg.instantiate(*m_active_graph, "comment_box", 200, 200);
                sync_and_recompile();
            }
            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("Plantillas")) {
            if (ImGui::MenuItem("1. HUD OSD & Low HP Auto-Heal")) {
                load_demo_node_graph(1);
            }
            if (ImGui::MenuItem("2. Copper Water & Scanlines")) {
                load_demo_node_graph(2);
            }
            if (ImGui::MenuItem("3. Cheat Engine Vidas Infinitas")) {
                load_demo_node_graph(3);
            }
            if (ImGui::MenuItem("4. Screen Shake & Flash FX al Recibir Daño")) {
                load_demo_node_graph(4);
            }
            if (ImGui::MenuItem("5. Snippet Python: Modulador & OSD")) {
                load_demo_node_graph(5);
            }
            if (ImGui::MenuItem("6. Macro Subgrafo & Cajas de Comentarios")) {
                load_demo_node_graph(6);
            }
            ImGui::Separator();
            if (ImGui::MenuItem("Lienzo en Blanco")) {
                push_undo_snapshot();
                m_graph.clear();
                m_active_graph = &m_graph;
                m_active_subgraph_node_id = 0;
                sync_and_recompile();
            }
            ImGui::EndMenu();
        }

        if (ImGui::BeginMenu("Ver")) {
            ImGui::MenuItem("Visor de Codigo Python", nullptr, &m_show_code_viewer);
            ImGui::MenuItem("Panel de Variables", nullptr, &m_show_variables_panel);
            ImGui::MenuItem("Depuracion Visual (Live)", nullptr, &m_enable_visual_debugging);
            ImGui::EndMenu();
        }

        ImGui::EndMenuBar();
    }

    if (!m_compiler.error().empty()) {
        ImGui::TextWrapped("%s", m_compiler.error().c_str());
    }

    // barra d'accions ràpides
    if (ui::button(ICON_FA_PLAY " Ejecutar", ImVec2(110, 36), true)) {
        m_compiler.set_debug_mode(m_enable_visual_debugging);
        m_last_compiled_code = m_compiler.compile(m_graph);
        auto& pm = visemu::plugins::PluginManager::instance();
        if (m_compiler.error().empty() && pm.run_code_string(m_last_compiled_code)) {
            m_live_execution_active = true;
        }
    }
    ImGui::SetItemTooltip("Ejecutar · F5");
    ImGui::SameLine();
    if (ui::button(ICON_FA_STOP "##Detener", ImVec2(40, 36))) {
        auto& pm = visemu::plugins::PluginManager::instance();
        pm.stop_script();
        m_live_execution_active = false;
        nodes::NodeDebugger::instance().clear();
    }
    ImGui::SetItemTooltip("Detener");
    ImGui::SameLine(0, 16);

    if (ui::button(ICON_FA_ARROW_ROTATE_LEFT "##Deshacer", ImVec2(40, 36), false, true) && can_undo()) {
        undo();
    }
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Deshacer ultima accion (Ctrl+Z)");

    ImGui::SameLine();
    if (ui::button(ICON_FA_ARROW_ROTATE_RIGHT "##Rehacer", ImVec2(40, 36), false, true) && can_redo()) {
        redo();
    }
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Rehacer accion (Ctrl+Y)");

    ImGui::SameLine();
    if (ui::button(ICON_FA_MAGNIFYING_GLASS "##Buscar", ImVec2(40, 36), false, true)) {
        m_show_search_bar = !m_show_search_bar;
    }
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Abrir / cerrar buscador de nodos (Ctrl+F)");

    ImGui::SameLine();
    if (ui::button(ICON_FA_EXPAND "##Centrar", ImVec2(40, 36), false, true)) {
        ax::NodeEditor::NavigateToContent(0.3f);
    }
    if (ImGui::IsItemHovered()) ImGui::SetTooltip("Centrar y encuadrar todo el grafo (Home)");

    ImGui::SameLine(0, 16);

    if (ui::button(ICON_FA_FLOPPY_DISK "##Guardar", ImVec2(40, 36), false, true)) {
#ifdef _WIN32
        char filename[MAX_PATH] = "mi_plugin.ngraph";
        OPENFILENAMEA ofn = {};
        ofn.lStructSize = sizeof(ofn);
        ofn.lpstrFilter = "VisEmu Node Graph (*.ngraph)\0*.ngraph\0All Files (*.*)\0*.*\0";
        ofn.lpstrFile = filename;
        ofn.nMaxFile = MAX_PATH;
        ofn.Flags = OFN_OVERWRITEPROMPT;
        if (GetSaveFileNameA(&ofn)) {
            m_graph.save_to_file(filename);
        }
#endif
    }
    ImGui::SameLine();
    if (ui::button(ICON_FA_FOLDER_OPEN "##Cargar", ImVec2(40, 36), false, true)) {
#ifdef _WIN32
        char filename[MAX_PATH] = "";
        OPENFILENAMEA ofn = {};
        ofn.lStructSize = sizeof(ofn);
        ofn.lpstrFilter = "VisEmu Node Graph (*.ngraph;*.vgraph)\0*.ngraph;*.vgraph\0All Files (*.*)\0*.*\0";
        ofn.lpstrFile = filename;
        ofn.nMaxFile = MAX_PATH;
        ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
        if (GetOpenFileNameA(&ofn)) {
            push_undo_snapshot();
            if (m_graph.load_from_file(filename)) {
                m_active_graph = &m_graph;
                m_active_subgraph_node_id = 0;
                sync_and_recompile();
            }
        }
#endif
    }

    ImGui::SameLine();
    if (ui::button(ICON_FA_FILE_EXPORT " Exportar", ImVec2(108, 36))) {
        m_show_export_modal = true;
    }

    ImGui::SameLine(0, 16);

    if (m_live_execution_active) ImGui::TextColored(ui::accent(), "En ejecución");
    else ImGui::TextDisabled("Detenido");
    if (ImGui::GetContentRegionAvail().x > 145) ImGui::SameLine(0, 16);
    ImGui::Checkbox("Telemetría", &m_enable_visual_debugging);
    if (ImGui::IsItemHovered()) {
        ImGui::SetTooltip("Activa la iluminacion de nodos ejecutados, pulsos en cables de flujo y watchpoints en tiempo real.");
    }

    ImGui::Separator();
}

void NodeStudioWindow::render_canvas() {
    if (!m_context || !m_active_graph) return;
    ax::NodeEditor::SetCurrentEditor(m_context);

    auto& dbg = nodes::NodeDebugger::instance();
    dbg.update_timers(ImGui::GetIO().DeltaTime);

    ImGuiIO& io = ImGui::GetIO();
    if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Z)) {
        undo();
    } else if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_Y)) {
        redo();
    } else if (io.KeyCtrl && ImGui::IsKeyPressed(ImGuiKey_F)) {
        m_show_search_bar = true;
    } else if (ImGui::IsKeyPressed(ImGuiKey_Home)) {
        ax::NodeEditor::NavigateToContent(0.3f);
    } else if (!io.WantTextInput && ImGui::IsKeyPressed(ImGuiKey_C)) {
        ax::NodeEditor::NodeId sel_nodes[64];
        int sel_count = ax::NodeEditor::GetSelectedNodes(sel_nodes, 64);
        push_undo_snapshot();
        auto& reg = nodes::NodeRegistry::instance();
        if (sel_count > 0) {
            float min_x = 1e9f, min_y = 1e9f, max_x = -1e9f, max_y = -1e9f;
            for (int i = 0; i < sel_count; ++i) {
                ImVec2 pos = ax::NodeEditor::GetNodePosition(sel_nodes[i]);
                ImVec2 sz = ax::NodeEditor::GetNodeSize(sel_nodes[i]);
                min_x = (std::min)(min_x, pos.x);
                min_y = (std::min)(min_y, pos.y);
                max_x = (std::max)(max_x, pos.x + sz.x);
                max_y = (std::max)(max_y, pos.y + sz.y);
            }
            float padding = 35.0f;
            auto* cbox = reg.instantiate(*m_active_graph, "comment_box", min_x - padding, min_y - padding - 35.0f);
            if (cbox) {
                cbox->size_x = (max_x - min_x) + padding * 2.0f;
                cbox->size_y = (max_y - min_y) + padding * 2.0f + 35.0f;
                ax::NodeEditor::SetNodePosition(cbox->id, ImVec2(min_x - padding, min_y - padding - 35.0f));
                ax::NodeEditor::SetGroupSize(cbox->id, ImVec2(cbox->size_x, cbox->size_y));
            }
        } else {
            ImVec2 mpos = ax::NodeEditor::ScreenToCanvas(ImGui::GetMousePos());
            reg.instantiate(*m_active_graph, "comment_box", mpos.x, mpos.y);
        }
        sync_and_recompile();
    }

    // tecla F9: activa o treu el breakpoint al node seleccionat
    if (ImGui::IsKeyPressed(ImGuiKey_F9)) {
        ax::NodeEditor::NodeId selected_nodes[1];
        if (ax::NodeEditor::GetSelectedNodes(selected_nodes, 1) > 0) {
            uint32_t nid = static_cast<uint32_t>(selected_nodes[0].Get());
            auto* n = m_active_graph->find_node(nid);
            if (n) {
                n->has_breakpoint = !n->has_breakpoint;
                dbg.toggle_breakpoint(nid);
            }
        }
    }

    ax::NodeEditor::Begin("NodeCanvas");

    // doble clic per entrar dins d'un subgraf macro
    ax::NodeEditor::NodeId double_clicked = ax::NodeEditor::GetDoubleClickedNode();
    if (double_clicked.Get() != 0) {
        uint32_t dnid = static_cast<uint32_t>(double_clicked.Get());
        auto* dn = m_active_graph->find_node(dnid);
        if (dn && dn->type_id == "macro_subgraph") {
            enter_subgraph(dnid);
        }
    }

    // passada 1: dibuixem primer les caixes de comentari (fons)
    for (auto& node_ptr : m_active_graph->get_nodes()) {
        auto* node = node_ptr.get();
        if (!node || !node->is_group) continue;

        ImGui::PushStyleVar(ImGuiStyleVar_Alpha, 0.75f);
        ax::NodeEditor::PushStyleColor(ax::NodeEditor::StyleColor_NodeBg, ImColor(255, 255, 255, 30));
        ax::NodeEditor::PushStyleColor(ax::NodeEditor::StyleColor_NodeBorder, ImColor(255, 255, 255, 60));

        ax::NodeEditor::BeginNode(node->id);
        ImGui::PushID(static_cast<int>(node->id));
        ImGui::BeginGroup();

        char title_buf[128] = {0};
        strncpy_s(title_buf, node->name.c_str(), sizeof(title_buf) - 1);
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.95f, 0.35f, 1.0f));
        ImGui::SetNextItemWidth(260.0f);
        if (ImGui::InputText("##group_title", title_buf, sizeof(title_buf))) {
            node->name = title_buf;
        }
        ImGui::PopStyleColor();

        ax::NodeEditor::Group(ImVec2(node->size_x > 60.0f ? node->size_x : 380.0f, node->size_y > 60.0f ? node->size_y : 220.0f));

        ImGui::EndGroup();
        ImGui::PopID();
        ax::NodeEditor::EndNode();

        ax::NodeEditor::PopStyleColor(2);
        ImGui::PopStyleVar();
    }

    // passada 2: dibuixem els nodes normals
    for (auto& node_ptr : m_active_graph->get_nodes()) {
        auto* node = node_ptr.get();
        if (!node || node->is_group) continue;

        bool is_hit = dbg.is_node_active(node->id);
        bool is_paused_here = (dbg.is_paused_at_breakpoint() && dbg.get_paused_node_id() == node->id);

        ax::NodeEditor::BeginNode(node->id);

        // capçalera
        uint32_t cat_color = nodes::get_category_color(node->category);
        if (is_paused_here) {
            cat_color = 0xFF2020FF; // vermell d'alerta
        } else if (is_hit) {
            cat_color = 0xFF20D0FF; // pols groc
        }

        // marca de breakpoint
        if (node->has_breakpoint) {
            ImGui::TextColored(ImVec4(1.0f, 0.2f, 0.2f, 1.0f), "*");
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("Punto de interrupcion activo (F9 para alternar)");
            }
            ImGui::SameLine();
        }

        if (is_paused_here) {
            ImGui::TextColored(ImVec4(1.0f, 0.9f, 0.2f, 1.0f), "[PAUSA]");
            ImGui::SameLine();
        }

        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1, 1, 1, 1));
        ImGui::TextUnformatted(node->name.c_str());
        ImGui::PopStyleColor();

        if (node->type_id == "macro_subgraph") {
            ImGui::SameLine();
            if (ImGui::SmallButton(" Abrir ")) {
                enter_subgraph(node->id);
            }
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("Abrir este subgrafo para editar sus nodos internos (o doble clic)");
            }
        }

        ImGui::Spacing();

        // dues columnes de pins (entrades a l'esquerra, sortides a la dreta)
        size_t max_rows = (std::max)(node->inputs.size(), node->outputs.size());
        for (size_t r = 0; r < max_rows; ++r) {
            // pin d'entrada
            if (r < node->inputs.size()) {
                auto& in_pin = node->inputs[r];
                bool is_linked = (m_active_graph->get_connected_links(in_pin.id).size() > 0);

                ax::NodeEditor::BeginPin(in_pin.id, ax::NodeEditor::PinKind::Input);
                
                // fem servir Dummy perquè el pin no es mengi els clics ni arrossegaments
                ImVec2 p_pos = ImGui::GetCursorScreenPos();
                ImGui::Dummy(ImVec2(14.0f, 14.0f));
                ImDrawList* dl = ImGui::GetWindowDrawList();
                uint32_t col = nodes::get_pin_color(in_pin.type);

                if (in_pin.type == nodes::PinType::Flow) {
                    ImVec2 p1(p_pos.x + 2.0f, p_pos.y + 1.0f);
                    ImVec2 p2(p_pos.x + 12.0f, p_pos.y + 7.0f);
                    ImVec2 p3(p_pos.x + 2.0f, p_pos.y + 13.0f);
                    if (is_linked) {
                        dl->AddTriangleFilled(p1, p2, p3, ImColor(col));
                    } else {
                        dl->AddTriangle(p1, p2, p3, ImColor(col), 2.0f);
                    }
                } else {
                    ImVec2 center(p_pos.x + 7.0f, p_pos.y + 7.0f);
                    if (is_linked) {
                        dl->AddCircleFilled(center, 5.0f, ImColor(col));
                        dl->AddCircle(center, 5.0f, ImColor(0xFFFFFFFF), 0, 1.2f);
                    } else {
                        dl->AddCircleFilled(center, 2.5f, ImColor(col));
                        dl->AddCircle(center, 5.0f, ImColor(col), 0, 1.6f);
                    }
                }

                ax::NodeEditor::EndPin();

                if (ImGui::IsItemHovered()) {
                    std::string rt_val = dbg.get_pin_value(in_pin.id);
                    if (!rt_val.empty()) {
                        ImGui::SetTooltip("Pin Entrada: %s\nTipo: %s\nValor en Vivo: %s\n(Clic derecho para alternar Watch)",
                                          in_pin.name.c_str(),
                                          nodes::pin_type_to_string(in_pin.type),
                                          rt_val.c_str());
                    } else {
                        ImGui::SetTooltip("Pin Entrada: %s\nTipo: %s\nValor por defecto: %s\n(Clic derecho para alternar Watch)",
                                          in_pin.name.c_str(),
                                          nodes::pin_type_to_string(in_pin.type),
                                          in_pin.default_value.empty() ? "(Sin valor fijo)" : in_pin.default_value.c_str());
                    }
                }

                if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) {
                    in_pin.is_watched = !in_pin.is_watched;
                    dbg.toggle_pin_watched(in_pin.id);
                }

                ImGui::SameLine();
                ImGui::TextUnformatted(in_pin.name.c_str());

                // si està vigilat ensenyem el valor en temps real
                if (in_pin.is_watched) {
                    ImGui::SameLine();
                    std::string live_v = dbg.get_pin_value(in_pin.id);
                    if (live_v.empty()) live_v = "...";
                    ImGui::TextColored(ImVec4(0.3f, 0.9f, 1.0f, 1.0f), "[%s]", live_v.c_str());
                }

                // si no té cable i no és de flux, posem un camp editable allà mateix
                if (in_pin.type != nodes::PinType::Flow && !is_linked) {
                    ImGui::SameLine();
                    ImGui::SetNextItemWidth(75.0f);
                    char buf[64] = {0};
                    strncpy_s(buf, in_pin.default_value.c_str(), sizeof(buf) - 1);
                    std::string input_id = "##in_" + std::to_string(in_pin.id);
                    if (ImGui::InputText(input_id.c_str(), buf, sizeof(buf))) {
                        in_pin.default_value = buf;
                        sync_and_recompile();
                    }
                }
            } else {
                ImGui::Dummy(ImVec2(14.0f, 14.0f));
            }

            // pin de sortida
            if (r < node->outputs.size()) {
                auto& out_pin = node->outputs[r];
                bool is_linked = (m_active_graph->get_connected_links(out_pin.id).size() > 0);

                ImGui::SameLine();
                ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 20.0f);
                ImGui::TextUnformatted(out_pin.name.c_str());
                ImGui::SameLine();

                ax::NodeEditor::BeginPin(out_pin.id, ax::NodeEditor::PinKind::Output);
                
                ImVec2 p_pos = ImGui::GetCursorScreenPos();
                ImGui::Dummy(ImVec2(14.0f, 14.0f));
                ImDrawList* dl = ImGui::GetWindowDrawList();
                uint32_t col = nodes::get_pin_color(out_pin.type);

                if (out_pin.type == nodes::PinType::Flow) {
                    ImVec2 p1(p_pos.x + 2.0f, p_pos.y + 1.0f);
                    ImVec2 p2(p_pos.x + 12.0f, p_pos.y + 7.0f);
                    ImVec2 p3(p_pos.x + 2.0f, p_pos.y + 13.0f);
                    if (is_linked) {
                        dl->AddTriangleFilled(p1, p2, p3, ImColor(col));
                    } else {
                        dl->AddTriangle(p1, p2, p3, ImColor(col), 2.0f);
                    }
                } else {
                    ImVec2 center(p_pos.x + 7.0f, p_pos.y + 7.0f);
                    if (is_linked) {
                        dl->AddCircleFilled(center, 5.0f, ImColor(col));
                        dl->AddCircle(center, 5.0f, ImColor(0xFFFFFFFF), 0, 1.2f);
                    } else {
                        dl->AddCircleFilled(center, 2.5f, ImColor(col));
                        dl->AddCircle(center, 5.0f, ImColor(col), 0, 1.6f);
                    }
                }

                ax::NodeEditor::EndPin();

                if (ImGui::IsItemHovered()) {
                    std::string rt_val = dbg.get_pin_value(out_pin.id);
                    if (!rt_val.empty()) {
                        ImGui::SetTooltip("Pin Salida: %s\nTipo: %s\nValor en Vivo: %s\n(Clic derecho para alternar Watch)",
                                          out_pin.name.c_str(),
                                          nodes::pin_type_to_string(out_pin.type),
                                          rt_val.c_str());
                    } else {
                        ImGui::SetTooltip("Pin Salida: %s\nTipo: %s\n(Clic derecho para alternar Watch)",
                                          out_pin.name.c_str(),
                                          nodes::pin_type_to_string(out_pin.type));
                    }
                }

                if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) {
                    out_pin.is_watched = !out_pin.is_watched;
                    dbg.toggle_pin_watched(out_pin.id);
                }

                if (out_pin.is_watched) {
                    ImGui::SameLine();
                    std::string live_v = dbg.get_pin_value(out_pin.id);
                    if (live_v.empty()) live_v = "...";
                    ImGui::TextColored(ImVec4(0.3f, 0.9f, 1.0f, 1.0f), "[%s]", live_v.c_str());
                }
            }

            ImGui::NewLine();
        }

        ax::NodeEditor::EndNode();
    }

    // dibuixem tots els cables
    for (const auto& link : m_active_graph->get_links()) {
        const auto* src_pin = m_active_graph->find_pin(link.from_pin);
        uint32_t col = src_pin ? nodes::get_pin_color(src_pin->type) : 0xFFFFFFFF;
        
        bool link_active = dbg.is_link_active(link.id);
        if (link_active) {
            col = 0xFF40FFFF; // pols groc/cian
        }
        ax::NodeEditor::Link(link.id, link.from_pin, link.to_pin, ImColor(col), link_active ? 4.0f : 2.5f);

        if (link_active) {
            ax::NodeEditor::Flow(link.id);
        }
    }

    // creació de cables nous
    if (ax::NodeEditor::BeginCreate()) {
        ax::NodeEditor::PinId startPinId = 0, endPinId = 0;
        if (ax::NodeEditor::QueryNewLink(&startPinId, &endPinId)) {
            uint32_t pin_a = static_cast<uint32_t>(startPinId.Get());
            uint32_t pin_b = static_cast<uint32_t>(endPinId.Get());

            if (pin_a && pin_b) {
                const auto* p1 = m_active_graph->find_pin(pin_a);
                const auto* p2 = m_active_graph->find_pin(pin_b);

                if (p1 && p2) {
                    uint32_t from = (p1->kind == nodes::PinKind::Output) ? pin_a : pin_b;
                    uint32_t to   = (p1->kind == nodes::PinKind::Input)  ? pin_a : pin_b;

                    if (m_active_graph->can_connect(from, to)) {
                        if (ax::NodeEditor::AcceptNewItem(ImColor(128, 255, 128), 3.0f)) {
                            push_undo_snapshot();
                            m_active_graph->add_link(from, to);
                            sync_and_recompile();
                        }
                    } else {
                        ax::NodeEditor::RejectNewItem(ImColor(255, 100, 100), 2.0f);
                    }
                }
            }
        }
        ax::NodeEditor::EndCreate();
    }

    // esborrat de cables i nodes
    if (ax::NodeEditor::BeginDelete()) {
        ax::NodeEditor::LinkId linkId;
        while (ax::NodeEditor::QueryDeletedLink(&linkId)) {
            if (ax::NodeEditor::AcceptDeletedItem()) {
                push_undo_snapshot();
                m_active_graph->remove_link(static_cast<uint32_t>(linkId.Get()));
                sync_and_recompile();
            }
        }

        ax::NodeEditor::NodeId nodeId;
        while (ax::NodeEditor::QueryDeletedNode(&nodeId)) {
            if (ax::NodeEditor::AcceptDeletedItem()) {
                push_undo_snapshot();
                m_active_graph->remove_node(static_cast<uint32_t>(nodeId.Get()));
                sync_and_recompile();
            }
        }
        ax::NodeEditor::EndDelete();
    }

    // menú contextual (clic dret al llenç)
    ax::NodeEditor::Suspend();
    if (ax::NodeEditor::ShowBackgroundContextMenu()) {
        ImGui::OpenPopup("NodeContextMenu");
        m_context_menu_pos = ImGui::GetMousePosOnOpeningCurrentPopup();
    }

    render_context_menu();
    ax::NodeEditor::Resume();

    ax::NodeEditor::End();
}

void NodeStudioWindow::render_context_menu() {
    if (ImGui::BeginPopup("NodeContextMenu")) {
        ImGui::TextDisabled("Agregar Nodo al Grafo");
        ImGui::Separator();

        if (ImGui::MenuItem("Crear Caja de Comentario / Grupo", "C")) {
            push_undo_snapshot();
            auto canvas_pos = ax::NodeEditor::ScreenToCanvas(m_context_menu_pos);
            nodes::NodeRegistry::instance().instantiate(*m_active_graph, "comment_box", canvas_pos.x, canvas_pos.y);
            sync_and_recompile();
        }

        if (ImGui::MenuItem("Crear Subgrafo / Macro", "")) {
            push_undo_snapshot();
            auto canvas_pos = ax::NodeEditor::ScreenToCanvas(m_context_menu_pos);
            nodes::NodeRegistry::instance().instantiate(*m_active_graph, "macro_subgraph", canvas_pos.x, canvas_pos.y);
            sync_and_recompile();
        }

        ImGui::Separator();

        ImGui::InputTextWithHint("##search", "Buscar nodo...", m_search_buffer, sizeof(m_search_buffer));
        auto& reg = nodes::NodeRegistry::instance();
        const auto& templates = reg.get_all_templates();
        const auto matches = [this](const nodes::NodeTemplate& item) {
            return !m_search_buffer[0] || ImStristr(item.name.c_str(), nullptr, m_search_buffer, nullptr) ||
                   ImStristr(item.description.c_str(), nullptr, m_search_buffer, nullptr) ||
                   ImStristr(item.query.c_str(), nullptr, m_search_buffer, nullptr);
        };
        const auto show_item = [&](const nodes::NodeTemplate& item) {
            if (ImGui::MenuItem(item.name.c_str())) {
                push_undo_snapshot();
                const auto pos = ax::NodeEditor::ScreenToCanvas(m_context_menu_pos);
                reg.instantiate(*m_active_graph, item.type_id, pos.x, pos.y);
                m_search_buffer[0] = '\0';
                sync_and_recompile();
            }
            if (ImGui::IsItemHovered() && !item.description.empty()) {
                ImGui::SetTooltip("%s", item.description.c_str());
            }
        };
        if (m_search_buffer[0]) {
            for (const auto& item : templates) {
                if (matches(item)) show_item(item);
            }
        } else {
            for (int i = 0; i < static_cast<int>(nodes::NodeCategory::Count); ++i) {
                const auto category = static_cast<nodes::NodeCategory>(i);
                if (std::ranges::none_of(templates, [category](const auto& item) { return item.category == category; })) continue;
                if (ImGui::BeginMenu(nodes::node_category_to_string(category))) {
                    for (const auto& item : templates) {
                        if (item.category == category) show_item(item);
                    }
                    ImGui::EndMenu();
                }
            }
        }

        ImGui::EndPopup();
    }
}

void NodeStudioWindow::render_code_viewer() {
    if (!m_compiler.error().empty()) {
        ImGui::TextWrapped("%s", m_compiler.error().c_str());
        return;
    }

    ImGui::PushStyleColor(ImGuiCol_FrameBg, ImVec4(0.08f, 0.09f, 0.12f, 1.0f));
    ImGui::InputTextMultiline("##CompiledPythonCode", m_last_compiled_code.data(),
                             m_last_compiled_code.size() + 1, ImVec2(-1, -1),
                             ImGuiInputTextFlags_ReadOnly);
    ImGui::PopStyleColor();
}

void NodeStudioWindow::render_variable_manager() {
    ImGui::Text("Variables");
    ImGui::Separator();

    for (const auto& var : m_graph.get_variables()) {
        ImGui::BulletText("%s (%s) = %s", var.name.c_str(), nodes::pin_type_to_string(var.type), var.initial_value.c_str());
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Text("Nueva variable");
    ImGui::InputText("Nombre##new_var", m_new_var_name, sizeof(m_new_var_name));
    ImGui::Combo("Tipo", &m_new_var_type, "Flow\0Bool\0Int\0Float\0String\0Color\0Buffer\0Any\0");
    if (ImGui::Button("Registrar Variable") && m_new_var_name[0] != '\0') {
        push_undo_snapshot();
        m_graph.add_variable(m_new_var_name, static_cast<nodes::PinType>(m_new_var_type), "0");
        m_new_var_name[0] = '\0';
        sync_and_recompile();
    }
}

void NodeStudioWindow::render_debugger_bar() {
    auto& dbg = nodes::NodeDebugger::instance();
    if (dbg.is_paused_at_breakpoint()) {
        ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.35f, 0.08f, 0.08f, 1.0f));
        ImGui::BeginChild("BreakpointAlertBar", ImVec2(0, 36), true, ImGuiWindowFlags_NoScrollbar);
        
        ImGui::AlignTextToFramePadding();
        ImGui::TextColored(ImVec4(1.0f, 0.85f, 0.2f, 1.0f), "  PAUSADO EN BREAKPOINT:");
        ImGui::SameLine();
        ImGui::TextColored(ImVec4(1.0f, 1.0f, 1.0f, 1.0f), "[Nodo #%u: %s]", dbg.get_paused_node_id(), dbg.get_paused_node_name().c_str());

        ImGui::SameLine(ImGui::GetWindowWidth() - 260);
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.2f, 0.7f, 0.25f, 1.0f));
        if (ImGui::Button(" Continuar (F5) ")) {
            dbg.resume_execution();
            visemu::plugins::PluginManager::instance().req_resume = true;
        }
        ImGui::PopStyleColor();

        ImGui::SameLine();
        if (ImGui::Button(" Paso a Paso (F10) ")) {
            visemu::plugins::PluginManager::instance().req_step_frame = true;
        }

        ImGui::EndChild();
        ImGui::PopStyleColor();
        ImGui::Spacing();
    }
}

void NodeStudioWindow::render_export_modal() {
    if (m_show_export_modal) {
        ImGui::OpenPopup("Exportar Plugin Standalone (.py)");
    }

    ImVec2 center = ImGui::GetMainViewport()->GetCenter();
    ImGui::SetNextWindowPos(center, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
    ImGui::SetNextWindowSize(ImVec2(520, 420), ImGuiCond_Appearing);

    if (ImGui::BeginPopupModal("Exportar Plugin Standalone (.py)", &m_show_export_modal, ImGuiWindowFlags_AlwaysAutoResize)) {
        ImGui::TextColored(ImVec4(0.3f, 0.85f, 1.0f, 1.0f), "Exportar plugin");
        ImGui::Separator();
        ImGui::Spacing();

        ImGui::InputText("ID de Archivo (nombre_plugin)", m_export_id, sizeof(m_export_id));
        ImGui::InputText("Titulo del Plugin", m_export_title, sizeof(m_export_title));
        ImGui::InputText("Autor", m_export_author, sizeof(m_export_author));
        ImGui::InputText("Version", m_export_version, sizeof(m_export_version));
        ImGui::InputTextMultiline("Descripcion", m_export_desc, sizeof(m_export_desc), ImVec2(0, 60));

        ImGui::Spacing();
        ImGui::Checkbox("Embeber grafo fuente (.ngraph) dentro del script", &m_export_embed_source);
        ImGui::Checkbox("Activar inmediatamente en el gestor de plugins", &m_export_activate_now);

        if (!m_export_status_msg.empty()) {
            ImGui::Spacing();
            if (m_export_success) {
                ImGui::TextColored(ImVec4(0.2f, 1.0f, 0.4f, 1.0f), "[OK] %s", m_export_status_msg.c_str());
            } else {
                ImGui::TextColored(ImVec4(1.0f, 0.3f, 0.3f, 1.0f), "X %s", m_export_status_msg.c_str());
            }
        }

        ImGui::Spacing();
        ImGui::Separator();

        if (ImGui::Button(" Exportar a plugins/ ", ImVec2(180, 32))) {
            nodes::PluginExportConfig cfg;
            cfg.plugin_id = m_export_id;
            cfg.title = m_export_title;
            cfg.author = m_export_author;
            cfg.version = m_export_version;
            cfg.description = m_export_desc;
            cfg.embed_graph_source = m_export_embed_source;
            cfg.output_directory = "plugins";

            auto res = nodes::NodePluginExporter::export_standalone_plugin(m_graph, cfg);
            m_export_success = res.success;
            if (res.success) {
                m_export_status_msg = "Exportado con exito: " + res.filepath;
                if (m_export_activate_now) {
                    visemu::plugins::PluginManager::instance().run_script_file(res.filepath);
                }
                visemu::plugins::PluginManager::instance().enqueue_toast(
                    "Plugin guardado en plugins/",
                    cfg.title,
                    "[Pkg]",
                    4.0f,
                    0xFF40E040
                );
            } else {
                m_export_status_msg = res.error_message;
            }
        }

        ImGui::SameLine();
        if (ImGui::Button(" Cerrar ", ImVec2(100, 32))) {
            m_show_export_modal = false;
            m_export_status_msg.clear();
            ImGui::CloseCurrentPopup();
        }

        ImGui::EndPopup();
    }
}

} // namespace visemu::frontend
