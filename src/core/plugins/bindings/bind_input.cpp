#include "bindings_common.hpp"

namespace visemu::plugins {

void bind_input(nb::module_ m) {
m.def("press_button", [](const std::string& button_name, bool pressed) {
        tremu::core::Button btn = parse_button_name(button_name);
        visemu::plugins::PluginManager::instance().enqueue_button(btn, pressed);
    }, nb::arg("button_name"), nb::arg("pressed") = true,
       "Presiona un boton de la consola ('A', 'B', 'UP', 'DOWN', 'LEFT', 'RIGHT', 'SELECT', 'START')");

    m.def("release_button", [](const std::string& button_name) {
        tremu::core::Button btn = parse_button_name(button_name);
        visemu::plugins::PluginManager::instance().enqueue_button(btn, false);
    }, nb::arg("button_name"), "Libera un boton de la consola");

    m.def("set_latch", [](const std::string& button_name, bool enabled) {
        tremu::core::Button btn = parse_button_name(button_name);
        visemu::plugins::PluginManager::instance().enqueue_latch(btn, enabled);
    }, nb::arg("button_name"), nb::arg("enabled") = true,
       "Activa o desactiva la fijacion (latch / toggle) de un boton");

    m.def("set_autofire", [](const std::string& button_name, bool enabled, float rate_hz) {
        if (rate_hz <= 0.0f || std::isnan(rate_hz)) {
            throw std::invalid_argument("La frecuencia de autofire debe ser mayor a 0 Hz");
        }
        tremu::core::Button btn = parse_button_name(button_name);
        visemu::plugins::PluginManager::instance().enqueue_autofire(btn, enabled, rate_hz);
    }, nb::arg("button_name"), nb::arg("enabled") = true, nb::arg("rate_hz") = 10.0f,
       "Activa o desactiva la rafaga continua (Auto-fire) de un boton a la frecuencia dada");

    m.def("set_dwell", [](const std::string& button_name, float seconds) {
        if (seconds < 0.0f || std::isnan(seconds)) {
            throw std::invalid_argument("El tiempo de dwell no puede ser negativo");
        }
        tremu::core::Button btn = parse_button_name(button_name);
        visemu::plugins::PluginManager::instance().enqueue_dwell(btn, seconds);
    }, nb::arg("button_name"), nb::arg("seconds") = 0.8f,
       "Configura el tiempo de fijacion de mirada/cursor (Dwell time) para un boton");

    m.def("release_all_latches", []() {
        visemu::plugins::PluginManager::instance().enqueue_release_all_latches();
    }, "Libera todos los botones fijados por Latch / Toggle");

    m.def("get_input_state", []() -> nb::dict {
        nb::dict d;
        auto& pm = visemu::plugins::PluginManager::instance();
        const auto states = pm.get_all_button_states();
        d["RIGHT"] = states[0];
        d["LEFT"] = states[1];
        d["UP"] = states[2];
        d["DOWN"] = states[3];
        d["A"] = states[4];
        d["B"] = states[5];
        d["SELECT"] = states[6];
        d["START"] = states[7];
        return d;
    }, "Devuelve un diccionario con el estado actual de los 8 botones de control");

    m.def("is_button_pressed", [](const std::string& button_name) -> bool {
        return visemu::plugins::PluginManager::instance().button_pressed(parse_button_name(button_name));
    }, nb::arg("button_name"), "Comprueba si un boton fisico o virtual esta presionado");

    m.def("start_input_recording", []() {
        visemu::plugins::PluginManager::instance().start_input_recording();
    }, "Inicia la grabacion fotograma a fotograma de las entradas del mando (TAS / Speedruns)");

    m.def("stop_input_recording", []() -> nb::list {
        auto recorded = visemu::plugins::PluginManager::instance().stop_input_recording();
        nb::list res;
        for (const auto& item : recorded) {
            nb::dict d;
            d["frame"] = item.frame_index;
            d["mask"] = item.buttons_mask;
            d["right"] = (item.buttons_mask & 0x01) != 0;
            d["left"]  = (item.buttons_mask & 0x02) != 0;
            d["up"]    = (item.buttons_mask & 0x04) != 0;
            d["down"]  = (item.buttons_mask & 0x08) != 0;
            d["a"]     = (item.buttons_mask & 0x10) != 0;
            d["b"]     = (item.buttons_mask & 0x20) != 0;
            d["select"]= (item.buttons_mask & 0x40) != 0;
            d["start"] = (item.buttons_mask & 0x80) != 0;
            res.append(d);
        }
        return res;
    }, "Detiene la grabacion de entradas y devuelve la lista de pulsaciones por fotograma");

    m.def("is_recording_inputs", []() -> bool {
        return visemu::plugins::PluginManager::instance().is_recording_inputs();
    }, "Comprueba si la grabacion de entradas Joypad esta activa");

    m.def("play_input_macro", [](nb::list macro_masks) {
        std::vector<uint8_t> masks;
        for (size_t i = 0; i < macro_masks.size(); ++i) {
            masks.push_back(nb::cast<uint8_t>(macro_masks[i]));
        }
        visemu::plugins::PluginManager::instance().queue_input_macro(masks);
    }, nb::arg("macro_masks"), "Reproduce una secuencia de entradas Joypad (macro TAS) fotograma a fotograma");

    auto get_mouse_impl = []() -> nb::dict {
        auto m = visemu::plugins::PluginManager::instance().get_mouse_viewport();
        nb::dict d;
        d["x"] = m.x;
        d["y"] = m.y;
        d["left"] = m.left;
        d["right"] = m.right;
        d["hover"] = m.hover;
        return d;
    };

    m.def("get_mouse", get_mouse_impl, "Devuelve las coordenadas del cursor proyectadas en el LCD consola portátil (0..159, 0..143) y estado de clics");

    m.def("inject_joypad", [](nb::dict buttons) {
        uint8_t mask = 0;
        if (buttons.contains("right") && nb::cast<bool>(buttons["right"]))   mask |= 0x01;
        if (buttons.contains("left") && nb::cast<bool>(buttons["left"]))     mask |= 0x02;
        if (buttons.contains("up") && nb::cast<bool>(buttons["up"]))         mask |= 0x04;
        if (buttons.contains("down") && nb::cast<bool>(buttons["down"]))     mask |= 0x08;
        if (buttons.contains("a") && nb::cast<bool>(buttons["a"]))           mask |= 0x10;
        if (buttons.contains("b") && nb::cast<bool>(buttons["b"]))           mask |= 0x20;
        if (buttons.contains("select") && nb::cast<bool>(buttons["select"])) mask |= 0x40;
        if (buttons.contains("start") && nb::cast<bool>(buttons["start"]))   mask |= 0x80;
        visemu::plugins::PluginManager::instance().inject_joypad_mask(mask);
    }, nb::arg("buttons"), "Inyecta un estado atomico de controles de botones para el siguiente fotograma (agentes de IA)");

    m.def("release_all_buttons", []() {
        visemu::plugins::PluginManager::instance().enqueue_release_all_latches();
        visemu::plugins::PluginManager::instance().inject_joypad_mask(0);
    }, "Libera inmediatamente todas las teclas y botones pulsados");

    m.def("is_latched", [](const std::string& button_name) -> bool {
        auto* pipe = visemu::plugins::PluginManager::instance().get_pipeline();
        if (!pipe) return false;
        tremu::core::Button btn = parse_button_name(button_name);
        return pipe->is_latched(btn);
    }, nb::arg("button_name"), "Comprueba si un boton se encuentra fijado por modo Latch / Toggle");

    m.def("get_dwell_progress", [](const std::string& button_name) -> float {
        auto* pipe = visemu::plugins::PluginManager::instance().get_pipeline();
        if (!pipe) return 0.0f;
        tremu::core::Button btn = parse_button_name(button_name);
        return pipe->get_dwell_progress(btn);
    }, nb::arg("button_name"), "Obtiene el progreso de activacion por fijacion de mirada/cursor (Dwell) de 0.0 a 1.0");

    m.def("set_hover", [](const std::string& button_name, bool hovering) {
        auto* pipe = visemu::plugins::PluginManager::instance().get_pipeline();
        tremu::core::Button btn = parse_button_name(button_name);
        if (pipe) {
            pipe->set_hover_state(btn, hovering);
        }
    }, nb::arg("button_name"), nb::arg("hovering") = true,
       "Actualiza el estado de posicionamiento del cursor o mirada (Hover) sobre un boton virtual para activacion Dwell");

    m.def("get_button_config", [](const std::string& button_name) -> nb::dict {
        nb::dict d;
        tremu::core::Button btn = parse_button_name(button_name);
        auto* pipe = visemu::plugins::PluginManager::instance().get_pipeline();
        if (!pipe) {
            d["latch_mode"] = false;
            d["auto_fire"] = false;
            d["auto_fire_rate_hz"] = 8.0f;
            d["dwell_time_sec"] = 0.6f;
            return d;
        }
        const auto& cfg = pipe->get_config(btn);
        d["latch_mode"] = cfg.latch_mode;
        d["auto_fire"] = cfg.auto_fire;
        d["auto_fire_rate_hz"] = cfg.auto_fire_rate_hz;
        d["dwell_time_sec"] = cfg.dwell_time_sec;
        return d;
    }, nb::arg("button_name"), "Devuelve la configuracion asistiva actual de un boton (latch, autofire, dwell)");

    m.def("set_orthogonal_dpad", [](bool enabled) {
        tremu::settings::SettingsManager::instance().controls.orthogonal_dpad_lock = enabled;
    }, nb::arg("enabled"), "Activa o desactiva el bloqueo ortogonal de 4 direcciones en la cruceta D-Pad");

    m.def("is_orthogonal_dpad", []() -> bool {
        return tremu::settings::SettingsManager::instance().controls.orthogonal_dpad_lock;
    }, "Indica si el bloqueo ortogonal de 4 direcciones en la cruceta D-Pad esta activo");

    m.def("get_joypad_mask", []() -> uint8_t {
        auto states = visemu::plugins::PluginManager::instance().get_all_button_states();
        uint8_t mask = 0;
        for (size_t i = 0; i < 8 && i < states.size(); ++i) {
            if (states[i]) {
                mask |= static_cast<uint8_t>(1u << i);
            }
        }
        return mask;
    }, "Devuelve la mascara binaria de 8 bits (0x00..0xFF) con el estado de todos los botones activos");

    m.def("get_joypad_register", []() -> nb::dict {
        nb::dict d;
        auto core = visemu::plugins::PluginManager::instance().lock_core();
        uint8_t p1 = core ? core->read_byte(0xFF00) : 0xFF;
        d["raw"] = p1;
        d["P1"] = p1;
        d["select_dpad"] = (p1 & 0x10) == 0;
        d["select_buttons"] = (p1 & 0x20) == 0;
        d["low_nibble"] = static_cast<uint8_t>(p1 & 0x0F);
        return d;
    }, "Lee y decodifica el registro hardware P1/JOYP ($FF00) de seleccion de matriz del mando");

    m.def("tap_button", [](const std::string& button_name, int hold_frames, int release_frames) {
        if (hold_frames < 1) {
            throw std::invalid_argument("hold_frames debe ser al menos 1");
        }
        if (release_frames < 0) {
            throw std::invalid_argument("release_frames no puede ser negativo");
        }
        tremu::core::Button btn = parse_button_name(button_name);
        uint8_t bit = static_cast<uint8_t>(1u << static_cast<uint8_t>(btn));
        std::vector<uint8_t> masks;
        masks.reserve(static_cast<size_t>(hold_frames + release_frames));
        for (int i = 0; i < hold_frames; ++i) masks.push_back(bit);
        for (int i = 0; i < release_frames; ++i) masks.push_back(0x00);
        visemu::plugins::PluginManager::instance().queue_input_macro(masks);
    }, nb::arg("button_name"), nb::arg("hold_frames") = 1, nb::arg("release_frames") = 1,
       "Encola una pulsacion determinista (tap) de un boton durante hold_frames seguida de release_frames en reposo");

    m.def("reset_pipeline", []() {
        auto& pm = visemu::plugins::PluginManager::instance();
        if (auto* pipe = pm.get_pipeline()) {
            pipe->reset();
        }
        pm.enqueue_release_all_latches();
        pm.inject_joypad_mask(0);
    }, "Reinicia por completo el pipeline de entrada asistiva (latches, autofire, dwell y botones pulsados)");

    m.def("get_controls_settings", []() -> nb::dict {
        auto& c = tremu::settings::SettingsManager::instance().controls;
        nb::dict d;
        d["default_dwell_time"] = c.default_dwell_time;
        d["default_autofire_rate"] = c.default_autofire_rate;
        d["switch_scan_interval"] = c.switch_scan_interval;
        d["orthogonal_dpad_lock"] = c.orthogonal_dpad_lock;
        return d;
    }, "Obtiene los parametros globales de configuracion de controles y accesibilidad");

    m.def("set_controls_settings", [](std::optional<float> default_dwell_time,
                                      std::optional<float> default_autofire_rate,
                                      std::optional<float> switch_scan_interval,
                                      std::optional<bool> orthogonal_dpad_lock) {
        auto& c = tremu::settings::SettingsManager::instance().controls;
        if (default_dwell_time.has_value()) {
            if (std::isnan(default_dwell_time.value()) || default_dwell_time.value() < 0.0f) {
                throw std::invalid_argument("default_dwell_time no puede ser negativo");
            }
            c.default_dwell_time = default_dwell_time.value();
        }
        if (default_autofire_rate.has_value()) {
            if (std::isnan(default_autofire_rate.value()) || default_autofire_rate.value() <= 0.0f) {
                throw std::invalid_argument("default_autofire_rate debe ser mayor a 0 Hz");
            }
            c.default_autofire_rate = default_autofire_rate.value();
        }
        if (switch_scan_interval.has_value()) {
            if (std::isnan(switch_scan_interval.value()) || switch_scan_interval.value() <= 0.0f) {
                throw std::invalid_argument("switch_scan_interval debe ser mayor a 0");
            }
            c.switch_scan_interval = switch_scan_interval.value();
        }
        if (orthogonal_dpad_lock.has_value()) {
            c.orthogonal_dpad_lock = orthogonal_dpad_lock.value();
        }
    }, nb::arg("default_dwell_time") = nb::none(),
       nb::arg("default_autofire_rate") = nb::none(),
       nb::arg("switch_scan_interval") = nb::none(),
       nb::arg("orthogonal_dpad_lock") = nb::none(),
       "Actualiza selectivamente los parametros globales de controles y accesibilidad");
}

} // namespace visemu::plugins
