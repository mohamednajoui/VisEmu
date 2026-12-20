#ifdef NDEBUG
#undef NDEBUG
#endif
#include "core/plugins/plugin_manager.hpp"
#include "core/nodes/node_compiler.hpp"
#include "core/nodes/node_registry.hpp"
#include "tremu/core.hpp"
#include "tremu/accessibility.hpp"

#include <iostream>
#include <cassert>
#include <thread>
#include <chrono>
#include <string_view>
#include <semaphore>
#include <memory>

static bool check_sprite_graph(visemu::plugins::PluginManager& pm) {
    using namespace visemu::nodes;
    auto& registry = NodeRegistry::instance();
    NodeGraph graph;
    auto* frame = registry.instantiate(graph, "event_on_frame", 0, 0);
    auto* sprites = registry.instantiate(graph, "api.ppu.get_sprites", 0, 0);
    auto* item = registry.instantiate(graph, "data_item", 0, 0);
    auto* field = registry.instantiate(graph, "data_field", 0, 0);
    auto* length = registry.instantiate(graph, "data_length", 0, 0);
    auto* notice = registry.instantiate(graph, "ui_show_notification", 0, 0);
    if (!sprites || !item || !field || !length || !notice || !frame) return false;
    graph.add_link(frame->outputs.front().id, notice->inputs.front().id);
    graph.add_link(sprites->outputs.front().id, item->inputs.front().id);
    graph.add_link(sprites->outputs.front().id, length->inputs.front().id);
    graph.add_link(item->outputs.front().id, field->inputs.front().id);
    graph.add_link(field->outputs.front().id, notice->find_input("Message")->id);
    graph.add_link(length->outputs.front().id, notice->find_input("Title")->id);
    NodeGraph reopened;
    if (!reopened.from_json(graph.to_json())) return false;
    NodeCompiler compiler;
    const auto source = compiler.compile(reopened);
    static_cast<void>(pm.drain_toasts());
    if (source.empty() || !pm.run_code_string_sync(source +
            "visemu.memory.write_byte(0xFE01, 50)\n_node_on_frame()\n"
            "visemu.memory.write_byte(0xFE01, 60)\n_node_on_frame()\n")) return false;
    const auto messages = pm.drain_toasts();
    pm.stop_script();
    return messages.size() == 2 && messages[0].title == "40" &&
           messages[0].message == "42" && messages[1].message == "52";
}

static bool check_node_api(visemu::plugins::PluginManager& pm) {
    using namespace visemu::nodes;
    NodeCompiler compiler;
    auto& registry = NodeRegistry::instance();
    int total = 0;
    for (const auto& entry : registry.get_all_templates()) {
        if (entry.query.empty()) continue;
        NodeGraph graph;
        auto* frame = registry.instantiate(graph, "event_on_frame", 0, 0);
        auto* query = registry.instantiate(graph, entry.type_id, 0, 0);
        auto* log = registry.instantiate(graph, "ui_log", 0, 0);
        if (!graph.add_link(frame->outputs.front().id, log->inputs.front().id) ||
            !graph.add_link(query->outputs.front().id, log->find_input("Message")->id)) return false;
        auto source = compiler.compile(graph);
        if (source.empty()) return false;
        source += "assert callable(visemu." + entry.query + ")\n";
        source += "_node_on_frame()\n";
        source += "visemu.system.clear_frame_callbacks()\n";
        if (!pm.run_code_string_sync(source)) {
            std::cerr << "Error en " << entry.query << '\n';
            return false;
        }
        ++total;
    }
    if (!pm.run_code_string_sync("assert visemu.cartridge.read_rom_word(0x100) == 0x1234")) return false;
    std::cout << "Consultas ejecutadas en el interprete: " << total << '\n';
    if (!check_sprite_graph(pm)) {
        std::cerr << "Fallo en el grafo de sprites\n";
        return false;
    }
    if (!pm.run_code_string_sync(R"(
import numpy as np
pixels = np.zeros((144, 160, 4), dtype=np.uint8)
pixels[-1, -1, :] = 42
visemu.video.override_framebuffer(pixels[::-1, ::-1])
)")) return false;
    std::vector<uint32_t> result;
    if (!pm.copy_custom_framebuffer(result) || result.front() != 0x2A2A2A2A || result.back() != 0) return false;
    pm.clear_framebuffer_override();
    for (int id = 1; id <= 6; ++id) {
        NodeGraph graph;
        graph.load_preset(id);
        const auto source = compiler.compile(graph);
        if (source.empty() || !pm.run_code_string_sync(source)) return false;
        if (id == 1 || id == 5 || id == 6) {
            if (!pm.run_code_string_sync("_node_on_frame()")) return false;
        }
        pm.stop_script();
    }
    NodeGraph graph;
    auto* write = registry.instantiate(graph, "event_on_write", 0, 0);
    auto* message = registry.instantiate(graph, "ui_show_notification", 0, 0);
    graph.add_link(write->outputs.front().id, message->inputs.front().id);
    graph.add_link(write->find_output("Value")->id, message->find_input("Message")->id);
    message->find_input("Title")->default_value = "Dato \"real\"\n{valor}";
    static_cast<void>(pm.drain_toasts());
    const auto source = compiler.compile(graph);
    if (source.empty() || !pm.run_code_string_sync(source + "visemu.memory.write_byte(0xC000, 42)\n")) return false;
    const auto toasts = pm.drain_toasts();
    pm.stop_script();
    return total > 0 && toasts.size() == 1 && toasts.front().message == "42";
}

static bool check_combined_input(visemu::plugins::PluginManager& pm,
                                 tremu::accessibility::AccessibilityPipeline& pipeline) {
    if (!pm.run_code_string_sync(R"(
import visemu
fixture = package_tests()
fixture.setUp()
a, speed, notice = fixture.rule_blocks()
blocks = [a, dict(a, values={"button": "B"}), dict(speed, inputs=[0, 1], match="any"),
          dict(notice, inputs=[0, 1], match="all")]
rules = fixture.registry
rules.api = visemu
rules.subscribe = visemu.system.on_frame
speed_before = visemu.system.get_speed()
rules.session(True)
rules.save_rule("", "Tiempo extra", blocks)
)")) return false;
    auto processed = std::make_shared<std::binary_semaphore>(0);
    auto marker = pm.register_frame_callback([processed]() { processed->release(); });
    static_cast<void>(pm.drain_toasts());
    std::vector<uint32_t> pixels(160 * 144);
    uint64_t index = 0;
    auto send = [&](bool a, bool b) {
        // El trabajador de plugins descarta imágenes que llegan a más de 30 Hz.
        std::this_thread::sleep_for(std::chrono::milliseconds(40));
        pipeline.set_raw_input(tremu::core::Button::A, a);
        pipeline.set_raw_input(tremu::core::Button::B, b);
        pipeline.update(0.016f);
        pm.publish_frame(pixels, ++index);
        return processed->try_acquire_for(std::chrono::seconds(2));
    };
    bool passed = send(true, false) && pm.drain_toasts().empty() &&
        pm.run_code_string_sync("assert abs(visemu.system.get_speed() - 0.7) < 0.001") &&
        send(true, true) && send(true, true) && pm.drain_toasts().size() == 1 &&
        send(false, true) && pm.run_code_string_sync("assert abs(visemu.system.get_speed() - 0.7) < 0.001") &&
        send(false, false) &&
        pm.run_code_string_sync("assert visemu.system.get_speed() == speed_before");
    pm.unregister_frame_callback(marker);
    pipeline.release_inputs();
    return pm.run_code_string_sync("rules.session(False)\nfixture.doCleanups()") && passed;
}

int main(int argc, char** argv) {
    std::cout << "==========================================\n";
    std::cout << "  VisEmu - Tests Interprete Python Embebido\n";
    std::cout << "==========================================\n\n";

    auto core = tremu::core::create_emulator_core();
    const bool test_api = argc == 2 && std::string_view(argv[1]) == "--api";
    const bool slot_write = argc == 2 && std::string_view(argv[1]) == "--slot-write";
    const bool slot_read = argc == 2 && std::string_view(argv[1]) == "--slot-read";
    {
        std::vector<uint8_t> cartridge(0x8000);
        cartridge[0x100] = 0x34;
        cartridge[0x101] = 0x12;
        cartridge[0x104] = 0x91;
        cartridge[0x105] = 0x73;
        cartridge[0x1234] = 0xFF; // Valor de comparación del código Game Genie 422-34E-105.
        cartridge[0x14D] = 0xE7;
        if (!core->load_rom(cartridge)) return 1;
    }
    tremu::accessibility::AccessibilityPipeline pipeline;

    std::cout << "[TEST] Inicializando interprete Python y modulo 'visemu'...\n";
    auto& pm = visemu::plugins::PluginManager::instance();
    bool ok = pm.initialize(core.get(), &pipeline);
    if (!ok) {
        std::cerr << "Fallo la inicializacion de Python\n";
        return 1;
    }
    std::cout << "  -> PASADO: Interprete embebido levantado con GIL gestionado.\n";

    if (slot_write || slot_read) {
        bool passed = false;
        if (slot_write) {
            core->write_byte(0xC000, 0x5A);
            passed = pm.save_state_slot(9);
        } else {
            passed = pm.load_state_slot(9) && core->read_byte(0xC000) == 0x5A;
            auto other = std::vector<uint8_t>(core->get_rom_data().begin(), core->get_rom_data().end());
            other[0x200] ^= 0xFF;
            passed = passed && core->load_rom(other) && !pm.load_state_slot(9) && core->read_byte(0xC000) == 0;
        }
        pm.shutdown();
        return passed ? 0 : 1;
    }
    if (test_api) {
        const bool passed = check_node_api(pm) && pm.run_script_file_sync("tests/python/test_visemu_runtime.py");
        if (!passed) for (const auto& line : pm.get_logs()) std::cerr << line << '\n';
        pm.shutdown();
        return passed ? 0 : 1;
    }
    const auto token = pm.register_frame_callback([] {}, true);
    pm.stop_script();
    const bool survived = pm.unregister_frame_callback(token);
    const bool packages_ok = pm.run_code_string_sync(R"(
import runpy, unittest
package_tests = runpy.run_path("tests/python/test_vismod.py")["PackageTests"]
suite = unittest.defaultTestLoader.loadTestsFromTestCase(package_tests)
result = unittest.TextTestRunner(verbosity=2).run(suite)
if not result.wasSuccessful() or result.skipped:
    raise RuntimeError("Fallaron las pruebas de módulos")
)");
    const bool combined = packages_ok && check_combined_input(pm, pipeline);
    if (!survived || !combined || (argc == 2 && std::string_view(argv[1]) == "--mods")) {
        for (const auto& entry : pm.get_logs()) std::cout << entry << '\n';
        pm.shutdown();
        return survived && combined ? 0 : 1;
    }

    std::cout << "[TEST] Ejecutando script de prueba de modulo 'visemu'...\n";
    // Publicar un cuadro de prueba
    std::vector<uint32_t> test_fb(160 * 144, 0xFF55AA33);
    pm.publish_frame(test_fb, 1);

    bool script_ok = pm.run_script_file("plugins/test_plugin.py");
    if (!script_ok) {
        std::cerr << "Fallo al despachar el script\n";
        return 1;
    }

    // Esperar a que el hilo asincrono complete el script
    int wait_count = 0;
    while (pm.is_script_running() && wait_count < 100) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        wait_count++;
    }

    // Test 3: Ejecutar scripts nuevos de plugins
    std::cout << "[TEST] Ejecutando rainbow_cycle.py...\n";
    assert(pm.run_script_file("plugins/rainbow_cycle.py") && "Fallo al despachar rainbow_cycle.py");
    std::this_thread::sleep_for(std::chrono::milliseconds(200));

    std::cout << "[TEST] Ejecutando hud_overlay.py...\n";
    assert(pm.run_script_file("plugins/hud_overlay.py") && "Fallo al despachar hud_overlay.py");
    std::this_thread::sleep_for(std::chrono::milliseconds(200));

    std::cout << "[TEST] Ejecutando hardware_dump.py...\n";
    assert(pm.run_script_file("plugins/hardware_dump.py") && "Fallo al despachar hardware_dump.py");
    std::this_thread::sleep_for(std::chrono::milliseconds(200));

    std::cout << "[TEST] Ejecutando audio_synth.py...\n";
    assert(pm.run_script_file("plugins/audio_synth.py") && "Fallo al despachar audio_synth.py");
    std::this_thread::sleep_for(std::chrono::milliseconds(200));

    std::cout << "[TEST] Ejecutando advanced_engine_inspect.py (Nuevas APIs de Hardware y Motor)...\n";
    bool adv_ok = pm.run_script_file_sync("plugins/advanced_engine_inspect.py");
    assert(adv_ok && "Fallo en ejecucion sincrona de advanced_engine_inspect.py");

    std::cout << "[TEST] Ejecutando custom_shader_fx.py (NumPy Framebuffer Override)...\n";
    bool shader_ok = pm.run_script_file_sync("plugins/custom_shader_fx.py");
    assert(shader_ok && "Fallo al ejecutar custom_shader_fx.py");
    // The script registers a frame callback. Publish a new frame and wait for its execution.
    std::this_thread::sleep_for(std::chrono::milliseconds(40));
    auto shader_done = std::make_shared<std::binary_semaphore>(0);
    const auto shader_marker = pm.register_frame_callback([shader_done] { shader_done->release(); });
    pm.publish_frame(test_fb, 2);
    assert(shader_done->try_acquire_for(std::chrono::seconds(2)));
    pm.unregister_frame_callback(shader_marker);
    assert(pm.has_framebuffer_override() && "Debe haberse activado el override de framebuffer por Python");
    std::vector<uint32_t> custom_fb;
    assert(pm.copy_custom_framebuffer(custom_fb) && "Debe copiarse el framebuffer modificado por Python");
    assert(custom_fb.size() == 160 * 144 && "El tamano del framebuffer customizado debe ser 160x144");
    pm.clear_framebuffer_override();
    assert(!pm.has_framebuffer_override() && "El override debe limpiarse correctamente");

    std::cout << "[TEST] Ejecutando game_genie.py (Cheats & Memory Dumps)...\n";
    bool genie_ok = pm.run_script_file_sync("plugins/game_genie.py");
    assert(genie_ok && "Fallo al ejecutar game_genie.py");

    std::cout << "[TEST] Ejecutando copper_raster_fx.py (Copper Bars, Distorsión Scanline, Audio & Screen FX)...\n";
    bool copper_ok = pm.run_script_file_sync("plugins/copper_raster_fx.py");
    assert(copper_ok && "Fallo al ejecutar copper_raster_fx.py");
    std::cout << "[TEST] Ejecutando test_visemu_runtime.py (Suite Completa)...\n";
    bool suite_ok = pm.run_script_file_sync("tests/python/test_visemu_runtime.py");
    assert(suite_ok && "Fallo al ejecutar test_visemu_runtime.py");
    std::cout << "  -> PASADO: Suite completa de runtime visemu ejecutada al 100%.\n";
    std::cout << "  -> PASADO: Copper Raster FX ejecutado al 100%.\n";

    // Verificar toasts emitidos por Python
    auto drained_toasts = pm.drain_toasts();
    std::cout << "[TEST] Toasts emitidos por Python: " << drained_toasts.size() << "\n";
    assert(!drained_toasts.empty() && "Deben haberse emitido notificaciones Toast desde Python");

    std::cout << "[TEST] Publicando cuadros para probar los callbacks y el bucle...\n";
    for (int i = 0; i < 5; ++i) {
        pm.publish_frame(test_fb, i + 2);
        std::this_thread::sleep_for(std::chrono::milliseconds(25));
    }

    // Drenar comandos generados por Python
    pm.drain_commands(*core, pipeline);

    std::cout << "[TEST] Probando callbacks de scanline y watchdog de presupuesto...\n";
    int scan_count = 0;
    pm.register_scanline_callback(10, [&scan_count](uint8_t line) {
        (void)line;
        scan_count++;
    });
    pm.on_scanline(10);
    assert(scan_count == 1 && "El callback de scanline debio ejecutarse");

    // Probar que un callback lento (>5ms) es desactivado de inmediato por el watchdog
    int slow_scan_count = 0;
    pm.register_scanline_callback(20, [&slow_scan_count](uint8_t line) {
        (void)line;
        slow_scan_count++;
        std::this_thread::sleep_for(std::chrono::milliseconds(6));
    });
    pm.on_scanline(20);
    assert(slow_scan_count == 1 && "Primera ejecucion lenta debe completarse");
    pm.on_scanline(20);
    assert(slow_scan_count == 1 && "El watchdog debio desactivar el callback de scanline lento");
    pm.clear_scanline_callbacks();

    std::cout << "[TEST] Probando callbacks de serial y watchdog de presupuesto...\n";
    int serial_count = 0;
    pm.register_serial_callback([&serial_count](uint8_t byte) {
        (void)byte;
        serial_count++;
    });
    pm.on_serial_output(0x55);
    assert(serial_count == 1 && "El callback serial debio ejecutarse");
    pm.clear_serial_callbacks();

    std::cout << "[TEST] Verificando logs generados por Python...\n";
    auto logs = pm.get_logs();
    for (const auto& l : logs) {
        std::cout << "  [Log Python] " << l << "\n";
    }
    assert(!logs.empty() && "Deben haberse registrado logs de Python");

    std::cout << "\n[TEST] Finalizando interprete Python...\n";
    pm.shutdown();
    std::cout << "  -> PASADO: Finalizacion limpia de Python.\n";

    std::cout << "\n==========================================\n";
    std::cout << "  TODAS LAS PRUEBAS DE PYTHON EMBEBIDO OK!\n";
    std::cout << "==========================================\n";
    return 0;
}
