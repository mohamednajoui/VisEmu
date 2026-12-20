#pragma once
#include "core/nodes/node_graph.hpp"
#include "core/nodes/node_compiler.hpp"
#include "core/nodes/node_registry.hpp"
#include "core/nodes/node_debugger.hpp"
#include "core/nodes/node_plugin_exporter.hpp"
#include <imgui.h>
#include <imgui_node_editor.h>
#include <string>
#include <vector>

namespace visemu::frontend {

class NodeStudioWindow {
public:
    NodeStudioWindow();
    ~NodeStudioWindow();

    void render(bool* p_open);
    void load_demo_node_graph(int demo_index);

    bool is_open() const { return m_open; }
    void set_open(bool open) { m_open = open; }

private:
    void render_toolbar();
    void render_canvas();
    void render_context_menu();
    void render_code_viewer();
    void render_variable_manager();
    void render_presets_menu();
    void render_export_modal();
    void render_debugger_bar();

    ax::NodeEditor::EditorContext* m_context = nullptr;
    nodes::NodeGraph m_graph;
    nodes::NodeCompiler m_compiler;

    bool m_open = false;
    bool m_show_code_viewer = true;
    bool m_show_variables_panel = false;
    bool m_live_execution_active = false;
    bool m_enable_visual_debugging = true;
    std::string m_last_compiled_code;

    // estat del diàleg d'exportació
    bool m_show_export_modal = false;
    char m_export_id[64] = "my_visual_plugin";
    char m_export_title[128] = "Mi Plugin Visual";
    char m_export_author[64] = "VisEmu User";
    char m_export_version[32] = "1.0.0";
    char m_export_desc[256] = "Plugin visual desarrollado con VisEmu Node Studio.";
    bool m_export_embed_source = true;
    bool m_export_activate_now = true;
    std::string m_export_status_msg;
    bool m_export_success = false;

    // filtre de cerca del menú contextual
    char m_search_buffer[128] = {0};
    ImVec2 m_context_menu_pos = ImVec2(0, 0);

    // creació de variables
    char m_new_var_name[64] = {0};
    int m_new_var_type = 1; // Int

    // desfer i refer
    void push_undo_snapshot();
    void undo();
    void redo();
    void sync_and_recompile();
    bool can_undo() const { return !m_undo_stack.empty(); }
    bool can_redo() const { return !m_redo_stack.empty(); }

    std::vector<std::string> m_undo_stack;
    std::vector<std::string> m_redo_stack;

    // subgrafs macro i ruta de navegació
    void enter_subgraph(uint32_t macro_node_id);
    void exit_subgraph();
    void render_breadcrumbs();

    nodes::NodeGraph* m_active_graph = nullptr;
    uint32_t m_active_subgraph_node_id = 0;
    std::string m_active_subgraph_name;
    nodes::NodeGraph m_subgraph_instance;

    // cercador ràpid (Ctrl+F)
    void render_search_bar();
    bool m_show_search_bar = false;
    char m_search_node_query[128] = {0};
};

} // namespace visemu::frontend
