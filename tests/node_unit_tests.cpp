#ifdef NDEBUG
#undef NDEBUG
#endif
#include "core/nodes/node_graph.hpp"
#include "core/nodes/node_compiler.hpp"
#include "core/nodes/node_registry.hpp"
#include "core/nodes/node_external_bridge.hpp"
#include "core/nodes/node_debugger.hpp"
#include "core/nodes/node_plugin_exporter.hpp"
#include <iostream>
#include <cassert>

using namespace visemu::nodes;

void test_graph_creation_and_connections() {
    std::cout << "[TEST] 1. Probando creacion de nodos y enlaces en NodeGraph...\n";
    NodeGraph graph;

    auto* node_frame = NodeRegistry::instance().instantiate(graph, "event_on_frame", 100, 100);
    assert(node_frame != nullptr);
    assert(node_frame->inputs.empty());
    assert(node_frame->outputs.size() == 1);
    assert(node_frame->outputs[0].type == PinType::Flow);

    auto* node_write = NodeRegistry::instance().instantiate(graph, "mem_write_byte", 300, 100);
    assert(node_write != nullptr);
    assert(node_write->inputs.size() == 3); // Exec, Address, Value
    assert(node_write->outputs.size() == 1); // Exec

    // prova de connexió de flux vàlida
    auto* link1 = graph.add_link(node_frame->outputs[0].id, node_write->inputs[0].id);
    assert(link1 != nullptr);
    assert(graph.get_links().size() == 1);

    // prova de connexió no vàlida (flux amb enter)
    auto* link_invalid = graph.add_link(node_frame->outputs[0].id, node_write->inputs[1].id);
    assert(link_invalid == nullptr);
    assert(graph.get_links().size() == 1);

    // prova d'esborrar un node i els seus cables
    uint32_t write_id = node_write->id;
    bool removed = graph.remove_node(write_id);
    assert(removed);
    assert(graph.find_node(write_id) == nullptr);
    assert(graph.get_links().empty()); // el cable s'ha esborrat sol

    std::cout << "  -> PASADO: Creacion, tipado de pines y borrado en cascada OK.\n";
}

void test_json_serialization() {
    std::cout << "[TEST] 2. Probando serializacion y deserializacion JSON (.ngraph)...\n";
    NodeGraph graph;

    auto* n1 = NodeRegistry::instance().instantiate(graph, "event_on_start", 50, 50);
    auto* n2 = NodeRegistry::instance().instantiate(graph, "cheat_add_game_genie", 250, 50);
    n2->find_input("Code")->default_value = "001-A2B-C4D";

    auto* link = graph.add_link(n1->outputs[0].id, n2->inputs[0].id);
    assert(link != nullptr);

    graph.add_variable("vidas", PinType::Int, "99");
    graph.add_variable("jugador", PinType::String, "Red");

    std::string json = graph.to_json();
    assert(!json.empty());
    assert(json.find("001-A2B-C4D") != std::string::npos);
    assert(json.find("vidas") != std::string::npos);

    // recarreguem en un graf nou
    NodeGraph loaded_graph;
    bool ok = loaded_graph.from_json(json);
    assert(ok);
    assert(loaded_graph.get_nodes().size() == 2);
    assert(loaded_graph.get_links().size() == 1);
    assert(loaded_graph.get_variables().size() == 2);

    auto* var = loaded_graph.find_variable("vidas");
    assert(var != nullptr);
    assert(var->initial_value == "99");

    std::cout << "  -> PASADO: Serializacion y deserializacion .ngraph exacta.\n";
}

void test_transpiler_compiler() {
    std::cout << "[TEST] 3. Probando transpilador Node-to-Python (Compiler)...\n";
    NodeGraph graph;

    auto* n_frame = NodeRegistry::instance().instantiate(graph, "event_on_frame", 100, 100);
    auto* n_branch = NodeRegistry::instance().instantiate(graph, "flow_branch", 300, 100);
    auto* n_draw = NodeRegistry::instance().instantiate(graph, "draw_text", 550, 100);
    auto* n_sound = NodeRegistry::instance().instantiate(graph, "audio_play_note", 550, 250);

    // Connect: On Frame -> Branch
    graph.add_link(n_frame->outputs[0].id, n_branch->inputs[0].id);
    // Branch True -> Draw Text
    graph.add_link(n_branch->find_output("True")->id, n_draw->find_input("Exec")->id);
    // Branch False -> Play Note
    graph.add_link(n_branch->find_output("False")->id, n_sound->find_input("Exec")->id);

    // variable pròpia
    graph.add_variable("vidas_infinitas", PinType::Bool, "True");

    NodeCompiler compiler;
    std::string py_code = compiler.compile(graph);

    assert(!py_code.empty());
    assert(py_code.find("import visemu") != std::string::npos);
    assert(py_code.find("def _node_on_frame():") != std::string::npos);
    assert(py_code.find("if False:") != std::string::npos);
    assert(py_code.find("visemu.drawing.draw_text") != std::string::npos);
    assert(py_code.find("visemu.audio.play_note") != std::string::npos);
    assert(py_code.find("visemu.system.on_frame(_node_on_frame)") != std::string::npos);

    std::cout << "  -> PASADO: Codigo Python generado sintacticamente correcto y estructurado.\n";
}

void test_external_libraries_and_snippets() {
    std::cout << "[TEST] 4. Probando librerias externas y Custom Python Snippet Nodes...\n";
    NodeGraph graph;

    // prova d'importar mòdul
    bool imported = NodeExternalBridge::instance().import_python_module("math");
    assert(imported);
    assert(NodeRegistry::instance().find_template("math_sqrt") != nullptr);

    // prova de node de codi lliure
    auto* snippet = NodeExternalBridge::instance().create_custom_snippet_node(
        graph,
        "OpenCV Contornos",
        "import cv2\nedges = cv2.Canny(frame, 100, 200)",
        { {"Threshold", PinType::Float} },
        { {"Edges", PinType::Buffer} },
        200, 200
    );
    assert(snippet != nullptr);
    assert(snippet->category == NodeCategory::CustomSnippet);
    assert(snippet->inputs.size() == 2);  // Exec + Threshold
    assert(snippet->outputs.size() == 2); // Exec + Edges
    auto* frame = NodeRegistry::instance().instantiate(graph, "event_on_frame", 0, 0);
    graph.add_link(frame->outputs.front().id, snippet->inputs.front().id);

    NodeCompiler compiler;
    std::string py = compiler.compile(graph);
    assert(py.find("cv2.Canny") != std::string::npos);

    std::cout << "  -> PASADO: Nodos de extension externa y Snippet integrados OK.\n";
}

void test_debugger_and_breakpoints() {
    std::cout << "[TEST] 5. Probando telemetria en vivo, pulsos, watches y breakpoints...\n";
    auto& dbg = NodeDebugger::instance();
    dbg.clear();

    // polsos
    dbg.hit_node(42);
    dbg.hit_link(108);
    assert(dbg.is_node_active(42));
    assert(dbg.is_link_active(108));
    assert(!dbg.is_node_active(999));

    // pins vigilats
    dbg.set_pin_watched(5, true);
    assert(dbg.is_pin_watched(5));
    dbg.set_pin_value(5, "0x4000");
    assert(dbg.get_pin_value(5) == "0x4000");

    // Breakpoints
    dbg.set_breakpoint(42, true);
    assert(dbg.has_breakpoint(42));
    assert(!dbg.has_breakpoint(99));

    dbg.trigger_breakpoint(42, "Read Byte");
    assert(dbg.is_paused_at_breakpoint());
    assert(dbg.get_paused_node_id() == 42);
    assert(dbg.get_paused_node_name() == "Read Byte");

    dbg.resume_execution();
    assert(!dbg.is_paused_at_breakpoint());

    // compte enrere del temporitzador
    dbg.update_timers(1.0f);
    assert(!dbg.is_node_active(42));
    assert(!dbg.is_link_active(108));

    std::cout << "  -> PASADO: Telemetria, pulsos, watches y breakpoints OK.\n";
}

void test_plugin_exporter() {
    std::cout << "[TEST] 6. Probando exportador de plugins standalone (.py y .ngraph)...\n";
    NodeGraph graph;
    graph.load_preset(1); // preset del HUD

    PluginExportConfig cfg;
    cfg.plugin_id = "test_exported_plugin";
    cfg.title = "Test HUD Auto-Heal";
    cfg.author = "VisEmu Test Runner";
    cfg.version = "1.0.0";
    cfg.description = "Exported test plugin";
    cfg.output_directory = "build";
    cfg.embed_graph_source = true;

    auto res = NodePluginExporter::export_standalone_plugin(graph, cfg);
    assert(res.success);
    assert(!res.filepath.empty());

    // comprovem que s'extreu el JSON incrustat
    std::string extracted_json;
    bool extracted = NodePluginExporter::extract_graph_json_from_plugin(res.filepath, extracted_json);
    assert(extracted);
    assert(!extracted_json.empty());
    assert(extracted_json.find("draw_health_bar") != std::string::npos);

    // comprovem que es pot recarregar el graf des del JSON
    NodeGraph reloaded;
    bool loaded = reloaded.from_json(extracted_json);
    assert(loaded);
    assert(reloaded.get_nodes().size() == graph.get_nodes().size());
    assert(reloaded.get_links().size() == graph.get_links().size());

    std::cout << "  -> PASADO: Exportacion a plugin standalone y extraccion inversa OK.\n";
}

void test_macro_subgraphs_and_comment_boxes() {
    std::cout << "[TEST] 7. Probando Cajas de Comentarios (Grupos) y Macro Subgrafos...\n";
    NodeGraph graph;

    // caixa de comentari
    auto* cbox = NodeRegistry::instance().instantiate(graph, "comment_box", 50, 50);
    assert(cbox != nullptr);
    assert(cbox->is_group);
    assert(cbox->category == NodeCategory::Comments);
    assert(cbox->size_x > 100.0f);
    assert(cbox->size_y > 100.0f);

    // subgraf macro
    auto* macro = NodeRegistry::instance().instantiate(graph, "macro_subgraph", 500, 100);
    assert(macro != nullptr);
    assert(macro->category == NodeCategory::Macros);

    // subgraf intern: macro_input -> math_add -> macro_output
    NodeGraph sub;
    auto* sub_in = NodeRegistry::instance().instantiate(sub, "macro_input", 50, 50);
    auto* sub_add = NodeRegistry::instance().instantiate(sub, "math_add", 250, 50);
    auto* sub_out = NodeRegistry::instance().instantiate(sub, "macro_output", 500, 50);

    // Connect sub_in In A -> sub_add A, sub_in In B -> sub_add B
    sub.add_link(sub_in->find_output("In A")->id, sub_add->find_input("A")->id);
    sub.add_link(sub_in->find_output("In B")->id, sub_add->find_input("B")->id);
    // Connect sub_add Result -> sub_out Out
    sub.add_link(sub_add->find_output("Result")->id, sub_out->find_input("Out")->id);

    macro->subgraph_json = sub.to_json();
    assert(!macro->subgraph_json.empty());

    // Connect on_start -> macro
    auto* n_start = NodeRegistry::instance().instantiate(graph, "event_on_start", 200, 100);
    graph.add_link(n_start->outputs[0].id, macro->find_input("Exec")->id);

    // prova de guardar grups i subgrafs en JSON
    std::string root_json = graph.to_json();
    assert(root_json.find("\"is_group\": true") != std::string::npos || root_json.find("\"is_group\":true") != std::string::npos);
    assert(root_json.find("macro_subgraph") != std::string::npos);
    assert(root_json.find("subgraph_json") != std::string::npos);

    NodeGraph loaded_graph;
    bool ok = loaded_graph.from_json(root_json);
    assert(ok);
    auto* loaded_cbox = loaded_graph.find_node(cbox->id);
    assert(loaded_cbox != nullptr && loaded_cbox->is_group);
    auto* loaded_macro = loaded_graph.find_node(macro->id);
    assert(loaded_macro != nullptr && !loaded_macro->subgraph_json.empty());

    // prova de convertir el subgraf en funció Python
    NodeCompiler compiler;
    std::string py = compiler.compile(graph);
    std::string func_decl = "def _macro_func_" + std::to_string(macro->id) + "(in_a, in_b):";
    assert(py.find(func_decl) != std::string::npos);
    assert(py.find("_macro_func_" + std::to_string(macro->id) + "(") != std::string::npos);

    std::cout << "  -> PASADO: Grupos, Subgrafos anidados y compilacion de Macros OK.\n";
}

void test_all_presets_and_compilation() {
    std::cout << "[TEST] 8. Probando carga y compilacion de todas las plantillas (Presets 1..6)...\n";
    NodeCompiler compiler;
    for (int p = 1; p <= 6; ++p) {
        NodeGraph g;
        g.load_preset(p);
        assert(!g.get_nodes().empty());
        assert(!g.get_links().empty());
        std::string py = compiler.compile(g);
        assert(!py.empty());
        assert(py.find("import visemu") != std::string::npos);
    }
    std::cout << "  -> PASADO: Todos los 6 presets cargan y compilan a Python con exito.\n";
}

void test_query_graph() {
    auto& registry = NodeRegistry::instance();
    NodeGraph graph;
    auto* start = registry.instantiate(graph, "event_on_write", 0, 0);
    auto* log = registry.instantiate(graph, "ui_log", 0, 0);
    auto* light = registry.instantiate(graph, "api.video.get_frame_luminance", 0, 0);
    assert(start && log && light);
    graph.add_link(log->find_input("Exec")->id, start->find_output("Exec")->id);
    graph.add_link(start->find_output("Value")->id, log->find_input("Message")->id);
    NodeCompiler compiler;
    auto code = compiler.compile(graph);
    assert(code.find("addr, is_write, val, pc") != std::string::npos);
    assert(code.find("str(val)") != std::string::npos);
    graph.add_link(light->outputs.front().id, log->find_input("Message")->id);
    code = compiler.compile(graph);
    assert(code.find("str(visemu.video.get_frame_luminance())") != std::string::npos);
    log->find_input("Level")->default_value = "¡Hola, María! 日本語 \"mundo\"\n{valor}\\fin";
    const auto json = graph.to_json();
    NodeGraph loaded;
    assert(loaded.from_json(json));
    assert(loaded.find_node(log->id)->category == log->category);
    assert(loaded.find_node(log->id)->find_input("Level")->default_value == log->find_input("Level")->default_value);
    assert(!loaded.from_json("{broken"));
    assert(loaded.to_json() == json);
    auto* a = registry.instantiate(graph, "math_add", 0, 0);
    auto* b = registry.instantiate(graph, "math_mul", 0, 0);
    graph.add_link(a->outputs.front().id, b->inputs.front().id);
    graph.add_link(b->outputs.front().id, a->inputs.front().id);
    graph.add_link(b->outputs.front().id, log->find_input("Message")->id);
    assert(compiler.compile(graph).empty());
    assert(compiler.error().find("Ciclo") != std::string::npos);
    assert(!compiler.compile(loaded).empty());
    assert(compiler.error().empty());
}

int main() {
    std::cout << "==========================================" << std::endl;
    std::cout << "  VisEmu - Suite de Tests Node Engine     " << std::endl;
    std::cout << "==========================================" << std::endl;

    try {
        test_query_graph();
        std::cout << "[MAIN] Ejecutando test_graph_creation_and_connections()..." << std::endl;
        test_graph_creation_and_connections();
        std::cout << "[MAIN] Ejecutando test_json_serialization()..." << std::endl;
        test_json_serialization();
        std::cout << "[MAIN] Ejecutando test_transpiler_compiler()..." << std::endl;
        test_transpiler_compiler();
        std::cout << "[MAIN] Ejecutando test_external_libraries_and_snippets()..." << std::endl;
        test_external_libraries_and_snippets();
        std::cout << "[MAIN] Ejecutando test_debugger_and_breakpoints()..." << std::endl;
        test_debugger_and_breakpoints();
        std::cout << "[MAIN] Ejecutando test_plugin_exporter()..." << std::endl;
        test_plugin_exporter();
        std::cout << "[MAIN] Ejecutando test_macro_subgraphs_and_comment_boxes()..." << std::endl;
        test_macro_subgraphs_and_comment_boxes();
        std::cout << "[MAIN] Ejecutando test_all_presets_and_compilation()..." << std::endl;
        test_all_presets_and_compilation();
    } catch (const std::exception& e) {
        std::cerr << "[ERROR] Fallo en la prueba: " << e.what() << std::endl;
        return 1;
    } catch (...) {
        std::cerr << "[ERROR] Excepcion desconocida." << std::endl;
        return 1;
    }

    std::cout << "==========================================" << std::endl;
    std::cout << "  TODAS LAS PRUEBAS DE NODOS PASARON AL 100%!" << std::endl;
    std::cout << "==========================================" << std::endl;
    return 0;
}
