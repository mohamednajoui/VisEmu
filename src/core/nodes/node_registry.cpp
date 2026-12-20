#include "node_registry.hpp"

namespace visemu::nodes {

NodeRegistry& NodeRegistry::instance() {
    static NodeRegistry reg;
    return reg;
}

NodeRegistry::NodeRegistry() {
    initialize_default_catalog();
}

void NodeRegistry::register_template(const NodeTemplate& tmpl) {
    if (m_index_by_type.find(tmpl.type_id) != m_index_by_type.end()) return;
    m_templates.push_back(tmpl);
    m_index_by_type[tmpl.type_id] = m_templates.size() - 1;
}

const NodeTemplate* NodeRegistry::find_template(const std::string& type_id) const {
    auto it = m_index_by_type.find(type_id);
    if (it != m_index_by_type.end()) {
        return &m_templates[it->second];
    }
    return nullptr;
}

NodeItem* NodeRegistry::instantiate(NodeGraph& graph, const std::string& type_id, float x, float y) {
    const NodeTemplate* tmpl = find_template(type_id);
    if (!tmpl) return nullptr;

    NodeItem* node = graph.add_node(tmpl->name, tmpl->type_id, tmpl->category);
    if (!node) return nullptr;

    node->pos_x = x;
    node->pos_y = y;

    for (const auto& in_pin : tmpl->inputs) {
        uint32_t pid = graph.allocate_id();
        node->inputs.emplace_back(pid, node->id, in_pin.name, in_pin.type, in_pin.kind, in_pin.default_val);
    }

    for (const auto& out_pin : tmpl->outputs) {
        uint32_t pid = graph.allocate_id();
        node->outputs.emplace_back(pid, node->id, out_pin.name, out_pin.type, out_pin.kind, out_pin.default_val);
    }

    if (tmpl->type_id == "comment_box" || tmpl->category == NodeCategory::Comments) {
        node->is_group = true;
        node->size_x = 380.0f;
        node->size_y = 240.0f;
    }

    return node;
}

void NodeRegistry::initialize_default_catalog() {
    // 1. Events
    register_template({
        "event_on_start", "On Start", "Al cargar o reiniciar el juego", NodeCategory::Events,
        {},
        { {"Exec", PinType::Flow, PinKind::Output, ""} }
    });

    register_template({
        "event_on_frame", "On Frame", "Al recibir una imagen en el hilo de plugins (30 Hz por defecto)", NodeCategory::Events,
        {},
        { {"Exec", PinType::Flow, PinKind::Output, ""} }
    });

    register_template({
        "event_on_scanline", "On Scanline", "Disparado cuando la PPU alcanza una linea horizontal", NodeCategory::Events,
        { {"Scanline", PinType::Int, PinKind::Input, "144"} },
        { {"Exec", PinType::Flow, PinKind::Output, ""} }
    });

    register_template({
        "event_on_write", "On Memory Write", "Al escribir en la dirección indicada", NodeCategory::Events,
        { {"Address", PinType::Int, PinKind::Input, "0xC000"} },
        { {"Exec", PinType::Flow, PinKind::Output, ""}, {"Value", PinType::Int, PinKind::Output, ""},
          {"PC", PinType::Int, PinKind::Output, ""}, {"Address", PinType::Int, PinKind::Output, ""} }
    });

    // 2. Flow Control
    register_template({
        "flow_branch", "Branch", "Bifurca el flujo segun una condicion booleana", NodeCategory::FlowControl,
        { {"Exec", PinType::Flow, PinKind::Input, ""}, {"Condition", PinType::Bool, PinKind::Input, "False"} },
        { {"True", PinType::Flow, PinKind::Output, ""}, {"False", PinType::Flow, PinKind::Output, ""} }
    });

    register_template({
        "flow_for_loop", "For Loop", "Repite el cuerpo del bucle un numero de veces", NodeCategory::FlowControl,
        { {"Exec", PinType::Flow, PinKind::Input, ""}, {"Start Index", PinType::Int, PinKind::Input, "0"}, {"End Index", PinType::Int, PinKind::Input, "10"} },
        { {"Loop Body", PinType::Flow, PinKind::Output, ""}, {"Completed", PinType::Flow, PinKind::Output, ""} }
    });

    register_template({
        "flow_sequence", "Sequence", "Ejecuta multiples ramas en orden secuencial", NodeCategory::FlowControl,
        { {"Exec", PinType::Flow, PinKind::Input, ""} },
        { {"Then 0", PinType::Flow, PinKind::Output, ""}, {"Then 1", PinType::Flow, PinKind::Output, ""}, {"Then 2", PinType::Flow, PinKind::Output, ""} }
    });

    // 3. Math & Logic
    register_template({
        "math_add", "Add (+)", "Suma dos valores numericos", NodeCategory::MathLogic,
        { {"A", PinType::Float, PinKind::Input, "0.0"}, {"B", PinType::Float, PinKind::Input, "0.0"} },
        { {"Result", PinType::Float, PinKind::Output, ""} }
    });

    register_template({
        "math_sub", "Subtract (-)", "Resta dos valores numericos (A - B)", NodeCategory::MathLogic,
        { {"A", PinType::Float, PinKind::Input, "0.0"}, {"B", PinType::Float, PinKind::Input, "0.0"} },
        { {"Result", PinType::Float, PinKind::Output, ""} }
    });

    register_template({
        "math_mul", "Multiply (*)", "Multiplica dos valores numericos", NodeCategory::MathLogic,
        { {"A", PinType::Float, PinKind::Input, "1.0"}, {"B", PinType::Float, PinKind::Input, "1.0"} },
        { {"Result", PinType::Float, PinKind::Output, ""} }
    });

    register_template({
        "math_div", "Divide (/)", "Divide dos valores numericos con proteccion a 0", NodeCategory::MathLogic,
        { {"A", PinType::Float, PinKind::Input, "1.0"}, {"B", PinType::Float, PinKind::Input, "1.0"} },
        { {"Result", PinType::Float, PinKind::Output, ""} }
    });

    register_template({
        "math_compare", "Compare (<)", "Compara si A es menor que B", NodeCategory::MathLogic,
        { {"A", PinType::Float, PinKind::Input, "0.0"}, {"B", PinType::Float, PinKind::Input, "0.0"} },
        { {"Result", PinType::Bool, PinKind::Output, ""} }
    });

    register_template({
        "logic_and", "Logic AND", "Conjuncion logica booleana", NodeCategory::MathLogic,
        { {"A", PinType::Bool, PinKind::Input, "True"}, {"B", PinType::Bool, PinKind::Input, "True"} },
        { {"Result", PinType::Bool, PinKind::Output, ""} }
    });

    register_template({
        "logic_or", "Logic OR", "Disyuncion logica booleana", NodeCategory::MathLogic,
        { {"A", PinType::Bool, PinKind::Input, "False"}, {"B", PinType::Bool, PinKind::Input, "False"} },
        { {"Result", PinType::Bool, PinKind::Output, ""} }
    });

    register_template({
        "logic_not", "Logic NOT", "Negacion logica booleana", NodeCategory::MathLogic,
        { {"In", PinType::Bool, PinKind::Input, "False"} },
        { {"Out", PinType::Bool, PinKind::Output, ""} }
    });

    // 4. Memory & Bus
    register_template({
        "mem_read_byte", "Read Byte", "Lee un byte (8-bit) de la memoria", NodeCategory::Memory,
        { {"Address", PinType::Int, PinKind::Input, "0xC000"} },
        { {"Value", PinType::Int, PinKind::Output, ""} }
    });

    register_template({
        "mem_write_byte", "Write Byte", "Escribe un byte (8-bit) en la memoria", NodeCategory::Memory,
        { {"Exec", PinType::Flow, PinKind::Input, ""}, {"Address", PinType::Int, PinKind::Input, "0xC000"}, {"Value", PinType::Int, PinKind::Input, "0"} },
        { {"Exec", PinType::Flow, PinKind::Output, ""} }
    });

    register_template({
        "mem_read_word", "Read Word", "Lee una palabra (16-bit) de la memoria", NodeCategory::Memory,
        { {"Address", PinType::Int, PinKind::Input, "0xC000"} },
        { {"Value", PinType::Int, PinKind::Output, ""} }
    });

    register_template({
        "mem_write_word", "Write Word", "Escribe una palabra (16-bit) en la memoria", NodeCategory::Memory,
        { {"Exec", PinType::Flow, PinKind::Input, ""}, {"Address", PinType::Int, PinKind::Input, "0xC000"}, {"Value", PinType::Int, PinKind::Input, "0"} },
        { {"Exec", PinType::Flow, PinKind::Output, ""} }
    });

    register_template({
        "mem_read_bit", "Read Bit", "Lee un bit individual (0-7) de una direccion", NodeCategory::Memory,
        { {"Address", PinType::Int, PinKind::Input, "0xC000"}, {"Bit", PinType::Int, PinKind::Input, "0"} },
        { {"Value", PinType::Bool, PinKind::Output, ""} }
    });

    register_template({
        "mem_write_bit", "Write Bit", "Escribe un bit individual (0-7) en una direccion", NodeCategory::Memory,
        { {"Exec", PinType::Flow, PinKind::Input, ""}, {"Address", PinType::Int, PinKind::Input, "0xC000"}, {"Bit", PinType::Int, PinKind::Input, "0"}, {"Value", PinType::Bool, PinKind::Input, "True"} },
        { {"Exec", PinType::Flow, PinKind::Output, ""} }
    });

    // 5. CPU
    register_template({
        "cpu_get_reg", "Get CPU Register", "Obtiene el valor de un registro de CPU", NodeCategory::CPU,
        { {"Register", PinType::String, PinKind::Input, "A"} },
        { {"Value", PinType::Int, PinKind::Output, ""} }
    });

    register_template({
        "cpu_set_reg", "Set CPU Register", "Modifica el valor de un registro de CPU", NodeCategory::CPU,
        { {"Exec", PinType::Flow, PinKind::Input, ""}, {"Register", PinType::String, PinKind::Input, "A"}, {"Value", PinType::Int, PinKind::Input, "0"} },
        { {"Exec", PinType::Flow, PinKind::Output, ""} }
    });

    // 6. Cheats Engine
    register_template({
        "cheat_add_freeze", "Add Freeze Cheat", "Mantiene congelada una direccion de memoria en un valor", NodeCategory::Cheats,
        { {"Exec", PinType::Flow, PinKind::Input, ""}, {"Name", PinType::String, PinKind::Input, "Cheat"}, {"Address", PinType::Int, PinKind::Input, "0xC000"}, {"Value", PinType::Int, PinKind::Input, "0"} },
        { {"Exec", PinType::Flow, PinKind::Output, ""} }
    });

    register_template({
        "cheat_add_game_genie", "Add Game Genie Cheat", "Aplica un truco en formato Game Genie", NodeCategory::Cheats,
        { {"Exec", PinType::Flow, PinKind::Input, ""}, {"Code", PinType::String, PinKind::Input, "001-A2B-C4D"} },
        { {"Exec", PinType::Flow, PinKind::Output, ""} }
    });

    register_template({
        "cheat_disable", "Disable Cheat", "Desactiva un truco activo por su nombre", NodeCategory::Cheats,
        { {"Exec", PinType::Flow, PinKind::Input, ""}, {"Name", PinType::String, PinKind::Input, "Cheat"} },
        { {"Exec", PinType::Flow, PinKind::Output, ""} }
    });

    // 7. Video & Emulation Controls
    register_template({
        "video_set_speed", "Set Speed Multiplier", "Ajusta la velocidad de emulacion (1.0 = normal)", NodeCategory::VideoEffects,
        { {"Exec", PinType::Flow, PinKind::Input, ""}, {"Speed", PinType::Float, PinKind::Input, "1.0"} },
        { {"Exec", PinType::Flow, PinKind::Output, ""} }
    });

    register_template({
        "video_toggle_pause", "Toggle Pause", "Alterna el estado de pausa de la emulacion", NodeCategory::VideoEffects,
        { {"Exec", PinType::Flow, PinKind::Input, ""} },
        { {"Exec", PinType::Flow, PinKind::Output, ""} }
    });

    register_template({
        "video_reset", "Reset System", "Reinicia la ejecucion de la consola portátil", NodeCategory::VideoEffects,
        { {"Exec", PinType::Flow, PinKind::Input, ""} },
        { {"Exec", PinType::Flow, PinKind::Output, ""} }
    });

    register_template({
        "video_shake", "Screen Shake", "Aplica una sacudida visual a la pantalla", NodeCategory::VideoEffects,
        { {"Exec", PinType::Flow, PinKind::Input, ""}, {"Duration", PinType::Float, PinKind::Input, "0.3"}, {"Intensity", PinType::Float, PinKind::Input, "4.0"} },
        { {"Exec", PinType::Flow, PinKind::Output, ""} }
    });

    register_template({
        "video_flash", "Screen Flash", "Genera un destello de color en la pantalla", NodeCategory::VideoEffects,
        { {"Exec", PinType::Flow, PinKind::Input, ""}, {"Color", PinType::Color, PinKind::Input, "0xFFFFFFFF"}, {"Duration", PinType::Float, PinKind::Input, "0.2"} },
        { {"Exec", PinType::Flow, PinKind::Output, ""} }
    });

    register_template({
        "video_set_filter", "Set Visual Filter", "Aplica un filtro post-procesado (Grayscale, Sepia, Matrix...)", NodeCategory::VideoEffects,
        { {"Exec", PinType::Flow, PinKind::Input, ""}, {"Filter Name", PinType::String, PinKind::Input, "Sepia"} },
        { {"Exec", PinType::Flow, PinKind::Output, ""} }
    });

    // Cartridge & Savestates
    register_template({
        "cartridge_save_state", "Save State", "Guarda el estado del juego en un slot", NodeCategory::Memory,
        { {"Exec", PinType::Flow, PinKind::Input, ""}, {"Slot", PinType::Int, PinKind::Input, "0"} },
        { {"Exec", PinType::Flow, PinKind::Output, ""} }
    });

    register_template({
        "cartridge_load_state", "Load State", "Carga el estado del juego desde un slot", NodeCategory::Memory,
        { {"Exec", PinType::Flow, PinKind::Input, ""}, {"Slot", PinType::Int, PinKind::Input, "0"} },
        { {"Exec", PinType::Flow, PinKind::Output, ""} }
    });

    // Hardware Queries
    register_template({
        "timer_get_div", "Get Timer DIV", "Obtiene el valor del registro divisor DIV ($FF04)", NodeCategory::Timer,
        {},
        { {"Value", PinType::Int, PinKind::Output, ""} }
    });

    register_template({
        "timer_get_tima", "Get Timer TIMA", "Obtiene el contador del temporizador TIMA ($FF05)", NodeCategory::Timer,
        {},
        { {"Value", PinType::Int, PinKind::Output, ""} }
    });

    register_template({
        "ppu_get_scanline", "Get Current Scanline", "Obtiene la linea de escaneo actual de la PPU (LY)", NodeCategory::PPU,
        {},
        { {"Scanline", PinType::Int, PinKind::Output, ""} }
    });

    register_template({
        "input_is_button_pressed", "Is Button Pressed", "Comprueba si un boton esta presionado (A, B, Start, Select, D-Pad)", NodeCategory::Events,
        { {"Button", PinType::String, PinKind::Input, "A"} },
        { {"Is Pressed", PinType::Bool, PinKind::Output, ""} }
    });

    // 8. Audio APU
    register_template({
        "audio_play_note", "Play Note", "Emite un tono por uno de los canales APU", NodeCategory::APU,
        { {"Exec", PinType::Flow, PinKind::Input, ""}, {"Channel", PinType::Int, PinKind::Input, "1"}, {"Frequency", PinType::Float, PinKind::Input, "440.0"}, {"Duration", PinType::Float, PinKind::Input, "0.5"} },
        { {"Exec", PinType::Flow, PinKind::Output, ""} }
    });

    register_template({
        "audio_set_master_volume", "Set Master Volume", "Ajusta el volumen maestro de audio (0.0 a 1.0)", NodeCategory::APU,
        { {"Exec", PinType::Flow, PinKind::Input, ""}, {"Volume", PinType::Float, PinKind::Input, "1.0"} },
        { {"Exec", PinType::Flow, PinKind::Output, ""} }
    });

    // 9. Drawing & HUD
    register_template({
        "draw_rect", "Draw Rect", "Dibuja un rectangulo vectorial en el HUD", NodeCategory::HUD,
        { {"Exec", PinType::Flow, PinKind::Input, ""}, {"X", PinType::Float, PinKind::Input, "10.0"}, {"Y", PinType::Float, PinKind::Input, "10.0"}, {"Width", PinType::Float, PinKind::Input, "100.0"}, {"Height", PinType::Float, PinKind::Input, "50.0"}, {"Color", PinType::Color, PinKind::Input, "0xFFFFFFFF"}, {"Radius", PinType::Float, PinKind::Input, "0.0"} },
        { {"Exec", PinType::Flow, PinKind::Output, ""} }
    });

    register_template({
        "draw_rect_filled", "Draw Rect Filled", "Dibuja un rectangulo solido relleno en el HUD", NodeCategory::HUD,
        { {"Exec", PinType::Flow, PinKind::Input, ""}, {"X", PinType::Float, PinKind::Input, "10.0"}, {"Y", PinType::Float, PinKind::Input, "10.0"}, {"Width", PinType::Float, PinKind::Input, "100.0"}, {"Height", PinType::Float, PinKind::Input, "50.0"}, {"Color", PinType::Color, PinKind::Input, "0x8000FF00"}, {"Radius", PinType::Float, PinKind::Input, "0.0"} },
        { {"Exec", PinType::Flow, PinKind::Output, ""} }
    });

    register_template({
        "draw_circle", "Draw Circle", "Dibuja un circulo vectorial en el HUD", NodeCategory::HUD,
        { {"Exec", PinType::Flow, PinKind::Input, ""}, {"Center X", PinType::Float, PinKind::Input, "80.0"}, {"Center Y", PinType::Float, PinKind::Input, "72.0"}, {"Radius", PinType::Float, PinKind::Input, "20.0"}, {"Color", PinType::Color, PinKind::Input, "0xFFFFFF00"} },
        { {"Exec", PinType::Flow, PinKind::Output, ""} }
    });

    register_template({
        "draw_circle_filled", "Draw Circle Filled", "Dibuja un circulo relleno solido en el HUD", NodeCategory::HUD,
        { {"Exec", PinType::Flow, PinKind::Input, ""}, {"Center X", PinType::Float, PinKind::Input, "80.0"}, {"Center Y", PinType::Float, PinKind::Input, "72.0"}, {"Radius", PinType::Float, PinKind::Input, "20.0"}, {"Color", PinType::Color, PinKind::Input, "0x80FFFF00"} },
        { {"Exec", PinType::Flow, PinKind::Output, ""} }
    });

    register_template({
        "draw_text", "Draw Text", "Dibuja una cadena de texto en el HUD", NodeCategory::HUD,
        { {"Exec", PinType::Flow, PinKind::Input, ""}, {"X", PinType::Float, PinKind::Input, "10.0"}, {"Y", PinType::Float, PinKind::Input, "10.0"}, {"Text", PinType::String, PinKind::Input, "VisEmu OSD"}, {"Color", PinType::Color, PinKind::Input, "0xFFFFFFFF"}, {"Size", PinType::Float, PinKind::Input, "14.0"} },
        { {"Exec", PinType::Flow, PinKind::Output, ""} }
    });

    register_template({
        "draw_line", "Draw Line", "Dibuja una linea vectorial en el HUD", NodeCategory::HUD,
        { {"Exec", PinType::Flow, PinKind::Input, ""}, {"X1", PinType::Float, PinKind::Input, "0.0"}, {"Y1", PinType::Float, PinKind::Input, "0.0"}, {"X2", PinType::Float, PinKind::Input, "160.0"}, {"Y2", PinType::Float, PinKind::Input, "144.0"}, {"Color", PinType::Color, PinKind::Input, "0xFFFF0000"}, {"Thickness", PinType::Float, PinKind::Input, "2.0"} },
        { {"Exec", PinType::Flow, PinKind::Output, ""} }
    });

    register_template({
        "draw_health_bar", "Draw Health Bar", "Dibuja una barra de vida con fondo, relleno y borde", NodeCategory::HUD,
        { {"Exec", PinType::Flow, PinKind::Input, ""}, {"X", PinType::Float, PinKind::Input, "10.0"}, {"Y", PinType::Float, PinKind::Input, "10.0"}, {"Width", PinType::Float, PinKind::Input, "120.0"}, {"Height", PinType::Float, PinKind::Input, "14.0"}, {"Current", PinType::Float, PinKind::Input, "10.0"}, {"Max", PinType::Float, PinKind::Input, "10.0"}, {"Fill Color", PinType::Color, PinKind::Input, "0xFF00FF00"}, {"Bg Color", PinType::Color, PinKind::Input, "0x80000000"} },
        { {"Exec", PinType::Flow, PinKind::Output, ""} }
    });

    // 10. Studio UI & Notifications
    register_template({
        "ui_log", "Log Message", "Escribe un mensaje de registro en la consola de scripts", NodeCategory::StudioUI,
        { {"Exec", PinType::Flow, PinKind::Input, ""}, {"Message", PinType::String, PinKind::Input, "Hello from Node Studio!"}, {"Level", PinType::String, PinKind::Input, "INFO"} },
        { {"Exec", PinType::Flow, PinKind::Output, ""} }
    });

    register_template({
        "ui_show_notification", "Show Notification", "Muestra un mensaje emergente (toast) en el emulador", NodeCategory::StudioUI,
        { {"Exec", PinType::Flow, PinKind::Input, ""}, {"Title", PinType::String, PinKind::Input, "VisEmu Toast"}, {"Message", PinType::String, PinKind::Input, "Accion completada"}, {"Duration", PinType::Float, PinKind::Input, "3.0"} },
        { {"Exec", PinType::Flow, PinKind::Output, ""} }
    });

    // 12. Vision & Advanced Telemetry
    register_template({
        "video_get_framebuffer", "Get Framebuffer", "Extrae el buffer de pantalla activo (160x144 RGBA) para vision/IA", NodeCategory::VideoEffects,
        {},
        { {"Buffer", PinType::Buffer, PinKind::Output, ""} }
    });

    register_template({
        "video_draw_vision_box", "Draw Vision Box", "Dibuja un rectangulo delimitador de vision artificial con etiqueta y confianza", NodeCategory::HUD,
        { {"Exec", PinType::Flow, PinKind::Input, ""}, {"X", PinType::Float, PinKind::Input, "20.0"}, {"Y", PinType::Float, PinKind::Input, "20.0"}, {"Width", PinType::Float, PinKind::Input, "60.0"}, {"Height", PinType::Float, PinKind::Input, "40.0"}, {"Label", PinType::String, PinKind::Input, "Enemigo"}, {"Confidence", PinType::Float, PinKind::Input, "0.95"}, {"Color", PinType::Color, PinKind::Input, "0xFF00FF00"} },
        { {"Exec", PinType::Flow, PinKind::Output, ""} }
    });

    // 13. Comments & Group Frames
    register_template({
        "comment_box", "Comment Box / Group", "Caja contenedora para rotular, agrupar y mover bloques de nodos visuales juntos", NodeCategory::Comments,
        {},
        {}
    });

    // 14. Macros & Subgraphs
    register_template({
        "macro_subgraph", "Macro Subgraph", "Encapsula un subgrafo de nodos en una funcion modular reutilizable", NodeCategory::Macros,
        { {"Exec", PinType::Flow, PinKind::Input, ""}, {"In A", PinType::Any, PinKind::Input, "0"}, {"In B", PinType::Any, PinKind::Input, "0"} },
        { {"Exec", PinType::Flow, PinKind::Output, ""}, {"Out", PinType::Any, PinKind::Output, ""} }
    });

    register_template({
        "macro_input", "Macro Inputs", "Entradas de parametros para la ejecucion del subgrafo", NodeCategory::Macros,
        {},
        { {"Exec", PinType::Flow, PinKind::Output, ""}, {"In A", PinType::Any, PinKind::Output, ""}, {"In B", PinType::Any, PinKind::Output, ""} }
    });

    register_template({
        "macro_output", "Macro Outputs", "Retorno de valores y finalizacion del subgrafo", NodeCategory::Macros,
        { {"Exec", PinType::Flow, PinKind::Input, ""}, {"Out", PinType::Any, PinKind::Input, "0"} },
        {}
    });
    register_template({
        "data_field", "Leer campo", "Obtiene el valor de una clave de un diccionario, por ejemplo x en un sprite", NodeCategory::Data,
        {{"Datos", PinType::Any, PinKind::Input, ""}, {"Campo", PinType::String, PinKind::Input, "x"}},
        {{"Valor", PinType::Any, PinKind::Output, ""}}
    });
    register_template({
        "data_item", "Elemento por índice", "Elige un elemento de una lista, matriz o bloque de bytes. El primero es el 0", NodeCategory::Data,
        {{"Datos", PinType::Any, PinKind::Input, ""}, {"Índice", PinType::Int, PinKind::Input, "0"}},
        {{"Valor", PinType::Any, PinKind::Output, ""}}
    });
    register_template({
        "data_length", "Cantidad de elementos", "Cuenta elementos de una colección o filas de una matriz", NodeCategory::Data,
        {{"Datos", PinType::Any, PinKind::Input, ""}},
        {{"Cantidad", PinType::Int, PinKind::Output, ""}}
    });
    const auto bind_query = [this](const std::string& id, const char* path) {
        m_templates.at(m_index_by_type.at(id)).query = path;
    };
#include "visemu_queries.inc"
}

} // namespace visemu::nodes
