#ifdef NDEBUG
#undef NDEBUG
#endif
#include "tremu/accessibility.hpp"
#include "tremu/core.hpp"
#include "frontend/aid_profile.hpp"
#include <iostream>
#include <cassert>

static void test_latch_toggle() {
    std::cout << "[TEST] Verificando modificador Latch / Toggle (Fijacion de estado)...\n";

    tremu::accessibility::AccessibilityPipeline pipeline;
    auto& cfg = pipeline.get_config(tremu::core::Button::A);
    cfg.latch_mode = true;

    assert(!pipeline.is_button_pressed(tremu::core::Button::A));

    // 1. Pulsación única (subida y bajada)
    pipeline.set_raw_input(tremu::core::Button::A, true);
    pipeline.update(0.016f);
    assert(pipeline.is_latched(tremu::core::Button::A));
    assert(pipeline.is_button_pressed(tremu::core::Button::A));

    pipeline.set_raw_input(tremu::core::Button::A, false);
    pipeline.update(0.016f);
    // Debe permanecer fijado (latched) aunque se suelte la entrada física
    assert(pipeline.is_latched(tremu::core::Button::A));
    assert(pipeline.is_button_pressed(tremu::core::Button::A));

    // 2. Segunda pulsación: debe liberar la fijación
    pipeline.set_raw_input(tremu::core::Button::A, true);
    pipeline.update(0.016f);
    assert(!pipeline.is_latched(tremu::core::Button::A));

    pipeline.set_raw_input(tremu::core::Button::A, false);
    pipeline.update(0.016f);
    assert(!pipeline.is_button_pressed(tremu::core::Button::A));

    std::cout << "  -> PASADO: Latch/Toggle fija y libera estado correctamente.\n";
}

static void test_dwell_timer() {
    std::cout << "[TEST] Verificando Dwell Timer (Fijacion de mirada / cursor asistivo)...\n";

    tremu::accessibility::AccessibilityPipeline pipeline;
    auto& cfg = pipeline.get_config(tremu::core::Button::B);
    cfg.dwell_time_sec = 0.5f;

    // Hover durante 0.3s (insuficiente)
    pipeline.set_hover_state(tremu::core::Button::B, true);
    pipeline.update(0.3f);
    assert(!pipeline.is_button_pressed(tremu::core::Button::B));
    assert(pipeline.get_dwell_progress(tremu::core::Button::B) > 0.5f);

    // Hover alcanza 0.5s -> Dispara
    pipeline.update(0.25f);
    assert(pipeline.is_button_pressed(tremu::core::Button::B));
    assert(pipeline.get_dwell_progress(tremu::core::Button::B) >= 1.0f);

    // Si deja de mirar (hover = false), se libera
    pipeline.set_hover_state(tremu::core::Button::B, false);
    pipeline.update(0.016f);
    assert(!pipeline.is_button_pressed(tremu::core::Button::B));
    assert(pipeline.get_dwell_progress(tremu::core::Button::B) == 0.0f);

    std::cout << "  -> PASADO: Dwell Timer activa boton exactamente al alcanzar el umbral.\n";
}

static void test_autofire() {
    std::cout << "[TEST] Verificando Auto-Fire Regulable...\n";

    tremu::accessibility::AccessibilityPipeline pipeline;
    auto& cfg = pipeline.get_config(tremu::core::Button::A);
    cfg.auto_fire = true;
    cfg.auto_fire_rate_hz = 10.0f; // Periodo = 0.1s (50ms ON, 50ms OFF)

    pipeline.set_raw_input(tremu::core::Button::A, true);

    // En t = 0.02s (< 50ms) -> Debe estar ON
    pipeline.update(0.02f);
    assert(pipeline.is_button_pressed(tremu::core::Button::A));

    // En t = 0.07s (> 50ms y < 100ms) -> Debe estar OFF
    pipeline.update(0.05f);
    assert(!pipeline.is_button_pressed(tremu::core::Button::A));

    // En t = 0.12s (nuevo periodo) -> Vuelve a ON
    pipeline.update(0.05f);
    assert(pipeline.is_button_pressed(tremu::core::Button::A));

    std::cout << "  -> PASADO: Auto-Fire oscila correctamente a la frecuencia indicada.\n";
}

static void test_core_integration_ff00() {
    std::cout << "[TEST] Verificando integracion con el registro Joypad ($FF00) de la consola portátil...\n";

    auto core = tremu::core::create_emulator_core();
    tremu::accessibility::AccessibilityPipeline pipeline;

    // Configurar Start en modo Latch
    auto& cfg = pipeline.get_config(tremu::core::Button::Start);
    cfg.latch_mode = true;

    core->write_byte(0xFF00, 0x10); // P15 bajo selecciona A, B, Select y Start.
    uint8_t val = core->read_byte(0xFF00) & 0x0F;
    assert((val & 0x08) != 0); // Bit 3 es Start (1 = no pulsado)

    // Activar Start via pipeline
    pipeline.set_raw_input(tremu::core::Button::Start, true);
    pipeline.update(0.016f);
    pipeline.apply_to_core(*core);

    // Ahora Start debe estar pulsado (bit 3 en 0 en $FF00)
    val = core->read_byte(0xFF00) & 0x0F;
    assert((val & 0x08) == 0); // Bit 3 en 0 (activo bajo = pulsado!)

    // Soltar entrada fisica
    pipeline.set_raw_input(tremu::core::Button::Start, false);
    pipeline.update(0.016f);
    pipeline.apply_to_core(*core);

    // Como esta en Latch, DEBE seguir pulsado en $FF00!
    val = core->read_byte(0xFF00) & 0x0F;
    assert((val & 0x08) == 0);

    // Liberar latches de emergencia
    pipeline.release_all_latches();
    pipeline.update(0.016f);
    pipeline.apply_to_core(*core);

    // Debe volver a 1 (no pulsado)
    val = core->read_byte(0xFF00) & 0x0F;
    assert((val & 0x08) != 0);

    std::cout << "  -> PASADO: Integracion del Pipeline con el Joypad ($FF00) verificada.\n";
}

static void test_button_routes() {
    using namespace tremu::accessibility;
    auto core = tremu::core::create_emulator_core();
    AccessibilityPipeline pipeline;
    constexpr std::array<std::string_view, 8> names{
        "Derecha", "Izquierda", "Arriba", "Abajo", "A", "B", "Select", "Start"
    };
    unsigned seen = 0;
    for (const auto& [button, name] : buttons) {
        const auto index = static_cast<unsigned>(button);
        assert(names[index] == name);
        seen |= 1u << index;
        auto& config = pipeline.get_config(button);
        config.dwell_time_sec = 0;
        pipeline.set_hover_state(button, true);
        pipeline.update(2);
        assert(!pipeline.is_button_pressed(button));
        pipeline.set_raw_input(button, true, InputSource::Pointer);
        pipeline.set_raw_input(button, true, InputSource::Keyboard);
        pipeline.set_raw_input(button, false, InputSource::Pointer);
        pipeline.update(0.016f);
        pipeline.apply_to_core(*core);
        core->write_byte(0xFF00, index < 4 ? 0x20 : 0x10);
        assert((core->read_byte(0xFF00) & 15) == (15 ^ (1 << (index % 4))));
        pipeline.set_raw_input(button, false, InputSource::Keyboard);
        pipeline.update(0.016f);
        assert(!pipeline.is_button_pressed(button));
        config.latch_mode = true;
        pipeline.set_raw_input(button, true, InputSource::Switch);
        pipeline.update(0.016f);
        assert(pipeline.is_button_pressed(button));
        pipeline.release_inputs();
        pipeline.apply_to_core(*core);
        assert(config.latch_mode && !pipeline.is_latched(button));
        assert((core->read_byte(0xFF00) & 15) == 15);
    }
    assert(seen == 255);

    const auto button = tremu::core::Button::A;
    pipeline.get_config(button).dwell_time_sec = 0.5f;
    pipeline.set_hover_state(button, true);
    pipeline.set_raw_input(button, true, InputSource::Pointer);
    pipeline.update(0.01f);
    pipeline.set_raw_input(button, false, InputSource::Pointer);
    pipeline.update(1.0f);
    assert(pipeline.is_latched(button));
    pipeline.set_hover_state(button, false);
    pipeline.update(0.01f);
    pipeline.set_hover_state(button, true);
    pipeline.update(0.6f);
    assert(!pipeline.is_latched(button));
}

static void test_saved_aids() {
    using tremu::frontend::AidProfile;
    using tremu::core::Button;
    using tremu::accessibility::InputSource;
    AidProfile profile;
    profile.show_pad = true;
    profile.scanning = true;
    profile.interval = 1.25f;
    profile.aids[static_cast<size_t>(Button::A)] = {{true, false, 8, 0}, true};
    profile.aids[static_cast<size_t>(Button::Left)] = {{true, false, 8, 0.45f}, true};
    profile.aids[static_cast<size_t>(Button::B)] = {{false, true, 12, 0}, false};
    AidProfile::Buffer file;
    const auto size = profile.serialize(file);
    assert(size > 0);
    AidProfile restored;
    assert(restored.parse({file.data(), size}));
    assert(!restored.parse({file.data(), size / 2}));
    assert(!restored.parse("VisEmu-1 0 0 -1"));
    assert(restored.scanning && restored.show_pad && restored.interval == 1.25f);

    tremu::accessibility::AccessibilityPipeline input;
    auto core = tremu::core::create_emulator_core();
    for (const auto& item : tremu::accessibility::buttons) restored.apply(input, item.button);
    assert(!input.get_config(Button::B).auto_fire);
    assert(restored.aids[static_cast<size_t>(Button::B)].config.auto_fire_rate_hz == 12);
    input.set_raw_input(Button::A, true, InputSource::Pointer);
    input.set_hover_state(Button::Left, true);
    input.update(0.5f);
    input.set_raw_input(Button::A, false, InputSource::Pointer);
    input.update(0.016f);
    input.apply_to_core(*core);
    core->write_byte(0xFF00, 0x10);
    assert((core->read_byte(0xFF00) & 15) == 14);
    restored.aids[static_cast<size_t>(Button::A)].enabled = false;
    restored.apply(input, Button::A);
    input.update(0.016f);
    input.apply_to_core(*core);
    assert((core->read_byte(0xFF00) & 15) == 15);
    core->write_byte(0xFF00, 0x20);
    assert((core->read_byte(0xFF00) & 15) == 13);
}

static void test_combined_buttons() {
    using tremu::core::Button;
    using tremu::frontend::AidProfile;
    using tremu::frontend::compatible_pair;
    assert(!compatible_pair(0, 1) && !compatible_pair(3, 2));
    assert(!compatible_pair(5, 5) && !compatible_pair(4, 8));
    assert(compatible_pair(4, 5) && compatible_pair(1, 2));
    std::string legacy = "VisEmu-1 0 1 0.80\n";
    for (int i = 0; i < 8; ++i) legacy += i == 4 ? "1 1 0 8.00 0.00\n" : "0 0 0 8.00 0.00\n";
    AidProfile profile;
    assert(profile.parse(legacy));
    auto& a = profile.aids[static_cast<size_t>(Button::A)];
    assert(a.enabled && a.config.latch_mode && !a.config.companion);
    a.config.companion = Button::B;
    profile.aids[static_cast<size_t>(Button::B)] = {{false, false, 8, 0, Button::Start}, true};
    AidProfile::Buffer data;
    const auto length = profile.serialize(data);
    AidProfile restored;
    assert(restored.parse({data.data(), length}));
    auto core = tremu::core::create_emulator_core();
    tremu::accessibility::AccessibilityPipeline input;
    for (const auto& item : tremu::accessibility::buttons) restored.apply(input, item.button);
    auto read = [&] {
        input.update(0.016f);
        input.apply_to_core(*core);
        core->write_byte(0xFF00, 0x10);
        return core->read_byte(0xFF00) & 15;
    };
    input.set_raw_input(Button::A, true);
    assert(read() == 12); // A + B, sin activar Start en cadena.
    input.set_raw_input(Button::A, false);
    assert(read() == 12);
    input.set_raw_input(Button::B, true);
    assert(read() == 4);
    input.set_raw_input(Button::A, true);
    assert(read() == 5); // La pulsación independiente de B sigue activa.
    input.release_inputs();
    assert(read() == 15);
}

int main() {
    std::cout << "==========================================\n";
    std::cout << "  Tr_emu - Tests Capa de Accesibilidad    \n";
    std::cout << "==========================================\n\n";

    test_latch_toggle();
    test_dwell_timer();
    test_autofire();
    test_core_integration_ff00();
    test_button_routes();
    test_saved_aids();
    test_combined_buttons();

    std::cout << "\n==========================================\n";
    std::cout << "  TODAS LAS PRUEBAS DE ACCESIBILIDAD OK!  \n";
    std::cout << "==========================================\n";
    return 0;
}
